#include "capture/YinPitchTracker.h"

#include <algorithm>
#include <cmath>

namespace hs
{

YinPitchTracker::YinPitchTracker (YinConfig c) : config (c) {}

std::vector<PitchFrame> YinPitchTracker::analyse (const float* samples,
                                                  std::size_t numSamples,
                                                  double sampleRate) const
{
    std::vector<PitchFrame> frames;
    if (samples == nullptr || sampleRate <= 0.0)
        return frames;

    // Lags cover one period of the lowest and highest expected f0. The
    // integration window is as long as the longest lag, so every frame sees
    // at least one full period of the lowest note.
    const auto tauMax = static_cast<std::size_t> (std::ceil (sampleRate / config.minF0Hz));
    const auto tauMin = std::max<std::size_t> (2, static_cast<std::size_t> (sampleRate / config.maxF0Hz));
    const std::size_t window = tauMax;
    const std::size_t frameLength = window + tauMax + 1;
    const auto hop = std::max<std::size_t> (1, static_cast<std::size_t> (std::lround (config.hopSec * sampleRate)));

    if (numSamples < frameLength)
        return frames;

    std::vector<float> diff (tauMax + 1);
    std::vector<float> cmnd (tauMax + 1);

    for (std::size_t start = 0; start + frameLength <= numSamples; start += hop)
    {
        const float* x = samples + start;
        PitchFrame frame;
        frame.timeSec = static_cast<double> (start) / sampleRate;

        double energy = 0.0;
        for (std::size_t j = 0; j < window; ++j)
            energy += static_cast<double> (x[j]) * x[j];
        frame.rms = static_cast<float> (std::sqrt (energy / static_cast<double> (window)));

        if (frame.rms < config.silenceRms)
        {
            frames.push_back (frame);
            continue;
        }

        // Step 2: difference function d(tau).
        for (std::size_t tau = 1; tau <= tauMax; ++tau)
        {
            double sum = 0.0;
            for (std::size_t j = 0; j < window; ++j)
            {
                const double delta = static_cast<double> (x[j]) - x[j + tau];
                sum += delta * delta;
            }
            diff[tau] = static_cast<float> (sum);
        }

        // Step 3: cumulative mean normalised difference d'(tau).
        cmnd[0] = 1.0f;
        double running = 0.0;
        for (std::size_t tau = 1; tau <= tauMax; ++tau)
        {
            running += diff[tau];
            cmnd[tau] = running > 0.0 ? static_cast<float> (diff[tau] * static_cast<double> (tau) / running) : 1.0f;
        }

        // Step 4: first dip under the threshold, then walk down to its local minimum.
        std::size_t best = 0;
        for (std::size_t tau = tauMin; tau < tauMax; ++tau)
        {
            if (cmnd[tau] < config.threshold)
            {
                while (tau + 1 < tauMax && cmnd[tau + 1] < cmnd[tau])
                    ++tau;
                best = tau;
                break;
            }
        }

        if (best == 0)
        {
            const auto lowest = std::min_element (cmnd.begin() + static_cast<std::ptrdiff_t> (tauMin),
                                                  cmnd.begin() + static_cast<std::ptrdiff_t> (tauMax));
            frame.confidence = std::clamp (1.0f - *lowest, 0.0f, 1.0f);
            frames.push_back (frame);
            continue;
        }

        // Step 5: parabolic interpolation around the chosen lag.
        double refined = static_cast<double> (best);
        {
            const double a = cmnd[best - 1], b = cmnd[best], c = cmnd[best + 1];
            const double denom = a - 2.0 * b + c;
            if (std::abs (denom) > 1e-12)
                refined += 0.5 * (a - c) / denom;
        }

        frame.voiced = true;
        frame.f0Hz = static_cast<float> (sampleRate / refined);
        frame.confidence = std::clamp (1.0f - cmnd[best], 0.0f, 1.0f);
        frames.push_back (frame);
    }

    return frames;
}

} // namespace hs
