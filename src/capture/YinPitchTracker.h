#pragma once

#include "capture/PitchTracker.h"

namespace hs
{

struct YinConfig
{
    double minF0Hz = 70.0;     // lowest hum we expect (low male voice)
    double maxF0Hz = 1000.0;   // highest hum we expect
    double hopSec = 0.010;     // frame spacing (architecture §3.2: 10-20 ms)
    float threshold = 0.15f;   // YIN absolute threshold on the normalised difference
    float silenceRms = 0.005f; // frames quieter than this are unvoiced (about -46 dBFS)
};

// YIN (de Cheveigné & Kawahara, 2002): difference function, cumulative mean
// normalisation, absolute threshold, parabolic interpolation.
class YinPitchTracker final : public PitchTracker
{
public:
    explicit YinPitchTracker (YinConfig config = {});

    std::vector<PitchFrame> analyse (const float* samples,
                                     std::size_t numSamples,
                                     double sampleRate) const override;

private:
    YinConfig config;
};

} // namespace hs
