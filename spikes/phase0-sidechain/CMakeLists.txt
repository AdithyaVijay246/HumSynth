# THROWAWAY SPIKE (Phase 0, architecture doc §8/§9.4). TDD-exempt per AGENT_RULES.md §4.
# Not part of the product build. Answers one question: can a host route a mic/track
# into a sidechain input bus on a VST3 instrument?
cmake_minimum_required(VERSION 3.22)
project(HumSynthPhase0Spike VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

set(SPIKE_SOURCES
    src/SpikeProcessor.cpp
    src/SpikeEditor.cpp)

# variant: 1 = sidechain is the only input bus, 2 = disabled main input + sidechain as bus 1
function(add_spike_variant target product_name plugin_code variant)
    juce_add_plugin(${target}
        COMPANY_NAME "HumSynth"
        PRODUCT_NAME "${product_name}"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        PLUGIN_MANUFACTURER_CODE Hums
        PLUGIN_CODE ${plugin_code}
        FORMATS VST3)

    target_sources(${target} PRIVATE ${SPIKE_SOURCES})

    target_compile_definitions(${target} PUBLIC
        HS_SPIKE_VARIANT=${variant}
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

    target_link_libraries(${target}
        PRIVATE
            juce::juce_audio_utils
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endfunction()

add_spike_variant(HumSynthSpikeA "HumSynth Spike A" Hsa0 1)
add_spike_variant(HumSynthSpikeB "HumSynth Spike B" Hsb0 2)
