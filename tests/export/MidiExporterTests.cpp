#include "export/MidiExporter.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace hs;
using Catch::Matchers::WithinAbs;

namespace
{
NoteEvent ev (std::int64_t start, std::int64_t dur, int pitch, int velocity = 100)
{
    NoteEvent n;
    n.startTick = start;
    n.durationTick = dur;
    n.pitch = pitch;
    n.velocity = velocity;
    return n;
}

TakeModel take (std::vector<NoteEvent> notes, double bpm = 120.0)
{
    TakeSettings s;
    s.bpm = bpm;
    return TakeModel (std::move (notes), s);
}

// Parses bytes with JUCE's own reader, independent of how they were written.
juce::MidiFile readBack (const std::vector<std::uint8_t>& bytes)
{
    juce::MidiFile file;
    juce::MemoryInputStream in (bytes.data(), bytes.size(), false);
    REQUIRE (file.readFrom (in));
    return file;
}

template <typename Pred>
std::vector<juce::MidiMessage> messagesWhere (const juce::MidiFile& f, Pred pred)
{
    std::vector<juce::MidiMessage> out;
    for (int t = 0; t < f.getNumTracks(); ++t)
        for (const auto* holder : *f.getTrack (t))
            if (pred (holder->message))
                out.push_back (holder->message);
    return out;
}

const auto isOn = [] (const juce::MidiMessage& m) { return m.isNoteOn(); };
const auto isOff = [] (const juce::MidiMessage& m) { return m.isNoteOff (false); };
const auto isTempo = [] (const juce::MidiMessage& m) { return m.isTempoMetaEvent(); };
const auto isTimeSig = [] (const juce::MidiMessage& m) { return m.isTimeSignatureMetaEvent(); };
} // namespace

TEST_CASE ("The MIDI file uses 960 ticks per quarter note", "[midi]")
{
    const auto file = readBack (takeToMidiFile (take ({ ev (0, 480, 60) })));
    CHECK (file.getTimeFormat() == ticksPerQuarter);
}

TEST_CASE ("Each note becomes a note-on and note-off at the right ticks", "[midi]")
{
    const auto file = readBack (takeToMidiFile (take ({ ev (0, 480, 60, 90), ev (480, 240, 67) })));

    const auto ons = messagesWhere (file, isOn);
    const auto offs = messagesWhere (file, isOff);
    REQUIRE (ons.size() == 2);
    REQUIRE (offs.size() == 2);

    CHECK (ons[0].getNoteNumber() == 60);
    CHECK (ons[0].getVelocity() == 90);
    CHECK (ons[0].getChannel() == 1);
    CHECK (ons[0].getTimeStamp() == 0.0);
    CHECK (ons[1].getNoteNumber() == 67);
    CHECK (ons[1].getTimeStamp() == 480.0);

    CHECK (offs[0].getNoteNumber() == 60);
    CHECK (offs[0].getTimeStamp() == 480.0);
    CHECK (offs[1].getTimeStamp() == 720.0);
}

TEST_CASE ("The take's tempo and a 4/4 time signature are at tick 0", "[midi]")
{
    const auto file = readBack (takeToMidiFile (take ({ ev (0, 480, 60) }, 97.5)));

    const auto tempos = messagesWhere (file, isTempo);
    REQUIRE (tempos.size() == 1);
    CHECK (tempos[0].getTimeStamp() == 0.0);
    CHECK_THAT (tempos[0].getTempoSecondsPerQuarterNote(), WithinAbs (60.0 / 97.5, 1e-6));

    const auto sigs = messagesWhere (file, isTimeSig);
    REQUIRE (sigs.size() == 1);
    int num = 0, den = 0;
    sigs[0].getTimeSignatureInfo (num, den);
    CHECK (num == 4);
    CHECK (den == 4);
}

TEST_CASE ("An empty take still makes a valid MIDI file", "[midi][edge]")
{
    const auto file = readBack (takeToMidiFile (TakeModel{}));
    CHECK (messagesWhere (file, isOn).empty());
}

TEST_CASE ("Out-of-range pitch and velocity are clamped to valid MIDI", "[midi][edge]")
{
    // Velocity 0 would be read as a note-off, so the floor is 1.
    const auto file = readBack (takeToMidiFile (take ({ ev (0, 240, 130, 0), ev (240, 240, -5, 200) })));

    const auto ons = messagesWhere (file, isOn);
    REQUIRE (ons.size() == 2);
    CHECK (ons[0].getNoteNumber() == 127);
    CHECK (ons[0].getVelocity() == 1);
    CHECK (ons[1].getNoteNumber() == 0);
    CHECK (ons[1].getVelocity() == 127);
}
