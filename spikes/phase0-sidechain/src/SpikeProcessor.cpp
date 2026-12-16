// THROWAWAY SPIKE (Phase 0). TDD-exempt per AGENT_RULES.md §4. Not product code.
#include "SpikeProcessor.h"
#include "SpikeEditor.h"

// Diagnostics written by the patched JUCE VST3 wrapper (patches/juce-vst3-input-diagnostics.patch).
namespace juce::hsDiag
{
    std::atomic<int> inputActivateCalls { 0 };
    std::atomic<int> lastInputActivateState { -1 };
    std::atomic<int> hostNumInputs { -2 };
    std::atomic<int> hostInput0Channels { -2 };
    std::atomic<float> hostRawInputPeak { 0.0f };
}

namespace
{
    using Set = juce::AudioChannelSet;

    bool isDisabledMonoOrStereo (const Set& set)
    {
        return set.isDisabled() || set == Set::mono() || set == Set::stereo();
    }
}

// BusesProperties is protected in AudioProcessor, so this has to be a member.
juce::AudioProcessor::BusesProperties SpikeProcessor::makeBuses()
{
    BusesProperties buses;

    if constexpr (variant == 2)
        buses = buses.withInput ("Main In", Set::stereo(), false);

    return buses.withOutput ("Output", Set::stereo(), true)
                .withInput ("Sidechain", Set::stereo(), sidechainOnByDefault);
}

SpikeProcessor::SpikeProcessor() : AudioProcessor (makeBuses()) {}

SpikeProcessor::~SpikeProcessor()
{
   #if HS_SPIKE_MIC
    micCapture.stop(); // close the OS device before anything else is torn down
   #endif
}

bool SpikeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != Set::stereo())
        return false;

    for (const auto& input : layouts.inputBuses)
        if (! isDisabledMonoOrStereo (input))
            return false;

    return true;
}

void SpikeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const auto numSamples = buffer.getNumSamples();

    if (! midi.isEmpty())
        midiEventsSeen.fetch_add (midi.getNumEvents(), std::memory_order_relaxed);
    blocksProcessed.fetch_add (1, std::memory_order_relaxed);

    if constexpr (variant == 2)
    {
        auto mainIn = getBusBuffer (buffer, true, 0);
        mainInChannels.store (mainIn.getNumChannels(), std::memory_order_relaxed);
        mainInPeak.store (mainIn.getNumChannels() > 0 ? mainIn.getMagnitude (0, numSamples) : 0.0f,
                          std::memory_order_relaxed);
    }

    // Input and output buses alias the same channels in JUCE's buffer, so read the
    // sidechain before touching the output, and skip copies onto the same memory.
    auto sidechain = getBusBuffer (buffer, true, sidechainBusIndex);
    auto output = getBusBuffer (buffer, false, 0);
    const auto scChannels = sidechain.getNumChannels();

    sidechainChannels.store (scChannels, std::memory_order_relaxed);
    sidechainPeak.store (scChannels > 0 ? sidechain.getMagnitude (0, numSamples) : 0.0f,
                         std::memory_order_relaxed);

    for (int ch = 0; ch < output.getNumChannels(); ++ch)
    {
        if (scChannels == 0)
        {
            output.clear (ch, 0, numSamples);
            continue;
        }

        const auto* src = sidechain.getReadPointer (juce::jmin (ch, scChannels - 1));
        auto* dst = output.getWritePointer (ch);

        if (src != dst)
            juce::FloatVectorOperations::copy (dst, src, numSamples);
    }
}

juce::AudioProcessorEditor* SpikeProcessor::createEditor()
{
    return new SpikeEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SpikeProcessor();
}
