// The application without its window: silent, in a folder of its own.
#include "Expect.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <mutex>
#include <span>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

import partition.studio;

using namespace partition;
using namespace webfront::bdd;

namespace {

/// A key is pressed on the dot: a sleep can end tens of milliseconds late on a busy virtual machine, a watched clock does not.
void waitUntil(std::chrono::duration<double, std::chrono::steady_clock::period> due) {
    while (std::chrono::steady_clock::now().time_since_epoch() < due) std::this_thread::yield();
}

struct Bench {
    std::filesystem::path   data = freshFolder("partition-test");
    std::mutex              mutex;
    std::vector<ReportView> reports;
    StateView               state;
    std::unique_ptr<Studio> studio;

    Bench() { open(); }
    ~Bench() {
        studio.reset();
        std::filesystem::remove_all(data);
    }
    void open() {
        studio = std::make_unique<Studio>(Paths{PARTITION_ASSETS "/scores", PARTITION_ENGRAVING, PARTITION_ASSETS "/catalogue.json", data, true, "Piano virtuel"},
                                          Listeners{.state      = [this](const StateView& s) { const std::scoped_lock lock(mutex); state = s; },
                                                    .judgements = [](const JudgementsView&) {},
                                                    .key        = [](int, int, int) {},
                                                    .pedal      = [](bool) {},
                                                    .beat       = [](bool) {},
                                                    .report     = [this](const ReportView& r) { const std::scoped_lock lock(mutex); reports.push_back(r); },
                                                    .devices    = [](const DevicesView&) {}});
    }
    StateView now() {
        const std::scoped_lock lock(mutex);
        return state;
    }
    static bool eventually(const std::function<bool()>& condition) {
        for (int i = 0; i < 2000; ++i) {
            if (condition()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return false;
    }
};

const Scenario session{"A passage is practised, journaled and found again", [] {
    given("a studio with Für Elise open", [] {
        Bench bench;
        const auto score = bench.studio->open("fur-elise");
        then("step by step", [&] {
        step("the page gets its notes", [&] { expect(score.noteId.size() == 905 && score.barNumber[9] == "8bis", "905 notes"); });
        step("the first advice is to listen to the first passage", [&] {
            const auto progress = bench.studio->progress();
            expect(progress.advicePassage == 0 && progress.adviceStage == 0, "listen");
        });
        step("the right hand of the first passage is played through the keys of the screen", [&] {
            const auto line = bench.studio->prepare(bench.studio->requestFor(0, 1));
            bench.studio->play();
            for (std::size_t i = 0; i < line.at.size(); ++i) {
                if (!line.mine[i]) continue;
                expect(Bench::eventually([&] { return bench.now().waiting && static_cast<int>(bench.now().limit) == line.at[i]; }), "note awaited");
                bench.studio->key(line.pitch[i], 80);
                bench.studio->key(line.pitch[i], 0);
            }
            expect(Bench::eventually([&] { const std::scoped_lock lock(bench.mutex); return bench.reports.size() == 1; }), "the end is told");
            const std::scoped_lock lock(bench.mutex);
            require(bench.reports.size() == 1);
            expect(bench.reports[0].accuracy == 1 && bench.reports[0].success && bench.reports[0].canReplay, "without a fault");
        });
        step("the learner's own rating and the run survive a restart", [&] {
            bench.studio->rate(3);
            bench.studio.reset();
            bench.open();
            bench.studio->open("fur-elise");
            const auto progress = bench.studio->progress();
            require(progress.runAccuracy.size() == 1);
            expect(progress.runAccuracy[0] == 1 && progress.runRating[0] == 3, "found again");
            expect(progress.seen[0] == 1, "the passage was seen");
        });
        });
    });
}};

const Scenario clockwork{"In rhythm, the studio follows the clock", [] {
    given("two bars at full tempo, the right hand played on time through the keys of the screen", [] {
        Bench bench;
        bench.studio->open("fur-elise");
        const auto   line    = bench.studio->prepare({.first = 1, .last = 2, .mode = 1, .left = false, .speed = 1, .countIn = false});
        const double tick    = 60 / (line.tempo * 480);
        const auto   started = std::chrono::steady_clock::now();
        bench.studio->play();
        for (std::size_t i = 0; i < line.at.size(); ++i) {
            if (!line.mine[i]) continue;
            waitUntil(started.time_since_epoch() + std::chrono::duration<double>((line.at[i] - line.start) * tick));
            bench.studio->key(line.pitch[i], 80);
            bench.studio->key(line.pitch[i], 0);
        }
        expect(Bench::eventually([&] { const std::scoped_lock lock(bench.mutex); return !bench.reports.empty(); }), "the end is told");
        const double lasted = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count(), due = (line.length - line.start) * tick;
        const std::scoped_lock lock(bench.mutex);
        then("every note is on time, and the end comes when it is due", [&] {
            const auto& report = bench.reports[0];
            expect(report.hit == report.expected && report.onTime == report.expected, std::to_string(report.onTime) + " on time of " + std::to_string(report.expected));
            expect(std::abs(report.meanOffset) < .01, std::to_string(report.meanOffset) + " s from the beat");
            expect(std::abs(lasted - due) < .05, std::to_string(lasted) + " s for " + std::to_string(due));
        });
    });
}};

const Scenario progressive{"A loop goes faster when it succeeds, slower when it fails", [] {
    given("a bar in a loop at 60 %, with the progressive tempo", [] {
        Bench bench;
        bench.studio->open("fur-elise");
        const auto line = bench.studio->prepare({.first = 1, .last = 1, .mode = 1, .left = false, .speed = .6, .loop = true, .countIn = false, .progressive = true});
        const auto ran  = [&](std::size_t n) { return Bench::eventually([&, n] { const std::scoped_lock lock(bench.mutex); return bench.reports.size() >= n; }); };
        const double tick    = 60 / (line.tempo * 480) / .6;
        const auto   started = std::chrono::steady_clock::now();
        bench.studio->play();
        for (std::size_t i = 0; i < line.at.size(); ++i) {
            if (!line.mine[i]) continue;
            waitUntil(started.time_since_epoch() + std::chrono::duration<double>((line.at[i] - line.start) * tick));
            bench.studio->key(line.pitch[i], 80);
            bench.studio->key(line.pitch[i], 0);
        }
        then("a good run adds 5 %, a missed one takes 10 % away", [&] {
            expect(ran(1), "a first run");
            expect(Bench::eventually([&] { return std::abs(bench.now().speed - .65) < 1e-9; }), "faster: " + std::to_string(bench.now().speed));
            expect(ran(2), "a second run, where nothing is played");
            expect(Bench::eventually([&] { return std::abs(bench.now().speed - .55) < 1e-9; }), "slower: " + std::to_string(bench.now().speed));
        });
    });
}};

const Scenario handsOnThePiano{"A passage is played, and played again, without the play button", [] {
    given("the upbeat and the first bar, right hand, in wait mode", [] {
        Bench bench;
        bench.studio->open("fur-elise");
        const auto line  = bench.studio->prepare({.first = 0, .last = 1, .mode = 2, .left = false});
        const auto press = [&](int pitch) { bench.studio->key(pitch, 80), bench.studio->key(pitch, 0); };
        const auto ends  = [&] { const std::scoped_lock lock(bench.mutex); return bench.reports.size(); };
        const auto play  = [&] { for (const int pitch : line.pitch) press(pitch); };
        then("step by step", [&] {
            step("a wrong key starts nothing, the first note does", [&] {
                press(60);
                expect(!bench.now().running, "still stopped");
                press(line.pitch[0]);
                expect(bench.now().running, "started");
            });
            step("the run goes to its end, without a fault", [&] {
                for (std::size_t i = 1; i < line.pitch.size(); ++i) press(line.pitch[i]);
                expect(Bench::eventually([&] { return ends() == 1 && !bench.now().running; }), "finished");
                const std::scoped_lock lock(bench.mutex);
                expect(bench.reports[0].accuracy == 1, "the first note counts, the key before the start does not");
            });
            step("playing on past the end does not start again", [&] {
                press(line.pitch[0]);
                expect(!bench.now().running, "too soon");
            });
            step("after a moment of rest it does", [&] {
                std::this_thread::sleep_for(std::chrono::milliseconds(1100));
                play();
                expect(Bench::eventually([&] { return ends() == 2; }), "a second run");
            });
            step("and never when the setting is off", [&] {
                bench.studio->prepare({.first = 0, .last = 1, .mode = 2, .left = false, .autoStart = false});
                press(line.pitch[0]);
                expect(!bench.now().running, "still stopped");
            });
        });
    });
}};

const Scenario tempoChanges{"The page is told every change of tempo", [] {
    given("a score of two bars, the second one faster", [] {
        Bench bench;
        const auto bar = [](int number, int tempo, bool first) {
            return "<measure number=\"" + std::to_string(number) + "\">" + (first ? "<attributes><divisions>1</divisions></attributes>" : "") + "<direction><sound tempo=\"" + std::to_string(tempo) +
                   "\"/></direction><note><pitch><step>C</step><octave>4</octave></pitch><duration>4</duration></note></measure>";
        };
        const std::string text = "<score-partwise><part-list><score-part id=\"P1\"><part-name>Piano</part-name></score-part></part-list><part id=\"P1\">" +
                                 bar(1, 60, true) + bar(2, 155, false) + "</part></score-partwise>";
        const auto id = bench.studio->import("tempos.musicxml", {reinterpret_cast<const unsigned char*>(text.data()), text.size()});
        bench.studio->open(id);
        const auto line = bench.studio->prepare({.first = 0, .last = 1, .mode = 0, .speed = 1});
        then("each tempo comes with the tick where it starts", [&] {
            expect(line.tempoAt == std::vector<int>{0, 1920}, "where");
            expect(line.tempoValue == std::vector<double>{60, 155}, "how fast");
        });
    });
}};

const Scenario importing{"Scores are imported and refused", [] {
    given("a studio", [] {
        Bench bench;
        then("a MusicXML file joins the library under a name of its own", [&] {
            std::ifstream file(PARTITION_ASSETS "/scores/fur-elise.musicxml", std::ios::binary);
            const std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(file), {}};
            const auto id = bench.studio->import("../Ma Partition (v2).musicxml", bytes);
            expect(id == "ma-partition-v2", id);
            expect(bench.studio->open(id).noteId.size() == 905, "it opens");
            expect(bench.studio->import("Ma Partition (v2).xml", bytes) == "ma-partition-v2-2", "nothing is overwritten");
        });
        then("a compressed MusicXML file is read too", [&] {
            const auto folder = bench.data / "zip";
            std::filesystem::create_directories(folder / "META-INF");
            std::filesystem::copy_file(PARTITION_ASSETS "/scores/fur-elise.musicxml", folder / "score.xml");
            std::ofstream(folder / "META-INF/container.xml") << R"(<?xml version="1.0"?><container><rootfiles><rootfile full-path="score.xml"/></rootfiles></container>)";
            const auto before = std::filesystem::current_path();
            std::filesystem::current_path(folder);
            const auto packed = std::system("\"" PARTITION_CMAKE "\" -E tar cf elise.mxl --format=zip META-INF score.xml");      // the one tool that every system of the build has
            std::filesystem::current_path(before);
            expect(packed == 0, "compressed");
            std::ifstream file(folder / "elise.mxl", std::ios::binary);
            const std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(file), {}};
            expect(bytes.size() > 1000 && bytes.size() < 100'000, std::to_string(bytes.size()) + " bytes");
            expect(bench.studio->open(bench.studio->import("elise.mxl", bytes)).noteId.size() == 905, "it opens");
        });
        then("another file, or a path as a name, is refused", [&] {
            const std::string text = "hello";
            const auto refuses = [](const auto& f) { try { f(); return false; } catch (const std::runtime_error&) { return true; } };
            expect(refuses([&] { bench.studio->import("a.mxl", {reinterpret_cast<const unsigned char*>(text.data()), text.size()}); }), "not a score");
            expect(refuses([&] { bench.studio->open("../../secret"); }), "a path");
        });
    });
}};

const Scenario again{"The application starts on the score that was open", [] {
    given("a studio that is closed and opened again", [] {
        Bench      bench;
        const auto restart = [&] {
            bench.studio.reset();
            bench.open();
            return bench.studio->openLast();
        };
        then("step by step", [&] {
            step("the first time, it opens a score of its library", [&] { expect(bench.studio->openLast().id == "fur-elise", "the only one"); });
            step("an exercise comes back as it was", [&] {
                const auto reading = bench.studio->openReading(2, 3, 41);
                const auto back    = restart();
                expect(back.id == reading.id && back.notePitch == reading.notePitch, "the same line to read");
                bench.studio->openScale("e");
                expect(restart().id == "exercice-gamme-e-mineur", "the scale");
            });
            step("so does a score of the catalogue", [&] {
                std::ifstream                    file(PARTITION_ASSETS "/scores/fur-elise.musicxml", std::ios::binary);
                const std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(file), {}};
                bench.studio->open(bench.studio->add({"c-essai", "Un titre", "Une compositrice"}, bytes));
                const auto back = restart();
                expect(back.id == "c-essai" && back.title == "Un titre" && back.composer == "Une compositrice", "with its name");
            });
            step("when it was taken out, another one opens", [&] {
                bench.studio->remove("c-essai");
                expect(restart().id == "fur-elise", "no error");
            });
        });
    });
}};

}   // namespace
