// A check that says in words what it verifies.
#pragma once

#include <chrono>
#include <filesystem>

#include <webfront/testing/Bdd.hpp>

#include <source_location>
#include <string_view>

inline void expect(bool condition, std::string_view what, std::source_location where = std::source_location::current()) {
    const auto described = webfront::bdd::info(what);
    webfront::bdd::check(condition, where);
}

/// One step of a story whose steps follow one another: unlike `then`, it does not start again from the beginning.
void step(std::string_view what, const auto& body) {
    const auto described = webfront::bdd::info(what);
    body();
}

/// A folder of this test's own; the caller removes it.
inline std::filesystem::path freshFolder(const std::string& name) {
    static const auto start = std::chrono::steady_clock::now().time_since_epoch().count();
    static int        count = 0;
    return std::filesystem::temp_directory_path() / (name + "-" + std::to_string(start) + "-" + std::to_string(++count));
}
