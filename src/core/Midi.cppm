// partition.midi: the MIDI instruments of the device. src/platform holds one implementation for each system: CoreMIDI on
// macOS and iOS, the ALSA sequencer on Linux, WinMM on Windows, and the MidiManager of Android.
module;

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

export module partition.midi;

export namespace partition {

struct MidiMessage {
    std::uint8_t status{};
    std::uint8_t data1{};
    std::uint8_t data2{};

    [[nodiscard]] bool isNoteOn() const { return (status & 0xF0) == 0x90 && data2 > 0; }
    [[nodiscard]] bool isNoteOff() const { return (status & 0xF0) == 0x80 || ((status & 0xF0) == 0x90 && data2 == 0); }
    [[nodiscard]] bool isPedal() const { return (status & 0xF0) == 0xB0 && data1 == 64; }
};

struct MidiPort {
    int         id{};
    std::string name;
};

/// Finds the messages in a stream of MIDI bytes, for the systems that give bytes. The real-time messages that may stand in the
/// middle of another one, and the system exclusive ones, are left out.
class MidiBytes {
public:
    template <typename Each>
    void read(std::span<const std::uint8_t> bytes, Each&& each) {
        for (const auto byte : bytes) {
            if (byte >= 0xF8) continue;
            if (byte >= 0x80) {
                status_ = byte < 0xF0 ? byte : 0;
                count_  = 0;
                continue;
            }
            if (status_ == 0) continue;
            const bool alone = (status_ & 0xE0) == 0xC0;   // the program and the channel pressure have one byte
            if (!alone && count_ == 0) {
                first_ = byte;
                count_ = 1;
                continue;
            }
            count_ = 0;                                     // the next message may leave its status out
            each(alone ? MidiMessage{status_, byte, 0} : MidiMessage{status_, first_, byte});
        }
    }

private:
    std::uint8_t status_{}, first_{};
    int          count_{};
};

/// Listens to every instrument that is plugged in, now or later, and sends to the one that is chosen.
/// Created on the main thread, whose run loop tells it when an instrument comes or goes.
class MidiSystem {
public:
    /// `onMessage` and `onChange` are called on threads of the system: they may call this class back. `only`: the one
    /// instrument to deal with, by its name; empty: all of them.
    MidiSystem(std::function<void(MidiMessage)> onMessage, std::function<void()> onChange, std::string only = {});
    ~MidiSystem();
    MidiSystem(const MidiSystem&)            = delete;
    MidiSystem& operator=(const MidiSystem&) = delete;

    [[nodiscard]] std::vector<MidiPort> inputs() const;
    [[nodiscard]] std::vector<MidiPort> outputs() const;
    void                                send(int output, MidiMessage message);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}   // namespace partition
