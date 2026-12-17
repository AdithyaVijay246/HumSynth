#include "capture/RhythmQuantizer.h"

#include <algorithm>
#include <cmath>

namespace hs
{

std::vector<NoteEvent> RhythmQuantizer::quantize (const std::vector<RawNote>& notes, const QuantizeSettings& settings) const
{
    std::vector<RawNote> sorted (notes);
    std::stable_sort (sorted.begin(), sorted.end(),
                      [] (const RawNote& a, const RawNote& b) { return a.startSec < b.startSec; });

    const double ticksPerSec = settings.bpm / 60.0 * ticksPerQuarter;
    const double grid = static_cast<double> (ticksPerQuarter) / std::max (1, settings.divisionsPerBeat);
    const double strength = std::clamp (settings.strength, 0.0, 1.0);

    const auto pull = [&] (double ticks) {
        const double snapped = std::round (ticks / grid) * grid;
        return ticks + strength * (snapped - ticks);
    };

    std::vector<NoteEvent> out;
    out.reserve (sorted.size());

    for (const auto& raw : sorted)
    {
        const double rawStart = (raw.startSec - settings.originSec) * ticksPerSec;
        const double rawEnd = (raw.startSec + raw.durationSec - settings.originSec) * ticksPerSec;
        // Shortest a note may become: one grid step at full strength, its own length at zero.
        const auto minLength = std::max<std::int64_t> (1, std::llround (grid * strength + (rawEnd - rawStart) * (1.0 - strength)));

        auto start = std::max<std::int64_t> (0, std::llround (pull (rawStart)));
        auto end = std::llround (pull (rawEnd));

        if (! out.empty() && start <= out.back().startTick)
            start = out.back().startTick + std::llround (grid);   // collided with the previous note: next slot
        if (end <= start)
            end = start + minLength;

        if (! out.empty())
        {
            auto& prev = out.back();
            prev.durationTick = std::min (prev.durationTick, start - prev.startTick); // monophonic: no overlap
        }

        NoteEvent ev;
        ev.startTick = start;
        ev.durationTick = end - start;
        ev.pitch = raw.midiNote;
        ev.centsOffset = raw.centsOffset;
        out.push_back (ev);
    }

    return out;
}

} // namespace hs
