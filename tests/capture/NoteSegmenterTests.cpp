#include "capture/NoteSegmenter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>

using namespace hs;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double hop = 0.010;

double midiToHz (double midi) { return 440.0 * std::pow (2.0, (midi - 69.0) / 12.0); }

// Builds an evenly spaced frame stream piece by piece.
struct FrameStream
{
    std::vector<PitchFrame> frames;

    FrameStream& voiced (double hz, int count)
    {
        for (int i = 0; i < count; ++i)
            push (true, static_cast<float> (hz));
        return *this;
    }

    FrameStream& unvoiced (int count)
    {
        for (int i = 0; i < count; ++i)
            push (false, 0.0f);
        return *this;
    }

    void push (bool isVoiced, float hz)
    {
        PitchFrame f;
        f.timeSec = static_cast<double> (frames.size()) * hop;
        f.voiced = isVoiced;
        f.f0Hz = hz;
        f.confidence = isVoiced ? 0.95f : 0.1f;
        f.rms = isVoiced ? 0.2f : 0.0f;
        frames.push_back (f);
    }
};
} // namespace

TEST_CASE ("A steady hum between silences becomes one note", "[segmenter]")
{
    const auto fs = FrameStream{}.unvoiced (10).voiced (440.0, 50).unvoiced (10).frames;
    const auto notes = NoteSegmenter{}.segment (fs, hop);

    REQUIRE (notes.size() == 1);
    CHECK (notes[0].midiNote == 69);
    CHECK_THAT (notes[0].startSec, WithinAbs (0.10, hop));
    CHECK_THAT (notes[0].durationSec, WithinAbs (0.50, hop));
    CHECK_THAT (notes[0].centsOffset, WithinAbs (0.0, 1.0));
}

TEST_CASE ("Notes separated by silence are split", "[segmenter]")
{
    const auto fs = FrameStream{}.voiced (midiToHz (57), 30).unvoiced (10).voiced (midiToHz (64), 30).frames;
    const auto notes = NoteSegmenter{}.segment (fs, hop);

    REQUIRE (notes.size() == 2);
    CHECK (notes[0].midiNote == 57);
    CHECK (notes[1].midiNote == 64);
    CHECK_THAT (notes[1].startSec, WithinAbs (0.40, hop));
}

TEST_CASE ("A legato pitch change with no gap starts a new note", "[segmenter]")
{
    const auto fs = FrameStream{}.voiced (midiToHz (60), 30).voiced (midiToHz (62), 30).frames;
    const auto notes = NoteSegmenter{}.segment (fs, hop);

    REQUIRE (notes.size() == 2);
    CHECK (notes[0].midiNote == 60);
    CHECK (notes[1].midiNote == 62);
    // The boundary is where the new pitch began, not where it was confirmed.
    CHECK_THAT (notes[1].startSec, WithinAbs (0.30, hop));
    CHECK_THAT (notes[0].durationSec, WithinAbs (0.30, hop));
}

TEST_CASE ("Blips shorter than the minimum note length are dropped", "[segmenter]")
{
    const auto fs = FrameStream{}.unvoiced (5).voiced (440.0, 5).unvoiced (5).frames; // 50 ms
    REQUIRE (NoteSegmenter{}.segment (fs, hop).empty());
}

TEST_CASE ("One octave-error frame inside a note doesn't split it", "[segmenter]")
{
    const auto fs = FrameStream{}.voiced (440.0, 20).voiced (880.0, 1).voiced (440.0, 20).frames;
    const auto notes = NoteSegmenter{}.segment (fs, hop);

    REQUIRE (notes.size() == 1);
    CHECK (notes[0].midiNote == 69);
    CHECK_THAT (notes[0].durationSec, WithinAbs (0.41, hop));
}

TEST_CASE ("Light vibrato stays one note and its median pitch is used", "[segmenter]")
{
    FrameStream s;
    for (int i = 0; i < 40; ++i)
        s.voiced (440.0 * std::pow (2.0, ((i % 2) ? 20.0 : -20.0) / 1200.0), 1);
    const auto notes = NoteSegmenter{}.segment (s.frames, hop);

    REQUIRE (notes.size() == 1);
    CHECK (notes[0].midiNote == 69);
    CHECK_THAT (notes[0].centsOffset, WithinAbs (0.0, 21.0));
}

TEST_CASE ("The cents offset from the nearest note is kept", "[segmenter]")
{
    const auto fs = FrameStream{}.voiced (446.0, 30).frames;
    const auto notes = NoteSegmenter{}.segment (fs, hop);

    REQUIRE (notes.size() == 1);
    CHECK (notes[0].midiNote == 69);
    CHECK_THAT (notes[0].centsOffset, WithinAbs (1200.0 * std::log2 (446.0 / 440.0), 0.5));
}

TEST_CASE ("A short breathy dropout inside a note doesn't end it", "[segmenter]")
{
    const auto fs = FrameStream{}.voiced (440.0, 20).unvoiced (2).voiced (440.0, 20).frames;
    REQUIRE (NoteSegmenter{}.segment (fs, hop).size() == 1);
}

TEST_CASE ("A note still sounding at the end of the take is closed there", "[segmenter][edge]")
{
    const auto fs = FrameStream{}.unvoiced (5).voiced (440.0, 30).frames;
    const auto notes = NoteSegmenter{}.segment (fs, hop);

    REQUIRE (notes.size() == 1);
    CHECK_THAT (notes[0].startSec + notes[0].durationSec, WithinAbs (0.35, hop));
}

TEST_CASE ("No frames, or only silence, gives no notes", "[segmenter][edge]")
{
    REQUIRE (NoteSegmenter{}.segment ({}, hop).empty());
    REQUIRE (NoteSegmenter{}.segment (FrameStream{}.unvoiced (50).frames, hop).empty());
}
