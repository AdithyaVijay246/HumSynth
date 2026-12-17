#pragma once

#include "capture/PitchTracker.h"

#include <vector>

namespace hs
{

// A note as hummed, before quantizing or scale-snapping (architecture §3.2).
struct RawNote
{
    double startSec = 0.0;
    double durationSec = 0.0;
    int midiNote = 0;         // nearest MIDI note to the note's median f0
    float centsOffset = 0.0f; // median f0 minus midiNote, in cents (kept for pitch-bend later)
};

struct SegmenterConfig
{
    int stableFrames = 3;          // consecutive frames that must agree to start or change a note
    double stableBandCents = 50.0; // "agree" = within this many cents of each other
    double changeCents = 70.0;     // a held pitch this far from the note starts a new note
    int releaseFrames = 3;         // consecutive unvoiced frames that end a note
    double minNoteSec = 0.07;      // shorter notes are glitches and are dropped (§3.2: 60-80 ms)
};

class NoteSegmenter
{
public:
    explicit NoteSegmenter (SegmenterConfig config = {});

    // frames must be evenly spaced by hopSec, as PitchTracker produces them.
    std::vector<RawNote> segment (const std::vector<PitchFrame>& frames, double hopSec) const;

private:
    SegmenterConfig config;
};

} // namespace hs
