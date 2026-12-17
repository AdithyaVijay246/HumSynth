#include "ui/HumSynthEditor.h"

#include "plugin/HumSynthProcessor.h"

#include <cmath>

namespace hs
{
namespace
{
const juce::Colour background (0xff23262d);
const juce::Colour recordRed (0xffe53935);
} // namespace

HumSynthEditor::HumSynthEditor (HumSynthProcessor& p) : AudioProcessorEditor (p), processor (p)
{
    auto& state = processor.state();

    // Mic choice. Nothing is enumerated or opened until the user clicks Refresh
    // or Record, so loading the plugin (or a validator) never touches the mic.
    for (auto* c : { &micLabel, &tempoLabel, &gridLabel, &strengthLabel })
        addAndMakeVisible (c);
    addAndMakeVisible (typeBox);
    addAndMakeVisible (deviceBox);
    addAndMakeVisible (refreshButton);
    typeBox.setTextWhenNothingSelected ("Mic type");
    deviceBox.setTextWhenNothingSelected ("Click Refresh to list mics");
    if (! state.micDeviceType.empty())
    {
        typeBox.addItem (juce::String (state.micDeviceType), 1);
        typeBox.setSelectedId (1, juce::dontSendNotification);
    }
    if (! state.micDeviceName.empty())
    {
        deviceBox.addItem (juce::String (state.micDeviceName), 1);
        deviceBox.setSelectedId (1, juce::dontSendNotification);
    }
    refreshButton.onClick = [this] { refreshDevices(); };
    typeBox.onChange = [this] {
        processor.state().micDeviceType = typeBox.getText().toStdString();
        fillDeviceNames();
    };
    deviceBox.onChange = [this] { processor.state().micDeviceName = deviceBox.getText().toStdString(); };

    // Record / Stop and the mic indicator.
    addAndMakeVisible (recordButton);
    recordButton.onClick = [this] { toggleRecording(); };
    addAndMakeVisible (micOnLabel);
    micOnLabel.setFont (juce::FontOptions (15.0f, juce::Font::bold));

    // Tempo: type it or tap it.
    addAndMakeVisible (bpmSlider);
    bpmSlider.setRange (40.0, 240.0, 1.0);
    bpmSlider.setTextValueSuffix (" BPM");
    bpmSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 80, 24);
    bpmSlider.onValueChange = [this] {
        processor.state().settings.bpm = bpmSlider.getValue();
        processor.tapper().setManualBpm (bpmSlider.getValue());
    };
    addAndMakeVisible (tapButton);
    tapButton.onClick = [this] {
        processor.tapper().tap (juce::Time::getMillisecondCounterHiRes() / 1000.0);
        if (const auto bpm = processor.tapper().bpm())
        {
            processor.state().settings.bpm = std::round (*bpm);
            syncTempoFromState();
        }
    };

    addAndMakeVisible (gridBox);
    gridBox.addItem ("1/4", 1);
    gridBox.addItem ("1/8", 2);
    gridBox.addItem ("1/16", 4);
    gridBox.onChange = [this] { processor.state().settings.divisionsPerBeat = gridBox.getSelectedId(); };

    addAndMakeVisible (strengthSlider);
    strengthSlider.setRange (0.0, 100.0, 1.0);
    strengthSlider.setTextValueSuffix (" %");
    strengthSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 22);
    strengthSlider.onValueChange = [this] { processor.state().settings.quantizeStrength = strengthSlider.getValue() / 100.0; };

    addAndMakeVisible (clickToggle);
    clickToggle.onClick = [this] { processor.state().clickOn = clickToggle.getToggleState(); };

    addAndMakeVisible (statusLabel);
    addAndMakeVisible (takeDisplay);

    syncTempoFromState();
    gridBox.setSelectedId (state.settings.divisionsPerBeat == 1 || state.settings.divisionsPerBeat == 2
                               ? state.settings.divisionsPerBeat : 4, juce::dontSendNotification);
    strengthSlider.setValue (state.settings.quantizeStrength * 100.0, juce::dontSendNotification);
    clickToggle.setToggleState (state.clickOn, juce::dontSendNotification);
    takeDisplay.setTake (state.take);
    setStatus ("Pick a mic, then press Record and hum. Press Stop when you're done.");

    setResizable (true, true);
    setResizeLimits (560, 380, 1600, 1000);
    setSize (760, 460);
    startTimerHz (30);
}

HumSynthEditor::~HumSynthEditor()
{
    // Never leave the mic open without its indicator on screen.
    processor.stopRecording();
}

void HumSynthEditor::syncTempoFromState()
{
    bpmSlider.setValue (processor.state().settings.bpm, juce::dontSendNotification);
}

void HumSynthEditor::refreshDevices()
{
    if (processor.isRecording())
        return;

    const auto previousType = juce::String (processor.state().micDeviceType);
    typeBox.clear (juce::dontSendNotification);
    const auto types = processor.mic().scanDeviceTypes();
    for (int i = 0; i < types.size(); ++i)
        typeBox.addItem (types[i], i + 1);

    const int index = juce::jmax (0, types.indexOf (previousType));
    typeBox.setSelectedItemIndex (index, juce::dontSendNotification);
    processor.state().micDeviceType = typeBox.getText().toStdString();
    fillDeviceNames();
}

void HumSynthEditor::fillDeviceNames()
{
    if (! processor.mic().hasScanned())
        return;

    const auto previous = juce::String (processor.state().micDeviceName);
    deviceBox.clear (juce::dontSendNotification);
    const auto names = processor.mic().inputDeviceNames (typeBox.getText());
    for (int i = 0; i < names.size(); ++i)
        deviceBox.addItem (names[i], i + 1);

    if (names.isEmpty())
    {
        setStatus ("No mics found for " + typeBox.getText() + ".", true);
        return;
    }
    deviceBox.setSelectedItemIndex (juce::jmax (0, names.indexOf (previous)), juce::dontSendNotification);
    processor.state().micDeviceName = deviceBox.getText().toStdString();
}

void HumSynthEditor::toggleRecording()
{
    if (processor.isRecording())
    {
        processor.stopRecording();
        setStatus ("Working out your notes...");
        return;
    }

    if (processor.state().micDeviceName.empty() || processor.state().micDeviceType.empty())
    {
        setStatus ("Pick a mic first: click Refresh, then choose one.", true);
        return;
    }

    if (const auto error = processor.startRecording(); error.isNotEmpty())
        setStatus ("Couldn't start the mic: " + error, true);
    else
        setStatus (processor.state().clickOn ? "Recording. Hum along with the click." : "Recording. Hum your melody.");
}

void HumSynthEditor::setStatus (const juce::String& text, bool isError)
{
    statusLabel.setText (text, juce::dontSendNotification);
    statusLabel.setColour (juce::Label::textColourId, isError ? juce::Colour (0xffff8a80) : juce::Colours::lightgrey);
}

void HumSynthEditor::timerCallback()
{
    const bool recording = processor.isRecording();
    const auto& rec = processor.recorder();

    if (recording && rec.overflowed())
    {
        processor.stopRecording();
        setStatus ("Reached the " + juce::String (static_cast<int> (HumSynthProcessor::maxTakeSeconds))
                   + " s limit, so recording stopped. Working out your notes...");
    }
    else if (recording && processor.mic().hadDeviceError())
    {
        const auto error = processor.mic().lastDeviceError();
        processor.stopRecording();
        setStatus ("The mic reported an error: " + error, true);
    }

    if (processor.pollAnalysis())
    {
        const auto count = processor.state().take.notes().size();
        takeDisplay.setTake (processor.state().take);
        setStatus (count == 0 ? "No notes found. Try humming louder or closer to the mic."
                              : "Got " + juce::String (count) + (count == 1 ? " note" : " notes")
                                    + ". Drag the take into your DAW, or press Record to try again.");
    }

    const bool nowRecording = processor.isRecording();
    recordButton.setButtonText (nowRecording ? "Stop" : "Record");
    recordButton.setColour (juce::TextButton::buttonColourId, nowRecording ? recordRed : juce::Colour (0xff3a3f4a));
    recordButton.setEnabled (! processor.isAnalysing());
    for (juce::Component* c : { static_cast<juce::Component*> (&typeBox), static_cast<juce::Component*> (&deviceBox),
                                static_cast<juce::Component*> (&refreshButton) })
        c->setEnabled (! nowRecording);

    micOnLabel.setText (nowRecording ? "MIC ON   " + juce::String (rec.recordedSeconds(), 1) + " s" : "Mic off",
                        juce::dontSendNotification);
    micOnLabel.setColour (juce::Label::textColourId, nowRecording ? recordRed : juce::Colours::grey);

    const float peak = processor.mic().takePeak();
    const float level = peak > 0.0f ? juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (peak) + 60.0f) / 60.0f) : 0.0f;
    meterLevel = nowRecording ? juce::jmax (level, meterLevel * 0.85f) : 0.0f;
    repaint (meterArea);
}

void HumSynthEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);

    g.setColour (juce::Colour (0xff15171b));
    g.fillRect (meterArea);
    g.setColour (meterLevel > 0.95f ? recordRed : juce::Colour (0xff66bb6a));
    g.fillRect (meterArea.withWidth (juce::roundToInt (static_cast<float> (meterArea.getWidth()) * meterLevel)));
}

void HumSynthEditor::resized()
{
    auto area = getLocalBounds().reduced (12);
    constexpr int rowH = 28, gap = 8;

    auto row = area.removeFromTop (rowH);
    micLabel.setBounds (row.removeFromLeft (40));
    refreshButton.setBounds (row.removeFromRight (80));
    row.removeFromRight (gap);
    typeBox.setBounds (row.removeFromLeft (220));
    row.removeFromLeft (gap);
    deviceBox.setBounds (row);

    area.removeFromTop (gap);
    row = area.removeFromTop (rowH + 8);
    recordButton.setBounds (row.removeFromLeft (110));
    row.removeFromLeft (gap);
    micOnLabel.setBounds (row.removeFromLeft (140));
    row.removeFromLeft (gap);
    meterArea = row.reduced (0, 10);

    area.removeFromTop (gap);
    row = area.removeFromTop (rowH);
    tempoLabel.setBounds (row.removeFromLeft (52));
    bpmSlider.setBounds (row.removeFromLeft (150));
    row.removeFromLeft (4);
    tapButton.setBounds (row.removeFromLeft (56));
    row.removeFromLeft (gap * 2);
    gridLabel.setBounds (row.removeFromLeft (38));
    gridBox.setBounds (row.removeFromLeft (76));
    row.removeFromLeft (gap * 2);
    strengthLabel.setBounds (row.removeFromLeft (70));
    strengthSlider.setBounds (row.removeFromLeft (juce::jmax (120, row.getWidth() - 190)));
    row.removeFromLeft (gap);
    clickToggle.setBounds (row);

    area.removeFromTop (gap);
    statusLabel.setBounds (area.removeFromTop (rowH));
    area.removeFromTop (gap);
    takeDisplay.setBounds (area);
}

} // namespace hs
