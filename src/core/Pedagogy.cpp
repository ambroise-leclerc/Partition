// partition.pedagogy: the path, the journal and the advice (see Pedagogy.cppm).
module;

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <format>
#include <locale>
#include <optional>
#include <ranges>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

module partition.pedagogy;

namespace partition {
namespace {

constexpr int    passageBars       = 4;
constexpr int    runsToValidate    = 2;      // one good run may be luck
constexpr double waitAccuracy      = .95;
constexpr double rhythmAccuracy    = .92;
constexpr double rhythmPunctuality = .7;
constexpr double poorAccuracy      = .8;
constexpr double weaknessMemory    = .6;     // weight kept by the past of a bar at each new run
constexpr std::array reviewDays{1, 3, 7, 14, 30};   // the first review after a night: that is when the gain settles

template <typename T>
bool read(std::string_view text, T& value) {
    if constexpr (std::is_floating_point_v<T>) {      // from_chars only reads them since iOS 26
        std::istringstream in{std::string(text)};
        in.imbue(std::locale::classic());
        return in >> std::noskipws >> value && in.peek() == std::istringstream::traits_type::eof();
    } else {
        const auto [end, problem] = std::from_chars(text.data(), text.data() + text.size(), value);
        return problem == std::errc{} && end == text.data() + text.size();
    }
}

std::vector<std::string_view> split(std::string_view text, char separator) {
    std::vector<std::string_view> parts;
    for (auto part : text | std::views::split(separator)) parts.emplace_back(part.begin(), part.end());
    return parts;
}

}   // namespace

StagePlan planOf(Stage stage) {
    StagePlan plan;
    auto&     s = plan.settings;
    switch (stage) {
        case Stage::listen: s.mode = Mode::listen; break;
        case Stage::rightHand: s.left = false; break;
        case Stage::leftHand: s.right = false; break;
        case Stage::bothHands: break;
        case Stage::slow: s.mode = Mode::rhythm, s.speed = .6, s.metronome = true; break;
        case Stage::medium: s.mode = Mode::rhythm, s.speed = .8, s.metronome = true, plan.aid = 1; break;
        case Stage::tempo: s.mode = Mode::rhythm, plan.aid = 1; break;
        case Stage::unaided: s.mode = Mode::rhythm, plan.aid = 2; break;
    }
    if (s.mode == Mode::wait) s.speed = .7;   // of the playhead between two notes
    return plan;
}

std::vector<Passage> cutPassages(const Score& score) {
    std::vector<Passage> passages;
    const int            count = static_cast<int>(score.bars.size());
    std::string          part;
    for (int from = 0; from < count;) {
        const auto& opening = score.bars[static_cast<std::size_t>(from)];
        if (!opening.mark.empty()) part = opening.mark;
        int to = from + 1;
        while (to < count && score.bars[static_cast<std::size_t>(to)].mark.empty() && !score.bars[static_cast<std::size_t>(to)].repeatStart
               && !(score.bars[static_cast<std::size_t>(to - 1)].repeatEnd && score.bars[static_cast<std::size_t>(to)].endings.empty()))
            ++to;
        // The first endings and an upbeat are not counted: they are played with their neighbours.
        std::vector<int> counted;
        for (int b = from; b < to; ++b) {
            const auto& bar     = score.bars[static_cast<std::size_t>(b)];
            const bool  upbeat  = b == from && bar.length < ticksPerQuarter * 4 * bar.beats / bar.beatType;
            const bool  replaced = std::ranges::contains(bar.endings, 1) && b + 1 < to;
            if (!upbeat && !replaced) counted.push_back(b);
        }
        const int size   = static_cast<int>(counted.size());
        const int pieces = std::max(1, static_cast<int>(std::lround(static_cast<double>(size) / passageBars)));
        int       begin  = from;
        for (int p = 0; p < pieces; ++p) {
            const int end = p + 1 == pieces ? to : counted[static_cast<std::size_t>(size * (p + 1) / pieces)];
            passages.push_back({.first = begin, .last = end - 1, .part = part});
            begin = end;
        }
        from = to;
    }
    for (auto& passage : passages) {
        const auto has = [&](Hand hand) {
            return std::ranges::any_of(score.notes, [&](const Note& n) { return n.hand == hand && n.bar >= passage.first && n.bar <= passage.last; });
        };
        const bool both = has(Hand::right) && has(Hand::left);
        passage.stages  = {Stage::listen};
        if (both) passage.stages.insert(passage.stages.end(), {Stage::rightHand, Stage::leftHand});
        passage.stages.insert(passage.stages.end(), {Stage::bothHands, Stage::slow, Stage::medium, Stage::tempo, Stage::unaided});
    }
    return passages;
}

Run makeRun(const Report& report, std::string piece, int first, int last, int stage, std::int64_t time) {
    Run run{.time = time, .piece = std::move(piece), .first = first, .last = last, .stage = stage, .mode = report.settings.mode,
            .right = report.settings.right, .left = report.settings.left, .speed = report.settings.speed, .expected = report.expected, .hit = report.hit,
            .wrong = report.wrong, .accuracy = report.accuracy(), .punctuality = report.punctuality(), .meanOffset = report.meanOffset,
            .spread = report.spread, .hesitation = report.hesitation};
    run.bars = report.bars;
    return run;
}

std::string toLine(const Run& run) {
    auto line = std::format("run\t{}\t{}\t{}\t{}\t{}\t{}\t{}{}\t{:.3f}\t{}\t{}\t{}\t{:.4f}\t{:.4f}\t{:.4f}\t{:.4f}\t{:.2f}\t", run.time, run.piece, run.first, run.last, run.stage,
                            std::to_underlying(run.mode), run.right ? "R" : "-", run.left ? "L" : "-", run.speed, run.expected, run.hit, run.wrong, run.accuracy,
                            run.punctuality, run.meanOffset, run.spread, run.hesitation);
    for (bool first = true; const auto& bar : run.bars) line += std::format("{}{}:{}:{}:{}", std::exchange(first, false) ? "" : ",", bar.bar, bar.expected, bar.hit, bar.wrong);
    return line;
}

std::optional<Run> fromLine(std::string_view line) {
    const auto f = split(line, '\t');
    if (f.size() != 18 || f[0] != "run" || f[7].size() != 2) return std::nullopt;
    Run  run;
    int  mode = 0;
    const bool ok = read(f[1], run.time) && read(f[3], run.first) && read(f[4], run.last) && read(f[5], run.stage) && read(f[6], mode) && read(f[8], run.speed)
                    && read(f[9], run.expected) && read(f[10], run.hit) && read(f[11], run.wrong) && read(f[12], run.accuracy) && read(f[13], run.punctuality)
                    && read(f[14], run.meanOffset) && read(f[15], run.spread) && read(f[16], run.hesitation);
    if (!ok || mode < 0 || mode > 2 || run.stage >= stageCount) return std::nullopt;
    run.piece = f[2];
    run.mode  = static_cast<Mode>(mode);
    run.right = f[7][0] == 'R';
    run.left  = f[7][1] == 'L';
    for (const auto text : split(f[17], ',')) {
        const auto parts = split(text, ':');
        BarReport  bar;
        if (parts.size() == 4 && read(parts[0], bar.bar) && read(parts[1], bar.expected) && read(parts[2], bar.hit) && read(parts[3], bar.wrong)) run.bars.push_back(bar);
    }
    return run;
}

bool succeeds(const Run& run) {
    switch (run.mode) {
        case Mode::listen: return true;
        case Mode::wait: return run.accuracy >= waitAccuracy;
        case Mode::rhythm: return run.accuracy >= rhythmAccuracy && run.punctuality >= rhythmPunctuality;
    }
    return false;
}

Progress::Progress(std::vector<Passage> passages, std::string piece) : passages_(std::move(passages)), states_(passages_.size()), piece_(std::move(piece)) {}

int Progress::passageOf(const Run& run) const {
    const auto found = std::ranges::find_if(passages_, [&](const Passage& p) { return p.first == run.first && p.last == run.last; });
    return found == passages_.end() ? -1 : static_cast<int>(found - passages_.begin());
}

void Progress::add(const Run& run) {
    if (run.piece != piece_) return;
    runs_.push_back(run);
    if (run.mode != Mode::listen)
        for (const auto& bar : run.bars) {
            const int    asked = bar.expected + bar.wrong;
            const double rate  = asked == 0 ? 0 : 1 - static_cast<double>(bar.hit) / asked;
            const auto   known = std::ranges::find(weakness_, bar.bar, &BarWeakness::bar);
            if (known == weakness_.end()) weakness_.push_back({bar.bar, rate});
            else known->errorRate = known->errorRate * weaknessMemory + rate * (1 - weaknessMemory);
        }
    const int index = passageOf(run);
    if (index < 0 || run.stage < 0) return;
    const auto& passage = passages_[static_cast<std::size_t>(index)];
    auto&       state   = states_[static_cast<std::size_t>(index)];
    const auto  stage   = std::ranges::find(passage.stages, static_cast<Stage>(run.stage));
    if (stage == passage.stages.end()) return;
    const auto position = static_cast<int>(stage - passage.stages.begin());
    const auto day      = dayOf(run.time);
    const int  total    = static_cast<int>(passage.stages.size());
    state.lastDay       = day;
    if (run.mode != Mode::listen) state.best = std::max(state.best, run.accuracy);
    if (position >= state.validated) {   // further than the next stage: succeeding there shows that the ones before are known
        if (std::exchange(state.streakAt, position) != position) state.streak = 0;
        state.streak = succeeds(run) ? state.streak + 1 : 0;
        if (state.streak >= (run.mode == Mode::listen ? 1 : runsToValidate)) {
            state.validated = position + 1;
            state.streak    = 0;
            if (state.validated == total) state.dueDay = day + reviewDays.front();
        }
    }
    else if (state.validated == total && position >= total - 2 && day >= state.dueDay) {   // a review
        if (succeeds(run)) state.reviews = std::min(state.reviews + 1, static_cast<int>(reviewDays.size()) - 1);
        else state.reviews = 0;
        state.dueDay = day + reviewDays[static_cast<std::size_t>(state.reviews)];
    }
}

void Progress::rateLast(int rating) {
    if (!runs_.empty()) runs_.back().rating = rating;
}

std::vector<BarWeakness> Progress::weakBars() const {
    auto bars = weakness_;
    std::erase_if(bars, [](const BarWeakness& b) { return b.errorRate < .02; });
    std::ranges::sort(bars, {}, &BarWeakness::bar);
    return bars;
}

Advice Progress::advise(std::int64_t today) const {
    const auto stageAt = [&](std::size_t p, int position) { return static_cast<int>(passages_[p].stages[static_cast<std::size_t>(position)]); };
    // What was learned comes back first, before it fades.
    for (std::size_t p = 0; p < passages_.size(); ++p)
        if (const auto& s = states_[p]; s.dueDay != 0 && s.dueDay <= today) return {Reason::review, static_cast<int>(p), stageAt(p, static_cast<int>(passages_[p].stages.size()) - 1)};
    for (std::size_t p = 0; p < passages_.size(); ++p) {
        const auto& s = states_[p];
        if (s.validated >= static_cast<int>(passages_[p].stages.size())) continue;
        // A passage left on another day is taken up one stage lower, to check that it held.
        if (s.validated > 1 && s.streak == 0 && s.lastDay != 0 && s.lastDay < today) return {Reason::consolidate, static_cast<int>(p), stageAt(p, s.validated - 1)};
        return {s.lastDay == 0 ? Reason::start : Reason::goOn, static_cast<int>(p), stageAt(p, s.validated)};
    }
    return {};
}

Conclusion Progress::conclude(const Run& run) const {
    // Where the errors gather: at most two bars side by side that hold most of them.
    int  total = 0;
    auto bars  = run.bars;
    for (const auto& b : bars) total += b.expected - b.hit + b.wrong;
    Conclusion conclusion;
    const auto errorsIn = [&](int from, int to) {
        int n = 0;
        for (const auto& b : bars)
            if (b.bar >= from && b.bar <= to) n += b.expected - b.hit + b.wrong;
        return n;
    };
    if (total >= 3 && run.last - run.first >= 2)
        for (const auto& b : bars)
            if (const int to = std::min(b.bar + 1, run.last); conclusion.focusFirst < 0 && errorsIn(b.bar, b.bar) > 0 && errorsIn(b.bar, to) * 10 >= total * 6)
                conclusion.focusFirst = b.bar, conclusion.focusLast = to;

    const int index = passageOf(run);
    if (run.mode != Mode::listen && !succeeds(run)) {
        if (conclusion.focusFirst >= 0) conclusion.followUp = FollowUp::focus;
        else if (run.accuracy < poorAccuracy && run.right && run.left && run.mode == Mode::wait) conclusion.followUp = FollowUp::oneHand;
        else if (run.mode == Mode::rhythm && run.speed > .45) conclusion.followUp = FollowUp::slower;
        else conclusion.followUp = FollowUp::again;
        return conclusion;
    }
    conclusion.followUp = FollowUp::again;
    if (index >= 0 && run.stage >= 0) {
        const auto& passage = passages_[static_cast<std::size_t>(index)];
        const auto& state   = states_[static_cast<std::size_t>(index)];
        if (state.validated == static_cast<int>(passage.stages.size())) conclusion.followUp = FollowUp::nextPassage;
        else if (state.streak > 0 && static_cast<int>(passage.stages[static_cast<std::size_t>(state.streakAt)]) == run.stage) conclusion.followUp = FollowUp::onceMore;
        else conclusion.followUp = FollowUp::nextStage;
    }
    return conclusion;
}

std::int64_t dayOf(std::int64_t time) {
    const std::time_t moment = static_cast<std::time_t>(time);
    std::tm           local{};
#if defined(_WIN32)
    localtime_s(&local, &moment);
#else
    localtime_r(&moment, &local);
#endif
    const std::chrono::year_month_day today{std::chrono::year(local.tm_year + 1900), std::chrono::month(static_cast<unsigned>(local.tm_mon) + 1), std::chrono::day(static_cast<unsigned>(local.tm_mday))};
    return std::chrono::sys_days(today).time_since_epoch().count();
}

}   // namespace partition
