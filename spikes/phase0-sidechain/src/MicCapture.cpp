// THROWAWAY SPIKE (Phase 0, option d). TDD-exempt per AGENT_RULES.md §4. Not product code.
#include "MicCapture.h"

MicCapture::MicCapture()
{
    for (auto& ch : fifoStorage)
        ch.assign ((size_t) fifoFrames, 0.0f); // pre-allocated here; the callback never allocates
}

MicCapture::~MicCapture()
{
    stop();
}

void MicCapture::logEvent (const juce::String& message)
{
    juce::File::getSpecialLocation (juce::File::tempDirectory)
        .getChildFile ("HumSynthSpikeE.log")
        .appendText (juce::Time::getCurrentTime().toString (true, true, true, true) + "  " + message + "\n");
}

juce::StringArray MicCapture::refreshDeviceTypes()
{
    logEvent ("REFRESH device types");
    stop();
    types.clear();

    // ASIO deliberately left out (needs JUCE_ASIO=1 + Steinberg SDK; see the Phase 0 option (d) plan).
    for (auto* t : { juce::AudioIODeviceType::createAudioIODeviceType_WASAPI (juce::WASAPIDeviceMode::shared),
                     juce::AudioIODeviceType::createAudioIODeviceType_WASAPI (juce::WASAPIDeviceMode::exclusive),
                     juce::AudioIODeviceType::createAudioIODeviceType_WASAPI (juce::WASAPIDeviceMode::sharedLowLatency),
                     juce::AudioIODeviceType::createAudioIODeviceType_DirectSound() })
        if (t != nullptr)
            types.add (t);

    juce::StringArray names;
    for (auto* t : types)
    {
        t->scanForDevices();
        names.add (t->getTypeName());
    }
    return names;
}

juce::AudioIODeviceType* MicCapture::findType (const juce::String& typeName) const
{
    for (auto* t : types)
        if (t->getTypeName() == typeName)
            return t;
    return nullptr;
}

juce::StringArray MicCapture::getInputDeviceNames (const juce::String& typeName) const
{
    if (auto* t = findType (typeName))
        return t->getDeviceNames (true);
    return {};
}

juce::String MicCapture::start (const juce::String& typeName, const juce::String& inputDeviceName)
{
    logEvent ("START type=\"" + typeName + "\" input=\"" + inputDeviceName + "\"");
    stop();

    auto* type = findType (typeName);
    if (type == nullptr)
        return lastStartError = "No such device type: " + typeName;

    // Empty output name: an input-only device (no output endpoint opened).
    device.reset (type->createDevice ({}, inputDeviceName));
    if (device == nullptr)
        return lastStartError = "createDevice returned nullptr for input \"" + inputDeviceName + "\"";

    juce::BigInteger inputs;
    inputs.setRange (0, juce::jmin (maxChannels, device->getInputChannelNames().size()), true);

    const auto rates = device->getAvailableSampleRates();
    const double rate = rates.contains (48000.0) ? 48000.0 : (rates.isEmpty() ? 0.0 : rates.getFirst());

    fifo.reset();
    blocksReceived.store (0);
    overflowFrames.store (0);
    deviceErrorFlag.store (false);

    auto error = device->open (inputs, {}, rate, device->getDefaultBufferSize());
    if (error.isEmpty())
    {
        device->start (this);
        error = device->getLastError();
    }

    if (error.isNotEmpty())
    {
        logEvent ("START FAILED: " + error);
        device->close();
        device.reset();
        return lastStartError = error;
    }

    lastStartError = {};
    logEvent ("START OK rate=" + juce::String (device->getCurrentSampleRate())
              + " buffer=" + juce::String (device->getCurrentBufferSizeSamples())
              + " inputs=" + juce::String (device->getActiveInputChannels().countNumberOfSetBits()));
    return {};
}

void MicCapture::stop()
{
    if (device == nullptr)
        return;

    logEvent ("STOP");
    device->stop();
    device->close();
    device.reset();
}

MicCapture::Status MicCapture::getStatus() const
{
    Status s;
    s.lastError = lastStartError;

    if (device != nullptr)
    {
        s.typeName = device->getTypeName();
        s.deviceName = device->getName();
        s.sampleRate = device->getCurrentSampleRate();
        s.bufferSize = device->getCurrentBufferSizeSamples();
        s.numInputChannels = device->getActiveInputChannels().countNumberOfSetBits();
        s.xruns = device->getXRunCount();

        if (deviceErrorFlag.load (std::memory_order_relaxed))
            s.lastError = "audioDeviceError: " + device->getLastError();
    }

    return s;
}

void MicCapture::audioDeviceIOCallbackWithContext (const float* const* inputChannelData, int numInputChannels,
                                                   float* const* outputChannelData, int numOutputChannels,
                                                   int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    // Real-time path: copy into the pre-allocated FIFO, bump atomics. No allocation, locks or logging.
    for (int ch = 0; ch < numOutputChannels; ++ch)
        if (outputChannelData[ch] != nullptr)
            juce::FloatVectorOperations::clear (outputChannelData[ch], numSamples);

    blocksReceived.fetch_add (1, std::memory_order_relaxed);

    int start1, size1, start2, size2;
    fifo.prepareToWrite (numSamples, start1, size1, start2, size2);

    const int channels = juce::jmin (numInputChannels, maxChannels);
    for (int ch = 0; ch < maxChannels; ++ch)
    {
        const float* src = (ch < channels) ? inputChannelData[ch] : nullptr;
        float* dst = fifoStorage[(size_t) ch].data();

        if (src == nullptr)
        {
            if (size1 > 0) juce::FloatVectorOperations::clear (dst + start1, size1);
            if (size2 > 0) juce::FloatVectorOperations::clear (dst + start2, size2);
            continue;
        }

        if (size1 > 0) juce::FloatVectorOperations::copy (dst + start1, src, size1);
        if (size2 > 0) juce::FloatVectorOperations::copy (dst + start2, src + size1, size2);
    }

    fifo.finishedWrite (size1 + size2);

    if (const auto dropped = numSamples - (size1 + size2); dropped > 0)
        overflowFrames.fetch_add (dropped, std::memory_order_relaxed);
}

void MicCapture::audioDeviceError (const juce::String&)
{
    // May arrive on a device thread: only set a flag. The text is read on the message thread.
    deviceErrorFlag.store (true, std::memory_order_relaxed);
}

float MicCapture::drainAndGetPeak()
{
    int start1, size1, start2, size2;
    fifo.prepareToRead (fifo.getNumReady(), start1, size1, start2, size2);

    const auto absPeak = [] (const float* data, int n)
    {
        const auto range = juce::FloatVectorOperations::findMinAndMax (data, n);
        return juce::jmax (std::abs (range.getStart()), std::abs (range.getEnd()));
    };

    float peak = 0.0f;
    for (const auto& ch : fifoStorage)
    {
        if (size1 > 0) peak = juce::jmax (peak, absPeak (ch.data() + start1, size1));
        if (size2 > 0) peak = juce::jmax (peak, absPeak (ch.data() + start2, size2));
    }

    fifo.finishedRead (size1 + size2);
    return peak;
}
