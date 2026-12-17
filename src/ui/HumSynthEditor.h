#pragma once

#include "ui/TakeDisplayComponent.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace hs
{

class HumSynthProcessor;

// Phase 1 window: mic choice, Record/Stop with a clear "mic on" indicator,
// tempo (tap or type), grid, quantize strength, click, and the read-only take.
class HumSynthEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit HumSynthEditor (HumSynthProcessor&);
    ~HumSynthEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshDevices();
    void fillDeviceNames();
    void toggleRecording();
    void setStatus (const juce::String& text, bool isError = false);
    void syncTempoFromState();

    HumSynthProcessor& processor;

    juce::Label micLabel { {}, "Mic" };
    juce::ComboBox typeBox, deviceBox;
    juce::TextButton refreshButton { "Refresh" };

    juce::TextButton recordButton { "Record" };
    juce::Label micOnLabel;
    float meterLevel = 0.0f;
    juce::Rectangle<int> meterArea;

    juce::Label tempoLabel { {}, "Tempo" };
    juce::Slider bpmSlider { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    juce::TextButton tapButton { "Tap" };
    juce::Label gridLabel { {}, "Grid" };
    juce::ComboBox gridBox;
    juce::Label strengthLabel { {}, "Quantize" };
    juce::Slider strengthSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::ToggleButton clickToggle { "Click while recording" };

    juce::Label statusLabel;
    TakeDisplayComponent takeDisplay;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HumSynthEditor)
};

} // namespace hs
