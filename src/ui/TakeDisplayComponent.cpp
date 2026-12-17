#include "ui/TakeDisplayComponent.h"

#include "export/MidiExporter.h"

#include <algorithm>

namespace hs
{

void TakeDisplayComponent::setTake (const TakeModel& newTake)
{
    take = newTake;
    repaint();
}

void TakeDisplayComponent::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.fillAll (juce::Colour (0xff1e2127));

    const auto& notes = take.notes();
    if (notes.empty())
    {
        g.setColour (juce::Colours::grey);
        g.setFont (15.0f);
        g.drawText ("Press Record and hum. Your notes appear here.", getLocalBounds(), juce::Justification::centred);
        return;
    }

    int lo = 127, hi = 0;
    std::int64_t endTick = 0;
    for (const auto& n : notes)
    {
        lo = std::min (lo, n.pitch);
        hi = std::max (hi, n.pitch);
        endTick = std::max (endTick, n.startTick + n.durationTick);
    }
    lo -= 2;
    hi += 2;

    const std::int64_t ticksPerBar = 4 * ticksPerQuarter;
    const std::int64_t bars = std::max<std::int64_t> (1, (endTick + ticksPerBar - 1) / ticksPerBar);
    const double totalTicks = static_cast<double> (bars * ticksPerBar);
    const float rowHeight = bounds.getHeight() / static_cast<float> (hi - lo + 1);
    const auto xFor = [&] (std::int64_t tick) { return bounds.getX() + bounds.getWidth() * static_cast<float> (tick / totalTicks); };
    const auto yFor = [&] (int pitch) { return bounds.getY() + rowHeight * static_cast<float> (hi - pitch); };

    // Black-key rows, then beat and bar lines.
    for (int p = lo; p <= hi; ++p)
        if (juce::MidiMessage::isMidiNoteBlack (p))
        {
            g.setColour (juce::Colour (0xff181a1f));
            g.fillRect (bounds.getX(), yFor (p), bounds.getWidth(), rowHeight);
        }
    for (std::int64_t t = 0; t <= bars * ticksPerBar; t += ticksPerQuarter)
    {
        g.setColour (t % ticksPerBar == 0 ? juce::Colour (0xff4a505c) : juce::Colour (0xff2c3038));
        g.drawVerticalLine (static_cast<int> (xFor (t)), bounds.getY(), bounds.getBottom());
    }

    g.setFont (juce::jmin (12.0f, rowHeight * 0.8f));
    for (const auto& n : notes)
    {
        const juce::Rectangle<float> r (xFor (n.startTick), yFor (n.pitch) + 1.0f,
                                        std::max (3.0f, xFor (n.startTick + n.durationTick) - xFor (n.startTick) - 1.0f),
                                        std::max (2.0f, rowHeight - 2.0f));
        g.setColour (juce::Colour (0xff4fc3f7));
        g.fillRoundedRectangle (r, 3.0f);
        if (r.getWidth() > 24.0f && rowHeight > 9.0f)
        {
            g.setColour (juce::Colour (0xff0d1b24));
            g.drawText (juce::MidiMessage::getMidiNoteName (n.pitch, true, true, 4), r.reduced (3.0f, 0.0f),
                        juce::Justification::centredLeft, false);
        }
    }

    g.setColour (juce::Colours::lightgrey.withAlpha (0.7f));
    g.setFont (13.0f);
    g.drawText ("Drag this into your DAW to get the MIDI", getLocalBounds().reduced (6), juce::Justification::bottomRight);
}

void TakeDisplayComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted || take.notes().empty() || e.getDistanceFromDragStart() < 6)
        return;
    dragStarted = true;

    const auto bytes = takeToMidiFile (take);
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("HumSynth take.mid");
    if (file.replaceWithData (bytes.data(), bytes.size()))
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
}

} // namespace hs
