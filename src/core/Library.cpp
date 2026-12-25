// partition.library: files (see Library.cppm). The archives are read by Verovio's zip reader.
module;

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <expected>
#include <filereader.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <pugixml.hpp>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

module partition.library;

import partition.score;

namespace partition {
namespace fs = std::filesystem;
namespace {

std::string slurp(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

/// The score inside a compressed MusicXML: its container names it.
std::string unzip(std::span<const unsigned char> bytes) {
    vrv::ZipFileReader archive;
    if (!archive.LoadBytes({bytes.begin(), bytes.end()})) return {};
    std::string        name;
    pugi::xml_document container;
    if (container.load_string(archive.ReadTextFile("META-INF/container.xml").c_str()))
        name = container.child("container").child("rootfiles").child("rootfile").attribute("full-path").as_string();
    if (name.empty())
        for (const auto& file : archive.GetFileList())
            if (!file.starts_with("META-INF") && (file.ends_with(".xml") || file.ends_with(".musicxml"))) name = file;
    return name.empty() ? std::string{} : archive.ReadTextFile(name);
}

/// A file name of letters, digits and dashes, whatever the user's file is called.
std::string slug(std::string_view name) {
    std::string out;
    for (const unsigned char c : name)
        if (std::isalnum(c) != 0 && c < 128) out += static_cast<char>(std::tolower(c));
        else if (!out.empty() && out.back() != '-') out += '-';
    while (out.ends_with('-')) out.pop_back();
    return out.empty() ? "partition" : out;
}

}   // namespace

Library::Library(fs::path bundled, fs::path data) : bundled_(std::move(bundled)), data_(std::move(data)) { fs::create_directories(data_ / "scores"); }

std::vector<Piece> Library::pieces() const {
    std::vector<Piece> pieces;
    const auto         add = [&](const fs::path& directory, bool imported) {
        std::error_code ignored;
        for (const auto& entry : fs::directory_iterator(directory, ignored)) {
            if (entry.path().extension() != ".musicxml") continue;
            pugi::xml_document xml;
            if (!xml.load_file(entry.path().c_str())) continue;
            const auto root = xml.child("score-partwise");
            pieces.push_back({entry.path().stem().string(), root.child("work").child("work-title").text().as_string(root.child("movement-title").text().as_string("Sans titre")),
                              root.child("identification").child("creator").text().as_string(), imported});
        }
    };
    add(bundled_, false);
    add(data_ / "scores", true);
    std::ranges::stable_sort(pieces, {}, [](const Piece& p) { return std::pair{p.imported, p.title}; });
    return pieces;
}

std::expected<std::string, std::string> Library::read(std::string_view id) const {
    if (slug(id) != id) return std::unexpected("Nom de partition invalide.");   // never a path
    for (const auto& directory : {bundled_, data_ / "scores"})
        if (const auto file = directory / (std::string(id) + ".musicxml"); fs::exists(file)) return slurp(file);
    return std::unexpected("Cette partition n'est plus dans la bibliothèque.");
}

std::expected<std::string, std::string> Library::import(std::string_view fileName, std::span<const unsigned char> bytes) const {
    const bool zipped = bytes.size() > 2 && bytes[0] == 'P' && bytes[1] == 'K';
    const auto xml    = zipped ? unzip(bytes) : std::string(bytes.begin(), bytes.end());
    if (xml.empty()) return std::unexpected("Cette archive ne contient pas de partition MusicXML.");
    if (const auto document = readMusicXml(xml); !document) return std::unexpected(document.error());
    const auto  base = slug(fs::path(fileName).stem().string());
    std::string id   = base;
    for (int n = 2; fs::exists(bundled_ / (id + ".musicxml")) || fs::exists(data_ / "scores" / (id + ".musicxml")); ++n) id = base + "-" + std::to_string(n);
    std::ofstream file(data_ / "scores" / (id + ".musicxml"), std::ios::binary);
    if (!(file << xml)) return std::unexpected("La partition n'a pas pu être enregistrée.");
    return id;
}

std::vector<std::string> Library::journal() const {
    std::vector<std::string> lines;
    std::ifstream            file(journalFile());
    for (std::string line; std::getline(file, line);) lines.push_back(line);
    return lines;
}

void Library::appendToJournal(std::string_view line) const {
    std::ofstream(journalFile(), std::ios::app) << line << '\n';
}

fs::path userDataDirectory() {
    const char* home = std::getenv("HOME");
    return fs::path(home != nullptr ? home : ".") / "Library" / "Application Support" / "Partition";
}

}   // namespace partition
