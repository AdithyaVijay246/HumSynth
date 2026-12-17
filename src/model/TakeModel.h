#pragma once

#include "model/NoteEvent.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace hs
{

struct TakeSettings
{
    double bpm = 120.0;
    int divisionsPerBeat = 4;
    double quantizeStrength = 1.0;

    bool operator== (const TakeSettings&) const = default;
};

// One finished take (architecture §3.5). Immutable: it has no setters, so a
// re-hum builds a new TakeModel and swaps it in rather than editing this one.
class TakeModel
{
public:
    static constexpr std::uint32_t schemaVersion = 1;

    TakeModel() = default;
    TakeModel (std::vector<NoteEvent> notes, TakeSettings settings);

    const std::vector<NoteEvent>& notes() const noexcept { return notes_; }
    const TakeSettings& settings() const noexcept { return settings_; }

    // Versioned binary form for getStateInformation (architecture §9.7).
    std::vector<std::uint8_t> serialize() const;

    // nullopt for anything that isn't a complete take of a version we understand.
    static std::optional<TakeModel> deserialize (const std::vector<std::uint8_t>& bytes);

    bool operator== (const TakeModel&) const = default;

private:
    std::vector<NoteEvent> notes_;
    TakeSettings settings_;
};

} // namespace hs
