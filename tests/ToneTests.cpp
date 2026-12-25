// The piano made by calculation: what it plays is measured, nothing is heard.
#include "Expect.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <span>
#include <string>
#include <vector>

import partition.tone;

using namespace partition;
using namespace webfront::bdd;

namespace {
constexpr double rate = 48000;

std::vector<float> hear(Tone& tone, double seconds) {
    std::vector<float> out(static_cast<std::size_t>(seconds * rate));
    for (std::size_t at = 0; at < out.size(); at += 256) tone.render(std::span(out).subspan(at, std::min<std::size_t>(256, out.size() - at)));
    return out;
}
double loudness(const std::vector<float>& sound) {
    double sum = 0;
    for (const float s : sound) sum += static_cast<double>(s) * s;
    return std::sqrt(sum / static_cast<double>(sound.size()));
}
/// How much of the frequency there is (Goertzel).
double strength(const std::vector<float>& sound, double frequency) {
    double re = 0, im = 0;
    for (std::size_t i = 0; i < sound.size(); ++i) {
        const double phase = 2 * std::numbers::pi * frequency * static_cast<double>(i) / rate;
        re += sound[i] * std::cos(phase);
        im += sound[i] * std::sin(phase);
    }
    return std::hypot(re, im) / static_cast<double>(sound.size());
}

const Scenario piano{"The device has a piano of its own", [] {
    given("a key that is struck", [] {
        then("its note is the one that sounds", [] {
            for (const int pitch : {36, 60, 69, 84, 100}) {
                Tone tone(rate);
                tone.note(pitch, 90);
                const auto   sound = hear(tone, .5);
                const double f     = 440 * std::exp2((pitch - 69) / 12.);
                expect(strength(sound, f) > 8 * strength(sound, f * std::exp2(1 / 12.)), "key " + std::to_string(pitch));
                expect(strength(sound, f) > 8 * strength(sound, f / std::exp2(1 / 12.)), "key " + std::to_string(pitch));
            }
        });
        then("a stronger stroke is louder", [] {
            Tone soft(rate), strong(rate);
            soft.note(60, 40);
            strong.note(60, 110);
            expect(loudness(hear(strong, .5)) > 2 * loudness(hear(soft, .5)), "twice at least");
        });
        then("it fades while it is held, stops when it is let go, and the pedal keeps it", [] {
            Tone held(rate), released(rate), pedalled(rate);
            pedalled.pedal(true);
            for (auto* tone : {&held, &released, &pedalled}) tone->note(60, 90), hear(*tone, .3);
            released.note(60, 0);
            pedalled.note(60, 0);
            for (auto* tone : {&held, &released, &pedalled}) hear(*tone, .7);
            const double rest = loudness(hear(held, .2));
            expect(rest > .003, "still there after a second");
            expect(loudness(hear(released, .2)) < rest / 50, "silence after the release");
            expect(std::abs(loudness(hear(pedalled, .2)) - rest) < rest / 20, "the pedal holds it");
            pedalled.pedal(false);
            hear(pedalled, .7);
            expect(loudness(hear(pedalled, .2)) < rest / 50, "until it goes up");
            hear(held, 12);
            expect(loudness(hear(held, .2)) < rest / 10, "and no string sounds for ever");
        });
    });
    given("both arms on the keyboard", [] {
        Tone tone(rate);
        for (int pitch = 21; pitch <= 108; ++pitch) tone.note(pitch, 127);
        then("the sound stays within its bounds, and is made in time", [&] {
            const auto   start = std::chrono::steady_clock::now();
            const auto   sound = hear(tone, 1);
            const double spent = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            expect(std::ranges::all_of(sound, [](float s) { return std::abs(s) <= 1; }), "never cut");
            expect(spent < .5, "one second of sound took " + std::to_string(spent) + " s");
        });
    });
    given("the metronome", [] {
        then("its strong beat is the louder one, and is short", [] {
            Tone strong(rate), weak(rate);
            strong.click(true);
            weak.click(false);
            expect(loudness(hear(strong, .1)) > 1.3 * loudness(hear(weak, .1)), "louder");
            hear(strong, .2);
            expect(loudness(hear(strong, .1)) < 1e-4, "short");
        });
    });
}};
}   // namespace
