// partition.tone: see Tone.cppm.
module;

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <numbers>
#include <span>
#include <vector>

module partition.tone;

namespace partition {
namespace {
constexpr double tau          = 2 * std::numbers::pi;
constexpr float  silent       = 1e-4F;
constexpr double hammer       = 1 / 8.0;   // where the hammer strikes: the partials that have a node there are weak
constexpr float  loudness     = .22F;
constexpr double damperTime   = .09, thumpTime = .012, clickTime = .028;
constexpr int    lastDamper   = 88;        // the highest strings of a piano have none

/// The factor of each sample that fades by e in `seconds`.
double fadeOver(double seconds, double rate) { return std::exp(-1 / (seconds * rate)); }
}   // namespace

Tone::Tone(double sampleRate) : rate_(sampleRate) {}

void Tone::note(int pitch, int velocity) {
    if (pitch < 0 || pitch > 127) return;
    for (auto& v : voices_)
        if (v.sounds && v.pitch == pitch && v.held) {
            v.held = false;
            if (velocity > 0 || !pedal_) damp(v);
        }
    if (velocity <= 0) return;

    // A free voice, else the one that was struck the longest ago.
    auto& v = *std::ranges::min_element(voices_, {}, [](const Voice& voice) { return voice.sounds ? 1 + static_cast<double>(voice.age) : 0.; });
    v       = {.pitch = pitch, .held = true, .sounds = true};
    v.age   = ++strikes_;
    const double force      = std::clamp(velocity, 1, 127) / 127.;
    const double frequency  = 440 * std::exp2((pitch - 69) / 12.);
    const double stiffness  = 7e-5 * std::exp2((pitch - 40) / 9.);                      // the partials of a real string are a little sharp
    const double brightness = (.35 + 1.25 * force) * std::exp2((60 - pitch) / 40.);     // a stronger stroke is brighter, not only louder
    const double sustain    = 5.5 * std::exp2((48 - pitch) / 17.);                      // seconds, for the first partial
    double       total      = 0;
    for (int k = 1; k <= most; ++k) {
        const double f = k * frequency * std::sqrt(1 + stiffness * k * k);
        if (f > std::min(.45 * rate_, 12000.)) break;
        const double amplitude = (std::abs(std::sin(k * std::numbers::pi * hammer)) + .06) * std::exp(-(k - 1) / (3.2 * brightness)) / std::pow(k, .55);
        const double seconds   = sustain / (1 + .28 * (k - 1) + .012 * k * k);
        const auto   i         = static_cast<std::size_t>(v.partials++);
        v.turn[i]              = std::complex<float>(std::polar(fadeOver(seconds, rate_), tau * f / rate_));
        v.state[i]             = {static_cast<float>(amplitude), 0};                      // the sine part is read: it starts at zero, without a crack
        total += amplitude;
    }
    const auto level = static_cast<float>(loudness * std::pow(force, 1.4) / std::max(.5, std::sqrt(total)) * std::exp2((55 - pitch) / 60.));
    for (auto& s : v.state) s *= level;
    v.thump     = level * .5F;
    v.thumpFade = static_cast<float>(fadeOver(thumpTime, rate_));
}

void Tone::damp(Voice& voice) const {
    if (voice.pitch > lastDamper) return;
    voice.damped = true;
    voice.fade   = static_cast<float>(fadeOver(damperTime * std::exp2((60 - voice.pitch) / 30.), rate_));
}

void Tone::pedal(bool down) {
    pedal_ = down;
    if (!down)
        for (auto& v : voices_)
            if (v.sounds && !v.held && !v.damped) damp(v);
}

void Tone::click(bool strong) {
    clickLevel_ = strong ? .5F : .3F;
    clickPhase_ = 0;
    clickStep_  = static_cast<float>(tau * (strong ? 1650 : 1180) / rate_);
}

void Tone::render(std::span<float> mono) {
    std::ranges::fill(mono, 0.F);
    for (auto& v : voices_) {
        if (!v.sounds) continue;
        for (int k = 0; k < v.partials; ++k) {
            const auto   i    = static_cast<std::size_t>(k);
            float        re   = v.state[i].real(), im = v.state[i].imag();
            const float  c    = v.turn[i].real(), s = v.turn[i].imag();
            float        gain = v.level;
            for (float& out : mono) {
                out += im * gain;
                gain *= v.fade;
                const float next = re * c - im * s;
                im               = re * s + im * c;
                re               = next;
            }
            v.state[i] = {re, im};
        }
        float energy = 0;
        for (const auto& s : v.state) energy += std::abs(s);
        for (float& out : mono) {
            if (v.thump > silent) {
                noise_ ^= noise_ << 13;
                noise_ ^= noise_ >> 17;
                noise_ ^= noise_ << 5;
                out += v.thump * (static_cast<float>(noise_ >> 8) / 8388608.F - 1);
                v.thump *= v.thumpFade;
            }
            v.level *= v.fade;
        }
        if (energy * v.level < silent) v.sounds = false;
    }
    const auto fade = static_cast<float>(fadeOver(clickTime, rate_));
    for (float& out : mono) {
        if (clickLevel_ > silent) {
            out += clickLevel_ * std::sin(clickPhase_);
            clickPhase_ += clickStep_;
            clickLevel_ *= fade;
        }
        out = std::tanh(out);   // many notes at once are rounded, never cut
    }
}

}   // namespace partition
