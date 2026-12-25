// partition.practice: the engine that moves along the score, plays what the learner does not, and judges what they play.
// It holds no clock and no thread: every call is given the time in seconds, so that a test drives it exactly.
module;

#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

export module partition.practice;

import partition.score;

export namespace partition {

/// A note at the time it is played, once the repeats are unrolled.
struct Event {
    Tick at{};
    Tick duration{};
    int  pitch{};
    Hand hand{};
    int  note{};   // index in Score::notes
    int  bar{};    // index in Score::bars
    bool grace{};
};

struct Visit {
    int  bar{};
    Tick at{};
    Tick length{};
};

/// What is played, from the first bar to the last, in the order it is played.
struct Timeline {
    std::vector<Visit>     visits;
    std::vector<Event>     events;   // by time
    std::vector<TempoMark> tempos;
    std::vector<PedalMark> pedals;
    std::vector<Tick>      beats;         // for the metronome
    std::vector<bool>      strongBeats;   // same size as beats
    Tick                   countIn{};     // a whole bar before the start, more when the piece starts on an upbeat
    Tick                   beat{};
    Tick                   fullBar{};
    Tick                   length{};
};

/// The bars from `first` to `last` (indices in printed order). The repeats are only played with the whole piece.
[[nodiscard]] Timeline unroll(const Score& score, int first, int last, bool withRepeats);

enum class Mode : std::uint8_t {
    listen,   // the application plays, the learner listens
    rhythm,   // the score moves on at the tempo, whatever is played
    wait,     // the score stops at each note until it is played
};

struct Settings {
    Mode   mode{Mode::wait};
    bool   right{true};   // the hands the learner plays
    bool   left{true};
    bool   accompany{true};   // the application plays the other hand
    bool   metronome{false};
    bool   countIn{true};
    bool   loop{false};
    double speed{1};            // of the tempo of the score
    double onTimeWindow{.07};   // seconds: closer to the beat than that is on time
};

enum class Verdict : std::uint8_t { onTime, early, late, wrong, missed };

struct Judgement {
    Verdict verdict{};
    int     event{-1};   // index in Timeline::events, -1 for a wrong note
    int     pitch{};
    int     bar{};
    Tick    at{};          // where the learner was
    double  offset{};      // seconds, positive when late
};

struct BarReport {
    int    bar{};
    int    expected{}, hit{}, wrong{}, missed{};
    double hesitation{};   // seconds spent looking for the notes, in wait mode
};

struct Report {
    Settings               settings;
    int                    expected{}, hit{}, wrong{}, missed{};
    int                    onTime{}, early{}, late{};
    double                 meanOffset{};   // seconds, positive: late on average
    double                 spread{};       // standard deviation of the offsets, in seconds
    double                 hesitation{};
    std::vector<BarReport> bars;

    /// The notes played right among all those expected and those played wrong.
    [[nodiscard]] double accuracy() const { return expected + wrong == 0 ? 1 : static_cast<double>(hit) / (expected + wrong); }
    [[nodiscard]] double punctuality() const { return hit == 0 ? 0 : static_cast<double>(onTime) / hit; }
};

/// A note the application plays, or stops when the velocity is 0.
struct Sound {
    int  pitch{};
    int  velocity{};
    Hand hand{};
};

struct Output {
    std::vector<Sound>     sounds;
    std::vector<bool>      clicks;   // true: a strong beat
    std::vector<bool>      pedal;
    std::vector<Judgement> judgements;
    std::optional<Report>  report;    // the end was reached
    bool                   moved{};   // the position jumped, stopped or left: the page must be told

    [[nodiscard]] bool empty() const { return sounds.empty() && clicks.empty() && pedal.empty() && judgements.empty() && !report && !moved; }
};

class Engine {
public:
    Engine(Timeline timeline, Settings settings);

    void start(double now);
    /// Stopped, and the learner strikes the first note they have to play: starts right there, without a count-in, since the
    /// note gives the time. False if this is another key. The note itself is then given to noteOn, as any other.
    bool startOn(double now, int pitch);
    void pause(double now);
    void seek(double now, Tick at);
    void setSpeed(double now, double speed);
    void setMetronome(bool on) { settings_.metronome = on; }
    void setLoop(bool on) { settings_.loop = on; }
    void setOnTimeWindow(double seconds) { settings_.onTimeWindow = seconds; }

    void noteOn(double now, int pitch);
    void advance(double now);
    /// What happened since the last call.
    [[nodiscard]] Output take() { return std::exchange(output_, {}); }

    [[nodiscard]] bool            running() const { return running_; }
    [[nodiscard]] bool            waiting() const { return running_ && settings_.mode == Mode::wait && position_ >= limit(); }
    [[nodiscard]] double          position() const { return position_; }
    [[nodiscard]] bool            finished() const { return position_ >= static_cast<double>(timeline_.length); }
    [[nodiscard]] double          ticksPerSecond() const { return tempoAt(position_) * ticksPerQuarter / 60 * settings_.speed; }
    [[nodiscard]] double          limit() const;   // where the position will stop by itself
    [[nodiscard]] const Settings& settings() const { return settings_; }
    [[nodiscard]] const Timeline& timeline() const { return timeline_; }
    /// The events the learner must play now, in wait mode.
    [[nodiscard]] std::vector<int> pending() const;
    [[nodiscard]] Report           report() const;

private:
    struct Step {
        Tick             at{};
        std::vector<int> events;
        bool             grace{};
    };
    struct Release {
        Tick at{};
        int  pitch{};
        Hand hand{};
    };

    [[nodiscard]] bool   mine(Hand hand) const { return settings_.mode != Mode::listen && (hand == Hand::right ? settings_.right : settings_.left); }
    [[nodiscard]] double tempoAt(double at) const;
    [[nodiscard]] double secondsBetween(double from, double to) const;
    void                 rewind(Tick at);
    void                 moveTo(double target);
    void                 play();
    void                 emit(double from, double to);
    void                 silence();
    void                 finish(double now);
    void                 judge(Judgement judgement);
    void                 hitInStep(int event);
    void                 completeSteps(double now);
    void                 noteOnWait(double now, int pitch);
    void                 noteOnRhythm(int pitch);
    [[nodiscard]] double searchWindow() const;
    BarReport&           barReport(int bar);

    Timeline               timeline_;
    Settings               settings_;
    std::vector<Step>      steps_;
    std::size_t            step_{};
    std::vector<char>      hit_;
    std::vector<char>      judged_;
    std::vector<Release>   releases_;
    std::vector<double>    offsets_;
    std::vector<BarReport> bars_;
    Report                 totals_;
    Output                 output_;
    double                 position_{};
    double                 played_{};   // everything up to there was played by the application
    double                 lastNow_{};
    double                 arrivedAt_{-1};   // when the current step began to wait
    Tick                   startAt_{};
    bool                   running_{};
};

}   // namespace partition
