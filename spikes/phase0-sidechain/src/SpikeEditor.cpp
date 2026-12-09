// THROWAWAY SPIKE (Phase 0). TDD-exempt per AGENT_RULES.md §4. Not product code.
#include "SpikeEditor.h"

namespace juce::hsDiag
{
    extern std::atomic<int> inputActivateCalls;
    extern std::atomic<int> lastInputActivateState;
    extern std::atomic<int> hostNumInputs;
    extern std::atomic<int> hostInput0Channels;
    extern std::atomic<float> hostRawInputPeak;
}

namespace
{
    juce::String toDb (float gain)
    {
        return gain <= 0.0f ? juce::String ("-inf dBFS")
                            : juce::String (juce::Decibels::gainToDecibels (gain), 1) + " dBFS";
    }

    juce::String busState (int channels)
    {
        return channels > 0 ? "ENABLED, " + juce::String (channels) + " ch" : juce::String ("disabled / no channels");
    }
}

SpikeEditor::SpikeEditor (SpikeProcessor& p) : AudioProcessorEditor (p), processor (p)
{
    setSize (520, 300);
    startTimerHz (30);
}

SpikeEditor::~SpikeEditor()
{
    stopTimer();
}

void SpikeEditor::timerCallback()
{
    // Simple peak hold with decay so short blips stay readable.
    sidechainPeakHold = juce::jmax (processor.getSidechainPeak(), sidechainPeakHold * 0.9f);
    mainInPeakHold = juce::jmax (processor.getMainInPeak(), mainInPeakHold * 0.9f);
    hostRawPeakHold = juce::jmax (juce::hsDiag::hostRawInputPeak.load (std::memory_order_relaxed), hostRawPeakHold * 0.9f);
    repaint();
}

void SpikeEditor::paint (juce::Graphics& g)
{
    const bool scLive = processor.getSidechainChannels() > 0;
    const bool hasSignal = sidechainPeakHold > 0.0001f; // about -80 dBFS

    g.fillAll (hasSignal ? juce::Colour (0xff1f4d2b) : (scLive ? juce::Colour (0xff4d451f) : juce::Colour (0xff3a1f1f)));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (16.0f));

    juce::StringArray lines;
    lines.add (juce::String ("HumSynth Phase 0 spike: ")
               + (SpikeProcessor::variant == 1 ? "single input as aux" : SpikeProcessor::variant == 2 ? "main in + aux sidechain" : "single input as main")
               + (SpikeProcessor::sidechainOnByDefault ? ", SC on at load" : ", SC off at load"));
    lines.add ("Sidechain bus: " + busState (processor.getSidechainChannels()));
    lines.add ("Sidechain peak: " + toDb (sidechainPeakHold));

    if constexpr (SpikeProcessor::variant == 2)
        lines.add ("Main In bus: " + busState (processor.getMainInChannels()) + ", peak " + toDb (mainInPeakHold));

    lines.add ("MIDI events seen: " + juce::String (processor.getMidiEventsSeen())
               + "   blocks: " + juce::String (processor.getBlocksProcessed()));

    // Host-side view, captured by the patched wrapper before JUCE's bus mapping.
    namespace d = juce::hsDiag;
    const auto lastState = d::lastInputActivateState.load (std::memory_order_relaxed);
    lines.add ("HOST activateBus(input) calls: " + juce::String (d::inputActivateCalls.load (std::memory_order_relaxed))
               + ", last: " + (lastState < 0 ? juce::String ("never called") : lastState == 1 ? juce::String ("ON") : juce::String ("OFF")));
    lines.add ("HOST inputs given: " + juce::String (d::hostNumInputs.load (std::memory_order_relaxed))
               + " bus(es), bus 0 has " + juce::String (d::hostInput0Channels.load (std::memory_order_relaxed)) + " ch");
    lines.add ("HOST raw input peak: " + toDb (hostRawPeakHold));

    auto area = getLocalBounds().reduced (12);
    for (const auto& line : lines)
        g.drawText (line, area.removeFromTop (30), juce::Justification::centredLeft);
}
