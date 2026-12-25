// The way to and from the instrument, through the MIDI system of this machine, with an instrument that only exists here.
#include "Expect.hpp"
#include "Instrument.hpp"

#include <chrono>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <array>
#include <cstdint>

import partition.midi;
import partition.studio;

using namespace partition;
using namespace webfront::bdd;

namespace {

bool eventually(const std::function<bool()>& condition) {
    for (int i = 0; i < 600; ++i) {
        if (condition()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

const Scenario instrument{"An instrument is heard and played", [] {
    given("an instrument that is plugged in", [] {
        if (!Instrument::available()) return;   // no sequencer on this machine: nothing to hear with
        const auto data = freshFolder("partition-midi");
        const auto name = data.filename().string();   // other tests may run at the same time
        Instrument piano(name);
        std::mutex mutex;
        std::vector<int> verdicts;
        int              reports = 0;
        {
            Studio studio({PARTITION_ASSETS "/scores", PARTITION_ENGRAVING, {}, data, false, name},
                          {.state      = [](const StateView&) {},
                           .judgements = [&](const JudgementsView& j) { const std::scoped_lock lock(mutex); verdicts.insert(verdicts.end(), j.verdict.begin(), j.verdict.end()); },
                           .key        = [](int, int, int) {},
                           .pedal      = [](bool) {},
                           .beat       = [](bool) {},
                           .report     = [&](const ReportView&) { const std::scoped_lock lock(mutex); ++reports; },
                           .devices    = [](const DevicesView&) {}});
            studio.open("fur-elise");
            then("it is chosen to sound, before the Mac", [&] {
                const auto devices = studio.devices();
                expect(devices.inputs.size() == 1 && devices.inputs[0] == name, "listened to");
                expect(devices.outputs.size() == 1 && devices.chosen == devices.outputIds[0], "played on");
            });
            then("its keys are judged", [&] {
                studio.prepare({.first = 0, .last = 1, .mode = 2, .left = false});
                studio.play();
                piano.press(76, 40);
                piano.press(60, 40);   // wrong
                piano.press(75, 40);
                expect(eventually([&] { const std::scoped_lock lock(mutex); return verdicts.size() == 3; }), "three verdicts");
                const std::scoped_lock lock(mutex);
                expect(verdicts == std::vector{0, 3, 0}, "right, wrong, right");
            });
            then("the application plays the passage on it, and lets every key go", [&] {
                studio.prepare({.first = 1, .last = 1, .mode = 0, .speed = 2});
                studio.play();
                expect(eventually([&] { const std::scoped_lock lock(mutex); return reports == 1; }), "to the end");
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                int on = 0, off = 0;
                for (const auto& [status, pitch] : piano.played()) {
                    on += status == 0x90;
                    off += status == 0x80;
                }
                expect(on == 6 && off == 6, std::to_string(on) + " pressed, " + std::to_string(off) + " released");
            });
        }
        std::filesystem::remove_all(data);
    });
}};

const Scenario bytes{"Messages are found in a stream of bytes", [] {
    given("the bytes of an instrument", [] {
        std::vector<std::array<int, 3>> found;
        MidiBytes                       stream;
        const auto                      read = [&](std::vector<std::uint8_t> data) {
            found.clear();
            stream.read(data, [&](MidiMessage m) { found.push_back({m.status, m.data1, m.data2}); });
        };
        using Found = std::vector<std::array<int, 3>>;
        then("a message may be cut in two", [&] {
            read({0x90, 60});
            expect(found.empty(), "not yet");
            read({64, 0x80, 60, 0});
            expect(found == Found{{0x90, 60, 64}, {0x80, 60, 0}}, "both");
        });
        then("a status that does not change may be left out, and the clock may come in between", [&] {
            read({0x90, 60, 64, 0xF8, 62, 0xFE, 65, 64, 0});
            expect(found == Found{{0x90, 60, 64}, {0x90, 62, 65}, {0x90, 64, 0}}, "three notes");
        });
        then("what is not for us is passed over", [&] {
            read({0xF0, 0x41, 0x10, 0x42, 0xF7, 0xC0, 5, 0xB0, 64, 127});
            expect(found == Found{{0xC0, 5, 0}, {0xB0, 64, 127}}, "the program and the pedal");
        });
    });
}};

}   // namespace
