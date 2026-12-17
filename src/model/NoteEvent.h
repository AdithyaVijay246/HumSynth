#pragma once

#include <cstdint>

namespace hs
{

inline constexpr int ticksPerQuarter = 960;

// One note of a take, in musical time (architecture §3.5).
struct NoteEvent
{
    std::int64_t startTick = 0;
    std::int64_t durationTick = 0;
    int pitch = 60;             // MIDI note number
    int velocity = 100;
    float centsOffset = 0.0f;   // hummed pitch minus `pitch`, kept for later pitch-bend use
    int chordGroupId = -1;      // -1 = not part of a chord (Phase 2 fills this in)

    bool operator== (const NoteEvent&) const = default;
};

} // namespace hs
