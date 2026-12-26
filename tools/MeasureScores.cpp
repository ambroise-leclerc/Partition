// Reads the scores that the catalogue may offer, as the application does, and prints what tools/catalogue.py needs to sort
// them: one line of JSON per file. A file that the application cannot read or draw is printed with its error and left out.
#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

import partition.engraving;
import partition.library;
import partition.practice;
import partition.score;

namespace {
using namespace partition;

double quantile(std::vector<double> values, double q) {
    if (values.empty()) return 0;
    std::ranges::sort(values);
    return values[static_cast<std::size_t>(q * static_cast<double>(values.size() - 1))];
}

/// The time of a tick, in seconds, from the tempo marks.
double seconds(const Score& score, Tick at) {
    double time = 0;
    for (std::size_t i = 0; i < score.tempos.size() && score.tempos[i].at < at; ++i) {
        const auto end = i + 1 < score.tempos.size() ? std::min(at, score.tempos[i + 1].at) : at;
        time += static_cast<double>(end - score.tempos[i].at) / static_cast<double>(ticksPerQuarter) * 60 / score.tempos[i].quartersPerMinute;
    }
    return time;
}

std::string measure(const std::filesystem::path& path, Engraver& engraver) {
    std::ifstream                    file(path, std::ios::binary);
    const std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(file), {}};
    const auto                       xml = musicXmlOf(bytes);
    if (!xml) return std::format(R"("error":"{}")", xml.error());
    const auto  document = readMusicXml(*xml);
    const auto& score    = document->score;

    // What each hand does: how fast, how wide, how far it jumps.
    std::array<std::map<Tick, std::vector<int>>, 2> chords;
    int black = 0, fingered = 0, altered = 0;
    for (const auto& note : score.notes) {
        fingered += note.finger > 0;
        black += std::set{1, 3, 6, 8, 10}.contains(note.pitch % 12);
        altered += note.alter != 0;
        if (!note.grace) chords[note.hand == Hand::left].try_emplace(note.onset).first->second.push_back(note.pitch);
    }
    std::vector<double> rates, spans, jumps, sizes;
    std::size_t         together = 0, moments = 0;
    for (const auto& hand : chords) {
        double before = -1, middle = 0;
        for (const auto& [at, pitches] : hand) {
            const auto [low, high] = std::ranges::minmax(pitches);
            const double time = seconds(score, at), centre = (low + high) / 2.0;
            spans.push_back(high - low);
            sizes.push_back(static_cast<double>(pitches.size()));
            if (before >= 0 && time > before) {
                rates.push_back(std::min(1 / (time - before), 30.0));
                jumps.push_back(std::abs(centre - middle) / std::max(time - before, .05));   // semitones a second
            }
            before = time;
            middle = centre;
        }
    }
    for (const auto& [at, pitches] : chords[0]) { ++moments; together += chords[1].contains(at); }

    engraver.load(document->xml).value();
    const auto  svg   = engraver.render({.width = 1000, .zoom = 1, .continuous = false});
    std::size_t drawn = 0;
    std::set<std::string_view> ids;
    for (auto at = svg.find("id=\""); at != std::string::npos; at = svg.find("id=\"", at + 4)) ids.insert(std::string_view(svg).substr(at + 4, svg.find('"', at + 4) - at - 4));
    for (const auto& note : score.notes) drawn += ids.contains(note.id);

    const auto n = static_cast<double>(score.notes.size());
    double     length = 0;
    for (const int bar : playingOrder(score, false)) {
        const auto& b = score.bars[static_cast<std::size_t>(bar)];
        length += seconds(score, b.start + b.length) - seconds(score, b.start);
    }
    std::string text;
    for (const char c : score.title + " / " + score.composer) text += c == '"' || c == '\\' || static_cast<unsigned char>(c) < 32 ? ' ' : c;
    return std::format(R"("named":"{}","bars":{},"notes":{},"staves":{},"fifths":{},"tempo":{:.0f},"tempos":{},"seconds":{:.0f},"left":{},"black":{:.3f},"altered":{:.3f},"fingered":{:.3f},)"
                       R"("rate":{:.2f},"rate50":{:.2f},"span":{:.0f},"span50":{:.0f},"jump":{:.1f},"size":{:.0f},"together":{:.2f},"drawn":{:.3f})",
                       text, score.bars.size(), score.notes.size(), score.staves, score.fifths, score.tempos.front().quartersPerMinute, score.tempos.size(), length, chords[1].size(), black / n, altered / n,
                       fingered / n, quantile(rates, .9), quantile(rates, .5), quantile(spans, .95), quantile(spans, .5), quantile(jumps, .9), quantile(sizes, .95),
                       moments > 0 ? static_cast<double>(together) / static_cast<double>(moments) : 0, static_cast<double>(drawn) / n);
}
}   // namespace

int main() {
    std::ios::sync_with_stdio(false);
    Engraver engraver(PARTITION_ENGRAVING);
    for (std::string path; std::getline(std::cin, path);) {
        std::string line;
        try { line = measure(path, engraver); }
        catch (const std::exception& error) { line = std::format(R"("error":"exception"  )"); std::cerr << path << ": " << error.what() << '\n'; }
        std::cout << "{\"file\":\"" << path << "\"," << line << "}\n" << std::flush;
    }
}
