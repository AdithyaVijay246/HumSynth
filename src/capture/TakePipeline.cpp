#include "capture/TakePipeline.h"

#include "capture/NoteSegmenter.h"
#include "capture/RhythmQuantizer.h"
#include "capture/YinPitchTracker.h"

namespace hs
{

TakeModel analyseTake (const std::vector<float>& mono, double sampleRate, const PipelineSettings& settings)
{
    TakeSettings takeSettings;
    takeSettings.bpm = settings.bpm;
    takeSettings.divisionsPerBeat = settings.divisionsPerBeat;
    takeSettings.quantizeStrength = settings.quantizeStrength;

    const YinConfig yin;
    const auto frames = YinPitchTracker (yin).analyse (mono.data(), mono.size(), sampleRate);
    const auto rawNotes = NoteSegmenter{}.segment (frames, yin.hopSec);

    QuantizeSettings q;
    q.bpm = settings.bpm;
    q.divisionsPerBeat = settings.divisionsPerBeat;
    q.strength = settings.quantizeStrength;
    q.originSec = (settings.clickWasOn || rawNotes.empty()) ? 0.0 : rawNotes.front().startSec;

    return TakeModel (RhythmQuantizer{}.quantize (rawNotes, q), takeSettings);
}

} // namespace hs
