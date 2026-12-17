#pragma once

#include <deque>
#include <optional>

namespace hs
{

struct TempoTapperConfig
{
    int maxIntervals = 8;        // average over the last N tap intervals
    double minBpm = 40.0;
    double maxBpm = 240.0;
    double outlierRatio = 0.25;  // intervals more than 25% off the median are ignored
    double resetAfterSec = 2.0;  // a longer pause starts a new tap sequence
};

// Tap tempo (architecture §3.2). Message thread only.
class TempoTapper
{
public:
    explicit TempoTapper (TempoTapperConfig config = {});

    void tap (double timeSec);
    void setManualBpm (double bpm); // typed value, clamped; replaced by the next tapped tempo
    void reset();

    std::optional<double> bpm() const;

private:
    TempoTapperConfig config;
    std::optional<double> lastTap;
    std::deque<double> intervals;
    std::optional<double> manualBpm;
};

} // namespace hs
