#pragma once

#include "model/TakeModel.h"

#include <vector>

namespace hs
{

struct PipelineSettings
{
    double bpm = 120.0;
    int divisionsPerBeat = 4;
    double quantizeStrength = 1.0;
    bool clickWasOn = false; // beat 1 = record start if the user hummed to the click, else the first note
};

// Mono hum in, finished take out: YIN, then NoteSegmenter, then
// RhythmQuantizer (architecture §4 steps 1-4, melody mode). Runs on a
// background thread after the user presses Stop.
TakeModel analyseTake (const std::vector<float>& mono, double sampleRate, const PipelineSettings& settings);

} // namespace hs
