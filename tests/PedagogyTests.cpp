// The passages, their path, and the advice drawn from the journal.
#include "Expect.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>

import partition.pedagogy;
import partition.practice;
import partition.score;

using namespace partition;
using namespace webfront::bdd;

namespace {

Score elise() {
    std::ifstream file(PARTITION_ASSETS "/scores/fur-elise.musicxml", std::ios::binary);
    return readMusicXml(std::string{std::istreambuf_iterator<char>(file), {}})->score;
}

constexpr std::int64_t day = 86400, monday = 1'800'000'000;

Run runOf(const Passage& passage, Stage stage, double accuracy, std::int64_t time) {
    const auto plan = planOf(stage);
    return {.time = time, .piece = "p", .first = passage.first, .last = passage.last, .stage = static_cast<int>(stage), .mode = plan.settings.mode,
            .right = plan.settings.right, .left = plan.settings.left, .speed = plan.settings.speed, .expected = 20, .hit = static_cast<int>(20 * accuracy), .accuracy = accuracy,
            .punctuality = .9};
}

const Scenario passages{"The piece is cut in passages of about four bars", [] {
    given("Für Elise", [] {
        const auto score = elise();
        const auto cut   = cutPassages(score);
        then("they follow one another and cover it all", [&] {
            expect(cut.front().first == 0 && cut.back().last == 105, "from end to end");
            for (std::size_t i = 1; i < cut.size(); ++i) expect(cut[i].first == cut[i - 1].last + 1, "no hole");
            for (const auto& p : cut) expect(p.last - p.first <= 6, "none is long");
        });
        then("the first one is the opening phrase, and each part starts one", [&] {
            expect(cut[0].last == 4 && cut[1].first == 5 && cut[1].last == 9, "bars 1-4, then 5-8 with its endings");
            for (const int start : {0, 10, 25, 40, 61, 84}) expect(std::ranges::contains(cut, start, &Passage::first), "a passage starts at " + std::to_string(start));
        });
        then("a passage where the left hand rests has no stage for it", [&] {
            const auto alone = std::ranges::find(cut, 40, &Passage::first);
            expect(alone->stages.size() == 8, "both hands in the theme");
            Score solo = score;
            std::erase_if(solo.notes, [](const Note& n) { return n.hand == Hand::left; });
            expect(!std::ranges::contains(cutPassages(solo)[0].stages, Stage::leftHand), "no left hand stage");
        });
    });
}};

const Scenario path{"A stage is validated by two good runs in a row", [] {
    given("the first passage", [] {
        Progress   progress(cutPassages(elise()), "p");
        const auto passage = progress.passages()[0];
        const auto today   = dayOf(monday);
        then("step by step", [&] {
        step("one starts by listening, once", [&] {
            expect(progress.advise(today).reason == Reason::start && progress.advise(today).stage == 0, "listen first");
            progress.add(runOf(passage, Stage::listen, 1, monday));
            expect(progress.advise(today).stage == static_cast<int>(Stage::rightHand), "then the right hand");
        });
        step("a fault between two good runs starts the count again", [&] {
            progress.add(runOf(passage, Stage::rightHand, 1, monday));
            expect(progress.conclude(progress.runs().back()).followUp == FollowUp::onceMore, "once more");
            progress.add(runOf(passage, Stage::rightHand, .6, monday));
            progress.add(runOf(passage, Stage::rightHand, 1, monday));
            expect(progress.states()[0].validated == 1, "not yet");
            progress.add(runOf(passage, Stage::rightHand, 1, monday));
            expect(progress.states()[0].validated == 2, "now");
            expect(progress.conclude(progress.runs().back()).followUp == FollowUp::nextStage, "on to the next one");
        });
        step("the next day starts one stage lower, to check that it held", [&] {
            const auto advice = progress.advise(today + 1);
            expect(advice.reason == Reason::consolidate && advice.stage == static_cast<int>(Stage::rightHand), "consolidate");
        });
        step("a finished passage comes back the next day, then later and later", [&] {
            for (const auto stage : passage.stages)
                if (stage != Stage::listen && stage != Stage::rightHand)
                    for (int i = 0; i < 2; ++i) progress.add(runOf(passage, stage, 1, monday));
            expect(progress.states()[0].dueDay == today + 1, "tomorrow");
            expect(progress.advise(today).passage == 1, "today, the next passage");
            expect(progress.advise(today + 1).reason == Reason::review && progress.advise(today + 1).passage == 0, "tomorrow, the review");
            progress.add(runOf(passage, Stage::unaided, 1, monday + day));
            expect(progress.states()[0].dueDay == today + 4, "then three days later");
            progress.add(runOf(passage, Stage::unaided, .5, monday + 4 * day));
            expect(progress.states()[0].dueDay == today + 5, "a failure brings it back at once");
        });
        });
    });
}};

const Scenario ahead{"Who already plays the passage does not climb every stage", [] {
    given("the first passage, never practised", [] {
        Progress   progress(cutPassages(elise()), "p");
        const auto passage = progress.passages()[0];
        then("two good runs at the tempo validate the stages before", [&] {
            progress.add(runOf(passage, Stage::tempo, 1, monday));
            expect(progress.states()[0].validated == 0 && progress.conclude(progress.runs().back()).followUp == FollowUp::onceMore, "once is not enough");
            progress.add(runOf(passage, Stage::tempo, 1, monday));
            expect(progress.states()[0].validated == 7, "only the last stage is left");
            expect(progress.advise(dayOf(monday)).stage == static_cast<int>(Stage::unaided), "which is advised");
        });
    });
}};

const Scenario focus{"Errors that gather in a bar make it the next loop", [] {
    given("a run whose faults are all in bar 3", [] {
        Progress progress(cutPassages(elise()), "p");
        auto     run = runOf(progress.passages()[0], Stage::bothHands, .7, monday);
        run.bars     = {{.bar = 1, .expected = 6, .hit = 6}, {.bar = 2, .expected = 7, .hit = 7}, {.bar = 3, .expected = 7, .hit = 3, .wrong = 2}, {.bar = 4, .expected = 6, .hit = 6}};
        progress.add(run);
        const auto conclusion = progress.conclude(run);
        then("the advice points at it", [&] {
            expect(conclusion.followUp == FollowUp::focus, "focus");
            expect(conclusion.focusFirst <= 3 && conclusion.focusLast >= 3 && conclusion.focusLast - conclusion.focusFirst <= 1, "bar 3, two bars at most");
            expect(progress.weakBars().size() == 1 && progress.weakBars()[0].bar == 3, "and the score shows it");
        });
    });
}};

const Scenario journal{"The journal gives back what was written", [] {
    given("a run", [] {
        Report report{.settings = {.mode = Mode::rhythm, .left = false, .speed = .8}, .expected = 10, .hit = 9, .wrong = 1, .onTime = 8, .late = 1, .meanOffset = -.0123, .spread = .034,
                      .bars = {{.bar = 4, .expected = 10, .hit = 9, .wrong = 1}}};
        const auto run  = makeRun(report, "fur-elise", 0, 4, 5, monday);
        const auto back = fromLine(toLine(run));
        then("its line reads the same", [&] {
            require(back.has_value());
            expect(back->piece == "fur-elise" && back->last == 4 && back->stage == 5 && back->mode == Mode::rhythm && back->right && !back->left, "what was played");
            expect(back->hit == 9 && back->meanOffset == -.0123 && back->bars.size() == 1 && back->bars[0].wrong == 1, "how");
            expect(toLine(*back) == toLine(run), "to the letter");
        });
        then("a damaged line is left out", [] { expect(!fromLine("run\t12\tx") && !fromLine("") && !fromLine("rating\t3"), "ignored"); });
    });
}};

}   // namespace
