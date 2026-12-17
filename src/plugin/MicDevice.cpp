#include "plugin/MicDevice.h"

namespace hs
{

MicDevice::MicDevice (TakeRecorder& r) : recorder (r) {}

MicDevice::~MicDevice()
{
    close();
}

juce::StringArray MicDevice::scanDeviceTypes()
{
    close();
    types.clear();

#if JUCE_WINDOWS
    // ASIO is left out: it needs Steinberg's SDK, and ASIO drivers are often
    // single-client, so the host would already hold them (Phase 0 decision 5).
    for (auto* t : { juce::AudioIODeviceType::createAudioIODeviceType_WASAPI (juce::WASAPIDeviceMode::shared),
                     juce::AudioIODeviceType::createAudioIODeviceType_WASAPI (juce::WASAPIDeviceMode::sharedLowLatency),
                     juce::AudioIODeviceType::createAudioIODeviceType_DirectSound() })
        if (t != nullptr)
            types.add (t);
#elif JUCE_MAC
    if (auto* t = juce::AudioIODeviceType::createAudioIODeviceType_CoreAudio())
        types.add (t);
#endif

    juce::StringArray names;
    for (auto* t : types)
    {
        t->scanForDevices();
        names.add (t->getTypeName());
    }
    return names;
}

juce::AudioIODeviceType* MicDevice::findType (const juce::String& typeName) const
{
    for (auto* t : types)
        if (t->getTypeName() == typeName)
            return t;
    return nullptr;
}

juce::StringArray MicDevice::inputDeviceNames (const juce::String& typeName) const
{
    if (auto* t = findType (typeName))
        return t->getDeviceNames (true);
    return {};
}

juce::String MicDevice::open (const juce::String& typeName, const juce::String& deviceName, double maxSeconds)
{
    close();
    if (! hasScanned())
        scanDeviceTypes();

    auto* type = findType (typeName);
    if (type == nullptr)
        return "This mic type isn't available: " + typeName;

    // Empty output name: input only, no output endpoint is opened.
    device.reset (type->createDevice ({}, deviceName));
    if (device == nullptr)
        return "Couldn't find the mic \"" + deviceName + "\". Try Refresh.";

    juce::BigInteger inputs;
    inputs.setRange (0, juce::jmin (2, device->getInputChannelNames().size()), true);

    const auto rates = device->getAvailableSampleRates();
    const double rate = rates.contains (48000.0) ? 48000.0 : (rates.isEmpty() ? 0.0 : rates.getFirst());

    // The device isn't running yet, so this allocation is safe (TakeRecorder precondition).
    recorder.prepare (rate, maxSeconds);
    peak.store (0.0f);
    deviceError.store (false);

    auto error = device->open (inputs, {}, rate, device->getDefaultBufferSize());
    if (error.isEmpty())
    {
        if (device->getCurrentSampleRate() != rate)
            recorder.prepare (device->getCurrentSampleRate(), maxSeconds);
        device->start (this);
        error = device->getLastError();
    }

    if (error.isNotEmpty())
    {
        device->close();
        device.reset();
        return error;
    }
    return {};
}

void MicDevice::close()
{
    if (device == nullptr)
        return;
    device->stop();
    device->close();
    device.reset();
}

void MicDevice::audioDeviceIOCallbackWithContext (const float* const* inputs, int numInputs,
                                                  float* const* outputs, int numOutputs,
                                                  int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    // Real-time path: no allocation, locks or logging.
    for (int ch = 0; ch < numOutputs; ++ch)
        if (outputs[ch] != nullptr)
            juce::FloatVectorOperations::clear (outputs[ch], numSamples);

    recorder.write (inputs, numInputs, numSamples);

    float blockPeak = 0.0f;
    for (int ch = 0; ch < numInputs; ++ch)
        if (inputs[ch] != nullptr)
            blockPeak = juce::jmax (blockPeak, juce::FloatVectorOperations::findMaximum (inputs[ch], numSamples),
                                    -juce::FloatVectorOperations::findMinimum (inputs[ch], numSamples));

    if (blockPeak > peak.load (std::memory_order_relaxed))
        peak.store (blockPeak, std::memory_order_relaxed);
}

} // namespace hs
