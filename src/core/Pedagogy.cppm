// partition.pedagogy: how a piece is learned. It cuts the piece in passages, gives each one a path of stages, and says what
// to do next from the journal of the runs. The reasons of these choices, with their studies, are in docs/PEDAGOGIE.md.
module;

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

export module partition.pedagogy;

import partition.practice;
import partition.score;

export namespace partition {

/// The path of a passage: listen, each hand, both hands at one's own pace, then in rhythm faster and faster, then without help.
enum class Stage : std::uint8_t { listen, rightHand, leftHand, bothHands, slow, medium, tempo, unaided };
inline constexpr int stageCount = 8;

/// How to practise a stage.
struct StagePlan {
    Settings settings;
    int      aid{};   // what the page shows: 0 everything, 1 no names, 2 the score only
};
[[nodiscard]] StagePlan planOf(Stage stage);

struct Passage {
    int                first{}, last{};   // bars, in printed order
    std::string        part;              // rehearsal mark of the part it belongs to
    std::vector<Stage> stages;            // those that make sense: no left hand stage where it rests
};

/// Passages of about four bars, cut at the parts and the repeats.
[[nodiscard]] std::vector<Passage> cutPassages(const Score& score);

/// One run, as the journal keeps it.
struct Run {
    std::int64_t           time{};    // seconds since 1970
    std::string            piece;
    int                    first{}, last{};
    int                    stage{-1};   // -1: practised freely
    Mode                   mode{};
    bool                   right{}, left{};
    double                 speed{1};
    int                    expected{}, hit{}, wrong{};
    double                 accuracy{}, punctuality{}, meanOffset{}, spread{}, hesitation{};
    int                    rating{};    // the learner's own judgement, 1 to 4, given before the result is shown; 0: none
    std::vector<BarReport> bars;        // the bars that went wrong
};

[[nodiscard]] Run         makeRun(const Report& report, std::string piece, int first, int last, int stage, std::int64_t time);
[[nodiscard]] std::string toLine(const Run& run);
[[nodiscard]] std::optional<Run> fromLine(std::string_view line);

/// Whether a run is good enough for its stage.
[[nodiscard]] bool succeeds(const Run& run);

struct PassageState {
    int          validated{};     // how many of its stages, from the first
    int          streak{};        // good runs in a row at one stage not validated yet
    int          streakAt{};      // which one, by its place in the path
    int          reviews{};       // successful reviews once the path is complete
    std::int64_t lastDay{};       // day of the last run, 0: never
    std::int64_t dueDay{};        // day of the next review, 0: none planned
    double       best{};          // best accuracy
};

struct BarWeakness {
    int    bar{};
    double errorRate{};   // recent runs weigh more
};

enum class Reason : std::uint8_t { start, goOn, review, consolidate, done };

struct Advice {
    Reason reason{Reason::done};
    int    passage{-1};
    int    stage{-1};
};

/// What a run suggests to do right after it.
enum class FollowUp : std::uint8_t { again, onceMore, nextStage, nextPassage, slower, oneHand, focus };

struct Conclusion {
    FollowUp followUp{};
    int      focusFirst{-1}, focusLast{-1};   // the bars where the errors gather
};

/// The progress in one piece, read from the runs.
class Progress {
public:
    Progress(std::vector<Passage> passages, std::string piece);

    void add(const Run& run);
    void rateLast(int rating);

    [[nodiscard]] const std::vector<Passage>&      passages() const { return passages_; }
    [[nodiscard]] const std::vector<PassageState>& states() const { return states_; }
    [[nodiscard]] const std::vector<Run>&          runs() const { return runs_; }
    [[nodiscard]] std::vector<BarWeakness>         weakBars() const;
    [[nodiscard]] Advice                           advise(std::int64_t today) const;
    [[nodiscard]] Conclusion                       conclude(const Run& run) const;

private:
    [[nodiscard]] int passageOf(const Run& run) const;

    std::vector<Passage>      passages_;
    std::vector<PassageState> states_;
    std::string               piece_;
    std::vector<Run>          runs_;
    std::vector<BarWeakness>  weakness_;
};

/// The day of a moment, in local time, counted from 1970.
[[nodiscard]] std::int64_t dayOf(std::int64_t time);

}   // namespace partition
