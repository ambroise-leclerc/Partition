// partition.studio: the application without its window. It joins the score, the engine, the instruments and the journal,
// and tells the page what happens. Every structure for the page is made of columns of numbers: they cross the bridge as
// typed arrays, whatever the length of the piece.
module;

#include <filesystem>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

export module partition.studio;

import partition.library;

export namespace partition {

struct PieceView {
    std::string id, title, composer;
    bool        imported{};
};

struct ScoreView {
    std::string              id, title, composer, source;
    int                      fifths{};
    std::vector<std::string> noteId;
    std::vector<int>         notePitch, noteStep, noteOctave, noteAlter, noteHand, noteOnset, noteBar, noteFinger;   // step: 0 is C
    std::vector<std::string> barNumber, barMark;
    std::vector<int>         barStart, barLength;
    std::vector<int>         clefStaff, clefAt, clefSign, clefLine, clefOctave;   // sign: its character
};

struct TimelineView {
    std::vector<int> at, duration, pitch, hand, note, bar;
    std::vector<int> mine;   // 1: the learner plays it
    std::vector<int> visitBar, visitAt, visitLength, beatAt, beatStrong;
    int              length{}, start{};
    double           tempo{};   // quarters a minute at the start, at full speed
    std::vector<int>    tempoAt;      // where the tempo is set, the first time at 0
    std::vector<double> tempoValue;   // and to how many quarters a minute, at full speed
};

/// How to practise: what the page asks for.
struct Request {
    int    first{}, last{};
    int    mode{};   // 0 listen, 1 rhythm, 2 wait
    bool   right{true}, left{true};
    double speed{1};
    bool   loop{}, metronome{}, accompany{true}, countIn{true}, repeats{};
    bool   progressive{};   // in a loop, the tempo follows the results
    int    stage{-1};
    double onTimeWindow{.07};
    bool   autoStart{true};   // the first right note starts, as the play button would
};

struct StateView {
    int    mode{};   // as Request::mode, 3: the last take is played back
    bool   running{}, waiting{};
    double position{}, ticksPerSecond{}, limit{}, speed{1};
};

struct JudgementsView {
    std::vector<int>    verdict, event, pitch, bar, at;   // verdict: 0 on time, 1 early, 2 late, 3 wrong, 4 missed
    std::vector<double> offset;
};

struct ReportView {
    int                 mode{}, stage{}, expected{}, hit{}, wrong{}, missed{}, onTime{}, early{}, late{};
    double              accuracy{}, punctuality{}, meanOffset{}, spread{}, hesitation{}, speed{};
    std::vector<int>    bar, barExpected, barHit, barWrong;
    std::vector<double> barHesitation;
    bool                success{}, canReplay{};
    int                 followUp{}, focusFirst{}, focusLast{};   // followUp: see FollowUp in partition.pedagogy
};

struct ProgressView {
    std::vector<int>              first, last, validated, streak, streakAt, lastDay, dueDay;   // days before (-) or after today
    std::vector<int>              seen;                                             // 1: practised at least once
    std::vector<double>           best;
    std::vector<std::string>      part;
    std::vector<std::vector<int>> stages;
    int                           adviceReason{}, advicePassage{-1}, adviceStage{-1};
    std::vector<int>              weakBar;
    std::vector<double>           weakRate;
    std::vector<double>           runTime, runAccuracy, runPunctuality, runSpeed, runMeanOffset;
    std::vector<int>              runFirst, runLast, runMode, runRating;
};

struct DevicesView {
    std::vector<std::string> inputs;
    std::vector<int>         outputIds;
    std::vector<std::string> outputs;
    int                      chosen{};   // 0: the sounds of this device, -1: silence, else the id of an instrument
};

/// What the page listens to. Called from any thread, never after the studio is destroyed.
struct Listeners {
    std::function<void(const StateView&)>      state;
    std::function<void(const JudgementsView&)> judgements;
    std::function<void(int pitch, int velocity, int who)> key;   // who: 0 the learner, 1 the application's right hand, 2 its left hand
    std::function<void(bool down)>             pedal;
    std::function<void(bool strong)>           beat;
    std::function<void(const ReportView&)>     report;
    std::function<void(const DevicesView&)>    devices;
};

struct Paths {
    std::filesystem::path scores;    // the bundled scores
    std::filesystem::path engraving; // Verovio's data
    std::filesystem::path catalogue; // the list of the scores that can be downloaded (tools/catalogue.py)
    std::filesystem::path data;      // the user's folder
    bool                  silent{};  // no sound at all: tests
    std::string           instrument;   // the only one to listen to and play on, by its name; empty: all
};

/// Its functions throw std::runtime_error with a sentence for the user.
class Studio {
public:
    Studio(const Paths& paths, Listeners listeners);
    ~Studio();
    Studio(const Studio&)            = delete;
    Studio& operator=(const Studio&) = delete;

    [[nodiscard]] std::vector<PieceView> pieces() const;
    ScoreView                            open(const std::string& id);
    /// The score that was open when the application closed, else the first of the library. An exercise counts.
    ScoreView                            openLast();
    ScoreView                            openReading(int clefs, int level, unsigned seed);   // clefs: 0 treble, 1 bass, 2 both
    ScoreView                            openScale(const std::string& key);
    ScoreView                            openBrokenChords();
    std::string                          import(const std::string& fileName, std::span<const unsigned char> bytes);
    [[nodiscard]] std::string            catalogue() const;   // as JSON; the page searches in it
    std::string                          add(const CatalogueEntry& entry, std::span<const unsigned char> bytes);
    void                                 remove(const std::string& id);
    std::string                          engrave(double width, double zoom, bool continuous);

    TimelineView prepare(const Request& request);
    void         play();
    void         pause();
    void         seek(int at);
    void         setSpeed(double speed);
    void         setOptions(bool loop, bool metronome, bool progressive, double onTimeWindow, bool autoStart);
    void         replay();
    void         rate(int rating);
    /// A key of the screen or of the computer: it is played and heard.
    void key(int pitch, int velocity);

    [[nodiscard]] ProgressView progress();
    [[nodiscard]] Request      requestFor(int passage, int stage);   // how to practise a stage
    [[nodiscard]] int          aidFor(int stage) const;
    [[nodiscard]] DevicesView  devices();
    void                       chooseOutput(int id);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}   // namespace partition
