cmake_minimum_required(VERSION 3.31)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

project(Partition VERSION 0.1.0 LANGUAGES C CXX)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(Cppmcache)
include(Dependencies)

if(NOT APPLE)
    message(FATAL_ERROR "Partition reads the piano through CoreMIDI: it only builds on macOS for now")
endif()

# The core: every subsystem is a named module. The headers of the libraries only appear in global module fragments.
add_library(partition_core STATIC)
target_sources(partition_core
    PUBLIC FILE_SET CXX_MODULES BASE_DIRS src/core FILES
        src/core/Score.cppm
        src/core/Practice.cppm
        src/core/Engraving.cppm
        src/core/Exercises.cppm
        src/core/Pedagogy.cppm
        src/core/Midi.cppm
        src/core/Synth.cppm
        src/core/Library.cppm
        src/core/Studio.cppm
    PRIVATE
        src/core/MusicXml.cpp
        src/core/Practice.cpp
        src/core/Engraving.cpp
        src/core/Exercises.cpp
        src/core/Pedagogy.cpp
        src/core/MidiCore.cpp
        src/core/SynthMac.cpp
        src/core/Library.cpp
        src/core/Studio.cpp)
target_link_libraries(partition_core PRIVATE verovio "-framework CoreMIDI" "-framework AudioToolbox" "-framework AudioUnit" "-framework CoreFoundation")
target_compile_options(partition_core PRIVATE -Wall -Wextra -Wno-missing-designated-field-initializers)
partition_enable_cache(partition_core)

# The window. Paths.cpp and Host.hpp are the only code shared by the application and its development program.
function(partition_add_window target)
    add_executable(${target} ${ARGN} src/app/Paths.cpp)
    target_link_libraries(${target} PRIVATE partition_core verovio WebFront::WebFront)
    target_compile_definitions(${target} PRIVATE PARTITION_SCORES="${CMAKE_CURRENT_SOURCE_DIR}/assets/scores" PARTITION_ENGRAVING="${PARTITION_VEROVIO_DIR}/data"
                                                 PARTITION_SOURCES="${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wno-missing-designated-field-initializers)
    webfront_use_native_window(${target})
    partition_enable_cache(${target})
endfunction()

# The application: a bundle that holds its scores and Verovio's data, and needs nothing else on the disk.
partition_add_window(Partition src/app/Main.cpp)
set(resources "$<TARGET_BUNDLE_CONTENT_DIR:Partition>/Resources")
set_target_properties(Partition PROPERTIES
    MACOSX_BUNDLE ON
    MACOSX_BUNDLE_BUNDLE_NAME "Partition"
    MACOSX_BUNDLE_GUI_IDENTIFIER "org.partition.app"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
target_compile_definitions(Partition PRIVATE WEBFRONT_DISTRIBUTION=1)
add_custom_command(TARGET Partition POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${CMAKE_CURRENT_SOURCE_DIR}/assets/scores" "${resources}/scores"
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${PARTITION_VEROVIO_DIR}/data" "${resources}/engraving"
    COMMENT "Copying the scores and the music fonts into the bundle" VERBATIM)

option(PARTITION_BUILD_DEVELOPER "Build the development program, with WebFront's `wf` commands" ON)
if(PARTITION_BUILD_DEVELOPER)
    partition_add_window(partition_dev src/app/Develop.cpp)
endif()

option(PARTITION_BUILD_TESTS "Build the tests" ON)
if(PARTITION_BUILD_TESTS)
    enable_testing()
    add_executable(partition_tests tests/Main.cpp tests/ScoreTests.cpp tests/PracticeTests.cpp tests/PedagogyTests.cpp tests/StudioTests.cpp tests/MidiTests.cpp)
    target_link_libraries(partition_tests PRIVATE partition_core verovio WebFront::Bdd "-framework CoreMIDI")
    target_compile_definitions(partition_tests PRIVATE PARTITION_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets" PARTITION_ENGRAVING="${PARTITION_VEROVIO_DIR}/data")
    target_compile_options(partition_tests PRIVATE -Wall -Wextra -Wno-missing-designated-field-initializers)
    partition_enable_cache(partition_tests)
    # A piano that only exists for the tests of the window (docs/DEVELOPPEMENT.md).
    add_executable(virtual_piano tests/VirtualPiano.cpp)
    target_link_libraries(virtual_piano PRIVATE "-framework CoreMIDI" "-framework CoreFoundation")
    set_target_properties(virtual_piano PROPERTIES CXX_SCAN_FOR_MODULES OFF)
    partition_enable_cache(virtual_piano)
    webfront_bdd_discover_tests(partition_tests TEST_PREFIX "Partition." PROPERTIES TIMEOUT 60)
endif()
