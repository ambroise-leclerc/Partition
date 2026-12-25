# miniaudio (https://miniaud.io, public domain or MIT-0): the sound output of the systems that have no synthesiser of their own.
include(FetchContent)
FetchContent_Declare(miniaudio_sources
    URL "https://github.com/mackron/miniaudio/archive/refs/tags/0.11.26.tar.gz"
    URL_HASH SHA256=838ba55a21c9142adf7b76bdc4351e5cd8b7ae128f46b25ec25f94ae9969c600
    DOWNLOAD_NO_PROGRESS ON
    SOURCE_SUBDIR "none")   # its own CMake builds tools that nobody needs here
FetchContent_MakeAvailable(miniaudio_sources)
add_library(miniaudio STATIC "${miniaudio_sources_SOURCE_DIR}/miniaudio.c")
target_include_directories(miniaudio SYSTEM PUBLIC "${miniaudio_sources_SOURCE_DIR}")
target_compile_definitions(miniaudio PUBLIC MA_NO_DECODING MA_NO_ENCODING MA_NO_GENERATION MA_NO_ENGINE MA_NO_NODE_GRAPH MA_NO_RESOURCE_MANAGER)
if(IOS)
    enable_language(OBJC)
    set_source_files_properties("${miniaudio_sources_SOURCE_DIR}/miniaudio.c" PROPERTIES LANGUAGE OBJC)   # it asks AVAudioSession for the speaker
    target_link_libraries(miniaudio PUBLIC "-framework AVFoundation" "-framework AudioToolbox" "-framework Foundation")
elseif(ANDROID)
    target_link_libraries(miniaudio PUBLIC OpenSLES)
elseif(UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(miniaudio PUBLIC Threads::Threads ${CMAKE_DL_LIBS} m)
endif()
