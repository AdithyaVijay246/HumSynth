#include "plugin/PluginState.h"

#include <juce_data_structures/juce_data_structures.h>

#include <algorithm>

namespace hs
{
namespace
{
const juce::Identifier rootType ("HumSynthState");
const juce::Identifier schemaVersionId ("schemaVersion");
const juce::Identifier bpmId ("bpm");
const juce::Identifier divisionsId ("divisionsPerBeat");
const juce::Identifier strengthId ("quantizeStrength");
const juce::Identifier clickOnId ("clickOn");
const juce::Identifier micTypeId ("micDeviceType");
const juce::Identifier micNameId ("micDeviceName");
const juce::Identifier takeId ("take");

// Same limits the UI and TempoTapper use.
constexpr double minBpm = 40.0, maxBpm = 240.0;
constexpr int minDivisions = 1, maxDivisions = 16;
} // namespace

juce::MemoryBlock writePluginState (const PluginState& state)
{
    juce::ValueTree tree (rootType);
    tree.setProperty (schemaVersionId, PluginState::schemaVersion, nullptr);
    tree.setProperty (bpmId, state.settings.bpm, nullptr);
    tree.setProperty (divisionsId, state.settings.divisionsPerBeat, nullptr);
    tree.setProperty (strengthId, state.settings.quantizeStrength, nullptr);
    tree.setProperty (clickOnId, state.clickOn, nullptr);
    tree.setProperty (micTypeId, juce::String (state.micDeviceType), nullptr);
    tree.setProperty (micNameId, juce::String (state.micDeviceName), nullptr);

    const auto takeBytes = state.take.serialize();
    tree.setProperty (takeId, juce::MemoryBlock (takeBytes.data(), takeBytes.size()), nullptr);

    juce::MemoryOutputStream out;
    tree.writeToStream (out);
    return out.getMemoryBlock();
}

std::optional<PluginState> readPluginState (const void* data, std::size_t numBytes)
{
    if (data == nullptr || numBytes == 0)
        return std::nullopt;

    const auto tree = juce::ValueTree::readFromData (data, numBytes);
    if (! tree.isValid() || ! tree.hasType (rootType))
        return std::nullopt;

    // Version 1 is the only one so far; older versions get migrated here.
    if (static_cast<int> (tree.getProperty (schemaVersionId, 0)) != PluginState::schemaVersion)
        return std::nullopt;

    PluginState s;
    s.settings.bpm = std::clamp (static_cast<double> (tree.getProperty (bpmId, s.settings.bpm)), minBpm, maxBpm);
    s.settings.divisionsPerBeat = std::clamp (static_cast<int> (tree.getProperty (divisionsId, s.settings.divisionsPerBeat)),
                                              minDivisions, maxDivisions);
    s.settings.quantizeStrength = std::clamp (static_cast<double> (tree.getProperty (strengthId, s.settings.quantizeStrength)), 0.0, 1.0);
    s.clickOn = static_cast<bool> (tree.getProperty (clickOnId, false));
    s.micDeviceType = tree.getProperty (micTypeId, juce::String()).toString().toStdString();
    s.micDeviceName = tree.getProperty (micNameId, juce::String()).toString().toStdString();

    if (const auto* block = tree.getProperty (takeId).getBinaryData())
    {
        const auto* bytes = static_cast<const std::uint8_t*> (block->getData());
        if (auto take = TakeModel::deserialize ({ bytes, bytes + block->getSize() }))
            s.take = std::move (*take);
    }

    return s;
}

} // namespace hs
