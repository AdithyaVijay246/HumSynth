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
   #if HS_SPIKE_MIC
    // No device enumeration or opening here: only on explicit clicks below.
    addAndMakeVisible (refreshButton);
    addAndMakeVisible (typeBox);
    addAndMakeVisible (deviceBox);
    addAndMakeVisible (startStopButton);
    typeBox.setTextWhenNothingSelected ("(click Refresh devices)");
    deviceBox.setTextWhenNothingSelected ("(input device)");
    refreshButton.onClick = [this] { refreshDevices(); };
    typeBox.onChange = [this] { updateDeviceList(); };
    startStopButton.onClick = [this] { toggleStartStop(); };
    setSize (640, 560);
   #else
    setSize (520, 300);
   #endif
    startTimerHz (30);
}

SpikeEditor::~SpikeEditor()
{
    stopTimer();
   #if HS_SPIKE_MIC
    processor.getMicCapture().stop(); // closing the editor closes the device
   #endif
}

void SpikeEditor::resized()
{
   #if HS_SPIKE_MIC
    auto row = getLocalBounds().reduced (12).removeFromTop (28);
    refreshButton.setBounds (row.removeFromLeft (130));
    row.removeFromLeft (8);
    typeBox.setBounds (row.removeFromLeft (190));
    row.removeFromLeft (8);
    startStopButton.setBounds (row.removeFromRight (100));
    row.removeFromRight (8);
    deviceBox.setBounds (row);
   #endif
}

#if HS_SPIKE_MIC
void SpikeEditor::refreshDevices()
{
    auto& mic = processor.getMicCapture();
    const auto types = mic.refreshDeviceTypes();
    typeBox.clear (juce::dontSendNotification);
    typeBox.addItemList (types, 1);
    if (types.size() > 0)
        typeBox.setSelectedItemIndex (0, juce::sendNotificationSync);
    startStopButton.setButtonText ("Start mic");
}

void SpikeEditor::updateDeviceList()
{
    deviceBox.clear (juce::dontSendNotification);
    deviceBox.addItemList (processor.getMicCapture().getInputDeviceNames (typeBox.getText()), 1);
    if (deviceBox.getNumItems() > 0)
        deviceBox.setSelectedItemIndex (0, juce::dontSendNotification);
}

void SpikeEditor::toggleStartStop()
{
    auto& mic = processor.getMicCapture();

    if (mic.isRunning())
        mic.stop();
    else if (typeBox.getText().isNotEmpty() && deviceBox.getText().isNotEmpty())
        mic.start (typeBox.getText(), deviceBox.getText());

    startStopButton.setButtonText (mic.isRunning() ? "Stop mic" : "Start mic");
    micPeakHold = 0.0f;
}
#endif

void SpikeEditor::timerCallback()
{
    // Simple peak hold with decay so short blips stay readable.
    sidechainPeakHold = juce::jmax (processor.getSidechainPeak(), sidechainPeakHold * 0.9f);
    mainInPeakHold = juce::jmax (processor.getMainInPeak(), mainInPeakHold * 0.9f);
    hostRawPeakHold = juce::jmax (juce::hsDiag::hostRawInputPeak.load (std::memory_order_relaxed), hostRawPeakHold * 0.9f);
   #if HS_SPIKE_MIC
    micPeakHold = juce::jmax (processor.getMicCapture().drainAndGetPeak(), micPeakHold * 0.9f);
   #endif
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

   #if HS_SPIKE_MIC
    area.removeFromTop (40); // controls row
    {
        auto& mic = processor.getMicCapture();
        const auto s = mic.getStatus();
        juce::StringArray micLines;
        micLines.add (juce::String ("MIC (option d): ") + (mic.isRunning() ? "RUNNING" : "stopped"));
        micLines.add ("Type: " + (s.typeName.isEmpty() ? juce::String ("-") : s.typeName)
                      + "   Device: " + (s.deviceName.isEmpty() ? juce::String ("-") : s.deviceName));
        micLines.add ("Rate: " + juce::String (s.sampleRate, 0) + " Hz   Buffer: " + juce::String (s.bufferSize)
                      + "   Channels: " + juce::String (s.numInputChannels));
        micLines.add ("Blocks: " + juce::String (mic.getBlocksReceived()) + "   Xruns: " + juce::String (s.xruns)
                      + "   FIFO overflow frames: " + juce::String (mic.getOverflowFrames()));
        micLines.add ("Mic peak: " + toDb (micPeakHold));
        micLines.add ("Error: " + (s.lastError.isEmpty() ? juce::String ("(none)") : s.lastError));

        g.setColour (juce::Colours::white);
        for (const auto& line : micLines)
            g.drawFittedText (line, area.removeFromTop (26), juce::Justification::centredLeft, 2);

        // Level bar: -60 dBFS .. 0 dBFS
        auto bar = area.removeFromTop (18).reduced (0, 2);
        const auto db = micPeakHold > 0.0f ? juce::Decibels::gainToDecibels (micPeakHold) : -100.0f;
        const auto frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRect (bar);
        g.setColour (juce::Colours::limegreen);
        g.fillRect (bar.withWidth (juce::roundToInt ((float) bar.getWidth() * frac)));
        area.removeFromTop (10);
    }
   #endif

    g.setColour (juce::Colours::white);
    for (const auto& line : lines)
        g.drawText (line, area.removeFromTop (30), juce::Justification::centredLeft);
}
