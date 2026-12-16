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
    GIT_SHALLOW    TRUE
    # Diagnostics only: records whether the host calls activateBus on input buses and
    # the raw host input level, so the spike window can show the host's side.
    PATCH_COMMAND  ${CMAKE_COMMAND}
                   -DPATCH_FILE=${CMAKE_CURRENT_SOURCE_DIR}/patches/juce-vst3-input-diagnostics.patch
                   -P ${CMAKE_CURRENT_SOURCE_DIR}/patches/apply-patch.cmake)
FetchContent_MakeAvailable(JUCE)

set(SPIKE_SOURCES
    src/SpikeProcessor.cpp
    src/SpikeEditor.cpp)

# variant: 1 = sidechain is the only input bus, 2 = disabled main input + sidechain as bus 1
# sc_default_on: 1 = sidechain bus active when the plugin loads, 0 = host must enable it
function(add_spike_variant target product_name plugin_code variant sc_default_on)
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
        HS_SPIKE_SC_DEFAULT_ON=${sc_default_on}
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

add_spike_variant(HumSynthSpikeA "HumSynth Spike A" Hsa0 1 0)
add_spike_variant(HumSynthSpikeB "HumSynth Spike B" Hsb0 2 0)
# C: same as A, but the sidechain is active on load. FL Studio 21 showed no
# input for A in the wrapper's Connections panel; C tests whether FL only lists
# buses that are already active.
add_spike_variant(HumSynthSpikeC "HumSynth Spike C" Hsc0 1 1)
# D: like C (single input, on at load), but reported to the host as kMain instead
# of kAux. In FL 21's Patcher, C's input was listed and linked yet received silence;
# D tests whether FL only feeds audio into kMain inputs.
add_spike_variant(HumSynthSpikeD "HumSynth Spike D" Hsd0 3 1)
# E: option (d). Same layout and sidechain behaviour as C, plus MicCapture, which opens
# an OS mic directly (bypassing FL's routing) only when the user clicks in the editor.
# Same project so it reuses the JUCE fetch and diagnostics patch (no second ~100 s fetch).
add_spike_variant(HumSynthSpikeE "HumSynth Spike E" Hse0 1 1)
target_sources(HumSynthSpikeE PRIVATE src/MicCapture.cpp)
target_compile_definitions(HumSynthSpikeE PRIVATE HS_SPIKE_MIC=1)
