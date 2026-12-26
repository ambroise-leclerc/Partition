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
# A module and whoever imports it must agree on the threads: with the NDK, only some of the libraries ask for them.
if(ANDROID)
    add_compile_options(-pthread)
endif()

include(Dependencies)

# Where the instruments and the sounds come from, on each system.
if(APPLE)
    set(partition_midi src/platform/MidiApple.cpp)
    set(partition_midi_libraries "-framework CoreMIDI" "-framework CoreFoundation")
elseif(ANDROID)
    set(partition_midi src/platform/MidiAndroid.cpp)
    set(partition_midi_libraries "")
elseif(WIN32)
    set(partition_midi src/platform/MidiWindows.cpp)
    set(partition_midi_libraries winmm)
else()
    find_package(ALSA REQUIRED)   # libasound2-dev, alsa-lib-devel
    set(partition_midi src/platform/MidiAlsa.cpp)
    set(partition_midi_libraries ALSA::ALSA)
endif()
if(APPLE AND NOT IOS)
    set(partition_synth src/platform/SynthMac.cpp)
    set(partition_synth_libraries "-framework AudioToolbox" "-framework AudioUnit")
else()
    include(Miniaudio)
    set(partition_synth src/platform/SynthDevice.cpp)
    set(partition_synth_libraries miniaudio)
endif()
if(MSVC)
    set(partition_warnings /W4 /utf-8 /bigobj)
else()
    set(partition_warnings -Wall -Wextra -Wno-missing-field-initializers)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        list(APPEND partition_warnings -Wno-missing-designated-field-initializers)
    endif()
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
        src/core/Tone.cppm
        src/core/Synth.cppm
        src/core/Library.cppm
        src/core/Studio.cppm
    PRIVATE
        src/core/MusicXml.cpp
        src/core/Practice.cpp
        src/core/Engraving.cpp
        src/core/Exercises.cpp
        src/core/Pedagogy.cpp
        src/core/Tone.cpp
        src/core/Library.cpp
        src/core/Studio.cpp
        ${partition_midi}
        ${partition_synth})
target_link_libraries(partition_core PRIVATE verovio ${partition_midi_libraries} ${partition_synth_libraries})
target_compile_options(partition_core PRIVATE ${partition_warnings})
partition_enable_cache(partition_core)

# What every program with a page needs.
function(partition_add_page target)
    target_link_libraries(${target} PRIVATE partition_core verovio WebFront::WebFront)
    target_compile_definitions(${target} PRIVATE PARTITION_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets" PARTITION_ENGRAVING="${PARTITION_VEROVIO_DIR}/data")
    target_compile_options(${target} PRIVATE ${partition_warnings})
    partition_enable_cache(${target})
endfunction()

if(ANDROID)
    # The library of the activity: platform/android builds the application around it.
    add_library(partition SHARED src/app/MainAndroid.cpp)
    partition_add_page(partition)
    target_compile_definitions(partition PRIVATE WEBFRONT_EMBED_ANDROID_WEBVIEW WEBFRONT_DISTRIBUTION=1)
    target_link_libraries(partition PRIVATE log)
    # One archive with the scores, the catalogue and Verovio's data: the activity unpacks it at its first start.
    set(PARTITION_ANDROID_RESOURCES "${CMAKE_BINARY_DIR}/resources" CACHE PATH "Where the archive goes")
    set(resources "${CMAKE_BINARY_DIR}/packed")
    file(COPY assets/scores assets/catalogue.json DESTINATION "${resources}")
    file(COPY "${PARTITION_VEROVIO_DIR}/data/" DESTINATION "${resources}/engraving")
    file(MAKE_DIRECTORY "${PARTITION_ANDROID_RESOURCES}")
    execute_process(COMMAND ${CMAKE_COMMAND} -E tar cf "${CMAKE_BINARY_DIR}/partition.zip" --format=zip scores catalogue.json engraving
        WORKING_DIRECTORY "${resources}" COMMAND_ERROR_IS_FATAL ANY)
    file(COPY_FILE "${CMAKE_BINARY_DIR}/partition.zip" "${PARTITION_ANDROID_RESOURCES}/partition.zip")
    return()
endif()

if(IOS)
    add_executable(Partition src/app/MainIos.cpp src/app/Paths.cpp)
    partition_add_page(Partition)
    target_compile_definitions(Partition PRIVATE WEBFRONT_DISTRIBUTION=1)
    webfront_link_uikit(Partition)
    webfront_uikit_bundle(Partition IDENTIFIER org.partition.app PRIVACY_MANIFEST)
    set(resources "$<TARGET_BUNDLE_CONTENT_DIR:Partition>")
else()
    # A window by default; `--browser` opens the system browser instead.
    add_executable(Partition src/app/Main.cpp src/app/Paths.cpp)
    partition_add_page(Partition)
    target_compile_definitions(Partition PRIVATE WEBFRONT_DISTRIBUTION=1)
    webfront_use_native_window(Partition)
    if(APPLE)
        set_target_properties(Partition PROPERTIES
            MACOSX_BUNDLE ON
            MACOSX_BUNDLE_BUNDLE_NAME "Partition"
            MACOSX_BUNDLE_GUI_IDENTIFIER "org.partition.app"
            MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
            MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
        set(resources "$<TARGET_BUNDLE_CONTENT_DIR:Partition>/Resources")
    else()
        set_target_properties(Partition PROPERTIES WIN32_EXECUTABLE ON)   # no console behind the window
        set(resources "$<TARGET_FILE_DIR:Partition>/Resources")
        include(GNUInstallDirs)
        if(WIN32)
            install(TARGETS Partition DESTINATION .)
            set(installed Resources)
        else()
            install(TARGETS Partition)
            install(FILES platform/linux/org.partition.app.desktop DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
            set(installed "${CMAKE_INSTALL_DATADIR}/partition")
        endif()
        install(DIRECTORY assets/scores DESTINATION "${installed}")
        install(DIRECTORY "${PARTITION_VEROVIO_DIR}/data/" DESTINATION "${installed}/engraving")
        install(FILES assets/catalogue.json DESTINATION "${installed}")
    endif()
endif()
# The program holds its scores, its catalogue and Verovio's data, and needs nothing else on the disk.
add_custom_command(TARGET Partition POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${CMAKE_CURRENT_SOURCE_DIR}/assets/scores" "${resources}/scores"
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${PARTITION_VEROVIO_DIR}/data" "${resources}/engraving"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/assets/catalogue.json" "${resources}/catalogue.json"
    COMMENT "Copying the scores and the music fonts beside the program" VERBATIM)
if(IOS)
    return()
endif()

option(PARTITION_BUILD_DEVELOPER "Build the development program, with WebFront's `wf` commands" ON)
if(PARTITION_BUILD_DEVELOPER)
    add_executable(partition_dev src/app/Develop.cpp src/app/Paths.cpp)
    partition_add_page(partition_dev)
    webfront_use_native_window(partition_dev)
endif()

# Measures the scores of the catalogue (tools/catalogue.py): only when asked for by name.
add_executable(measure_scores EXCLUDE_FROM_ALL tools/MeasureScores.cpp)
target_link_libraries(measure_scores PRIVATE partition_core verovio)
target_compile_definitions(measure_scores PRIVATE PARTITION_ENGRAVING="${PARTITION_VEROVIO_DIR}/data")
target_compile_options(measure_scores PRIVATE ${partition_warnings})
partition_enable_cache(measure_scores)

option(PARTITION_BUILD_TESTS "Build the tests" ON)
if(PARTITION_BUILD_TESTS)
    enable_testing()
    add_executable(partition_tests tests/Main.cpp tests/ScoreTests.cpp tests/PracticeTests.cpp tests/PedagogyTests.cpp tests/StudioTests.cpp tests/MidiTests.cpp tests/ToneTests.cpp
        tests/LibraryTests.cpp)
    target_link_libraries(partition_tests PRIVATE partition_core verovio WebFront::Bdd ${partition_midi_libraries})
    target_compile_definitions(partition_tests PRIVATE PARTITION_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets" PARTITION_ENGRAVING="${PARTITION_VEROVIO_DIR}/data" PARTITION_CMAKE="${CMAKE_COMMAND}")
    target_compile_options(partition_tests PRIVATE ${partition_warnings})
    partition_enable_cache(partition_tests)
    if(NOT WIN32)   # WinMM has no instruments made by a program
        # A piano that only exists for the tests of the window (docs/DEVELOPPEMENT.md).
        add_executable(virtual_piano tests/VirtualPiano.cpp)
        target_link_libraries(virtual_piano PRIVATE ${partition_midi_libraries})
        set_target_properties(virtual_piano PROPERTIES CXX_SCAN_FOR_MODULES OFF)
        partition_enable_cache(virtual_piano)
    endif()
    webfront_bdd_discover_tests(partition_tests TEST_PREFIX "Partition." PROPERTIES TIMEOUT 60)
endif()
