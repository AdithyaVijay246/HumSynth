#pragma once

#include "model/TakeModel.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace hs
{

// Read-only view of the current take (architecture §3.5). No note editing:
// the only interaction is dragging the whole take out as a .mid file.
class TakeDisplayComponent final : public juce::Component
{
public:
    void setTake (const TakeModel& take);

    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragStarted = false; }

private:
    TakeModel take;
    bool dragStarted = false;
};

} // namespace hs
