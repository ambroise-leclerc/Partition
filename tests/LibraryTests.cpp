// The scores on the disk: those of the catalogue, and the one to open again.
#include "Expect.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

import partition.library;
import partition.score;

using namespace partition;
using namespace webfront::bdd;

namespace {
std::vector<unsigned char> bytesOf(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), {}};
}

const Scenario catalogue{"A score of the catalogue joins the library", [] {
    given("a file whose own title says little", [] {
        const auto    data = freshFolder("partition-library");
        const Library library(PARTITION_ASSETS "/scores", data);
        const auto    file = bytesOf(PARTITION_ASSETS "/scores/fur-elise.musicxml");
        const CatalogueEntry entry{"c-essai", "Bagatelle & « suite » n° 25", "Ludwig van Beethoven"};
        const auto    imported = [&] {
            auto pieces = library.pieces();
            std::erase_if(pieces, [](const Piece& p) { return !p.imported; });
            return pieces;
        };
        then("step by step", [&] {
            step("it takes the title and the composer of the catalogue, and keeps its notes", [&] {
            expect(library.add(entry, file) == "c-essai", "its own id");
            const auto pieces = imported();
            expect(pieces.size() == 1 && pieces[0].title == entry.title && pieces[0].composer == entry.composer, "listed");
            const auto before = readMusicXml(*library.read("fur-elise")), after = readMusicXml(*library.read("c-essai"));
            expect(after.has_value() && after->score.title == entry.title && after->score.composer == entry.composer, "named");
            expect(after->score.notes.size() == before->score.notes.size() && after->score.bars.size() == before->score.bars.size(), "the same music");
        });
            step("downloading it again replaces it", [&] {
            expect(library.add(entry, file).has_value() && imported().size() == 1, "one copy");
        });
            step("a file that is cut short or a name that leaves the folder is refused, and leaves nothing", [&] {
            auto half = file;
            half.resize(half.size() / 2);
            expect(!library.add({"c-moitie", "x", "y"}, half).has_value(), "half a file");
            for (const char* id : {"../dehors", "a/b", "", "fur-elise"}) expect(!library.add({id, "x", "y"}, file).has_value(), id);
            expect(imported().size() == 1, "nothing more");
            expect(std::ranges::none_of(std::filesystem::directory_iterator(data / "scores"), [](const auto& f) { return f.path().extension() == ".tmp"; }), "no scrap");
        });
            step("it can be taken out, and the scores of the application cannot", [&] {
            expect(library.remove("c-essai").has_value() && imported().empty(), "gone");
            expect(!library.remove("fur-elise").has_value() && library.read("fur-elise").has_value(), "still there");
            expect(!library.remove("../journal").has_value(), "never another file");
        });
            step("the last score is remembered", [&] {
            expect(library.last().empty(), "nothing at first");
            library.rememberLast("open fur-elise");
            expect(Library(PARTITION_ASSETS "/scores", data).last() == "open fur-elise", "after a restart");
        });
        });
        std::filesystem::remove_all(data);
    });
}};
}   // namespace
