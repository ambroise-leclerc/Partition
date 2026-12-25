// Where the application finds its files.
#include <mach-o/dyld.h>

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>

import partition.library;
import partition.studio;

namespace partition::app {

Paths paths() {
    namespace fs = std::filesystem;
    std::uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::string executable(size, '\0');
    _NSGetExecutablePath(executable.data(), &size);
    const auto  resources = fs::weakly_canonical(fs::path(executable.c_str())).parent_path().parent_path() / "Resources";
    const bool  bundled   = fs::exists(resources / "scores");
    const char* data      = std::getenv("PARTITION_DATA");
    const char* only      = std::getenv("PARTITION_INSTRUMENT");
    return {.scores    = bundled ? resources / "scores" : fs::path(PARTITION_SCORES),
            .engraving = bundled ? resources / "engraving" : fs::path(PARTITION_ENGRAVING),
            .data      = data != nullptr && *data != '\0' ? fs::path(data) : userDataDirectory(),
            .silent    = std::getenv("PARTITION_SILENT") != nullptr,
            .instrument = only != nullptr ? only : ""};
}

}   // namespace partition::app
