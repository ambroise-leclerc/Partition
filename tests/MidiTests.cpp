// The way to and from the instrument, through CoreMIDI, with an instrument that only exists in this program.
#include "Expect.hpp"

#include <CoreMIDI/CoreMIDI.h>

#include <chrono>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <unistd.h>

import partition.studio;

using namespace partition;
using namespace webfront::bdd;

namespace {

/// An instrument with keys to press and a memory of what it is made to play.
struct Instrument {
    MIDIClientRef       client{};
    MIDIEndpointRef     keys{}, sounds{};
    std::mutex          mutex;
    std::vector<UInt32> played;
    std::string         name = "Piano d'essai " + std::to_string(getpid());

    Instrument() {
        const auto text = CFStringCreateWithCString(nullptr, name.c_str(), kCFStringEncodingUTF8);
        MIDIClientCreate(CFSTR("Partition MIDI tests"), nullptr, nullptr, &client);
        MIDISourceCreateWithProtocol(client, text, kMIDIProtocol_1_0, &keys);
        MIDIDestinationCreateWithProtocol(client, text, kMIDIProtocol_1_0, &sounds, ^(const MIDIEventList* events, void*) {
            const std::scoped_lock lock(mutex);
            for (UInt32 p = 0; p < events->numPackets; ++p) played.push_back(events->packet[p].words[0]);   // one packet at a time is sent
        });
        CFRelease(text);
    }
    ~Instrument() { MIDIClientDispose(client); }

    void press(int pitch, int velocity) const {
        MIDIEventList list;
        auto*         packet = MIDIEventListInit(&list, kMIDIProtocol_1_0);
        const UInt32  word   = 0x20900000U | static_cast<UInt32>(pitch) << 8 | static_cast<UInt32>(velocity);
        MIDIEventListAdd(&list, sizeof list, packet, 0, 1, &word);
        MIDIReceivedEventList(keys, &list);
    }
};

bool eventually(const std::function<bool()>& condition) {
    for (int i = 0; i < 600; ++i) {
        if (condition()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

const Scenario instrument{"An instrument is heard and played", [] {
    given("an instrument that is plugged in", [] {
        Instrument piano;
        const auto data = std::filesystem::temp_directory_path() / ("partition-midi-" + std::to_string(getpid()));
        std::mutex mutex;
        std::vector<int> verdicts;
        int              reports = 0;
        {
            Studio studio({PARTITION_ASSETS "/scores", PARTITION_ENGRAVING, data, false, piano.name},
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
                expect(devices.inputs.size() == 1 && devices.inputs[0] == piano.name, "listened to");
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
                const std::scoped_lock lock(piano.mutex);
                int on = 0, off = 0;
                for (const auto word : piano.played) {
                    on += (word >> 20 & 0xF) == 9;
                    off += (word >> 20 & 0xF) == 8;
                }
                expect(on == 6 && off == 6, std::to_string(on) + " pressed, " + std::to_string(off) + " released");
            });
        }
        std::filesystem::remove_all(data);
    });
}};

}   // namespace
