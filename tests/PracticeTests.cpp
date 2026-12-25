// The engine, driven with times chosen by the test.
#include "Expect.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

import partition.practice;
import partition.score;

using namespace partition;
using namespace webfront::bdd;

namespace {

Score elise() {
    std::ifstream file(PARTITION_ASSETS "/scores/fur-elise.musicxml", std::ios::binary);
    return readMusicXml(std::string{std::istreambuf_iterator<char>(file), {}})->score;
}

struct Heard {
    std::vector<Sound>     sounds;
    std::vector<Judgement> judgements;
    std::vector<Report>    reports;
    int                    clicks{};

    void add(Output out) {
        sounds.insert(sounds.end(), out.sounds.begin(), out.sounds.end());
        judgements.insert(judgements.end(), out.judgements.begin(), out.judgements.end());
        clicks += static_cast<int>(out.clicks.size());
        if (out.report) reports.push_back(*out.report);
    }
    [[nodiscard]] long struck() const { return std::ranges::count_if(sounds, [](const Sound& s) { return s.velocity > 0; }); }
    [[nodiscard]] long count(Verdict v) const { return std::ranges::count(judgements, v, &Judgement::verdict); }
};

double secondsAt(const Engine& engine, Tick at) { return static_cast<double>(at) / engine.ticksPerSecond(); }

const Scenario listening{"Listening plays every note once and lets every key go", [] {
    given("the whole piece with its repeats, twice as fast", [] {
        const auto score = elise();
        Engine     engine(unroll(score, 0, 105, true), {.mode = Mode::listen, .countIn = false, .speed = 2});
        Heard      heard;
        engine.start(0);
        for (double t = 0; engine.running() && t < 600; t += .005) engine.advance(t), heard.add(engine.take());
        then("the application plays all the events, and nothing is left sounding", [&] {
            expect(heard.struck() == static_cast<long>(engine.timeline().events.size()), "each event once");
            expect(static_cast<long>(heard.sounds.size()) == 2 * heard.struck(), "each key released");
            expect(heard.judgements.empty(), "nothing is judged");
            expect(heard.reports.size() == 1, "one end");
        });
        then("it lasts as long as the score says", [&] {
            // 127 bars worth 125 full ones (the upbeats complete the endings) of three eighths at 144 a minute.
            const double expected = secondsAt(engine, engine.timeline().length);
            expect(std::abs(expected - 125 * 1.25 / 2) < .01, std::to_string(expected) + " s at double speed");
        });
    });
}};

const Scenario waiting{"Waiting stops at each note until it is played", [] {
    given("the first four bars, both hands", [] {
        const auto score = elise();
        Engine     engine(unroll(score, 0, 4, false), {.mode = Mode::wait});
        Heard      heard;
        engine.start(0);
        then("step by step", [&] {
        step("time alone does not move it", [&] {
            engine.advance(30);
            heard.add(engine.take());
            expect(engine.waiting() && engine.position() == 0, "still on the first note");
            expect(heard.struck() == 0, "the application does not play the learner's notes");
        });
        step("a wrong key is told and does not move it", [&] {
            engine.noteOn(31, 60);
            const auto out = engine.take();
            require(out.judgements.size() == 1);
            expect(out.judgements[0].verdict == Verdict::wrong && out.judgements[0].pitch == 60, "wrong");
            expect(engine.position() == 0, "still there");
        });
        step("the right keys lead to the end, played as fast as one likes", [&] {
            double time = 32;
            while (engine.running() && time < 200) {
                for (const int e : engine.pending()) engine.noteOn(time, engine.timeline().events[static_cast<std::size_t>(e)].pitch);
                time += .01;
                engine.advance(time);
                heard.add(engine.take());
            }
            require(heard.reports.size() == 1);
            const auto& report = heard.reports[0];
            expect(report.hit == report.expected && report.missed == 0, "all played");
            expect(report.wrong == 1, "one fault");
            expect(report.hesitation > 30, "the wait at the start is counted");
        });
        });
    });
}};

const Scenario chords{"A chord is complete when all its keys were struck, in any order", [] {
    given("the bar of the chords of C sharp diminished, part C", [] {
        const auto score = elise();
        Engine     engine(unroll(score, 62, 62, false), {.mode = Mode::wait});
        engine.start(0);
        const auto chord = engine.pending();
        then("each key counts once and a repeated one is no fault", [&] {
            require(chord.size() == 5);   // four notes in the right hand, one in the left
            engine.noteOn(1, 73), engine.noteOn(1.01, 64), engine.noteOn(1.02, 64), engine.noteOn(1.03, 70);
            expect(engine.pending().size() == 2, "two are missing");
            engine.noteOn(1.04, 67), engine.noteOn(1.05, 45);
            expect(engine.position() == 0 && engine.pending().size() == 1, "the next note is the bass alone");
            expect(engine.report().wrong == 0, "no fault");
        });
    });
}};

const Scenario oneHand{"One hand is played by the learner, the other by the application", [] {
    given("bars 1 to 4 with the right hand to play", [] {
        const auto score = elise();
        Engine     engine(unroll(score, 0, 4, false), {.mode = Mode::wait, .left = false});
        Heard      heard;
        engine.start(0);
        double time = 0;
        // The learner reaches the A of bar 2, which the bass of the application comes with.
        for (int i = 0; i < 8; ++i) {
            time += .5;
            engine.advance(time);
            for (const int e : engine.pending()) engine.noteOn(time, engine.timeline().events[static_cast<std::size_t>(e)].pitch);
        }
        engine.advance(time + 1);
        heard.add(engine.take());
        then("the bass waits for the melody", [&] {
            expect(heard.struck() == 0, "nothing before the A");
            engine.noteOn(time + 2, 69);
            heard.add(engine.take());
            expect(heard.struck() == 1 && heard.sounds.front().pitch == 45, "then A2 with it");
        });
    });
}};

const Scenario graces{"An ornament may be left out", [] {
    given("bar 23, which opens with two graces, right hand", [] {
        const auto score = elise();
        Engine     engine(unroll(score, 25, 25, false), {.mode = Mode::wait, .left = false});
        engine.start(0);
        then("playing the C at once is right", [&] {
            engine.noteOn(1, 72);
            expect(engine.report().wrong == 0 && engine.report().hit == 3, "taken with its ornament");
        });
    });
}};

const Scenario rhythm{"In rhythm, each note is judged by its time", [] {
    given("bars 1 to 4, right hand, at 60 %, played with a constant delay", [] {
        const auto score  = elise();
        const auto play   = [&](double delay, bool skipFirst) {
            Engine engine(unroll(score, 0, 4, false), {.mode = Mode::rhythm, .left = false, .countIn = false, .speed = .6});
            Heard  heard;
            engine.start(0);
            std::vector<std::pair<double, int>> keys;
            for (const auto& e : engine.timeline().events)
                if (e.hand == Hand::right && !(skipFirst && e.at == 0)) keys.emplace_back(secondsAt(engine, e.at) + delay, e.pitch);
            std::size_t next = 0;
            for (double t = 0; engine.running() && t < 60; t += .002) {
                while (next < keys.size() && keys[next].first <= t) engine.noteOn(keys[next].first, keys[next].second), ++next;
                engine.advance(t);
                heard.add(engine.take());
            }
            return heard;
        };
        then("on the beat, all is right", [&] {
            const auto heard = play(.01, false);
            require(heard.reports.size() == 1);
            expect(heard.count(Verdict::onTime) == heard.reports[0].expected, "all on time");
            expect(std::abs(heard.reports[0].meanOffset - .01) < .003, "10 ms late on average");
        });
        then("a tenth of a second behind, all is late but nothing is wrong", [&] {
            const auto heard = play(.12, false);
            expect(heard.count(Verdict::late) == heard.reports[0].expected, "all late");
            expect(heard.count(Verdict::wrong) == 0, "none wrong");
        });
        then("a note left out is missed, and only that one", [&] {
            const auto heard = play(.0, true);
            expect(heard.count(Verdict::missed) == 1, "one missed");
            expect(heard.reports[0].accuracy() < 1, "the accuracy says so");
        });
        then("the application accompanies with the left hand", [&] { expect(play(0, false).struck() == 9, "three bars of three notes"); });
    });
}};

const Scenario countIn{"The count-in gives a bar, and completes the upbeat", [] {
    given("the start of the piece, which is an upbeat of an eighth", [] {
        const auto score = elise();
        Engine     engine(unroll(score, 0, 4, false), {.mode = Mode::rhythm});
        Heard      heard;
        engine.start(0);
        for (double t = 0; engine.position() < 0; t += .002) engine.advance(t), heard.add(engine.take());
        then("five eighths are counted", [&] { expect(heard.clicks == 5, std::to_string(heard.clicks) + " clicks"); });
    });
}};

const Scenario firstNote{"The first right note starts the run", [] {
    given("bars 1 to 4, both hands, not started", [] {
        const auto score = elise();
        then("in wait mode another key does nothing, the first note starts and counts", [&] {
            Engine engine(unroll(score, 0, 4, false), {.mode = Mode::wait});
            expect(!engine.startOn(0, 75) && !engine.running() && engine.take().empty(), "the second note is not the first");
            expect(engine.startOn(1, 76) && engine.running(), "started");
            engine.noteOn(1, 76);
            engine.advance(2);
            expect(engine.report().hit == 1 && engine.report().wrong == 0, "judged right");
            expect(engine.pending().size() == 1 && engine.timeline().events[static_cast<std::size_t>(engine.pending()[0])].pitch == 75, "the second is awaited");
        });
        then("in rhythm it gives the time, without a count-in", [&] {
            Engine engine(unroll(score, 0, 4, false), {.mode = Mode::rhythm});
            Heard  heard;
            expect(engine.startOn(5, 76), "started");
            engine.noteOn(5, 76);
            engine.advance(5.1);
            heard.add(engine.take());
            expect(heard.clicks == 0 && heard.count(Verdict::onTime) == 1, "on time, nothing counted");
            expect(std::abs(engine.position() - .1 * engine.ticksPerSecond()) < 1e-6, "the clock runs from that note");
        });
        then("the left hand alone starts where it begins", [&] {
            Engine engine(unroll(score, 0, 4, false), {.mode = Mode::rhythm, .right = false});
            const auto first = std::ranges::find(engine.timeline().events, Hand::left, &Event::hand);
            expect(first->at > 0 && engine.startOn(0, first->pitch), "started");
            expect(engine.position() == static_cast<double>(first->at), "at its first note");
        });
        then("after a pause, the next note goes on", [&] {
            Engine engine(unroll(score, 0, 4, false), {.mode = Mode::rhythm, .countIn = false});
            engine.start(0);
            engine.noteOn(0, 76);
            engine.advance(.15);
            engine.pause(.15);
            expect(!engine.startOn(9, 76) && engine.startOn(9, 75), "the second note, not the first");
            engine.noteOn(9, 75);
            expect(engine.report().hit == 2 && engine.report().missed == 0, "both right");
        });
        then("once finished, it starts again from the beginning", [&] {
            Engine engine(unroll(score, 0, 1, false), {.mode = Mode::rhythm, .countIn = false});
            engine.start(0);
            engine.advance(60);
            expect(engine.finished() && !engine.running(), "finished");
            expect(engine.startOn(70, 76) && engine.position() == 0 && engine.report().missed == 0, "with a clean slate");
        });
        then("listening is never started by a key", [&] {
            Engine engine(unroll(score, 0, 4, false), {.mode = Mode::listen});
            expect(!engine.startOn(0, 76), "still stopped");
        });
    });
}};

const Scenario looping{"A loop starts again with a clean slate", [] {
    given("two bars in a loop, listened to", [] {
        const auto score = elise();
        Engine     engine(unroll(score, 1, 2, false), {.mode = Mode::listen, .countIn = false, .loop = true});
        Heard      heard;
        engine.start(0);
        for (double t = 0; t < 10; t += .005) engine.advance(t), heard.add(engine.take());
        then("it goes on, pass after pass", [&] {
            // Two bars of 3/8 at 72: 2.5 s.
            expect(heard.reports.size() == 3 || heard.reports.size() == 4, std::to_string(heard.reports.size()) + " passes");
            expect(engine.running(), "still running");
        });
    });
}};

}   // namespace
