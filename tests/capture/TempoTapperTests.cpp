#include "capture/TempoTapper.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <initializer_list>

using namespace hs;
using Catch::Matchers::WithinAbs;

namespace
{
// Taps at the given gaps, starting at t = start. Returns the time of the last tap.
double tapGaps (TempoTapper& t, double start, std::initializer_list<double> gaps)
{
    double now = start;
    t.tap (now);
    for (double g : gaps)
        t.tap (now += g);
    return now;
}
} // namespace

TEST_CASE ("Steady taps half a second apart give 120 BPM", "[tempo]")
{
    TempoTapper t;
    tapGaps (t, 0.0, { 0.5, 0.5, 0.5 });
    REQUIRE (t.bpm().has_value());
    REQUIRE_THAT (t.bpm().value_or (-1.0), WithinAbs (120.0, 1e-6));
}

TEST_CASE ("There is no tempo before two taps", "[tempo][edge]")
{
    TempoTapper t;
    REQUIRE_FALSE (t.bpm().has_value());
    t.tap (1.0);
    REQUIRE_FALSE (t.bpm().has_value());
}

TEST_CASE ("Jittery taps are averaged", "[tempo]")
{
    TempoTapper t;
    tapGaps (t, 0.0, { 0.49, 0.51, 0.48, 0.52 });
    REQUIRE_THAT (t.bpm().value_or (-1.0), WithinAbs (120.0, 0.01));
}

TEST_CASE ("A badly late tap is ignored as an outlier", "[tempo]")
{
    TempoTapper t;
    tapGaps (t, 0.0, { 0.5, 0.5, 0.9, 0.5, 0.5 });
    REQUIRE_THAT (t.bpm().value_or (-1.0), WithinAbs (120.0, 1e-6));
}

TEST_CASE ("Only the most recent intervals count, so a new tempo takes over", "[tempo]")
{
    TempoTapper t;
    const double end = tapGaps (t, 0.0, { 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0 }); // 60 BPM
    tapGaps (t, end + 0.5, { 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5 });               // 8 more intervals at 0.5
    REQUIRE_THAT (t.bpm().value_or (-1.0), WithinAbs (120.0, 1e-6));
}

TEST_CASE ("A long pause starts a fresh tap sequence", "[tempo]")
{
    TempoTapper t;
    const double end = tapGaps (t, 0.0, { 0.5, 0.5, 0.5 });
    tapGaps (t, end + 3.0, { 1.0, 1.0 });
    REQUIRE_THAT (t.bpm().value_or (-1.0), WithinAbs (60.0, 1e-6));
}

TEST_CASE ("Tapped tempo is clamped to 40-240 BPM", "[tempo][edge]")
{
    TempoTapper fast;
    tapGaps (fast, 0.0, { 0.1, 0.1, 0.1 });
    REQUIRE_THAT (fast.bpm().value_or (-1.0), WithinAbs (240.0, 1e-6));

    TempoTapper slow;
    tapGaps (slow, 0.0, { 1.9, 1.9 });
    REQUIRE_THAT (slow.bpm().value_or (-1.0), WithinAbs (40.0, 1e-6));
}

TEST_CASE ("A typed tempo is clamped and is replaced by later taps", "[tempo]")
{
    TempoTapper t;
    t.setManualBpm (97.0);
    REQUIRE_THAT (t.bpm().value_or (-1.0), WithinAbs (97.0, 1e-9));

    t.setManualBpm (1000.0);
    REQUIRE_THAT (t.bpm().value_or (-1.0), WithinAbs (240.0, 1e-9));

    tapGaps (t, 10.0, { 0.5, 0.5 });
    REQUIRE_THAT (t.bpm().value_or (-1.0), WithinAbs (120.0, 1e-6));
}

TEST_CASE ("reset clears taps and typed tempo", "[tempo]")
{
    TempoTapper t;
    tapGaps (t, 0.0, { 0.5, 0.5 });
    t.setManualBpm (90.0);
    t.reset();
    REQUIRE_FALSE (t.bpm().has_value());
}
