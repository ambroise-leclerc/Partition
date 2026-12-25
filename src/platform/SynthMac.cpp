// partition.synth: Apple's DLS synthesiser connected to the default output.
module;

#include <AudioToolbox/AudioToolbox.h>

#include <memory>

module partition.synth;

namespace partition {

struct Synth::Impl {
    AudioUnit synth{};
    AudioUnit output{};
    bool      ready{};

    static AudioUnit create(OSType type, OSType subtype) {
        const AudioComponentDescription wanted{type, subtype, kAudioUnitManufacturer_Apple, 0, 0};
        const auto                      component = AudioComponentFindNext(nullptr, &wanted);
        AudioUnit                       unit      = nullptr;
        if (component != nullptr) AudioComponentInstanceNew(component, &unit);
        return unit;
    }

    Impl() : synth(create(kAudioUnitType_MusicDevice, kAudioUnitSubType_DLSSynth)), output(create(kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput)) {
        if (synth == nullptr || output == nullptr) return;
        const AudioUnitConnection connection{synth, 0, 0};
        if (AudioUnitSetProperty(output, kAudioUnitProperty_MakeConnection, kAudioUnitScope_Input, 0, &connection, sizeof connection) != noErr) return;
        if (AudioUnitInitialize(synth) != noErr || AudioUnitInitialize(output) != noErr) return;
        ready = AudioOutputUnitStart(output) == noErr;
    }

    ~Impl() {
        if (ready) AudioOutputUnitStop(output);
        if (output != nullptr) AudioComponentInstanceDispose(output);
        if (synth != nullptr) AudioComponentInstanceDispose(synth);
    }

    void send(UInt32 status, UInt32 data1, UInt32 data2) const {
        if (ready) MusicDeviceMIDIEvent(synth, status, data1, data2, 0);
    }
};

Synth::Synth() : impl_(std::make_unique<Impl>()) {}
Synth::~Synth() = default;

void Synth::note(int pitch, int velocity) { impl_->send(velocity > 0 ? 0x90 : 0x80, static_cast<UInt32>(pitch), static_cast<UInt32>(velocity)); }
void Synth::pedal(bool down) { impl_->send(0xB0, 64, down ? 127 : 0); }
void Synth::click(bool strong) { impl_->send(0x99, strong ? 76 : 77, strong ? 110 : 80); }   // the wood blocks of the drum channel

}   // namespace partition
