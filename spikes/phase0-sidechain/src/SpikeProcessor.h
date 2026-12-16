// THROWAWAY SPIKE (Phase 0). TDD-exempt per AGENT_RULES.md §4. Not product code.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

#ifndef HS_SPIKE_MIC
 #define HS_SPIKE_MIC 0
#endif

#if HS_SPIKE_MIC
 #include "MicCapture.h"
#endif

#ifndef HS_SPIKE_VARIANT
 #error "HS_SPIKE_VARIANT must be 1 or 2"
#endif

// Instrument with a stereo output and an optional sidechain input that is copied
// straight to the output.
// Variant 1: the sidechain is the only input bus (index 0). JUCE's VST3 wrapper reports
//            input bus 0 as kMain unless VST3ClientExtensions::getPluginHasMainInput()
//            returns false, so variant 1 overrides that to expose it as kAux (sidechain).
// Variant 2: a disabled-by-default "Main In" at index 0 (kMain), sidechain at index 1 (kAux).
// Variant 3: one input bus at index 0, left as JUCE's default kMain (no extensions hook).
class SpikeProcessor final : public juce::AudioProcessor
{
public:
    static constexpr int variant = HS_SPIKE_VARIANT;
    static constexpr int sidechainBusIndex = (variant == 2 ? 1 : 0);
    static constexpr bool sidechainOnByDefault = (HS_SPIKE_SC_DEFAULT_ON != 0);

    SpikeProcessor();
    ~SpikeProcessor() override;

    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::VST3ClientExtensions* getVST3ClientExtensions() override
    {
        if constexpr (variant == 1)
            return &auxOnlyInput;
        else
            return nullptr;
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    // Written on the audio thread, read by the editor's timer. Lock-free.
    float getSidechainPeak() const noexcept   { return sidechainPeak.load (std::memory_order_relaxed); }
    int getSidechainChannels() const noexcept { return sidechainChannels.load (std::memory_order_relaxed); }
    float getMainInPeak() const noexcept      { return mainInPeak.load (std::memory_order_relaxed); }
    int getMainInChannels() const noexcept    { return mainInChannels.load (std::memory_order_relaxed); }
    int getMidiEventsSeen() const noexcept    { return midiEventsSeen.load (std::memory_order_relaxed); }
    int getBlocksProcessed() const noexcept   { return blocksProcessed.load (std::memory_order_relaxed); }

   #if HS_SPIKE_MIC
    // Option (d): the plugin opens an OS mic itself. Message-thread use only.
    MicCapture& getMicCapture() noexcept { return micCapture; }
   #endif

private:
    static BusesProperties makeBuses();

    struct AuxOnlyInput final : juce::VST3ClientExtensions
    {
        bool getPluginHasMainInput() const override { return false; }
    };

    AuxOnlyInput auxOnlyInput;

    std::atomic<float> sidechainPeak { 0.0f };
    std::atomic<int> sidechainChannels { 0 };
    std::atomic<float> mainInPeak { 0.0f };
    std::atomic<int> mainInChannels { 0 };
    std::atomic<int> midiEventsSeen { 0 };
    std::atomic<int> blocksProcessed { 0 };

   #if HS_SPIKE_MIC
    MicCapture micCapture; // owns no device until the user clicks Refresh/Start
   #endif

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpikeProcessor)
};
