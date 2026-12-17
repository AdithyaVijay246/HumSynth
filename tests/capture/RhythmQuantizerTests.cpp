#include "capture/RhythmQuantizer.h"

#include <catch2/catch_test_macros.hpp>

using namespace hs;

namespace
{
RawNote note (double start, double dur, int midi = 60, float cents = 0.0f)
{
    RawNote n;
    n.startSec = start;
    n.durationSec = dur;
    n.midiNote = midi;
    n.centsOffset = cents;
    return n;
}

QuantizeSettings at120 (double strength, double origin = 0.0)
{
    QuantizeSettings s;
    s.bpm = 120.0; // one beat = 0.5 s = 960 ticks; a 1/16 = 240 ticks
    s.divisionsPerBeat = 4;
    s.strength = strength;
    s.originSec = origin;
    return s;
}
} // namespace

TEST_CASE ("Full strength snaps start and end to the 1/16 grid", "[quantize]")
{
    // 0.26 s = 499.2 ticks -> 480; end 0.50 s = 960 ticks.
    const auto out = RhythmQuantizer{}.quantize ({ note (0.26, 0.24) }, at120 (1.0));
    REQUIRE (out.size() == 1);
    CHECK (out[0].startTick == 480);
    CHECK (out[0].durationTick == 480);
}

TEST_CASE ("Zero strength keeps raw timing, converted to ticks", "[quantize]")
{
    const auto out = RhythmQuantizer{}.quantize ({ note (0.26, 0.24) }, at120 (0.0));
    REQUIRE (out.size() == 1);
    CHECK (out[0].startTick == 499);
    CHECK (out[0].durationTick == 461); // end 960 - start 499.2, rounded
}

TEST_CASE ("Half strength moves halfway to the grid", "[quantize]")
{
    const auto out = RhythmQuantizer{}.quantize ({ note (0.26, 0.24) }, at120 (0.5));
    REQUIRE (out.size() == 1);
    CHECK (out[0].startTick == 490); // 499.2 + 0.5 * (480 - 499.2) = 489.6
}

TEST_CASE ("Timing is measured from the origin", "[quantize]")
{
    const auto out = RhythmQuantizer{}.quantize ({ note (1.26, 0.24) }, at120 (1.0, 1.0));
    REQUIRE (out.size() == 1);
    CHECK (out[0].startTick == 480);
    CHECK (out[0].durationTick == 480);
}

TEST_CASE ("A very short note keeps at least one grid step at full strength", "[quantize][edge]")
{
    const auto out = RhythmQuantizer{}.quantize ({ note (0.0, 0.05) }, at120 (1.0));
    REQUIRE (out.size() == 1);
    CHECK (out[0].startTick == 0);
    CHECK (out[0].durationTick == 240);
}

TEST_CASE ("Pitch and cents pass through unchanged", "[quantize]")
{
    const auto out = RhythmQuantizer{}.quantize ({ note (0.0, 0.5, 67, -12.5f) }, at120 (1.0));
    REQUIRE (out.size() == 1);
    CHECK (out[0].pitch == 67);
    CHECK (out[0].centsOffset == -12.5f);
    CHECK (out[0].velocity == 100);
    CHECK (out[0].chordGroupId == -1);
}

TEST_CASE ("Notes that snap to the same slot are both kept and never overlap", "[quantize][edge]")
{
    // Both start within the first 1/16 slot.
    const auto out = RhythmQuantizer{}.quantize ({ note (0.00, 0.30, 60), note (0.05, 0.30, 62) }, at120 (1.0));
    REQUIRE (out.size() == 2);
    CHECK (out[0].pitch == 60);
    CHECK (out[1].pitch == 62);
    CHECK (out[1].startTick == 240);
    CHECK (out[0].startTick + out[0].durationTick <= out[1].startTick);
    CHECK (out[0].durationTick > 0);
}

TEST_CASE ("Output is in time order even if input isn't", "[quantize]")
{
    const auto out = RhythmQuantizer{}.quantize ({ note (1.0, 0.25, 64), note (0.0, 0.25, 60) }, at120 (1.0));
    REQUIRE (out.size() == 2);
    CHECK (out[0].pitch == 60);
    CHECK (out[1].pitch == 64);
}

TEST_CASE ("A note before the origin is clamped to tick 0", "[quantize][edge]")
{
    const auto out = RhythmQuantizer{}.quantize ({ note (0.9, 0.5) }, at120 (1.0, 1.0));
    REQUIRE (out.size() == 1);
    CHECK (out[0].startTick == 0);
    CHECK (out[0].durationTick > 0);
}

TEST_CASE ("No notes in gives no notes out", "[quantize][edge]")
{
    REQUIRE (RhythmQuantizer{}.quantize ({}, at120 (1.0)).empty());
}
