cmake_minimum_required(VERSION 3.28)
project(rsans VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)

# Fetch CMUdict from GitHub
FetchContent_Declare(
    cmudict
    GIT_REPOSITORY https://github.com/cmusphinx/cmudict.git
    GIT_TAG master
)
FetchContent_MakeAvailable(cmudict)

# Fetch FTXUI (terminal UI framework) - Skipping extra builds
set(FTXUI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(FTXUI_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(FTXUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(FTXUI_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    ftxui
    URL https://github.com/ArthurSonzogni/FTXUI/archive/refs/tags/v6.0.0.zip
)
FetchContent_MakeAvailable(ftxui)

# Copy the pronouncing dictionary and its license to engine/cmudict/, where the
# terminal UI and the GUI find it during development
set(CMUDICT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/cmudict)
file(MAKE_DIRECTORY ${CMUDICT_DIR})
file(COPY ${cmudict_SOURCE_DIR}/cmudict.dict
     DESTINATION ${CMUDICT_DIR})
file(COPY ${cmudict_SOURCE_DIR}/LICENSE
     DESTINATION ${CMUDICT_DIR})

# Download a Whisper model to engine/models/, once, as part of the build, so
# analyze works straight away. Off in CI (GitHub Actions), which has no use for
# it; configure with -DRSANS_DOWNLOAD_WHISPER_MODEL=OFF to skip it anywhere.
if(DEFINED ENV{GITHUB_ACTIONS})
    set(downloadModelDefault OFF)
else()
    set(downloadModelDefault ON)
endif()
option(RSANS_DOWNLOAD_WHISPER_MODEL "Download a Whisper model to engine/models/ when building" ${downloadModelDefault})
set(RSANS_WHISPER_MODEL "base.en" CACHE STRING "The Whisper model the build downloads (base.en, base, ...)")

if(RSANS_DOWNLOAD_WHISPER_MODEL)
    if(DEFINED ENV{GITHUB_ACTIONS})
        message(FATAL_ERROR "RSANS_DOWNLOAD_WHISPER_MODEL is not allowed in GitHub Actions")
    endif()
    set(MODELS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/models)
    set(modelFile ${MODELS_DIR}/ggml-${RSANS_WHISPER_MODEL}.bin)
    file(MAKE_DIRECTORY ${MODELS_DIR})
    add_custom_command(
        OUTPUT ${modelFile}
        COMMAND ${CMAKE_COMMAND} -DMODEL=${RSANS_WHISPER_MODEL} -DDESTINATION=${modelFile}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/DownloadWhisperModel.cmake
        COMMENT "Downloading Whisper model ${RSANS_WHISPER_MODEL}"
        VERBATIM
    )
    add_custom_target(whisper_model ALL DEPENDS ${modelFile})
endif()

include(CTest)

add_subdirectory(src)
add_subdirectory(tests)

# Run clang-tidy on project targets only (not on fetched dependencies)
set_target_properties(rsans-engine rsans_cli rsans_core rsans_io rsans_tui test_rsans
    PROPERTIES CXX_CLANG_TIDY "clang-tidy"
)

install(TARGETS rsans-engine
    RUNTIME DESTINATION bin
)
