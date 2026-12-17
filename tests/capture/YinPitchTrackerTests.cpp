#include "capture/YinPitchTracker.h"
#include "support/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>

using namespace hs;
using Catch::Matchers::WithinAbs;

TEST_CASE ("YIN finds the pitch of pure sines within 10 cents", "[yin]")
{
    const double sampleRate = GENERATE (44100.0, 48000.0);
    const double f0 = GENERATE (110.0, 220.0, 440.0);
    CAPTURE (sampleRate, f0);

    const auto signal = test::sine (f0, sampleRate, 0.5);
    const auto frames = YinPitchTracker{}.analyse (signal.data(), signal.size(), sampleRate);

    REQUIRE (frames.size() > 10);
    for (const auto& fr : frames)
    {
        REQUIRE (fr.voiced);
        REQUIRE_THAT (test::centsBetween (fr.f0Hz, f0), WithinAbs (0.0, 10.0));
        REQUIRE (fr.confidence > 0.8f);
    }
}

TEST_CASE ("YIN reports the fundamental, not the octave, when the 2nd harmonic is strongest", "[yin]")
{
    // Hum-like: weak fundamental, dominant 2nd harmonic. A naive peak picker
    // would say 300 Hz.
    const double sampleRate = 48000.0;
    const auto signal = test::harmonicTone (150.0, sampleRate, 0.5,
                                            { { 1, 0.3 }, { 2, 1.0 }, { 3, 0.5 }, { 4, 0.2 } });
    const auto frames = YinPitchTracker{}.analyse (signal.data(), signal.size(), sampleRate);

    REQUIRE (frames.size() > 10);
    for (const auto& fr : frames)
    {
        REQUIRE (fr.voiced);
        REQUIRE_THAT (test::centsBetween (fr.f0Hz, 150.0), WithinAbs (0.0, 10.0));
    }
}

TEST_CASE ("YIN marks silence as unvoiced with zero f0", "[yin]")
{
    const std::vector<float> silence (24000, 0.0f);
    const auto frames = YinPitchTracker{}.analyse (silence.data(), silence.size(), 48000.0);

    REQUIRE (frames.size() > 10);
    for (const auto& fr : frames)
    {
        REQUIRE_FALSE (fr.voiced);
        REQUIRE (fr.f0Hz == 0.0f);
        REQUIRE (fr.rms == 0.0f);
    }
}

TEST_CASE ("YIN marks white noise as (almost entirely) unvoiced", "[yin]")
{
    const auto noise = test::whiteNoise (48000.0, 0.5, 0.3f, 1234u);
    const auto frames = YinPitchTracker{}.analyse (noise.data(), noise.size(), 48000.0);

    REQUIRE (frames.size() > 10);
    std::size_t voiced = 0;
    for (const auto& fr : frames)
        voiced += fr.voiced ? 1 : 0;
    REQUIRE (voiced * 10 <= frames.size()); // at most 10% false positives
}

TEST_CASE ("YIN frames are spaced by the hop and report the window RMS", "[yin]")
{
    const double sampleRate = 48000.0;
    const auto signal = test::sine (220.0, sampleRate, 0.5, 0.5);
    const auto frames = YinPitchTracker{}.analyse (signal.data(), signal.size(), sampleRate);

    REQUIRE (frames.size() > 10);
    REQUIRE_THAT (frames[0].timeSec, WithinAbs (0.0, 1e-9));
    for (std::size_t i = 1; i < frames.size(); ++i)
        REQUIRE_THAT (frames[i].timeSec - frames[i - 1].timeSec, WithinAbs (0.010, 1.0 / sampleRate));

    // RMS of a sine with amplitude A is A / sqrt(2).
    REQUIRE_THAT (frames[0].rms, WithinAbs (0.5 / std::sqrt (2.0), 0.01));
}

TEST_CASE ("YIN returns no frames for a buffer shorter than one analysis window", "[yin][edge]")
{
    const std::vector<float> tiny (100, 0.1f);
    REQUIRE (YinPitchTracker{}.analyse (tiny.data(), tiny.size(), 48000.0).empty());
    REQUIRE (YinPitchTracker{}.analyse (nullptr, 0, 48000.0).empty());
}
