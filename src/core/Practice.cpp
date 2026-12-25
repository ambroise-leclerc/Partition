// partition.practice: the engine (see Practice.cppm).
module;

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numeric>
#include <tuple>
#include <utility>
#include <vector>

module partition.practice;

namespace partition {

namespace {
constexpr double closeEnough    = .22;   // seconds around a note within which a key is taken for it, at full tempo
constexpr double widestWindow   = .4;    // slower, the notes are further apart and so may be the learner
constexpr double slowestTempo   = 5;
constexpr double hesitationFrom = .4;   // looking at the page is not hesitating
constexpr int    rightVelocity = 66, leftVelocity = 52;
constexpr double heldPart = .96;   // a repeated note must be released before it is struck again
}   // namespace

Timeline unroll(const Score& score, int first, int last, bool withRepeats) {
    const int count = static_cast<int>(score.bars.size());
    first           = std::clamp(first, 0, std::max(0, count - 1));
    last            = std::clamp(last, first, std::max(0, count - 1));
    const bool       whole = first == 0 && last == count - 1;
    auto             order = playingOrder(score, withRepeats && whole);
    std::erase_if(order, [&](int bar) { return bar < first || bar > last; });
    if (order.empty())   // a range that only holds a first ending
        for (int bar = first; bar <= last; ++bar) order.push_back(bar);

    std::vector<std::vector<int>> notesOf(score.bars.size());
    for (std::size_t i = 0; i < score.notes.size(); ++i) notesOf[static_cast<std::size_t>(score.notes[i].bar)].push_back(static_cast<int>(i));

    Timeline line;
    Tick     at    = 0;
    double   tempo = 0;
    for (const int index : order) {
        const auto& bar   = score.bars[static_cast<std::size_t>(index)];
        const Tick  shift = at - bar.start, end = bar.start + bar.length;
        line.visits.push_back({index, at, bar.length});
        for (const int n : notesOf[static_cast<std::size_t>(index)]) {
            const auto& note = score.notes[static_cast<std::size_t>(n)];
            line.events.push_back({note.onset + shift, note.duration, note.pitch, note.hand, n, index, note.grace});
        }
        for (const auto& mark : score.tempos)
            if (mark.at <= bar.start || mark.at < end) {
                const Tick when = std::max(mark.at, bar.start) + shift;
                if (mark.quartersPerMinute == tempo && !line.tempos.empty()) continue;
                if (!line.tempos.empty() && line.tempos.back().at == when) line.tempos.back().quartersPerMinute = mark.quartersPerMinute;
                else line.tempos.push_back({when, mark.quartersPerMinute});
                tempo = mark.quartersPerMinute;
            }
        for (const auto& mark : score.pedals)
            if (mark.at >= bar.start && mark.at < end) line.pedals.push_back({mark.at + shift, mark.down});
        const Tick beat = ticksPerQuarter * 4 / bar.beatType, full = beat * bar.beats;
        const Tick upbeat = bar.length < full && index == order.front() ? full - bar.length : 0;
        for (Tick t = 0; t < bar.length; t += beat) {
            line.beats.push_back(at + t);
            line.strongBeats.push_back((t + upbeat) % full == 0 || (bar.beats > 3 && bar.beats % 3 == 0 && (t + upbeat) % (3 * beat) == 0));
        }
        if (index == order.front() && line.visits.size() == 1) {
            line.countIn = full + upbeat;
            line.fullBar = full;
            line.beat    = beat;
        }
        at += bar.length;
    }
    line.length = at;
    std::ranges::stable_sort(line.events, {}, [](const Event& e) { return std::tuple{e.at, e.hand, e.pitch}; });
    if (line.tempos.empty()) line.tempos.push_back({0, 90});
    return line;
}

Engine::Engine(Timeline timeline, Settings settings) : timeline_(std::move(timeline)), settings_(settings) {
    if (!settings_.right && !settings_.left) settings_.mode = Mode::listen;
    settings_.speed = std::clamp(settings_.speed, .1, 2.);
    for (std::size_t i = 0; i < timeline_.events.size(); ++i) {
        const auto& event = timeline_.events[i];
        if (!mine(event.hand)) continue;
        if (steps_.empty() || steps_.back().at != event.at) steps_.push_back({event.at, {}, event.grace});
        steps_.back().events.push_back(static_cast<int>(i));
        steps_.back().grace = steps_.back().grace && event.grace;
    }
    const Tick first = timeline_.events.empty() ? 0 : std::min<Tick>(0, timeline_.events.front().at);
    startAt_         = first;
    rewind(first);
}

void Engine::rewind(Tick at) {
    hit_.assign(timeline_.events.size(), 0);
    judged_.assign(timeline_.events.size(), 0);
    offsets_.clear();
    bars_.clear();
    totals_    = {};
    step_      = static_cast<std::size_t>(std::ranges::lower_bound(steps_, at, {}, &Step::at) - steps_.begin());
    position_  = static_cast<double>(at);
    played_    = position_ - .5;
    arrivedAt_ = -1;
    for (std::size_t i = 0; i < timeline_.events.size(); ++i) {
        const auto& event = timeline_.events[i];
        if (event.at < at) judged_[i] = 1;   // before the start: not asked
        else if (mine(event.hand)) {
            ++totals_.expected;
            ++barReport(event.bar).expected;
        }
    }
}

double Engine::tempoAt(double at) const {
    double tempo = timeline_.tempos.front().quartersPerMinute;
    for (const auto& mark : timeline_.tempos)
        if (static_cast<double>(mark.at) <= at) tempo = mark.quartersPerMinute;
    return std::max(slowestTempo, tempo);
}

double Engine::secondsBetween(double from, double to) const {
    return (to - from) * 60 / (tempoAt(std::min(from, to)) * ticksPerQuarter * settings_.speed);
}

double Engine::limit() const {
    if (settings_.mode == Mode::wait && step_ < steps_.size()) return static_cast<double>(steps_[step_].at);
    return static_cast<double>(timeline_.length);
}

std::vector<int> Engine::pending() const {
    std::vector<int> events;
    if (settings_.mode == Mode::wait && step_ < steps_.size())
        std::ranges::copy_if(steps_[step_].events, std::back_inserter(events), [this](int e) { return !hit_[static_cast<std::size_t>(e)]; });
    return events;
}

void Engine::start(double now) {
    if (running_) return;
    lastNow_ = now;
    running_ = true;
    if (finished()) rewind(startAt_);
    // A count-in gives the tempo before the first note; nothing to count when the score waits.
    if (settings_.countIn && settings_.mode != Mode::wait && position_ <= static_cast<double>(startAt_))
        position_ = static_cast<double>(std::min<Tick>(startAt_, 0) - timeline_.countIn);
    arrivedAt_    = -1;
    output_.moved = true;
    played_       = position_ - .5;   // what sounds right at the start is played too
    play();
}

bool Engine::startOn(double now, int pitch) {
    if (running_ || settings_.mode == Mode::listen) return false;
    const bool again = finished();
    const auto asked = [&](int e) { return again || !judged_[static_cast<std::size_t>(e)]; };
    auto       step  = std::ranges::find_if(steps_, [&](const Step& s) { return std::ranges::any_of(s.events, asked); });
    const auto holds = [&](const Step& s) {
        return std::ranges::any_of(s.events, [&](int e) { return asked(e) && timeline_.events[static_cast<std::size_t>(e)].pitch == pitch; });
    };
    while (step != steps_.end() && step->grace && !holds(*step)) ++step;   // an ornament may be left out
    if (step == steps_.end() || !holds(*step)) return false;
    if (again) rewind(startAt_);
    lastNow_      = now;
    running_      = true;
    position_     = static_cast<double>(step->at);
    played_       = position_ - .5;
    arrivedAt_    = -1;
    output_.moved = true;
    play();
    return true;
}

void Engine::pause(double now) {
    if (!running_) return;
    advance(now);
    running_ = false;
    silence();
    output_.moved = true;
}

void Engine::seek(double now, Tick at) {
    const bool wasRunning = std::exchange(running_, false);
    silence();
    rewind(std::clamp<Tick>(at, startAt_, timeline_.length));
    lastNow_      = now;
    running_      = wasRunning;
    output_.moved = true;
    if (running_) play();
}

void Engine::setSpeed(double now, double speed) {
    advance(now);
    settings_.speed = std::clamp(speed, .1, 2.);
    output_.moved   = true;
}

void Engine::advance(double now) {
    if (!running_) return;
    double left = now - lastNow_;
    lastNow_    = std::max(lastNow_, now);
    // By pieces of constant tempo.
    while (left > 0 && running_) {
        const double stop = limit();
        double       next = stop;
        for (const auto& mark : timeline_.tempos)
            if (static_cast<double>(mark.at) > position_) next = std::min(next, static_cast<double>(mark.at));
        const double needed = std::max(0., secondsBetween(position_, next));
        if (needed > left) {
            moveTo(position_ + left * ticksPerSecond());
            left = 0;
        }
        else {
            const bool stuck = next <= position_;
            moveTo(next);
            left -= needed;
            if (next >= static_cast<double>(timeline_.length)) {
                finish(now - left);
                return;
            }
            if (next >= stop) {   // the next notes are awaited
                if (arrivedAt_ < 0) {
                    arrivedAt_    = now - left;
                    output_.moved = true;
                }
                return;
            }
            if (stuck) return;
        }
    }
}

void Engine::moveTo(double target) {
    position_ = target;
    play();
    if (settings_.mode != Mode::rhythm) return;
    for (std::size_t i = 0; i < timeline_.events.size(); ++i) {
        const auto& event = timeline_.events[i];
        if (static_cast<double>(event.at) > position_) break;
        if (judged_[i] || !mine(event.hand)) continue;
        if (secondsBetween(static_cast<double>(event.at), position_) <= searchWindow()) continue;
        judged_[i] = 1;
        judge({Verdict::missed, static_cast<int>(i), event.pitch, event.bar, event.at, 0});
    }
}

/// Plays everything up to the position. What falls with an awaited note stays silent until the learner plays it.
void Engine::play() {
    const bool   awaited = settings_.mode == Mode::wait && step_ < steps_.size() && position_ >= limit();
    const double to      = awaited ? limit() - .5 : position_;
    if (to <= played_) return;
    emit(played_, to);
    played_ = to;
}

/// Plays what lies in (from, to]: the notes of the application, their ends, the metronome.
void Engine::emit(double from, double to) {
    const auto within = [&](Tick at) { return static_cast<double>(at) > from && static_cast<double>(at) <= to; };
    std::erase_if(releases_, [&](const Release& r) {
        if (static_cast<double>(r.at) > to) return false;
        output_.sounds.push_back({r.pitch, 0, r.hand});
        return true;
    });
    for (const auto& event : timeline_.events) {
        if (static_cast<double>(event.at) > to) break;
        if (!within(event.at) || mine(event.hand) || (settings_.mode != Mode::listen && !settings_.accompany)) continue;
        // The same key may still be down for the other hand: let it go first.
        std::erase_if(releases_, [&](const Release& r) {
            if (r.pitch != event.pitch) return false;
            output_.sounds.push_back({r.pitch, 0, r.hand});
            return true;
        });
        output_.sounds.push_back({event.pitch, event.hand == Hand::right ? rightVelocity : leftVelocity, event.hand});
        releases_.push_back({event.at + std::max<Tick>(1, std::llround(static_cast<double>(event.duration) * heldPart)), event.pitch, event.hand});
    }
    if (settings_.mode == Mode::listen)
        for (const auto& mark : timeline_.pedals)
            if (within(mark.at)) output_.pedal.push_back(mark.down);
    if (settings_.mode == Mode::wait) return;
    if (settings_.metronome)
        for (std::size_t i = 0; i < timeline_.beats.size(); ++i)
            if (within(timeline_.beats[i])) output_.clicks.push_back(timeline_.strongBeats[i]);
    // The count-in is always heard: it is what gives the tempo.
    for (Tick t = -timeline_.countIn; t < 0 && timeline_.beat > 0; t += timeline_.beat)
        if (within(t)) output_.clicks.push_back((t + timeline_.countIn) % timeline_.fullBar == 0);
}

void Engine::silence() {
    for (const auto& r : releases_) output_.sounds.push_back({r.pitch, 0, r.hand});
    releases_.clear();
    if (settings_.mode == Mode::listen) output_.pedal.push_back(false);
}

BarReport& Engine::barReport(int bar) {
    const auto found = std::ranges::find(bars_, bar, &BarReport::bar);
    return found != bars_.end() ? *found : bars_.emplace_back(BarReport{.bar = bar});
}

void Engine::judge(Judgement judgement) {
    auto& bar = barReport(judgement.bar);
    switch (judgement.verdict) {
        case Verdict::wrong: ++totals_.wrong, ++bar.wrong; break;
        case Verdict::missed: ++totals_.missed, ++bar.missed; break;
        default:
            ++totals_.hit, ++bar.hit;
            ++(judgement.verdict == Verdict::onTime ? totals_.onTime : judgement.verdict == Verdict::early ? totals_.early : totals_.late);
            offsets_.push_back(judgement.offset);
    }
    output_.judgements.push_back(judgement);
}

void Engine::noteOn(double now, int pitch) {
    advance(now);
    if (!running_ || settings_.mode == Mode::listen) return;
    if (settings_.mode == Mode::wait) noteOnWait(now, pitch);
    else noteOnRhythm(pitch);
}

void Engine::hitInStep(int event) {
    const auto index = static_cast<std::size_t>(event);
    hit_[index] = judged_[index] = 1;
    judge({Verdict::onTime, event, timeline_.events[index].pitch, timeline_.events[index].bar, timeline_.events[index].at, 0});
}

void Engine::completeSteps(double now) {
    const auto& step = steps_[step_];
    if (std::ranges::any_of(step.events, [this](int e) { return !hit_[static_cast<std::size_t>(e)]; })) return;
    if (arrivedAt_ >= 0 && now - arrivedAt_ > hesitationFrom) {
        const double lost = now - arrivedAt_;
        totals_.hesitation += lost;
        barReport(timeline_.events[static_cast<std::size_t>(step.events.front())].bar).hesitation += lost;
    }
    arrivedAt_ = -1;
    // Played before the playhead arrived: it catches up with the learner.
    position_ = std::max(position_, static_cast<double>(step.at));
    ++step_;
    play();
    output_.moved = true;
}

void Engine::noteOnWait(double now, int pitch) {
    if (step_ >= steps_.size()) return;
    const auto wanted = [&](const Step& step) {
        return std::ranges::find_if(step.events, [&](int e) {
            return timeline_.events[static_cast<std::size_t>(e)].pitch == pitch && !hit_[static_cast<std::size_t>(e)];
        });
    };
    const auto& step = steps_[step_];
    if (const auto found = wanted(step); found != step.events.end()) {
        // Both hands may ask for the same key: one press answers for both.
        for (const int e : step.events)
            if (timeline_.events[static_cast<std::size_t>(e)].pitch == pitch && !hit_[static_cast<std::size_t>(e)]) hitInStep(e);
        completeSteps(now);
        return;
    }
    // Struck twice while the rest of the chord is awaited: no fault.
    if (std::ranges::any_of(step.events, [&](int e) { return timeline_.events[static_cast<std::size_t>(e)].pitch == pitch; })) return;
    if (step.grace) {   // an ornament may be left out
        std::size_t main = step_;
        while (main < steps_.size() && steps_[main].grace) ++main;
        if (main < steps_.size() && wanted(steps_[main]) != steps_[main].events.end()) {
            for (; step_ < main; completeSteps(now))
                for (const int e : steps_[step_].events)
                    if (!hit_[static_cast<std::size_t>(e)]) hitInStep(e);
            noteOnWait(now, pitch);
            return;
        }
    }
    judge({Verdict::wrong, -1, pitch, timeline_.events[static_cast<std::size_t>(step.events.front())].bar, step.at, 0});
}

double Engine::searchWindow() const { return std::min(widestWindow, closeEnough / settings_.speed); }

void Engine::noteOnRhythm(int pitch) {
    int    best = -1;
    double nearest = searchWindow();
    bool   othersNote = false;
    for (std::size_t i = 0; i < timeline_.events.size(); ++i) {
        const auto& event = timeline_.events[i];
        if (event.pitch != pitch) continue;
        const double offset = secondsBetween(static_cast<double>(event.at), position_);
        if (std::abs(offset) > searchWindow()) continue;
        if (!mine(event.hand)) othersNote = true;
        else if (!judged_[i] && std::abs(offset) < nearest) {
            nearest = std::abs(offset);
            best    = static_cast<int>(i);
        }
    }
    if (best >= 0) {
        const auto&  event  = timeline_.events[static_cast<std::size_t>(best)];
        const double offset = secondsBetween(static_cast<double>(event.at), position_);
        const auto   verdict = event.grace || std::abs(offset) <= settings_.onTimeWindow ? Verdict::onTime : offset < 0 ? Verdict::early : Verdict::late;
        hit_[static_cast<std::size_t>(best)] = judged_[static_cast<std::size_t>(best)] = 1;
        judge({verdict, best, pitch, event.bar, event.at, offset});
        return;
    }
    if (othersNote || position_ < 0) return;   // doubling the hand the application plays, or warming up in the count-in
    const auto visit = std::ranges::find_if(timeline_.visits, [this](const Visit& v) { return position_ < static_cast<double>(v.at + v.length); });
    judge({Verdict::wrong, -1, pitch, visit == timeline_.visits.end() ? timeline_.visits.back().bar : visit->bar, std::llround(position_), 0});
}

Report Engine::report() const {
    auto report     = totals_;
    report.settings = settings_;
    report.bars     = bars_;
    std::ranges::sort(report.bars, {}, &BarReport::bar);
    if (!offsets_.empty()) {
        const auto count  = static_cast<double>(offsets_.size());
        report.meanOffset = std::accumulate(offsets_.begin(), offsets_.end(), 0.) / count;
        double squares    = 0;
        for (const double o : offsets_) squares += (o - report.meanOffset) * (o - report.meanOffset);
        report.spread = std::sqrt(squares / count);
    }
    return report;
}

void Engine::finish(double now) {
    if (settings_.mode == Mode::rhythm)   // the last notes were still within their window
        for (std::size_t i = 0; i < timeline_.events.size(); ++i)
            if (const auto& event = timeline_.events[i]; !judged_[i] && mine(event.hand)) {
                judged_[i] = 1;
                judge({Verdict::missed, static_cast<int>(i), event.pitch, event.bar, event.at, 0});
            }
    silence();
    output_.report = report();
    output_.moved  = true;
    running_       = false;
    if (settings_.loop) {
        rewind(startAt_);
        start(now);
    }
}

}   // namespace partition
