#pragma once

#include "capture/NoteSegmenter.h"
#include "model/NoteEvent.h"

#include <vector>

namespace hs
{

struct QuantizeSettings
{
    double bpm = 120.0;
    int divisionsPerBeat = 4; // 4 = 1/16 notes in 4/4
    double strength = 1.0;    // 0 = keep raw timing, 1 = hard snap (architecture §3.2)
    double originSec = 0.0;   // where beat 1 sits in the recording: record start with the click on, first note without
};

// Offline pass over a finished take (architecture §3.2, §9.6).
class RhythmQuantizer
{
public:
    std::vector<NoteEvent> quantize (const std::vector<RawNote>& notes, const QuantizeSettings& settings) const;
};

} // namespace hs
