#include "capture/TakeRecorder.h"

#include <algorithm>
#include <cmath>

namespace hs
{

void TakeRecorder::prepare (double sampleRate, double maxSeconds)
{
    recording.store (false, std::memory_order_release);
    rate = sampleRate > 0.0 ? sampleRate : 0.0;
    const double frames = std::max (0.0, std::ceil (rate * maxSeconds));
    buffer.assign (static_cast<std::size_t> (frames), 0.0f);
    written.store (0, std::memory_order_release);
    overflow.store (false, std::memory_order_release);
}

void TakeRecorder::start()
{
    written.store (0, std::memory_order_release);
    overflow.store (false, std::memory_order_release);
    recording.store (true, std::memory_order_release);
}

void TakeRecorder::stop()
{
    recording.store (false, std::memory_order_release);
}

void TakeRecorder::write (const float* const* channels, int numChannels, int numSamples) noexcept
{
    if (! recording.load (std::memory_order_acquire) || channels == nullptr || numChannels <= 0
        || numSamples <= 0 || buffer.empty())
        return;
    for (int c = 0; c < numChannels; ++c)
        if (channels[c] == nullptr)
            return;

    // This thread is the only writer of `written`, so a relaxed load is enough.
    const std::size_t pos = written.load (std::memory_order_relaxed);
    const std::size_t space = buffer.size() - pos;
    const std::size_t n = std::min (static_cast<std::size_t> (numSamples), space);
    if (n < static_cast<std::size_t> (numSamples))
        overflow.store (true, std::memory_order_release);

    const float scale = 1.0f / static_cast<float> (numChannels);
    for (std::size_t i = 0; i < n; ++i)
    {
        float sum = 0.0f;
        for (int c = 0; c < numChannels; ++c)
            sum += channels[c][i];
        buffer[pos + i] = sum * scale;
    }
    // Publish the samples only after they're written.
    written.store (pos + n, std::memory_order_release);
}

double TakeRecorder::recordedSeconds() const noexcept
{
    return rate > 0.0 ? static_cast<double> (numRecorded()) / rate : 0.0;
}

std::vector<float> TakeRecorder::samples() const
{
    const std::size_t n = written.load (std::memory_order_acquire);
    return { buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t> (n) };
}

} // namespace hs
