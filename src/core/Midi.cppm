// partition.midi: the MIDI instruments of the machine, through CoreMIDI.
module;

#include <cstdint>
#include <functional>
#include <memory>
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

/// Listens to every instrument that is plugged in, now or later, and sends to the one that is chosen.
/// Created on the main thread, whose run loop tells it when an instrument comes or goes.
class MidiSystem {
public:
    /// `onMessage` is called on CoreMIDI's thread, `onChange` on the main one. `only`: the one instrument to deal with, by
    /// its name; empty: all of them.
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
