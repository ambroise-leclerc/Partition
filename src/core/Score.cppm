// partition.score: the score as the application works with it (notes, bars, clefs, tempo) and its MusicXML reader.
// Times are ticks of the printed order: a repeated bar is there once. partition.practice unrolls the repeats.
module;

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

export module partition.score;

export namespace partition {

using Tick = std::int64_t;
inline constexpr Tick ticksPerQuarter = 480;

enum class Hand : std::uint8_t { right, left };

struct Note {
    std::string id;           // the id of the note in the MusicXML, which the engraving keeps
    int         pitch{};      // MIDI number, 60 is middle C
    char        step{'C'};
    int         alter{};      // -1 flat, 1 sharp
    int         octave{};
    Hand        hand{};
    Tick        onset{};
    Tick        duration{};   // the tied notes that follow are included
    int         bar{};        // index in Score::bars
    int         finger{};     // 0: none printed
    bool        grace{};      // its onset is a little before the note it leads to
};

struct Bar {
    std::string      number;   // as printed
    Tick             start{};
    Tick             length{};
    int              beats{4};
    int              beatType{4};
    bool             repeatStart{};
    bool             repeatEnd{};
    std::vector<int> endings;   // the passes that play this bar, empty: all
    std::string      mark;      // rehearsal mark: a part of the piece starts here
};

struct Clef {
    int  staff{};   // 0: upper, 1: lower
    Tick at{};
    char sign{'G'};
    int  line{2};
    int  octave{};   // octaves above the usual one
};

struct TempoMark {
    Tick   at{};
    double quartersPerMinute{};
};

struct PedalMark {
    Tick at{};
    bool down{};
};

struct Score {
    std::string            title;
    std::string            composer;
    std::string            source;
    std::string            rights;
    int                    fifths{};   // key signature at the start: sharps, or flats when negative
    int                    staves{2};
    std::vector<Note>      notes;      // by onset, then pitch
    std::vector<Bar>       bars;
    std::vector<Clef>      clefs;
    std::vector<TempoMark> tempos;     // never empty, the first one at 0
    std::vector<PedalMark> pedals;

    [[nodiscard]] Tick length() const { return bars.empty() ? 0 : bars.back().start + bars.back().length; }
};

struct Document {
    Score       score;
    std::string xml;   // the MusicXML with an id on every note: what the engraving reads
};

/// Reads a score-partwise MusicXML. The error is a sentence for the user.
[[nodiscard]] std::expected<Document, std::string> readMusicXml(std::string_view xml);

/// The bars in the order they are played: the repeats and their endings, or the last pass only.
[[nodiscard]] std::vector<int> playingOrder(const Score& score, bool withRepeats);

}   // namespace partition
