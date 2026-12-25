// Where the application finds its files, on each desktop system. Android gives its own (MainAndroid.cpp).
#include "Host.hpp"

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#elif defined(_WIN32)
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

namespace partition::app {
namespace {
namespace fs = std::filesystem;

fs::path executable() {
#if defined(__APPLE__)
    std::uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::string path(size, '\0');
    _NSGetExecutablePath(path.data(), &size);
    return fs::weakly_canonical(path.c_str());
#elif defined(_WIN32)
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    return path;
#else
    std::error_code ignored;
    return fs::read_symlink("/proc/self/exe", ignored);
#endif
}

fs::path folderOf(const char* variable) {
    const char* value = std::getenv(variable);
    return value != nullptr && *value != '\0' ? fs::path(value) : fs::path{};
}

/// The folder of the user's scores and progress, where the system wants it.
fs::path userData() {
#if defined(_WIN32)
    const wchar_t* roaming = _wgetenv(L"APPDATA");
    return fs::path(roaming != nullptr ? roaming : L".") / "Partition";
#elif defined(__APPLE__)
    return folderOf("HOME") / "Library" / "Application Support" / "Partition";
#else
    const auto data = folderOf("XDG_DATA_HOME");
    return (data.is_absolute() ? data : folderOf("HOME") / ".local" / "share") / "partition";
#endif
}

/// The folder that holds `scores`, `engraving` and the catalogue: beside the program when it was installed.
fs::path resources() {
    const auto here = executable().parent_path();
    for (const auto& folder : {here / ".." / "Resources", here / ".." / "share" / "partition", here / "Resources", here})
        if (std::error_code ignored; fs::exists(folder / "scores", ignored)) return folder.lexically_normal();
    return {};
}
}   // namespace

Paths paths() {
    const auto  bundle = resources();
    const auto  data   = folderOf("PARTITION_DATA");
    const char* only   = std::getenv("PARTITION_INSTRUMENT");
    const bool  whole  = !bundle.empty();
    return {.scores     = whole ? bundle / "scores" : fs::path(PARTITION_ASSETS) / "scores",
            .engraving  = whole ? bundle / "engraving" : fs::path(PARTITION_ENGRAVING),
            .catalogue  = (whole ? bundle : fs::path(PARTITION_ASSETS)) / "catalogue.json",
            .data       = data.empty() ? userData() : data,
            .silent     = std::getenv("PARTITION_SILENT") != nullptr,
            .instrument = only != nullptr ? only : ""};
}

}   // namespace partition::app
