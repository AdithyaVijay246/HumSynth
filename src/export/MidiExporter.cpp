#include "export/MidiExporter.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <cmath>

namespace hs
{

std::vector<std::uint8_t> takeToMidiFile (const TakeModel& take)
{
    constexpr int channel = 1;

    juce::MidiMessageSequence track;

    const double bpm = take.settings().bpm > 0.0 ? take.settings().bpm : 120.0;
    auto tempo = juce::MidiMessage::tempoMetaEvent (static_cast<int> (std::lround (60'000'000.0 / bpm)));
    tempo.setTimeStamp (0.0);
    track.addEvent (tempo);

    auto timeSig = juce::MidiMessage::timeSignatureMetaEvent (4, 4);
    timeSig.setTimeStamp (0.0);
    track.addEvent (timeSig);

    for (const auto& n : take.notes())
    {
        const int pitch = std::clamp (n.pitch, 0, 127);
        const auto velocity = static_cast<juce::uint8> (std::clamp (n.velocity, 1, 127)); // 0 would mean note-off

        auto on = juce::MidiMessage::noteOn (channel, pitch, velocity);
        on.setTimeStamp (static_cast<double> (n.startTick));
        track.addEvent (on);

        auto off = juce::MidiMessage::noteOff (channel, pitch);
        off.setTimeStamp (static_cast<double> (n.startTick + std::max<std::int64_t> (1, n.durationTick)));
        track.addEvent (off);
    }
    track.updateMatchedPairs();

    juce::MidiFile file;
    file.setTicksPerQuarterNote (ticksPerQuarter);
    file.addTrack (track);

    juce::MemoryOutputStream out;
    file.writeTo (out, 1);
    const auto* data = static_cast<const std::uint8_t*> (out.getData());
    return { data, data + out.getDataSize() };
}

} // namespace hs
