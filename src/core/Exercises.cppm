// partition.exercises: small scores written on demand, which go through the same engine as the pieces.
module;

#include <cstdint>
#include <string>

export module partition.exercises;

export namespace partition {

enum class Reading : std::uint8_t { treble, bass, both };

/// Notes to read, drawn at random. `level` 1: around middle C and in steps, 2: the whole staff, 3: ledger lines and accidentals.
[[nodiscard]] std::string readingExercise(Reading clefs, int level, unsigned seed);

/// A scale up and down over two octaves, hands together, with its usual fingering.
/// `key`: C, G, D, A, E for the major scales, a, e, d for the harmonic minor ones.
[[nodiscard]] std::string scaleExercise(char key);

/// The broken chords of the left hand of Für Elise, one a bar: A minor, E major, C major, G major.
[[nodiscard]] std::string brokenChordExercise();

}   // namespace partition
