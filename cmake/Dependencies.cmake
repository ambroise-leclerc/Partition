# WebFront (https://github.com/BareNative/WebFront): the window and the bridge to the page, header-only.
# A sibling checkout is used when present, otherwise the sources are fetched.
include(FetchContent)

set(PARTITION_WEBFRONT_DIR "" CACHE PATH "Path of a WebFront checkout (empty: ../WebFront, then a download)")
set(PARTITION_WEBFRONT_TAG "daf4ce5ed37e57724446efba3c1cb0f5fef1765f" CACHE STRING "Git revision of WebFront when it is downloaded")
if(NOT PARTITION_WEBFRONT_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../WebFront/CMakeLists.txt")
    set(PARTITION_WEBFRONT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../WebFront")
endif()
if(PARTITION_WEBFRONT_DIR)
    message(STATUS "Partition: WebFront from ${PARTITION_WEBFRONT_DIR}")
    add_subdirectory("${PARTITION_WEBFRONT_DIR}" "${CMAKE_BINARY_DIR}/_webfront" EXCLUDE_FROM_ALL)
else()
    FetchContent_Declare(WebFront
        GIT_REPOSITORY https://github.com/BareNative/WebFront.git
        GIT_TAG ${PARTITION_WEBFRONT_TAG}
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(WebFront)
endif()

# Verovio (https://www.verovio.org, LGPL-3.0): music engraving, MusicXML to SVG. Its own CMake project builds a command
# or a shared library with global flags, so only its sources are taken and the target is declared here.
FetchContent_Declare(verovio_sources
    URL https://github.com/rism-digital/verovio/archive/refs/tags/version-6.5.0.tar.gz
    URL_HASH SHA256=9a95980411f71cbf13e6a6f96bbd799768445819c4f17e33708158d16c19b52a
    SOURCE_SUBDIR no-cmake-project-here)
FetchContent_MakeAvailable(verovio_sources)
set(PARTITION_VEROVIO_DIR "${verovio_sources_SOURCE_DIR}")
set(vrv "${PARTITION_VEROVIO_DIR}")
if(NOT EXISTS "${vrv}/include/vrv/git_commit.h")
    file(WRITE "${vrv}/include/vrv/git_commit.h" "#define GIT_COMMIT \"\"\n")
endif()

file(GLOB vrv_sources CONFIGURE_DEPENDS "${vrv}/src/*.cpp" "${vrv}/libmei/dist/*.cpp" "${vrv}/libmei/addons/*.cpp"
    "${vrv}/external/crc/*.cpp" "${vrv}/external/midifile/src/*.cpp")
add_library(verovio STATIC ${vrv_sources}
    "${vrv}/external/pugixml/src/pugixml.cpp"
    "${vrv}/external/harfbuzz/src/verovio-harfbuzz.cc"
    "${vrv}/external/woff2/src/verovio-woff2.cc"
    "${vrv}/external/brotli/c/verovio-brotli.c")
target_include_directories(verovio SYSTEM PUBLIC
    "${vrv}/include" "${vrv}/include/vrv" "${vrv}/libmei/dist" "${vrv}/libmei/addons" "${vrv}/external/crc"
    "${vrv}/external/json" "${vrv}/external/midifile/include" "${vrv}/external/miniz-cpp" "${vrv}/external/pugixml/src"
    "${vrv}/external/tuning-library/include" "${vrv}/external/harfbuzz/src" "${vrv}/external/woff2/include"
    "${vrv}/external/woff2/src" "${vrv}/external/brotli/c/include")
# Only MusicXML and MEI are read. The definitions change the headers, so the users of the library need them too.
# USE_PAE_OLD_PARSER goes with NO_PAE_SUPPORT, as in Verovio's own project: MSVC refuses the table of the newer parser.
target_compile_definitions(verovio PUBLIC RESOURCE_DIR="${vrv}/data" NO_DARMS_SUPPORT NO_HUMDRUM_SUPPORT NO_PAE_SUPPORT USE_PAE_OLD_PARSER
    NO_ABC_SUPPORT NO_GABC_SUPPORT NO_EDIT_SUPPORT NO_RUNTIME BROTLI_STATIC)
target_compile_options(verovio PRIVATE -w)
if(WIN32)
    target_include_directories(verovio SYSTEM PRIVATE "${vrv}/include/win32")   # dirent and time, which Windows lacks
endif()
if(MSVC)
    target_compile_options(verovio PRIVATE /bigobj)                              # some of its files have too many sections
endif()
set_source_files_properties("${vrv}/external/harfbuzz/src/verovio-harfbuzz.cc" PROPERTIES
    COMPILE_DEFINITIONS "HB_LEAN;HB_MINI;HB_OPTIMIZE_SIZE_MORE;HB_CONFIG_OVERRIDE_H=\"verovio-hb-config.h\"")
set_target_properties(verovio PROPERTIES CXX_SCAN_FOR_MODULES OFF   # no modules in there: saves one scan per file
    CXX_STANDARD 20)                                            # the standard of its own project
partition_enable_cache(verovio)
