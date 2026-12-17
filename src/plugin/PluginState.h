#pragma once

#include "model/TakeModel.h"

#include <juce_core/juce_core.h>

#include <optional>
#include <string>

namespace hs
{

// Everything the host project saves for one HumSynth instance
// (architecture §3.1 "Session persistence", §9.7).
struct PluginState
{
    static constexpr int schemaVersion = 1;

    TakeSettings settings;      // tempo, grid, quantize strength
    bool clickOn = false;
    std::string micDeviceType;  // last mic the user picked; reopened only on their click
    std::string micDeviceName;
    TakeModel take;

    bool operator== (const PluginState&) const = default;
};

juce::MemoryBlock writePluginState (const PluginState& state);

// nullopt for data that isn't a HumSynth state of a version we understand.
// Out-of-range settings are clamped, and a corrupt take is dropped while the
// settings are kept.
std::optional<PluginState> readPluginState (const void* data, std::size_t numBytes);

} // namespace hs
