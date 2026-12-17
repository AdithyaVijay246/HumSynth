#pragma once

#include <cstddef>
#include <vector>

namespace hs
{

// One analysis frame of a pitch tracker's output (architecture §3.2).
struct PitchFrame
{
    double timeSec = 0.0;    // start of the frame's analysis window
    float f0Hz = 0.0f;       // estimated fundamental; 0 when unvoiced
    float confidence = 0.0f; // 0..1, higher is more periodic
    float rms = 0.0f;        // RMS of the analysis window
    bool voiced = false;
};

// Abstract so a neural tracker can replace YIN later without touching callers
// (architecture §3.2, "upgrade path").
class PitchTracker
{
public:
    virtual ~PitchTracker() = default;

    // Offline analysis of a finished, mono take (architecture §5, v0.4).
    virtual std::vector<PitchFrame> analyse (const float* samples,
                                             std::size_t numSamples,
                                             double sampleRate) const = 0;
};

} // namespace hs
