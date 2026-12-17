#include "capture/TakePipeline.h"
#include "support/Signals.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>

using namespace hs;

namespace
{
constexpr double sr = 48000.0;

double midiToHz (int midi) { return 440.0 * std::pow (2.0, (midi - 69) / 12.0); }

void appendSilence (std::vector<float>& out, double seconds)
{
    out.insert (out.end(), static_cast<std::size_t> (seconds * sr), 0.0f);
}

void appendHum (std::vector<float>& out, int midi, double seconds)
{
    // Hum-like: weak fundamental, strong 2nd harmonic, quiet overall.
    const auto tone = test::harmonicTone (midiToHz (midi), sr, seconds, { { 1, 0.08 }, { 2, 0.2 }, { 3, 0.06 } });
    out.insert (out.end(), tone.begin(), tone.end());
}

// C4 D4 E4, one beat each at 120 BPM (0.45 s hum + 0.05 s breath), after 0.3 s of silence.
std::vector<float> threeNoteHum()
{
    std::vector<float> s;
    appendSilence (s, 0.3);
    for (int midi : { 60, 62, 64 })
    {
        appendHum (s, midi, 0.45);
        appendSilence (s, 0.05);
    }
    appendSilence (s, 0.3);
    return s;
}
} // namespace

TEST_CASE ("A hummed melody becomes the right notes on the beat (click off)", "[pipeline]")
{
    PipelineSettings settings; // 120 BPM, 1/16, full strength, click off
    const auto take = analyseTake (threeNoteHum(), sr, settings);

    REQUIRE (take.notes().size() == 3);
    CHECK (take.notes()[0].pitch == 60);
    CHECK (take.notes()[1].pitch == 62);
    CHECK (take.notes()[2].pitch == 64);

    // Beat 1 is the first note, so the notes land on beats 1, 2 and 3.
    CHECK (take.notes()[0].startTick == 0);
    CHECK (take.notes()[1].startTick == 960);
    CHECK (take.notes()[2].startTick == 1920);

    CHECK (take.settings().bpm == 120.0);
    CHECK (take.settings().divisionsPerBeat == 4);
    CHECK (take.settings().quantizeStrength == 1.0);
}

TEST_CASE ("With the click on, timing is measured from record start", "[pipeline]")
{
    PipelineSettings settings;
    settings.clickWasOn = true;
    const auto take = analyseTake (threeNoteHum(), sr, settings);

    REQUIRE (take.notes().size() == 3);
    // 0.3 s lead-in = 576 ticks, snapped to the nearest 1/16 (480).
    CHECK (take.notes()[0].startTick == 480);
    CHECK (take.notes()[1].startTick == 1440);
    CHECK (take.notes()[2].startTick == 2400);
}

TEST_CASE ("A silent take gives an empty take with the settings kept", "[pipeline][edge]")
{
    PipelineSettings settings;
    settings.bpm = 90.0;
    const auto take = analyseTake (std::vector<float> (48000, 0.0f), sr, settings);
    CHECK (take.notes().empty());
    CHECK (take.settings().bpm == 90.0);
}

TEST_CASE ("An empty recording doesn't crash", "[pipeline][edge]")
{
    CHECK (analyseTake ({}, sr, {}).notes().empty());
}
