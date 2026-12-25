// partition.studio: see Studio.cppm. One lock guards everything; one thread moves the engine while it runs.
module;

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <exception>
#include <expected>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

module partition.studio;

import partition.engraving;
import partition.exercises;
import partition.library;
import partition.midi;
import partition.pedagogy;
import partition.practice;
import partition.score;
import partition.synth;

namespace partition {
namespace {

constexpr auto   tickPeriod   = std::chrono::milliseconds(2);
constexpr double syncPeriod   = .25;   // the page is told the position again
constexpr double speedUp = .05, slowDown = .1, slowest = .3;
constexpr double restartBelow = .8;
constexpr double restBeforeStart = 1;   // seconds without a key after a stop: who plays on past the end is not starting again
constexpr int    ownSounds = 0, silence = -1;
constexpr int    replayMode = 3;
constexpr std::string_view exercisePrefix = "exercice-";

double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
std::int64_t clockTime() { return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }

/// What the learner played, to be heard again.
struct Take {
    double time{};
    double position{};
    int    pitch{}, velocity{};
};

}   // namespace

struct Studio::Impl {
    Impl(const Paths& paths, Listeners told)
        : listeners(std::move(told)), catalogue(paths.catalogue), library(paths.scores, paths.data), engraver(paths.engraving.string()), silent(paths.silent),
          midi([this](MidiMessage message) { onMidi(message); }, [this] { onDevicesChanged(); }, paths.instrument) {
        chooseDefaultOutput();
        if (!silent) synth = std::make_unique<Synth>();
        ready  = true;
        worker = std::thread([this] { run(); });
    }

    ~Impl() {
        {
            const std::scoped_lock lock(mutex);
            ready    = false;
            stopping = true;
            quiet();
        }
        wake.notify_all();
        worker.join();
    }

    // ----- sounds -----------------------------------------------------------------------------------------------------

    void sound(int pitch, int velocity) {
        if (velocity > 0) sounding.insert(pitch);
        else sounding.erase(pitch);
        if (silent || output == silence) return;
        if (output == ownSounds) synth->note(pitch, velocity);
        else midi.send(output, {static_cast<std::uint8_t>(velocity > 0 ? 0x90 : 0x80), static_cast<std::uint8_t>(pitch), static_cast<std::uint8_t>(velocity > 0 ? velocity : 64)});
    }

    void pedal(bool down) {
        listeners.pedal(down);
        if (silent || output == silence) return;
        if (output == ownSounds) synth->pedal(down);
        else midi.send(output, {0xB0, 64, static_cast<std::uint8_t>(down ? 127 : 0)});
    }

    void quiet() {
        for (const int pitch : std::exchange(sounding, {})) {
            sound(pitch, 0);
            if (ready) listeners.key(pitch, 0, 1);
        }
    }

    void chooseDefaultOutput() {
        const auto outputs = midi.outputs();
        output             = outputs.empty() ? ownSounds : outputs.front().id;
    }

    // ----- instruments ------------------------------------------------------------------------------------------------

    void onMidi(MidiMessage message) {
        if (!message.isNoteOn() && !message.isNoteOff() && !message.isPedal()) return;
        const std::scoped_lock lock(mutex);
        if (!ready) return;
        if (message.isPedal()) {   // a real pedal sends its whole travel
            if (const bool down = message.data2 >= 64; std::exchange(pedalDown, down) != down) listeners.pedal(down);
        }
        else played(message.data1, message.isNoteOn() ? message.data2 : 0);
    }

    void onDevicesChanged() {
        const std::scoped_lock lock(mutex);
        if (!ready) return;
        // The instrument that sounds was unplugged, or one came while nothing had been chosen.
        const bool gone = output != ownSounds && output != silence && !std::ranges::contains(midi.outputs(), output, &MidiPort::id);
        if (gone || !outputChosen) chooseDefaultOutput();
        listeners.devices(devices());
    }

    [[nodiscard]] DevicesView devices() const {
        DevicesView view{.chosen = output};
        for (auto& port : midi.inputs()) view.inputs.push_back(std::move(port.name));
        for (auto& port : midi.outputs()) view.outputIds.push_back(port.id), view.outputs.push_back(std::move(port.name));
        return view;
    }

    /// The learner pressed or released a key.
    void played(int pitch, int velocity) {
        const double time = now();
        listeners.key(pitch, velocity, 0);
        if (!engine || replaying) return;
        if (velocity > 0) {
            if (!engine->running() && request.autoStart && request.mode != std::to_underlying(Mode::listen)) startWith(time, pitch);
            engine->noteOn(time, pitch);
        }
        if (engine->running() && engine->position() >= 0) take.push_back({time, engine->position(), pitch, velocity});
        dispatch();
    }

    void startWith(double time, int pitch) {
        if (time - restlessAt < restBeforeStart) {
            restlessAt = time;
            return;
        }
        if (!engine->startOn(time, pitch)) return;
        dispatch();   // the page clears the last run before this note is judged
        wake.notify_all();
    }

    // ----- the engine -------------------------------------------------------------------------------------------------

    void run() {
        std::unique_lock lock(mutex);
        while (!stopping) {
            if (replaying) advanceReplay();
            else if (engine && engine->running()) {
                engine->advance(now());
                dispatch();
                if (now() - lastSync > syncPeriod) tellState();
            }
            else {
                wake.wait(lock, [this] { return stopping || replaying || (engine && engine->running()); });
                continue;
            }
            lock.unlock();
            std::this_thread::sleep_for(tickPeriod);
            lock.lock();
        }
    }

    void dispatch() {
        auto out = engine->take();
        if (out.empty()) return;
        for (const auto& s : out.sounds) {
            sound(s.pitch, s.velocity);
            listeners.key(s.pitch, s.velocity, s.hand == Hand::right ? 1 : 2);
        }
        for (const bool down : out.pedal) pedal(down);
        for (const bool strong : out.clicks) {
            if (!silent && output != silence) synth->click(strong);
            listeners.beat(strong);
        }
        if (!out.judgements.empty()) {
            JudgementsView view;
            for (const auto& j : out.judgements) {
                view.verdict.push_back(std::to_underlying(j.verdict));
                view.event.push_back(j.event);
                view.pitch.push_back(j.pitch);
                view.bar.push_back(j.bar);
                view.at.push_back(static_cast<int>(j.at));
                view.offset.push_back(j.offset);
            }
            listeners.judgements(view);
        }
        if (out.report) conclude(*out.report);
        if (out.moved) tellState();
        if (std::exchange(wasRunning, engine->running()) && !wasRunning) restlessAt = now();
    }

    void conclude(const Report& report) {
        lastTake           = std::exchange(take, {});
        const bool partial = std::exchange(partialRun, false);
        const auto stage   = partial ? -1 : request.stage;
        const auto run     = makeRun(report, pieceId, request.first, request.last, stage, clockTime());
        if (!partial && (report.settings.mode != Mode::listen || stage >= 0)) {
            library.appendToJournal(toLine(run));
            learned->add(run);
        }
        const auto conclusion = learned->conclude(run);
        ReportView view{.mode = std::to_underlying(run.mode), .stage = stage, .expected = report.expected, .hit = report.hit, .wrong = report.wrong, .missed = report.missed,
                        .onTime = report.onTime, .early = report.early, .late = report.late, .accuracy = run.accuracy, .punctuality = run.punctuality,
                        .meanOffset = run.meanOffset, .spread = run.spread, .hesitation = run.hesitation, .speed = run.speed};
        for (const auto& bar : report.bars) {
            view.bar.push_back(bar.bar);
            view.barExpected.push_back(bar.expected);
            view.barHit.push_back(bar.hit);
            view.barWrong.push_back(bar.wrong);
            view.barHesitation.push_back(bar.hesitation);
        }
        view.success    = succeeds(run);
        view.canReplay  = !lastTake.empty();
        view.followUp   = std::to_underlying(conclusion.followUp);
        view.focusFirst = conclusion.focusFirst;
        view.focusLast  = conclusion.focusLast;
        if (request.progressive && request.loop && run.mode == Mode::rhythm) {
            const double speed = run.speed;
            if (view.success) engine->setSpeed(now(), std::max(speed, std::min(1., speed + speedUp)));
            else if (run.accuracy < restartBelow) engine->setSpeed(now(), std::max(std::min(speed, slowest), speed - slowDown));
        }
        listeners.report(view);
    }

    void tellState() {
        lastSync = now();
        if (!engine) return;
        listeners.state({.mode = std::to_underlying(engine->settings().mode), .running = engine->running(), .waiting = engine->waiting(), .position = engine->position(),
                         .ticksPerSecond = engine->running() && !engine->waiting() ? engine->ticksPerSecond() : 0, .limit = engine->limit(), .speed = engine->settings().speed});
    }

    void advanceReplay() {
        const double elapsed = now() - replayStart;
        while (replayNext < lastTake.size() && lastTake[replayNext].time - lastTake.front().time <= elapsed) {
            const auto& t = lastTake[replayNext];
            sound(t.pitch, t.velocity);
            listeners.key(t.pitch, t.velocity, 1);
            ++replayNext;
            const bool   more = replayNext < lastTake.size();
            const double next = more ? lastTake[replayNext].position : t.position, wait = more ? lastTake[replayNext].time - t.time : 0;
            listeners.state({.mode = replayMode, .running = more, .waiting = false, .position = t.position, .ticksPerSecond = wait > 0 ? (next - t.position) / wait : 0,
                             .limit = next, .speed = 1});
        }
        if (replayNext >= lastTake.size()) stopReplay();
    }

    void stopReplay() {
        if (!std::exchange(replaying, false)) return;
        quiet();
        tellState();
    }

    void halt() {
        stopReplay();
        if (engine && engine->running()) {
            engine->pause(now());
            dispatch();
        }
        take.clear();
    }

    // ----- the score --------------------------------------------------------------------------------------------------

    /// `opening`: how to open it again, for the next start.
    ScoreView show(std::string id, std::string_view xml, const std::string& opening) {
        auto read = readMusicXml(xml);
        if (!read) throw std::runtime_error(read.error());
        halt();
        library.rememberLast(opening);
        engine.reset();
        lastTake.clear();
        pieceId  = std::move(id);
        document = std::move(*read);
        static_cast<void>(engraver.load(document.xml));
        learned.emplace(cutPassages(document.score), pieceId);
        for (const auto& line : library.journal()) {
            if (const auto run = fromLine(line)) {
                if (run->piece == pieceId) learned->add(*run);
                ratedHere = run->piece == pieceId;
            }
            else if (line.starts_with("rating\t") && line.size() == 8 && ratedHere) learned->rateLast(line.back() - '0');
        }
        ratedHere = false;

        const auto& score = document.score;
        ScoreView   view{.id = pieceId, .title = score.title, .composer = score.composer, .source = score.source, .fifths = score.fifths};
        for (const auto& n : score.notes) {
            view.noteId.push_back(n.id);
            view.notePitch.push_back(n.pitch);
            view.noteStep.push_back((n.step - 'A' + 5) % 7);
            view.noteOctave.push_back(n.octave);
            view.noteAlter.push_back(n.alter);
            view.noteHand.push_back(std::to_underlying(n.hand));
            view.noteOnset.push_back(static_cast<int>(n.onset));
            view.noteBar.push_back(n.bar);
            view.noteFinger.push_back(n.finger);
        }
        for (const auto& b : score.bars) {
            view.barNumber.push_back(b.number);
            view.barMark.push_back(b.mark);
            view.barStart.push_back(static_cast<int>(b.start));
            view.barLength.push_back(static_cast<int>(b.length));
        }
        for (const auto& c : score.clefs) {
            view.clefStaff.push_back(c.staff);
            view.clefAt.push_back(static_cast<int>(c.at));
            view.clefSign.push_back(c.sign);
            view.clefLine.push_back(c.line);
            view.clefOctave.push_back(c.octave);
        }
        return view;
    }

    void requireScore() const {
        if (!learned) throw std::runtime_error("Aucune partition n'est ouverte.");
    }

    Listeners                listeners;
    std::filesystem::path    catalogue;
    Library                  library;
    Engraver                 engraver;
    bool                     silent;
    std::mutex               mutex;
    std::condition_variable  wake;
    bool                     ready{}, stopping{};
    bool                     pedalDown{};   // the learner's
    std::unique_ptr<Synth>   synth;
    int                      output{ownSounds};
    bool                     outputChosen{};   // by the user
    std::set<int>            sounding;
    std::string              pieceId;
    Document                 document;
    std::optional<Progress>  learned;
    std::optional<Engine>    engine;
    Request                  request;
    bool                     partialRun{}, ratedHere{};
    double                   lastSync{};
    bool                     wasRunning{};
    double                   restlessAt{};   // when the last run stopped, or a key was struck too soon after
    std::vector<Take>        take, lastTake;
    bool                     replaying{};
    double                   replayStart{};
    std::size_t              replayNext{};
    std::thread              worker;
    MidiSystem               midi;   // last: its thread uses all the others
};

Studio::Studio(const Paths& paths, Listeners listeners) : impl_(std::make_unique<Impl>(paths, std::move(listeners))) {}
Studio::~Studio() = default;

std::vector<PieceView> Studio::pieces() const {
    std::vector<PieceView> views;
    for (auto& p : impl_->library.pieces()) views.push_back({std::move(p.id), std::move(p.title), std::move(p.composer), p.imported});
    return views;
}

ScoreView Studio::open(const std::string& id) {
    const auto xml = impl_->library.read(id);
    if (!xml) throw std::runtime_error(xml.error());
    const std::scoped_lock lock(impl_->mutex);
    return impl_->show(id, *xml, "open " + id);
}

ScoreView Studio::openLast() {
    std::istringstream words(impl_->library.last());
    std::string        how, what;
    int                level = 0;
    unsigned           seed  = 0;
    words >> how >> what >> level >> seed;
    try {
        if (how == "open") return open(what);
        if (how == "scale") return openScale(what);
        if (how == "chords") return openBrokenChords();
        if (how == "reading") return openReading(what == "2" ? 2 : what == "1" ? 1 : 0, level, seed);
    } catch (const std::exception&) {   // it was removed, or its file is damaged: another one will do
    }
    const auto pieces = impl_->library.pieces();
    if (pieces.empty()) throw std::runtime_error("La bibliothèque est vide.");
    return open(pieces.front().id);
}

ScoreView Studio::openReading(int clefs, int level, unsigned seed) {
    const std::scoped_lock lock(impl_->mutex);
    return impl_->show(std::string(exercisePrefix) + "lecture", readingExercise(static_cast<Reading>(std::clamp(clefs, 0, 2)), std::clamp(level, 1, 3), seed),
                       std::format("reading {} {} {}", clefs, level, seed));
}

ScoreView Studio::openScale(const std::string& key) {
    const std::scoped_lock lock(impl_->mutex);
    const char             name = key.empty() ? 'a' : key.front();
    // Some file systems ignore the case: minor and major keys get different names.
    return impl_->show(std::string(exercisePrefix) + "gamme-" + name + (name >= 'a' ? "-mineur" : "-majeur"), scaleExercise(name),
                       std::string("scale ") + name);
}

ScoreView Studio::openBrokenChords() {
    const std::scoped_lock lock(impl_->mutex);
    return impl_->show(std::string(exercisePrefix) + "accords", brokenChordExercise(), "chords");
}

std::string Studio::import(const std::string& fileName, std::span<const unsigned char> bytes) {
    auto id = impl_->library.import(fileName, bytes);
    if (!id) throw std::runtime_error(id.error());
    return *id;
}

std::string Studio::catalogue() const {
    std::ifstream file(impl_->catalogue, std::ios::binary);
    if (!file) throw std::runtime_error("Le catalogue est introuvable.");
    return {std::istreambuf_iterator<char>(file), {}};
}

std::string Studio::add(const CatalogueEntry& entry, std::span<const unsigned char> bytes) {
    auto id = impl_->library.add(entry, bytes);
    if (!id) throw std::runtime_error(id.error());
    return *id;
}

void Studio::remove(const std::string& id) {
    if (const auto done = impl_->library.remove(id); !done) throw std::runtime_error(done.error());
}

std::string Studio::engrave(double width, double zoom, bool continuous) {
    const std::scoped_lock lock(impl_->mutex);
    impl_->requireScore();
    auto svg = impl_->engraver.render({width, zoom, continuous});
    if (svg.empty()) throw std::runtime_error("Cette partition n'a pas pu être dessinée.");
    return svg;
}

TimelineView Studio::prepare(const Request& request) {
    const std::scoped_lock lock(impl_->mutex);
    impl_->requireScore();
    impl_->halt();
    impl_->request    = request;
    impl_->partialRun = false;
    auto line         = unroll(impl_->document.score, request.first, request.last, request.repeats);
    impl_->engine.emplace(std::move(line), Settings{.mode = static_cast<Mode>(std::clamp(request.mode, 0, 2)), .right = request.right, .left = request.left,
                                                    .accompany = request.accompany, .metronome = request.metronome, .countIn = request.countIn, .loop = request.loop,
                                                    .speed = request.speed, .onTimeWindow = request.onTimeWindow});
    const auto&  timeline = impl_->engine->timeline();
    const auto&  settings = impl_->engine->settings();
    TimelineView view{.length = static_cast<int>(timeline.length), .start = static_cast<int>(impl_->engine->position()), .tempo = timeline.tempos.front().quartersPerMinute};
    for (const auto& mark : timeline.tempos) {
        view.tempoAt.push_back(static_cast<int>(mark.at));
        view.tempoValue.push_back(mark.quartersPerMinute);
    }
    for (const auto& e : timeline.events) {
        view.at.push_back(static_cast<int>(e.at));
        view.duration.push_back(static_cast<int>(e.duration));
        view.pitch.push_back(e.pitch);
        view.hand.push_back(std::to_underlying(e.hand));
        view.note.push_back(e.note);
        view.bar.push_back(e.bar);
        view.mine.push_back(settings.mode != Mode::listen && (e.hand == Hand::right ? settings.right : settings.left) ? 1 : 0);
    }
    for (const auto& v : timeline.visits) {
        view.visitBar.push_back(v.bar);
        view.visitAt.push_back(static_cast<int>(v.at));
        view.visitLength.push_back(static_cast<int>(v.length));
    }
    for (std::size_t i = 0; i < timeline.beats.size(); ++i) {
        view.beatAt.push_back(static_cast<int>(timeline.beats[i]));
        view.beatStrong.push_back(timeline.strongBeats[i] ? 1 : 0);
    }
    impl_->restlessAt = 0;
    impl_->tellState();
    return view;
}

void Studio::play() {
    {
        const std::scoped_lock lock(impl_->mutex);
        impl_->stopReplay();
        if (!impl_->engine) return;
        impl_->engine->start(now());
        impl_->dispatch();
    }
    impl_->wake.notify_all();
}

void Studio::pause() {
    const std::scoped_lock lock(impl_->mutex);
    impl_->stopReplay();
    if (!impl_->engine) return;
    impl_->engine->pause(now());
    impl_->dispatch();
}

void Studio::seek(int at) {
    const std::scoped_lock lock(impl_->mutex);
    impl_->stopReplay();
    if (!impl_->engine) return;
    impl_->engine->seek(now(), at);
    impl_->take.clear();
    impl_->restlessAt = 0;
    impl_->partialRun = impl_->engine->position() > 0;   // a run that starts in the middle does not count
    impl_->dispatch();
}

void Studio::setSpeed(double speed) {
    const std::scoped_lock lock(impl_->mutex);
    // Slower than its stage asks: it is free practice from now on.
    if (impl_->request.stage >= 0 && speed < planOf(static_cast<Stage>(impl_->request.stage)).settings.speed) impl_->request.stage = -1;
    impl_->request.speed = speed;
    if (!impl_->engine) return;
    impl_->engine->setSpeed(now(), speed);
    impl_->dispatch();
}

void Studio::setOptions(bool loop, bool metronome, bool progressive, double onTimeWindow, bool autoStart) {
    const std::scoped_lock lock(impl_->mutex);
    impl_->request.loop        = loop;
    impl_->request.metronome   = metronome;
    impl_->request.progressive = progressive;
    impl_->request.autoStart   = autoStart;
    if (!impl_->engine) return;
    impl_->engine->setLoop(loop);
    impl_->engine->setMetronome(metronome);
    impl_->engine->setOnTimeWindow(onTimeWindow);
}

void Studio::replay() {
    {
        const std::scoped_lock lock(impl_->mutex);
        if (impl_->lastTake.empty()) return;
        if (impl_->engine && impl_->engine->running()) {
            impl_->engine->pause(now());
            impl_->dispatch();
        }
        impl_->replaying   = true;
        impl_->replayStart = now();
        impl_->replayNext  = 0;
    }
    impl_->wake.notify_all();
}

void Studio::rate(int rating) {
    const std::scoped_lock lock(impl_->mutex);
    if (!impl_->learned || impl_->learned->runs().empty() || rating < 1 || rating > 4) return;
    impl_->learned->rateLast(rating);
    impl_->library.appendToJournal("rating\t" + std::to_string(rating));
}

void Studio::key(int pitch, int velocity) {
    if (pitch < 21 || pitch > 108 || velocity < 0 || velocity > 127) return;
    const std::scoped_lock lock(impl_->mutex);
    impl_->sound(pitch, velocity);
    impl_->played(pitch, velocity);
}

ProgressView Studio::progress() {
    const std::scoped_lock lock(impl_->mutex);
    impl_->requireScore();
    const auto&  learned = *impl_->learned;
    const auto   today   = dayOf(clockTime());
    ProgressView view;
    for (std::size_t i = 0; i < learned.passages().size(); ++i) {
        const auto& p = learned.passages()[i];
        const auto& s = learned.states()[i];
        view.first.push_back(p.first);
        view.last.push_back(p.last);
        view.part.push_back(p.part);
        view.validated.push_back(s.validated);
        view.streak.push_back(s.streak);
        view.streakAt.push_back(s.streakAt);
        view.seen.push_back(s.lastDay != 0 ? 1 : 0);
        view.lastDay.push_back(s.lastDay == 0 ? 0 : static_cast<int>(s.lastDay - today));
        view.dueDay.push_back(s.dueDay == 0 ? 0 : static_cast<int>(s.dueDay - today));
        view.best.push_back(s.best);
        auto& stages = view.stages.emplace_back();
        for (const auto stage : p.stages) stages.push_back(std::to_underlying(stage));
    }
    const auto advice  = learned.advise(today);
    view.adviceReason  = std::to_underlying(advice.reason);
    view.advicePassage = advice.passage;
    view.adviceStage   = advice.stage;
    for (const auto& bar : learned.weakBars()) view.weakBar.push_back(bar.bar), view.weakRate.push_back(bar.errorRate);
    constexpr std::size_t shownRuns = 200;
    const auto&           runs      = learned.runs();
    for (std::size_t i = runs.size() > shownRuns ? runs.size() - shownRuns : 0; i < runs.size(); ++i) {
        const auto& r = runs[i];
        view.runTime.push_back(static_cast<double>(r.time));
        view.runAccuracy.push_back(r.accuracy);
        view.runPunctuality.push_back(r.punctuality);
        view.runSpeed.push_back(r.speed);
        view.runMeanOffset.push_back(r.meanOffset);
        view.runFirst.push_back(r.first);
        view.runLast.push_back(r.last);
        view.runMode.push_back(std::to_underlying(r.mode));
        view.runRating.push_back(r.rating);
    }
    return view;
}

Request Studio::requestFor(int passage, int stage) {
    const std::scoped_lock lock(impl_->mutex);
    impl_->requireScore();
    const auto& passages = impl_->learned->passages();
    if (passage < 0 || passage >= static_cast<int>(passages.size()) || stage < 0 || stage >= stageCount) throw std::runtime_error("Passage inconnu.");
    const auto& p    = passages[static_cast<std::size_t>(passage)];
    const auto  plan = planOf(static_cast<Stage>(stage));
    const auto& s    = plan.settings;
    return {.first = p.first, .last = p.last, .mode = std::to_underlying(s.mode), .right = s.right, .left = s.left, .speed = s.speed, .metronome = s.metronome,
            .accompany = s.mode != Mode::wait, .stage = stage};
}

int Studio::aidFor(int stage) const { return stage < 0 || stage >= stageCount ? 0 : planOf(static_cast<Stage>(stage)).aid; }

DevicesView Studio::devices() {
    const std::scoped_lock lock(impl_->mutex);
    return impl_->devices();
}

void Studio::chooseOutput(int id) {
    const std::scoped_lock lock(impl_->mutex);
    impl_->quiet();
    impl_->output       = id;
    impl_->outputChosen = true;
    impl_->listeners.devices(impl_->devices());
}

}   // namespace partition
