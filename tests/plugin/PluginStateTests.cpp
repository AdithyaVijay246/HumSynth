#include "plugin/PluginState.h"

#include <juce_data_structures/juce_data_structures.h>

#include <catch2/catch_test_macros.hpp>

using namespace hs;

namespace
{
PluginState sampleState()
{
    NoteEvent n;
    n.startTick = 960;
    n.durationTick = 480;
    n.pitch = 62;
    n.centsOffset = 7.5f;

    PluginState s;
    s.settings.bpm = 101.0;
    s.settings.divisionsPerBeat = 2;
    s.settings.quantizeStrength = 0.6;
    s.clickOn = true;
    s.micDeviceType = "Windows Audio";
    s.micDeviceName = "Microphone Array (Realtek(R) Audio)";
    s.take = TakeModel ({ n }, s.settings);
    return s;
}

std::optional<PluginState> roundTrip (const juce::ValueTree& tree)
{
    juce::MemoryOutputStream out;
    tree.writeToStream (out);
    return readPluginState (out.getData(), out.getDataSize());
}

// The saved form, decoded, so tests can tamper with single fields.
juce::ValueTree savedTree (const PluginState& s)
{
    const auto block = writePluginState (s);
    return juce::ValueTree::readFromData (block.getData(), block.getSize());
}
} // namespace

TEST_CASE ("Plugin state round-trips every field", "[state]")
{
    const auto state = sampleState();
    const auto block = writePluginState (state);
    const auto restored = readPluginState (block.getData(), block.getSize());

    REQUIRE (restored.has_value());
    CHECK (*restored == state);
}

TEST_CASE ("Saved state carries its schema version", "[state]")
{
    const auto tree = savedTree (sampleState());
    REQUIRE (tree.isValid());
    CHECK (static_cast<int> (tree.getProperty ("schemaVersion")) == PluginState::schemaVersion);
}

TEST_CASE ("State from a newer schema version is rejected", "[state][edge]")
{
    auto tree = savedTree (sampleState());
    REQUIRE (tree.isValid());
    tree.setProperty ("schemaVersion", PluginState::schemaVersion + 1, nullptr);
    CHECK_FALSE (roundTrip (tree).has_value());
}

TEST_CASE ("Empty or foreign data is rejected", "[state][edge]")
{
    CHECK_FALSE (readPluginState (nullptr, 0).has_value());

    const char junk[] = "not a humsynth state";
    CHECK_FALSE (readPluginState (junk, sizeof (junk)).has_value());

    CHECK_FALSE (roundTrip (juce::ValueTree ("SomeOtherPlugin")).has_value());
}

TEST_CASE ("A corrupt take is dropped but the settings survive", "[state][edge]")
{
    auto tree = savedTree (sampleState());
    REQUIRE (tree.isValid());
    juce::MemoryBlock garbage ("xx", 2);
    tree.setProperty ("take", garbage, nullptr);

    const auto restored = roundTrip (tree);
    REQUIRE (restored.has_value());
    CHECK (restored->take.notes().empty());
    CHECK (restored->settings.bpm == 101.0);
    CHECK (restored->micDeviceName == "Microphone Array (Realtek(R) Audio)");
}

TEST_CASE ("Out-of-range settings are clamped on load", "[state][edge]")
{
    auto tree = savedTree (sampleState());
    REQUIRE (tree.isValid());
    tree.setProperty ("bpm", 1000.0, nullptr);
    tree.setProperty ("divisionsPerBeat", 0, nullptr);
    tree.setProperty ("quantizeStrength", 2.5, nullptr);

    const auto restored = roundTrip (tree);
    REQUIRE (restored.has_value());
    CHECK (restored->settings.bpm == 240.0);
    CHECK (restored->settings.divisionsPerBeat == 1);
    CHECK (restored->settings.quantizeStrength == 1.0);
}

TEST_CASE ("A default state round-trips", "[state][edge]")
{
    const PluginState state;
    const auto block = writePluginState (state);
    const auto restored = readPluginState (block.getData(), block.getSize());
    REQUIRE (restored.has_value());
    CHECK (*restored == state);
}
