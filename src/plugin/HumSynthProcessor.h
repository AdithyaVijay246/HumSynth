#pragma once

#include "capture/ClickTrack.h"
#include "capture/TakePipeline.h"
#include "capture/TakeRecorder.h"
#include "capture/TempoTapper.h"
#include "plugin/MicDevice.h"
#include "plugin/PluginState.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <future>

namespace hs
{

// The HumSynth instrument (architecture §3.1). Phase 1: capture a hum,
// show the take, drag it out as MIDI. No synth yet.
//
// Threads: processBlock (host audio thread) only renders the click; the mic
// has its own device thread (MicDevice); analysis runs on a background task;
// everything else is message-thread only.
class HumSynthProcessor final : public juce::AudioProcessor
{
public:
    static constexpr double maxTakeSeconds = 60.0;

    HumSynthProcessor();
    ~HumSynthProcessor() override;

    // juce::AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "HumSynth"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Message-thread API for the editor.
    PluginState& state() noexcept { return pluginState; }
    TempoTapper& tapper() noexcept { return tempoTapper; }
    MicDevice& mic() noexcept { return micDevice; }
    const TakeRecorder& recorder() const noexcept { return takeRecorder; }

    juce::String startRecording(); // uses state().micDeviceType/Name; empty string on success
    void stopRecording();          // closes the mic and starts analysis
    bool isRecording() const noexcept { return takeRecorder.isRecording(); }
    bool isAnalysing() const noexcept { return analysis.valid(); }
    bool pollAnalysis();           // true if a new take was swapped in

private:
    PluginState pluginState;
    TempoTapper tempoTapper;
    TakeRecorder takeRecorder;
    MicDevice micDevice { takeRecorder };
    std::future<TakeModel> analysis;
    PipelineSettings recordingSettings;

    // Click: owned by the audio thread, commanded through atomics.
    ClickTrack click;
    std::atomic<bool> clickWanted { false };
    std::atomic<double> clickBpm { 120.0 };
    std::atomic<unsigned> clickStartRequests { 0 };
    unsigned clickStartsHandled = 0; // audio thread only

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HumSynthProcessor)
};

} // namespace hs
