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

class Library {
public:
    /// `bundled`: the scores that come with the application. `data`: the user's folder, created when it is missing.
    Library(std::filesystem::path bundled, std::filesystem::path data);

    [[nodiscard]] std::vector<Piece>                      pieces() const;
    [[nodiscard]] std::expected<std::string, std::string> read(std::string_view id) const;   // its MusicXML
    /// Adds a MusicXML file, plain (.musicxml, .xml) or compressed (.mxl). Gives its id.
    [[nodiscard]] std::expected<std::string, std::string> import(std::string_view fileName, std::span<const unsigned char> bytes) const;

    [[nodiscard]] std::vector<std::string> journal() const;
    void                                   appendToJournal(std::string_view line) const;

private:
    [[nodiscard]] std::filesystem::path journalFile() const { return data_ / "journal.tsv"; }

    std::filesystem::path bundled_;
    std::filesystem::path data_;
};

/// The folder where the application keeps the user's data.
[[nodiscard]] std::filesystem::path userDataDirectory();

}   // namespace partition
