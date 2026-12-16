// THROWAWAY SPIKE (Phase 0, option d). TDD-exempt per AGENT_RULES.md §4. Not product code.
#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <array>
#include <atomic>
#include <vector>
#include <memory>

// Opens an OS audio input directly from inside the plugin, bypassing the host's
// audio routing. Uses AudioIODeviceType/AudioIODevice rather than AudioDeviceManager,
// because AudioDeviceManager::setCurrentAudioDeviceType() opens the type's default
// devices (output included) as a side effect.
//
// Threading: every public method except the atomic getters is message-thread only.
// The device callback only copies samples into a pre-allocated FIFO and bumps atomics.
// Nothing here touches an audio device until refreshDeviceTypes() / start() is called.
class MicCapture final : private juce::AudioIODeviceCallback
{
public:
    static constexpr int maxChannels = 2;
    static constexpr int fifoFrames = 1 << 17; // ~2.7 s at 48 kHz

    MicCapture();
    ~MicCapture() override;

    // Creates the device-type objects and scans them. Called only on a user click.
    juce::StringArray refreshDeviceTypes();
    juce::StringArray getInputDeviceNames (const juce::String& typeName) const;

    // Returns an empty string on success, otherwise the error text verbatim.
    juce::String start (const juce::String& typeName, const juce::String& inputDeviceName);
    void stop();
    bool isRunning() const noexcept { return device != nullptr; }

    struct Status
    {
        juce::String typeName, deviceName, lastError;
        double sampleRate = 0.0;
        int bufferSize = 0, numInputChannels = 0, xruns = -1;
    };

    Status getStatus() const;

    // Message thread: drains everything queued by the callback; returns its peak.
    float drainAndGetPeak();

    int getBlocksReceived() const noexcept     { return blocksReceived.load (std::memory_order_relaxed); }
    int64_t getOverflowFrames() const noexcept  { return overflowFrames.load (std::memory_order_relaxed); }
    bool hasDeviceErrorFlag() const noexcept    { return deviceErrorFlag.load (std::memory_order_relaxed); }

    // Appends to %TEMP%\HumSynthSpikeE.log. Message thread only, never from the callback.
    static void logEvent (const juce::String& message);

private:
    void audioDeviceIOCallbackWithContext (const float* const* inputChannelData, int numInputChannels,
                                           float* const* outputChannelData, int numOutputChannels,
                                           int numSamples, const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override {}
    void audioDeviceStopped() override {}
    void audioDeviceError (const juce::String&) override;

    juce::AudioIODeviceType* findType (const juce::String& typeName) const;

    juce::OwnedArray<juce::AudioIODeviceType> types;
    std::unique_ptr<juce::AudioIODevice> device;
    juce::String lastStartError;

    // Plain arrays rather than AudioBuffer: AudioBuffer's write paths set an internal
    // non-atomic isClear flag that the reader also checks, which would be a data race.
    juce::AbstractFifo fifo { fifoFrames };
    std::array<std::vector<float>, maxChannels> fifoStorage;

    std::atomic<int> blocksReceived { 0 };
    std::atomic<int64_t> overflowFrames { 0 };
    std::atomic<bool> deviceErrorFlag { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MicCapture)
};
