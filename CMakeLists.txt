cmake_minimum_required(VERSION 3.22)
project(HumSynth VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

# Code that needs JUCE but no plugin wrapper. It's compiled into each target
# that uses it (the plugin and the tests), because JUCE modules have to be
# linked PRIVATE (JUCE "CMake API.md", juce_add_module).
set(HUMSYNTH_JUCE_SOURCES
    src/export/MidiExporter.cpp
    src/plugin/PluginState.cpp)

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
    src/model/TakeModel.cpp
    src/capture/TakeRecorder.cpp
    src/capture/TakePipeline.cpp
    src/capture/ClickTrack.cpp)
target_include_directories(humsynth_core PUBLIC src)
if(MSVC)
    target_compile_options(humsynth_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(humsynth_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

# ---------------------------------------------------------------------------
# The HumSynth instrument plugin (VST3)
# ---------------------------------------------------------------------------
juce_add_plugin(HumSynth
    COMPANY_NAME "HumSynth"
    PRODUCT_NAME "HumSynth"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Hums
    PLUGIN_CODE Hsyn
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "HumSynth listens to your humming while you press Record."
    FORMATS VST3)

target_sources(HumSynth PRIVATE
    ${HUMSYNTH_JUCE_SOURCES}
    src/plugin/HumSynthProcessor.cpp
    src/plugin/MicDevice.cpp
    src/ui/HumSynthEditor.cpp
    src/ui/TakeDisplayComponent.cpp)
target_compile_definitions(HumSynth PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(HumSynth
    PRIVATE
        humsynth_core
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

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

    # A JUCE console app, the way JUCE builds its own UnitTestRunner, so the
    # tests can link JUCE modules. Catch2WithMain supplies main().
    juce_add_console_app(humsynth_tests
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE)
    target_sources(humsynth_tests PRIVATE
        ${HUMSYNTH_JUCE_SOURCES}
        tests/capture/YinPitchTrackerTests.cpp
        tests/capture/NoteSegmenterTests.cpp
        tests/capture/TempoTapperTests.cpp
        tests/capture/RhythmQuantizerTests.cpp
        tests/model/TakeModelTests.cpp
        tests/export/MidiExporterTests.cpp
        tests/capture/TakeRecorderTests.cpp
        tests/capture/TakePipelineTests.cpp
        tests/capture/ClickTrackTests.cpp
        tests/plugin/PluginStateTests.cpp)
    target_include_directories(humsynth_tests PRIVATE tests)
    target_compile_definitions(humsynth_tests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
    target_link_libraries(humsynth_tests PRIVATE
        humsynth_core
        Catch2::Catch2WithMain
        juce::juce_audio_basics
        juce::juce_data_structures
        juce::juce_recommended_config_flags)

    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
    include(CTest)
    include(Catch)
    catch_discover_tests(humsynth_tests)
endif()
