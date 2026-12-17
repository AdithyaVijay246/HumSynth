#pragma once

#include <cmath>
#include <cstddef>
#include <random>
#include <utility>
#include <vector>

namespace hs::test
{

inline constexpr double twoPi = 6.283185307179586;

// Sum of harmonics of f0: each pair is (harmonic number, amplitude).
inline std::vector<float> harmonicTone (double f0Hz, double sampleRate, double seconds,
                                        const std::vector<std::pair<int, double>>& partials)
{
    std::vector<float> out (static_cast<std::size_t> (seconds * sampleRate));
    for (std::size_t i = 0; i < out.size(); ++i)
    {
        double v = 0.0;
        for (auto [n, amp] : partials)
            v += amp * std::sin (twoPi * f0Hz * n * static_cast<double> (i) / sampleRate);
        out[i] = static_cast<float> (v);
    }
    return out;
}

inline std::vector<float> sine (double f0Hz, double sampleRate, double seconds, double amp = 0.5)
{
    return harmonicTone (f0Hz, sampleRate, seconds, { { 1, amp } });
}

inline std::vector<float> whiteNoise (double sampleRate, double seconds, float amp, unsigned seed)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> dist (-amp, amp);
    std::vector<float> out (static_cast<std::size_t> (seconds * sampleRate));
    for (auto& s : out)
        s = dist (rng);
    return out;
}

inline double centsBetween (double f, double target)
{
    return 1200.0 * std::log2 (f / target);
}

} // namespace hs::test
