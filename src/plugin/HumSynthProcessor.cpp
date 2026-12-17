#include "plugin/HumSynthProcessor.h"

#include "ui/HumSynthEditor.h"

namespace hs
{

HumSynthProcessor::HumSynthProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

HumSynthProcessor::~HumSynthProcessor()
{
    takeRecorder.stop();
    micDevice.close();
    if (analysis.valid())
        analysis.wait();
}

bool HumSynthProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return layouts.inputBuses.isEmpty()
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void HumSynthProcessor::prepareToPlay (double sampleRate, int)
{
    click.prepare (sampleRate);
    clickStartsHandled = clickStartRequests.load();
}

void HumSynthProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    midi.clear();

    if (const auto requests = clickStartRequests.load (std::memory_order_acquire); requests != clickStartsHandled)
    {
        clickStartsHandled = requests;
        click.start (clickBpm.load (std::memory_order_relaxed));
    }
    if (! clickWanted.load (std::memory_order_acquire) && click.isRunning())
        click.stop();

    click.render (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), buffer.getNumSamples());
}

juce::String HumSynthProcessor::startRecording()
{
    if (isRecording() || isAnalysing())
        return "Wait for the current take to finish.";

    const auto error = micDevice.open (juce::String (pluginState.micDeviceType),
                                       juce::String (pluginState.micDeviceName), maxTakeSeconds);
    if (error.isNotEmpty())
        return error;

    recordingSettings.bpm = pluginState.settings.bpm;
    recordingSettings.divisionsPerBeat = pluginState.settings.divisionsPerBeat;
    recordingSettings.quantizeStrength = pluginState.settings.quantizeStrength;
    recordingSettings.clickWasOn = pluginState.clickOn;

    takeRecorder.start();
    if (pluginState.clickOn)
    {
        clickBpm.store (pluginState.settings.bpm, std::memory_order_relaxed);
        clickWanted.store (true, std::memory_order_release);
        clickStartRequests.fetch_add (1, std::memory_order_release);
    }
    return {};
}

void HumSynthProcessor::stopRecording()
{
    if (! isRecording())
        return;

    takeRecorder.stop();
    clickWanted.store (false, std::memory_order_release);
    micDevice.close(); // the mic is open only while recording

    auto samples = takeRecorder.samples();
    analysis = std::async (std::launch::async,
                           [samples = std::move (samples), rate = takeRecorder.sampleRate(), settings = recordingSettings] {
                               return analyseTake (samples, rate, settings);
                           });
}

bool HumSynthProcessor::pollAnalysis()
{
    if (! analysis.valid() || analysis.wait_for (std::chrono::seconds (0)) != std::future_status::ready)
        return false;

    pluginState.take = analysis.get(); // a re-hum replaces the take wholesale (§3.5)
    return true;
}

void HumSynthProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    dest = writePluginState (pluginState);
}

void HumSynthProcessor::setStateInformation (const void* data, int size)
{
    if (size <= 0)
        return;
    if (auto loaded = readPluginState (data, static_cast<std::size_t> (size)))
        pluginState = std::move (*loaded);
}

juce::AudioProcessorEditor* HumSynthProcessor::createEditor()
{
    return new HumSynthEditor (*this);
}

} // namespace hs

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new hs::HumSynthProcessor();
}
