// partition.engraving: the score drawn as SVG by Verovio. The notes keep their MusicXML id, which is how the page finds them.
module;

#include <expected>
#include <memory>
#include <string>
#include <string_view>

export module partition.engraving;

export namespace partition {

struct Layout {
    double width{1200};       // CSS pixels available
    double zoom{1};           // 1: a staff of about 34 pixels
    bool   continuous{};      // one endless line instead of systems
};

class Engraver {
public:
    /// `resources` is Verovio's data directory (the music fonts).
    explicit Engraver(const std::string& resources);
    ~Engraver();
    Engraver(const Engraver&)            = delete;
    Engraver& operator=(const Engraver&) = delete;

    [[nodiscard]] std::expected<void, std::string> load(std::string_view musicXml);
    /// The whole score as one SVG image.
    [[nodiscard]] std::string render(const Layout& layout);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}   // namespace partition
