// THROWAWAY SPIKE (Phase 0). TDD-exempt per AGENT_RULES.md §4. Not product code.
#pragma once

#include "SpikeProcessor.h"

// Debug readout only: shows whether the sidechain bus is live and receiving audio.
class SpikeEditor final : public juce::AudioProcessorEditor,
                          private juce::Timer
{
public:
    explicit SpikeEditor (SpikeProcessor&);
    ~SpikeEditor() override;

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    SpikeProcessor& processor;
    float sidechainPeakHold = 0.0f;
    float mainInPeakHold = 0.0f;
    float hostRawPeakHold = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpikeEditor)
};
