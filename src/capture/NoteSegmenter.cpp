#include "capture/NoteSegmenter.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace hs
{
namespace
{
// Pitch in fractional MIDI notes, so cents are just differences * 100.
double hzToMidi (double hz) { return 69.0 + 12.0 * std::log2 (hz / 440.0); }

double median (std::vector<double> values)
{
    const auto mid = values.size() / 2;
    std::nth_element (values.begin(), values.begin() + static_cast<std::ptrdiff_t> (mid), values.end());
    const double upper = values[mid];
    if (values.size() % 2 != 0)
        return upper;
    const double lower = *std::max_element (values.begin(), values.begin() + static_cast<std::ptrdiff_t> (mid));
    return 0.5 * (lower + upper);
}
} // namespace

NoteSegmenter::NoteSegmenter (SegmenterConfig c) : config (c) {}

std::vector<RawNote> NoteSegmenter::segment (const std::vector<PitchFrame>& frames, double hopSec) const
{
    const std::size_t n = frames.size();
    const auto stable = static_cast<std::size_t> (std::max (1, config.stableFrames));
    const double band = config.stableBandCents / 100.0;   // in semitones
    const double change = config.changeCents / 100.0;

    std::vector<double> pitch (n, 0.0);
    for (std::size_t i = 0; i < n; ++i)
        if (frames[i].voiced && frames[i].f0Hz > 0.0f)
            pitch[i] = hzToMidi (frames[i].f0Hz);

    const auto isVoiced = [&] (std::size_t i) { return pitch[i] != 0.0; };

    // True if frames [i, i + stable) are voiced and within the band of each other.
    const auto stableRunAt = [&] (std::size_t i) {
        if (i + stable > n)
            return false;
        double lo = 1e9, hi = -1e9;
        for (std::size_t k = i; k < i + stable; ++k)
        {
            if (! isVoiced (k))
                return false;
            lo = std::min (lo, pitch[k]);
            hi = std::max (hi, pitch[k]);
        }
        return hi - lo <= band;
    };

    std::vector<RawNote> notes;

    std::size_t noteStart = 0, lastVoiced = 0;
    std::vector<double> notePitches;   // in-band pitches only, for the median
    bool inNote = false;

    const auto closeNote = [&] {
        RawNote note;
        note.startSec = frames[noteStart].timeSec;
        note.durationSec = frames[lastVoiced].timeSec + hopSec - note.startSec;
        const double m = median (notePitches);
        note.midiNote = static_cast<int> (std::lround (m));
        note.centsOffset = static_cast<float> ((m - note.midiNote) * 100.0);
        if (note.durationSec + 1e-9 >= config.minNoteSec)
            notes.push_back (note);
        inNote = false;
        notePitches.clear();
    };

    const auto openNote = [&] (std::size_t i) {
        inNote = true;
        noteStart = lastVoiced = i;
        notePitches.assign (1, pitch[i]);
    };

    std::size_t unvoicedRun = 0;
    for (std::size_t i = 0; i < n; ++i)
    {
        if (! inNote)
        {
            if (stableRunAt (i))
                openNote (i);
            continue;
        }

        if (! isVoiced (i))
        {
            if (++unvoicedRun >= static_cast<std::size_t> (std::max (1, config.releaseFrames)))
            {
                closeNote();
                unvoicedRun = 0;
            }
            continue;
        }
        unvoicedRun = 0;

        const double reference = median (notePitches);
        if (std::abs (pitch[i] - reference) > change)
        {
            // A new held pitch starts a new note; a lone stray frame (an octave
            // error, a crack) only extends the current one.
            bool held = stableRunAt (i);
            for (std::size_t k = i; held && k < i + stable; ++k)
                held = std::abs (pitch[k] - reference) > change;

            if (held)
            {
                closeNote();
                openNote (i);
            }
            else
            {
                lastVoiced = i;
            }
            continue;
        }

        notePitches.push_back (pitch[i]);
        lastVoiced = i;
    }

    if (inNote)
        closeNote();

    return notes;
}

} // namespace hs
