#pragma once

#include <atomic>
#include <cstddef>
#include <vector>

namespace hs
{

// Holds the raw hum while the user records (architecture §5, v0.4).
// prepare(), start(), stop() and samples() run on the message thread.
// write() runs on the audio device's callback thread: it never allocates,
// locks or blocks, it only copies into the buffer prepare() allocated.
// Preconditions: call prepare() only while the device is stopped (it
// reallocates the buffer), and start() only while not recording (it resets
// the write position the callback owns).
class TakeRecorder
{
public:
    void prepare (double sampleRate, double maxSeconds);

    void start();   // discards any previous take
    void stop();

    // Device callback. Downmixes to mono. Ignored unless recording.
    void write (const float* const* channels, int numChannels, int numSamples) noexcept;

    bool isRecording() const noexcept { return recording.load (std::memory_order_acquire); }
    bool overflowed() const noexcept { return overflow.load (std::memory_order_acquire); }
    std::size_t capacity() const noexcept { return buffer.size(); }
    std::size_t numRecorded() const noexcept { return written.load (std::memory_order_acquire); }
    double sampleRate() const noexcept { return rate; }
    double recordedSeconds() const noexcept;

    // Copy of what's been recorded so far.
    std::vector<float> samples() const;

private:
    std::vector<float> buffer;
    double rate = 0.0;
    std::atomic<std::size_t> written { 0 };
    std::atomic<bool> recording { false };
    std::atomic<bool> overflow { false };
};

} // namespace hs
