#pragma once

#include "capture/TakeRecorder.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <atomic>
#include <memory>

namespace hs
{

// Opens the OS microphone from inside the plugin (architecture §9.4, v0.4),
// ported from Phase 0 Spike E. Uses AudioIODeviceType/AudioIODevice directly:
// AudioDeviceManager would open default devices, output included, as a side
// effect. Nothing touches an audio device until the user clicks.
//
// Every method except the atomic getters is message-thread only. The device
// callback only writes into the TakeRecorder and updates a peak atomic.
class MicDevice final : private juce::AudioIODeviceCallback
{
public:
    explicit MicDevice (TakeRecorder& recorder);
    ~MicDevice() override;

    // Creates and scans the device types. Only on a user action.
    juce::StringArray scanDeviceTypes();
    bool hasScanned() const noexcept { return ! types.isEmpty(); }
    juce::StringArray inputDeviceNames (const juce::String& typeName) const;

    // Opens the input, prepares the recorder for maxSeconds and starts the
    // device. Returns an empty string on success, otherwise the error text.
    juce::String open (const juce::String& typeName, const juce::String& deviceName, double maxSeconds);
    void close();
    bool isOpen() const noexcept { return device != nullptr; }

    // Highest absolute sample since the last call (for the level meter).
    float takePeak() noexcept { return peak.exchange (0.0f, std::memory_order_relaxed); }
    bool hadDeviceError() const noexcept { return deviceError.load (std::memory_order_relaxed); }
    juce::String lastDeviceError() const { return device != nullptr ? device->getLastError() : juce::String(); }

private:
    void audioDeviceIOCallbackWithContext (const float* const* inputs, int numInputs,
                                           float* const* outputs, int numOutputs,
                                           int numSamples, const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override {}
    void audioDeviceStopped() override {}
    void audioDeviceError (const juce::String&) override { deviceError.store (true, std::memory_order_relaxed); }

    juce::AudioIODeviceType* findType (const juce::String& typeName) const;

    TakeRecorder& recorder;
    juce::OwnedArray<juce::AudioIODeviceType> types;
    std::unique_ptr<juce::AudioIODevice> device;
    std::atomic<float> peak { 0.0f };
    std::atomic<bool> deviceError { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MicDevice)
};

} // namespace hs
