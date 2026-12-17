cmake_minimum_required(VERSION 3.22)
project(HumSynth VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# ---------------------------------------------------------------------------
# humsynth_core: plain C++ (no JUCE). Pitch tracking, segmentation, tempo,
# quantizing and the take model live here so they build and test fast and
# can't touch the audio device or the GUI.
# ---------------------------------------------------------------------------
add_library(humsynth_core STATIC
    src/capture/YinPitchTracker.cpp
    src/capture/NoteSegmenter.cpp
    src/capture/TempoTapper.cpp
    src/capture/RhythmQuantizer.cpp
    src/model/TakeModel.cpp)
target_include_directories(humsynth_core PUBLIC src)
if(MSVC)
    target_compile_options(humsynth_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(humsynth_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# Tests (Catch2 v3, run through ctest)
# ---------------------------------------------------------------------------
option(HUMSYNTH_BUILD_TESTS "Build the HumSynth unit tests" ON)
if(HUMSYNTH_BUILD_TESTS)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.16.1
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(Catch2)

    add_executable(humsynth_tests
        tests/capture/YinPitchTrackerTests.cpp
        tests/capture/NoteSegmenterTests.cpp
        tests/capture/TempoTapperTests.cpp
        tests/capture/RhythmQuantizerTests.cpp
        tests/model/TakeModelTests.cpp)
    target_include_directories(humsynth_tests PRIVATE tests)
    target_link_libraries(humsynth_tests PRIVATE humsynth_core Catch2::Catch2WithMain)

    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
    include(CTest)
    include(Catch)
    catch_discover_tests(humsynth_tests)
endif()
