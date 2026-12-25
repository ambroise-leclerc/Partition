// partition.exercises: writes the MusicXML of the exercises.
module;

#include <algorithm>
#include <array>
#include <format>
#include <random>
#include <string>
#include <string_view>
#include <vector>

module partition.exercises;

namespace partition {
namespace {

struct Pitch {
    int degree{};   // steps above C0: 7 per octave
    int alter{};
};

struct Tone {
    Pitch pitch;
    int   finger{};
    int   length{1};   // in divisions
    bool  rest{};
};

constexpr std::string_view steps = "CDEFGAB";

std::string typeOf(int length, int divisions) {
    const int quarters = length * 4 / divisions;   // in sixteenths
    return quarters >= 16 ? "whole" : quarters >= 8 ? "half" : quarters >= 4 ? "quarter" : quarters >= 2 ? "eighth" : "16th";
}

/// A score of two staves whose bars all have the same length. `keyAlter[d]`: what the key signature does to a degree.
class Writer {
public:
    Writer(std::string_view title, int fifths, int beats, int beatType, int divisions, int tempo)
        : divisions_(divisions), barLength_(divisions * 4 * beats / beatType), group_(beatType == 8 ? barLength_ : divisions) {
        constexpr std::array sharps{3, 0, 4, 1, 5, 2, 6};   // F C G D A E B
        for (int i = 0; i < fifths; ++i) key_[static_cast<std::size_t>(sharps[static_cast<std::size_t>(i)])] = 1;
        for (int i = 0; i < -fifths; ++i) key_[static_cast<std::size_t>(sharps[static_cast<std::size_t>(6 - i)])] = -1;
        xml_ = std::format(R"(<?xml version="1.0" encoding="UTF-8"?>
<score-partwise version="4.0"><work><work-title>{}</work-title></work><part-list><score-part id="P1"><part-name></part-name></score-part></part-list><part id="P1">)", title);
        attributes_ = std::format("<attributes><divisions>{}</divisions><key><fifths>{}</fifths></key><time><beats>{}</beats><beat-type>{}</beat-type></time>"
                                  "<staves>2</staves><clef number=\"1\"><sign>G</sign><line>2</line></clef><clef number=\"2\"><sign>F</sign><line>4</line></clef>"
                                  "</attributes><sound tempo=\"{}\"/>", divisions, fifths, beats, beatType, tempo);
    }

    [[nodiscard]] int keyAlter(int degree) const { return key_[static_cast<std::size_t>(degree % 7)]; }

    std::string finish(const std::vector<Tone>& right, const std::vector<Tone>& left) {
        const auto  upper = bars(right, 1), lower = bars(left, 2);
        const auto  count = std::max(upper.size(), lower.size());
        for (std::size_t b = 0; b < count; ++b) {
            xml_ += std::format("<measure number=\"{}\">{}", b + 1, b == 0 ? attributes_ : "");
            xml_ += b < upper.size() ? upper[b] : silence(1);
            xml_ += std::format("<backup><duration>{}</duration></backup>", barLength_);
            xml_ += b < lower.size() ? lower[b] : silence(2);
            if (b + 1 == count) xml_ += R"(<barline location="right"><bar-style>light-heavy</bar-style></barline>)";
            xml_ += "</measure>";
        }
        return xml_ + "</part></score-partwise>";
    }

private:
    [[nodiscard]] std::string silence(int staff) const {
        return std::format(R"(<note><rest measure="yes"/><duration>{}</duration><voice>{}</voice><staff>{}</staff></note>)", barLength_, staff == 1 ? 1 : 5, staff);
    }

    [[nodiscard]] std::vector<std::string> bars(const std::vector<Tone>& tones, int staff) const {
        std::vector<std::string> out;
        std::array<int, 80>      shown{};
        int                      at = 0;
        for (std::size_t i = 0; i < tones.size(); ++i) {
            const auto& tone = tones[i];
            if (at % barLength_ == 0) {
                out.emplace_back();
                for (std::size_t d = 0; d < shown.size(); ++d) shown[d] = key_[d % 7];
            }
            const auto voice = staff == 1 ? 1 : 5;
            const auto type  = typeOf(tone.length, divisions_);
            if (tone.rest && tone.length == barLength_) out.back() += silence(staff);
            else if (tone.rest)
                out.back() += std::format("<note><rest/><duration>{}</duration><voice>{}</voice><type>{}</type><staff>{}</staff></note>", tone.length, voice, type, staff);
            else {
                const auto degree = static_cast<std::size_t>(tone.pitch.degree);
                auto       note   = std::format("<note><pitch><step>{}</step>{}<octave>{}</octave></pitch><duration>{}</duration><voice>{}</voice><type>{}</type>", steps[degree % 7],
                                                tone.pitch.alter ? std::format("<alter>{}</alter>", tone.pitch.alter) : "", degree / 7, tone.length, voice, type);
                if (shown[degree] != tone.pitch.alter) note += tone.pitch.alter == 0 ? "<accidental>natural</accidental>" : tone.pitch.alter > 0 ? "<accidental>sharp</accidental>" : "<accidental>flat</accidental>";
                shown[degree] = tone.pitch.alter;
                note += std::format("<staff>{}</staff>", staff);
                if (tone.length < divisions_) {   // beamed by beat, and by bar in 3/8
                    const auto beamed = [&](std::size_t j, int when) { return j < tones.size() && !tones[j].rest && tones[j].length < divisions_ && when / group_ == at / group_; };
                    const bool before = i > 0 && at % group_ != 0 && beamed(i - 1, at - tones[i - 1].length), after = beamed(i + 1, at + tone.length);
                    if (before || after)
                        for (int level = 1; level <= (tone.length * 4 <= divisions_ ? 2 : 1); ++level)
                            note += std::format("<beam number=\"{}\">{}</beam>", level, before && after ? "continue" : before ? "end" : "begin");
                }
                if (tone.finger) note += std::format(R"(<notations><technical><fingering placement="{}">{}</fingering></technical></notations>)", staff == 1 ? "above" : "below", tone.finger);
                out.back() += note + "</note>";
            }
            at += tone.length;
        }
        for (; at % barLength_ != 0; ++at)
            out.back() += std::format("<note><rest/><duration>1</duration><voice>{}</voice><type>{}</type><staff>{}</staff></note>", staff == 1 ? 1 : 5, typeOf(1, divisions_), staff);
        return out;
    }

    int                divisions_, barLength_, group_;
    std::array<int, 7> key_{};
    std::string        xml_, attributes_;
};

}   // namespace

std::string readingExercise(Reading clefs, int level, unsigned seed) {
    constexpr int bars = 8, perBar = 4;
    std::mt19937  random(seed);
    const auto    pick = [&](int low, int high) { return std::uniform_int_distribution(low, high)(random); };
    struct Range { int low, high, start; };
    // Degrees above C0: 28 is C4, middle C.
    const Range treble = level <= 1 ? Range{28, 34, 28} : level == 2 ? Range{28, 39, 32} : Range{26, 44, 34};
    const Range bass   = level <= 1 ? Range{22, 28, 28} : level == 2 ? Range{17, 28, 24} : Range{12, 30, 22};
    Writer      writer("Lecture de notes", 0, 4, 4, 1, 60);
    std::vector<Tone> right, left;
    const auto melody = [&](std::vector<Tone>& out, const Range& range, int& last) {
        for (int i = 0; i < perBar; ++i) {
            const int reach = level <= 1 ? 2 : level == 2 ? 4 : 6;
            int       next  = last;
            while (next == last) next = std::clamp(last + pick(-reach, reach), range.low, range.high);
            last           = next;
            const int step = next % 7;
            // The accidentals of Für Elise: G sharp, D sharp, B flat.
            const int alter = level >= 3 && pick(0, 3) == 0 ? (step == 4 || step == 1 ? 1 : step == 6 ? -1 : 0) : 0;
            out.push_back({.pitch = {next, alter}});
        }
    };
    const auto rest = [](std::vector<Tone>& out) { out.push_back({.length = perBar, .rest = true}); };
    int        high = treble.start, low = bass.start;
    for (int b = 0; b < bars; ++b) {
        const bool upper = clefs == Reading::treble || (clefs == Reading::both && b % 2 == 0);
        if (upper) melody(right, treble, high), rest(left);
        else melody(left, bass, low), rest(right);
    }
    return writer.finish(right, left);
}

std::string scaleExercise(char key) {
    struct Kind { char name; int tonic, fifths; bool minor; std::string_view title; };
    constexpr std::array kinds{Kind{'C', 0, 0, false, "Gamme de do majeur"}, Kind{'G', 4, 1, false, "Gamme de sol majeur"}, Kind{'D', 1, 2, false, "Gamme de ré majeur"},
                               Kind{'A', 5, 3, false, "Gamme de la majeur"}, Kind{'E', 2, 4, false, "Gamme de mi majeur"}, Kind{'a', 5, 0, true, "Gamme de la mineur harmonique"},
                               Kind{'e', 2, 1, true, "Gamme de mi mineur harmonique"}, Kind{'d', 1, -1, true, "Gamme de ré mineur harmonique"}};
    const auto found = std::ranges::find(kinds, key, &Kind::name);
    const auto kind  = found == kinds.end() ? kinds[5] : *found;
    Writer     writer(kind.title, kind.fifths, 4, 4, 2, 60);
    // Thumb under after the third finger, then after the fourth: the fingering these eight scales share.
    constexpr std::array rightHand{1, 2, 3, 1, 2, 3, 4, 1, 2, 3, 1, 2, 3, 4, 5}, leftHand{5, 4, 3, 2, 1, 3, 2, 1, 4, 3, 2, 1, 3, 2, 1};
    std::vector<Tone> right, left;
    const auto add = [&](int i, int length) {
        const auto tone = [&](int base, int finger) {
            const int degree = base + kind.tonic + i;
            return Tone{.pitch = {degree, writer.keyAlter(degree) + (kind.minor && i % 7 == 6 ? 1 : 0)}, .finger = finger, .length = length};
        };
        const int octave = kind.tonic >= 4 ? 21 : 28;   // from the tonic nearest to middle C
        right.push_back(tone(octave, rightHand[static_cast<std::size_t>(i)]));
        left.push_back(tone(octave - 7, leftHand[static_cast<std::size_t>(i)]));
    };
    for (int i = 0; i < 14; ++i) add(i, 1);
    for (int i = 14; i > 0; --i) add(i, 1);
    add(0, 4);
    return writer.finish(right, left);
}

std::string brokenChordExercise() {
    Writer            writer("Accords brisés de la Lettre à Élise", 0, 3, 8, 4, 50);
    std::vector<Tone> right, left;
    struct Chord { std::array<Pitch, 3> tones; };
    const Chord a{{{{19}, {23}, {26}}}}, e{{{{16}, {23}, {25, 1}}}}, c{{{{21}, {25}, {28}}}}, g{{{{18}, {25}, {27}}}};
    for (const auto& chord : {a, e, a, e, c, g, a, e, a, a}) {
        constexpr std::array fingers{5, 2, 1};
        for (std::size_t i = 0; i < 3; ++i) left.push_back({.pitch = chord.tones[i], .finger = fingers[i]});
        left.push_back({.length = 1, .rest = true});
        left.push_back({.length = 2, .rest = true});
        right.push_back({.length = 6, .rest = true});
    }
    return writer.finish(right, left);
}

}   // namespace partition
