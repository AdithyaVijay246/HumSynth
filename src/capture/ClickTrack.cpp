#include "capture/ClickTrack.h"

#include <algorithm>
#include <cmath>

namespace hs
{
namespace
{
std::vector<float> makeClick (double sampleRate, double hz)
{
    constexpr double twoPi = 6.283185307179586;
    constexpr double peak = 0.4;
    constexpr double decaySec = 0.006;
    const auto length = static_cast<std::size_t> (ClickTrack::clickSeconds * sampleRate);

    std::vector<float> click (length);
    for (std::size_t i = 0; i < length; ++i)
    {
        const double t = static_cast<double> (i) / sampleRate;
        const double fadeOut = 1.0 - static_cast<double> (i) / static_cast<double> (length); // no step at the end
        click[i] = static_cast<float> (peak * std::exp (-t / decaySec) * fadeOut * std::cos (twoPi * hz * t));
    }
    return click;
}
} // namespace

void ClickTrack::prepare (double sampleRate)
{
    rate = sampleRate;
    normalClick = makeClick (sampleRate, normalHz);
    accentClick = makeClick (sampleRate, accentHz);
    running = false;
}

void ClickTrack::start (double bpm, int barLength)
{
    samplesPerBeat = bpm > 0.0 ? 60.0 / bpm * rate : 0.0;
    beatsPerBar = std::max (1, barLength);
    position = 0;
    running = samplesPerBeat > 0.0;
}

void ClickTrack::stop()
{
    running = false;
}

void ClickTrack::render (float* const* channels, int numChannels, int numSamples) noexcept
{
    if (! running || normalClick.empty() || channels == nullptr || numChannels <= 0 || numSamples <= 0)
        return;

    const std::int64_t blockStart = position;
    const std::int64_t blockEnd = position + numSamples;
    const auto clickLength = static_cast<std::int64_t> (normalClick.size());

    // Beats whose click overlaps this block. Beat k starts at round(k * samplesPerBeat),
    // computed from the absolute position so block size never changes the result.
    auto beat = static_cast<std::int64_t> (std::floor (static_cast<double> (std::max<std::int64_t> (0, blockStart - clickLength)) / samplesPerBeat));
    for (;; ++beat)
    {
        const auto beatStart = static_cast<std::int64_t> (std::llround (static_cast<double> (beat) * samplesPerBeat));
        if (beatStart >= blockEnd)
            break;
        if (beatStart + clickLength <= blockStart)
            continue;

        const auto& click = (beat % beatsPerBar == 0) ? accentClick : normalClick;
        const std::int64_t from = std::max (beatStart, blockStart);
        const std::int64_t to = std::min (beatStart + clickLength, blockEnd);
        for (std::int64_t s = from; s < to; ++s)
        {
            const float v = click[static_cast<std::size_t> (s - beatStart)];
            for (int c = 0; c < numChannels; ++c)
                if (channels[c] != nullptr)
                    channels[c][s - blockStart] += v;
        }
    }

    position = blockEnd;
}

} // namespace hs
