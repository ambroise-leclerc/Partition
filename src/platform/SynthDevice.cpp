// partition.synth: the piano of partition.tone on the sound output of the system, through miniaudio.
module;

#include <miniaudio.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

module partition.synth;

import partition.tone;

namespace partition {
namespace {
enum class Order : std::uint8_t { note, pedal, click };
struct Command {
    Order        order{};
    std::uint8_t value{}, velocity{};
};
}   // namespace

struct Synth::Impl {
    // One writer (the studio, under its lock) and one reader (the sound thread, which must never wait).
    std::array<Command, 1024> commands{};
    std::atomic<std::size_t>  written{}, read{};
    ma_device                 device{};
    std::unique_ptr<Tone>     tone;
    bool                      ready{};

    Impl() {
        auto config               = ma_device_config_init(ma_device_type_playback);
        config.playback.format    = ma_format_f32;
        config.playback.channels  = 1;
        config.periodSizeInFrames = 0;
        config.performanceProfile = ma_performance_profile_low_latency;
        config.pUserData          = this;
        config.dataCallback       = [](ma_device* from, void* output, const void*, ma_uint32 frames) {
            static_cast<Impl*>(from->pUserData)->fill({static_cast<float*>(output), frames});
        };
        if (ma_device_init(nullptr, &config, &device) != MA_SUCCESS) return;
        tone  = std::make_unique<Tone>(device.sampleRate);
        ready = ma_device_start(&device) == MA_SUCCESS;
        if (!ready) ma_device_uninit(&device);
    }
    ~Impl() {
        if (ready) ma_device_uninit(&device);
    }

    void fill(std::span<float> out) {
        for (auto at = read.load(std::memory_order_relaxed); at != written.load(std::memory_order_acquire); read.store(++at, std::memory_order_release)) {
            const auto [order, value, velocity] = commands[at % commands.size()];
            switch (order) {
            case Order::note: tone->note(value, velocity); break;
            case Order::pedal: tone->pedal(value != 0); break;
            case Order::click: tone->click(value != 0); break;
            }
        }
        tone->render(out);
    }

    void send(Command command) {
        const auto at = written.load(std::memory_order_relaxed);
        if (!ready || at - read.load(std::memory_order_acquire) == commands.size()) return;   // the output stopped: nothing to hear anyway
        commands[at % commands.size()] = command;
        written.store(at + 1, std::memory_order_release);
    }
};

Synth::Synth() : impl_(std::make_unique<Impl>()) {}
Synth::~Synth() = default;

void Synth::note(int pitch, int velocity) { impl_->send({Order::note, static_cast<std::uint8_t>(pitch), static_cast<std::uint8_t>(velocity)}); }
void Synth::pedal(bool down) { impl_->send({Order::pedal, static_cast<std::uint8_t>(down), 0}); }
void Synth::click(bool strong) { impl_->send({Order::click, static_cast<std::uint8_t>(strong), 0}); }

}   // namespace partition
