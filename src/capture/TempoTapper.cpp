#include "capture/TempoTapper.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace hs
{

TempoTapper::TempoTapper (TempoTapperConfig c) : config (c) {}

void TempoTapper::tap (double timeSec)
{
    if (lastTap.has_value())
    {
        const double gap = timeSec - *lastTap;
        if (gap > config.resetAfterSec || gap <= 0.0)
        {
            intervals.clear();
        }
        else
        {
            intervals.push_back (gap);
            while (intervals.size() > static_cast<std::size_t> (std::max (1, config.maxIntervals)))
                intervals.pop_front();
            manualBpm.reset();
        }
    }
    lastTap = timeSec;
}

void TempoTapper::setManualBpm (double bpm)
{
    manualBpm = std::clamp (bpm, config.minBpm, config.maxBpm);
    intervals.clear();
    lastTap.reset();
}

void TempoTapper::reset()
{
    manualBpm.reset();
    intervals.clear();
    lastTap.reset();
}

std::optional<double> TempoTapper::bpm() const
{
    if (manualBpm.has_value())
        return manualBpm;
    if (intervals.empty())
        return std::nullopt;

    std::vector<double> sorted (intervals.begin(), intervals.end());
    std::sort (sorted.begin(), sorted.end());
    const auto mid = sorted.size() / 2;
    const double median = sorted.size() % 2 != 0 ? sorted[mid] : 0.5 * (sorted[mid - 1] + sorted[mid]);

    double sum = 0.0;
    int count = 0;
    for (double gap : intervals)
    {
        if (std::abs (gap - median) <= config.outlierRatio * median)
        {
            sum += gap;
            ++count;
        }
    }
    const double meanGap = count > 0 ? sum / count : median;
    return std::clamp (60.0 / meanGap, config.minBpm, config.maxBpm);
}

} // namespace hs
