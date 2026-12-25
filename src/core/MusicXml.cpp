// partition.score: the MusicXML reader (pugixml, which comes with Verovio).
module;

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <expected>
#include <map>
#include <pugixml.hpp>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

module partition.score;

namespace partition {
namespace {

constexpr Tick   graceLength   = ticksPerQuarter / 8;
constexpr double defaultTempo  = 90;
constexpr int    semitones[]   = {9, 11, 0, 2, 4, 5, 7};   // A to G

struct Reader {
    Document         document;
    Score&           score = document.score;
    std::set<std::string> ids;
    int              nextId{1};
    // The notes waiting for the end of their tie: (staff, pitch) -> index in score.notes.
    std::map<std::pair<int, int>, std::size_t> tied;

    std::string idOf(pugi::xml_node note) {
        std::string id = note.attribute("id").as_string();
        while (id.empty() || !ids.insert(id).second) id = "pn" + std::to_string(nextId++);
        if (!note.attribute("id")) note.prepend_attribute("id");
        note.attribute("id").set_value(id.c_str());
        return id;
    }

    void readDirection(pugi::xml_node direction, Tick at, int bar) {
        for (auto type : direction.children("direction-type")) {
            if (auto mark = type.child("rehearsal")) score.bars[static_cast<std::size_t>(bar)].mark = mark.text().as_string();
            if (auto pedal = type.child("pedal")) {
                const std::string_view kind = pedal.attribute("type").as_string();
                if (kind == "start" || kind == "stop") score.pedals.push_back({at, kind == "start"});
                if (kind == "change") score.pedals.insert(score.pedals.end(), {{at, false}, {at, true}});
            }
        }
        readSound(direction.child("sound"), at);
        const auto metronome = direction.child("direction-type").child("metronome");
        if (metronome && !direction.child("sound").attribute("tempo")) {
            const std::map<std::string, double> quarters{{"whole", 4}, {"half", 2}, {"quarter", 1}, {"eighth", .5}, {"16th", .25}};
            const auto unit = quarters.find(metronome.child("beat-unit").text().as_string());
            const auto rate = metronome.child("per-minute").text().as_double();
            if (unit != quarters.end() && rate > 0) setTempo(at, rate * unit->second * (metronome.child("beat-unit-dot") ? 1.5 : 1));
        }
    }

    void readSound(pugi::xml_node sound, Tick at) {
        if (const double tempo = sound.attribute("tempo").as_double(); tempo > 0) setTempo(at, tempo);
    }

    void setTempo(Tick at, double tempo) {
        std::erase_if(score.tempos, [at](const TempoMark& mark) { return mark.at == at; });
        score.tempos.push_back({at, tempo});
    }

    /// Reads a part whose first staff is `staffBase`. The first part creates the bars, the second one joins them.
    void readPart(pugi::xml_node part, int staffBase, bool first) {
        double divisions = 1;
        int    beats = 4, beatType = 4, index = 0;
        Tick   start = 0;
        const auto ticks = [&](pugi::xml_node node) {
            return static_cast<Tick>(std::llround(node.child("duration").text().as_double() * ticksPerQuarter / divisions));
        };
        for (auto measure : part.children("measure")) {
            if (first) score.bars.push_back({.number = measure.attribute("number").as_string(), .start = start});
            else if (index >= static_cast<int>(score.bars.size())) break;
            else start = score.bars[static_cast<std::size_t>(index)].start;
            Tick                     at = start, previous = start, end = start;
            std::vector<std::size_t> graces;
            for (auto node : measure.children()) {
                const std::string_view name = node.name();
                if (name == "attributes") {
                    divisions = std::max(1., node.child("divisions").text().as_double(divisions));
                    if (first && index == 0) score.fifths = node.child("key").child("fifths").text().as_int();
                    if (auto time = node.child("time"); time.child("beats")) {
                        beats    = std::max(1, time.child("beats").text().as_int(4));
                        beatType = std::max(1, time.child("beat-type").text().as_int(4));
                    }
                    for (auto clef : node.children("clef"))
                        score.clefs.push_back({.staff  = std::min(1, staffBase + clef.attribute("number").as_int(1) - 1),
                                               .at     = at,
                                               .sign   = *clef.child("sign").text().as_string("G"),
                                               .line   = clef.child("line").text().as_int(2),
                                               .octave = clef.child("clef-octave-change").text().as_int()});
                }
                else if (name == "backup") at -= ticks(node);
                else if (name == "forward") at += ticks(node);
                else if (name == "direction" && first) readDirection(node, at, index);
                else if (name == "sound" && first) readSound(node, at);
                else if (name == "barline" && first) {
                    auto& bar = score.bars.back();
                    if (auto repeat = node.child("repeat"))
                        (std::string_view(repeat.attribute("direction").as_string()) == "forward" ? bar.repeatStart : bar.repeatEnd) = true;
                    readEnding(node.child("ending"));
                }
                else if (name == "note") {
                    const bool chord = node.child("chord"), grace = node.child("grace");
                    const Tick onset = chord ? previous : at, length = grace ? graceLength : ticks(node);
                    readNote(node, staffBase, index, onset, length, grace, graces);
                    if (!chord) {
                        previous = at;
                        if (!grace) at += length;
                    }
                }
                at  = std::max(at, start);
                end = std::max(end, at);
            }
            if (first) {
                auto& bar    = score.bars.back();
                bar.length   = end - start;
                bar.beats    = beats;
                bar.beatType = beatType;
                bar.endings  = openEnding;
                if (endingCloses) openEnding.clear();
                endingCloses = false;
                start        = end;
            }
            ++index;
        }
    }

    std::vector<int> openEnding;
    bool             endingCloses{};

    void readEnding(pugi::xml_node ending) {
        if (!ending) return;
        if (std::string_view(ending.attribute("type").as_string()) == "start") {
            openEnding.clear();
            std::string text = ending.attribute("number").as_string();
            std::ranges::replace(text, ',', ' ');
            std::istringstream numbers(text);
            for (int n; numbers >> n;) openEnding.push_back(n);
        }
        else endingCloses = true;
    }

    void readNote(pugi::xml_node node, int staffBase, int bar, Tick onset, Tick length, bool grace, std::vector<std::size_t>& graces) {
        const auto pitch = node.child("pitch");
        if (!pitch || node.child("cue")) return;
        const char step = *pitch.child("step").text().as_string("C");
        if (step < 'A' || step > 'G') return;
        const int staff  = std::min(1, staffBase + node.child("staff").text().as_int(1) - 1);
        const int alter  = static_cast<int>(std::lround(pitch.child("alter").text().as_double()));
        const int octave = pitch.child("octave").text().as_int(4);
        const int midi   = 12 * (octave + 1) + semitones[step - 'A'] + alter;
        const auto id    = idOf(node);
        bool starts = false, stops = false;
        for (auto tie : node.children("tie")) (std::string_view(tie.attribute("type").as_string()) == "start" ? starts : stops) = true;
        const auto key = std::pair{staff, midi};
        if (const auto held = tied.find(key); stops && held != tied.end()) {
            auto& origin    = score.notes[held->second];
            origin.duration = std::max(origin.duration, onset + length - origin.onset);
            if (!starts) tied.erase(held);
            return;
        }
        int finger = 0;
        for (auto notations : node.children("notations"))
            if (auto f = notations.child("technical").child("fingering"); f && finger == 0) finger = f.text().as_int();
        score.notes.push_back({.id = id, .pitch = midi, .step = step, .alter = alter, .octave = octave, .hand = staff == 0 ? Hand::right : Hand::left,
                               .onset = onset, .duration = length, .bar = bar, .finger = finger, .grace = grace});
        if (starts) tied[key] = score.notes.size() - 1;
        if (grace) {
            // The graces lead to the note that follows them: each new one pushes the others back. A chord of graces moves together.
            if (!node.child("chord"))
                for (const auto g : graces) score.notes[g].onset = std::max<Tick>(0, score.notes[g].onset - graceLength);
            graces.push_back(score.notes.size() - 1);
            score.notes.back().onset = std::max<Tick>(0, onset - graceLength);
        }
        else graces.clear();
    }
};

}   // namespace

std::expected<Document, std::string> readMusicXml(std::string_view xml) {
    pugi::xml_document source;
    const auto         parsed = source.load_buffer(xml.data(), xml.size(), pugi::parse_default | pugi::parse_doctype | pugi::parse_declaration);
    if (!parsed) return std::unexpected("Ce fichier n'est pas un XML lisible (" + std::string(parsed.description()) + ").");
    auto root = source.child("score-partwise");
    if (!root)
        return std::unexpected(source.child("score-timewise") ? "Les partitions « score-timewise » ne sont pas prises en charge : exportez en « score-partwise »."
                                                              : "Ce fichier XML n'est pas une partition MusicXML.");

    Reader reader;
    auto&  score    = reader.score;
    score.title     = root.child("work").child("work-title").text().as_string(root.child("movement-title").text().as_string("Sans titre"));
    const auto who  = root.child("identification");
    score.composer  = who.child("creator").text().as_string();
    score.rights    = who.child("rights").text().as_string();
    score.source    = who.child("source").text().as_string();

    // A piano score is one part of two staves, or two parts of one staff. The other parts are not for these hands.
    const auto part   = root.child("part");
    const int  staves = part.child("measure").child("attributes").child("staves").text().as_int(1);
    reader.readPart(part, 0, true);
    score.staves = staves;
    if (const auto second = part.next_sibling("part"); staves == 1 && second) {
        reader.tied.clear();
        reader.readPart(second, 1, false);
        score.staves = 2;
    }
    for (auto other = part.next_sibling("part"); other; other = other.next_sibling("part"))   // ids for the engraving's sake
        for (auto measure : other.children("measure"))
            for (auto note : measure.children("note"))
                if (!note.attribute("id")) reader.idOf(note);
    if (score.notes.empty()) return std::unexpected("Cette partition ne contient aucune note.");

    std::ranges::stable_sort(score.notes, {}, [](const Note& n) { return std::tuple{n.onset, n.hand, n.pitch}; });
    std::ranges::stable_sort(score.clefs, {}, &Clef::at);
    std::ranges::stable_sort(score.pedals, {}, &PedalMark::at);
    std::ranges::stable_sort(score.tempos, {}, &TempoMark::at);
    if (score.tempos.empty()) score.tempos.push_back({0, defaultTempo});
    score.tempos.front().at = 0;

    std::ostringstream text;
    source.save(text, "", pugi::format_raw);
    reader.document.xml = std::move(text).str();
    return std::move(reader.document);
}

std::vector<int> playingOrder(const Score& score, bool withRepeats) {
    const int        count = static_cast<int>(score.bars.size());
    std::vector<int> order;
    const auto       bar = [&](int i) -> const Bar& { return score.bars[static_cast<std::size_t>(i)]; };
    int              from = 0;
    while (from < count) {
        // A repeated section: up to its last ending. `passes` is how many times it is played.
        int  end    = from, passes = 1;
        bool closed = false;
        for (; end < count; ++end) {
            if (end > from && bar(end).repeatStart) break;
            if (closed && bar(end).endings.empty()) break;
            for (const int e : bar(end).endings) passes = std::max(passes, e);
            if (bar(end).repeatEnd) {
                closed = true;
                passes = std::max(passes, 2);
                if (bar(end).endings.empty()) {   // no endings: the section stops at the sign
                    ++end;
                    break;
                }
            }
        }
        if (!closed) passes = 1;
        for (int pass = withRepeats ? 1 : passes; pass <= passes; ++pass)
            for (int i = from; i < end; ++i)
                if (!closed || bar(i).endings.empty() || std::ranges::contains(bar(i).endings, pass)) order.push_back(i);
        from = end;
    }
    return order;
}

}   // namespace partition
