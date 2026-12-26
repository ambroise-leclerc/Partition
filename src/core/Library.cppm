// partition.library: the scores and the journal on disk.
module;

#include <expected>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

export module partition.library;

export namespace partition {

struct Piece {
    std::string id;   // the name of its file, without extension
    std::string title;
    std::string composer;
    bool        imported{};
};

/// The MusicXML of a file, plain (.musicxml, .xml) or compressed (.mxl).
[[nodiscard]] std::expected<std::string, std::string> musicXmlOf(std::span<const unsigned char> bytes);

/// A score of the catalogue: its file rarely names itself as well as the catalogue does.
struct CatalogueEntry {
    std::string id;
    std::string title;
    std::string composer;
};

class Library {
public:
    /// `bundled`: the scores that come with the application. `data`: the user's folder, created when it is missing.
    Library(std::filesystem::path bundled, std::filesystem::path data);

    [[nodiscard]] std::vector<Piece>                      pieces() const;
    [[nodiscard]] std::expected<std::string, std::string> read(std::string_view id) const;   // its MusicXML
    /// Adds a MusicXML file, plain (.musicxml, .xml) or compressed (.mxl). Gives its id.
    [[nodiscard]] std::expected<std::string, std::string> import(std::string_view fileName, std::span<const unsigned char> bytes) const;

    /// Adds a score of the catalogue under its own id, in place of an earlier copy.
    [[nodiscard]] std::expected<std::string, std::string> add(const CatalogueEntry& entry, std::span<const unsigned char> bytes) const;
    /// Takes an imported score out of the library. The journal keeps what was practised.
    [[nodiscard]] std::expected<void, std::string> remove(std::string_view id) const;

    /// How the last score was opened, empty at first (see Studio::openLast).
    [[nodiscard]] std::string last() const;
    void                      rememberLast(std::string_view opening) const;

    [[nodiscard]] std::vector<std::string> journal() const;
    void                                   appendToJournal(std::string_view line) const;

private:
    [[nodiscard]] std::filesystem::path journalFile() const { return data_ / "journal.tsv"; }

    std::filesystem::path bundled_;
    std::filesystem::path data_;
};

}   // namespace partition
