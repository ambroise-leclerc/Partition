// partition.synth: the sounds of the device itself: the metronome, and a piano when none is plugged in. The Mac has a General
// MIDI synthesiser (SynthMac.cpp); elsewhere partition.tone makes the sound (SynthDevice.cpp).
module;

#include <memory>

export module partition.synth;

export namespace partition {

class Synth {
public:
    Synth();
    ~Synth();
    Synth(const Synth&)            = delete;
    Synth& operator=(const Synth&) = delete;

    /// A velocity of 0 stops the note.
    void note(int pitch, int velocity);
    void pedal(bool down);
    void click(bool strong);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;   // null when the machine has no sound output
};

}   // namespace partition
