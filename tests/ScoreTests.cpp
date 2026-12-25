// The score of Für Elise as it is read, the order of its bars, and the exercises.
#include "Expect.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <string>

import partition.engraving;
import partition.exercises;
import partition.score;

using namespace partition;
using namespace webfront::bdd;

namespace {

std::string slurp(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

Document elise() { return *readMusicXml(slurp(PARTITION_ASSETS "/scores/fur-elise.musicxml")); }

const Scenario reading{"Für Elise is read whole", [] {
    given("the bundled score", [] {
        const auto document = elise();
        const auto& score = document.score;
        then("it has its 905 notes, 106 printed bars and three graces", [&] {
            expect(score.notes.size() == 905, "905 notes");
            expect(score.bars.size() == 106, "106 bars");
            expect(std::ranges::count_if(score.notes, &Note::grace) == 3, "3 graces");
            expect(score.title == "Für Elise", "title");
        });
        then("the theme opens on E and D sharp, in the right hand", [&] {
            expect(score.notes[0].pitch == 76 && score.notes[1].pitch == 75, "E5 D#5");
            expect(score.notes[0].hand == Hand::right, "right hand");
            expect(score.notes[1].onset == ticksPerQuarter / 4, "a sixteenth later");
        });
        then("the tempo is the one of the source, 72 quarters a minute", [&] { expect(score.tempos.front().quartersPerMinute == 72, "72"); });
        then("the notes sound between A1 and E7", [&] {
            const auto [low, high] = std::ranges::minmax(score.notes, {}, &Note::pitch);
            expect(low.pitch == 33 && high.pitch == 100, "A1 to E7");
        });
    });
}};

const Scenario order{"The repeats are played as they are printed", [] {
    given("the bundled score", [] {
        const auto score = elise().score;
        then("with the repeats, the first endings come first and the second ones after", [&] {
            const auto played = playingOrder(score, true);
            // 0-8, then 0-7 and 8bis; 9-22, then 9-21 and 22bis; then to the end.
            expect(played.size() == 9 + 9 + 14 + 14 + 81, "127 bars played, not " + std::to_string(played.size()));
            expect(played[8] == 8 && played[9] == 0 && played[17] == 9, "back to the upbeat, then the second ending");
        });
        then("without them, only the second endings are played", [&] {
            const auto played = playingOrder(score, false);
            expect(played.size() == 104, "104 bars");
            expect(!std::ranges::contains(played, 8), "no first ending");
            expect(std::ranges::is_sorted(played), "straight on");
        });
    });
}};

const Scenario engraved{"The engraving keeps the notes findable", [] {
    given("the bundled score and Verovio", [] {
        const auto document = elise();
        Engraver   engraver(PARTITION_ENGRAVING);
        require(engraver.load(document.xml).has_value());
        const auto svg = engraver.render({.width = 1200, .zoom = 1});
        then("every note is in the drawing under its id", [&] {
            const auto missing = std::ranges::count_if(document.score.notes, [&](const Note& n) { return !svg.contains("id=\"" + n.id + "\""); });
            expect(missing == 0, std::to_string(missing) + " notes missing");
        });
        then("another width gives another drawing, still whole", [&] {
            const auto narrow = engraver.render({.width = 700, .zoom = 1});
            expect(narrow != svg && narrow.contains("id=\"n905\""), "redrawn");
        });
        then("the endless line is one system", [&] {
            const auto line = engraver.render({.width = 1200, .zoom = 1, .continuous = true});
            std::size_t systems = 0;
            for (std::size_t at = 0; (at = line.find("class=\"system\"", at)) != std::string::npos; ++at) ++systems;
            expect(systems == 1, std::to_string(systems) + " systems");
        });
    });
}};

const Scenario exercises{"The exercises are scores like the others", [] {
    given("every exercise", [] {
        then("a reading of each level and clef can be read and stays in its hand", [] {
            for (int clefs = 0; clefs < 3; ++clefs)
                for (int level = 1; level <= 3; ++level) {
                    const auto read = readMusicXml(readingExercise(static_cast<Reading>(clefs), level, 42));
                    require(read.has_value());
                    expect(read->score.notes.size() == 32, "32 notes");
                    expect(read->score.bars.size() == 8, "8 bars");
                    if (clefs != 2) expect(std::ranges::all_of(read->score.notes, [&](const Note& n) { return (n.hand == Hand::left) == (clefs == 1); }), "one hand");
                }
        });
        then("the harmonic A minor scale has its G sharp and its fingering", [] {
            const auto read = readMusicXml(scaleExercise('a'));
            require(read.has_value());
            const auto& notes = read->score.notes;
            expect(notes.size() == 58, "29 notes a hand");
            expect(std::ranges::none_of(notes, [](const Note& n) { return n.pitch % 12 == 7; }), "no G natural");
            expect(std::ranges::any_of(notes, [](const Note& n) { return n.pitch % 12 == 8; }), "a G sharp");
            expect(std::ranges::all_of(notes, [](const Note& n) { return n.finger >= 1 && n.finger <= 5; }), "a finger on each note");
        });
        then("the E major scale follows its key signature", [] {
            const auto read = readMusicXml(scaleExercise('E'));
            require(read.has_value());
            const int  major[] = {4, 6, 8, 9, 11, 1, 3};
            expect(std::ranges::all_of(read->score.notes, [&](const Note& n) { return std::ranges::contains(major, n.pitch % 12); }), "only its seven notes");
        });
        then("the broken chords are those of the left hand", [] {
            const auto read = readMusicXml(brokenChordExercise());
            require(read.has_value());
            expect(read->score.notes[0].pitch == 45 && read->score.notes[1].pitch == 52 && read->score.notes[2].pitch == 57, "A2 E3 A3");
            expect(read->score.notes[3].pitch == 40 && read->score.notes[5].pitch == 56, "E2 .. G#3");
        });
    });
}};

const Scenario refused{"A file that is not a score is refused with a reason", [] {
    given("something else", [] {
        then("the reader says why", [] {
            expect(!readMusicXml("hello").has_value(), "text");
            expect(!readMusicXml("<html></html>").has_value(), "another XML");
            expect(readMusicXml("<score-timewise/>").error().contains("score-partwise"), "the other MusicXML");
        });
    });
}};

const Scenario ties{"Tied notes are played once, for their whole length", [] {
    given("a quarter tied to a half over a bar line", [] {
        const auto read = readMusicXml(R"(<score-partwise><part-list/><part id="P1">
            <measure number="1"><attributes><divisions>1</divisions><time><beats>1</beats><beat-type>4</beat-type></time></attributes>
              <note><pitch><step>C</step><octave>4</octave></pitch><duration>1</duration><tie type="start"/></note></measure>
            <measure number="2"><note><pitch><step>C</step><octave>4</octave></pitch><duration>2</duration><tie type="stop"/></note></measure></part></score-partwise>)");
        require(read.has_value());
        then("there is one note of three quarters", [&] {
            expect(read->score.notes.size() == 1, "one note");
            expect(read->score.notes[0].duration == 3 * ticksPerQuarter, "three quarters");
        });
    });
}};

}   // namespace
