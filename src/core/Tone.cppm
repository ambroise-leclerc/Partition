// partition.tone: a small piano made by calculation, for the systems that do not come with one. No clock, no sound card:
// it fills buffers. Each string is a sum of partials that fade at their own pace, struck by a short noise.
module;

#include <array>
#include <complex>
#include <cstdint>
#include <span>
#include <vector>

export module partition.tone;

export namespace partition {

class Tone {
public:
    explicit Tone(double sampleRate);

    /// A velocity of 0 lets the key go: the damper falls, unless the pedal is down.
    void note(int pitch, int velocity);
    void pedal(bool down);
    void click(bool strong);
    /// Adds what comes next to `mono`, between -1 and 1.
    void render(std::span<float> mono);

private:
    static constexpr int most = 26;   // partials of a string

    struct Voice {
        int                                  pitch{};
        bool                                 held{}, damped{};
        int                                  partials{};
        std::array<std::complex<float>, most> state{}, turn{};   // one oscillator a partial; `turn` holds its decay
        float                                level{1}, fade{1};  // the damper
        float                                thump{}, thumpFade{};
        std::uint32_t                        age{};
        bool                                 sounds{};
    };
    void damp(Voice& voice) const;

    double                rate_;
    std::array<Voice, 48> voices_{};
    bool                  pedal_{};
    std::uint32_t         strikes_{};
    std::uint32_t         noise_{0x2545F491};
    float                 clickLevel_{}, clickPhase_{}, clickStep_{};
};

}   // namespace partition
