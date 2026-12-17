#pragma once

#include "model/TakeModel.h"

#include <cstdint>
#include <vector>

namespace hs
{

// Writes a take as a Standard MIDI File (type 1, 960 PPQ, one track on
// channel 1, with tempo and 4/4 time signature at tick 0). The bytes are what
// the take display drags out to the host (architecture §3.5).
std::vector<std::uint8_t> takeToMidiFile (const TakeModel& take);

} // namespace hs
