#pragma once

#include <cstdint>
#include <vector>

namespace hs
{

// Optional metronome heard while humming (architecture §3.2, §9.8).
// Lives on the plugin's audio thread: prepare() allocates, everything else
// is allocation-free. Beat 1 sounds on the first sample rendered after start().
class ClickTrack
{
public:
    static constexpr double clickSeconds = 0.03;
    static constexpr double normalHz = 1000.0;
    static constexpr double accentHz = 1500.0; // first beat of each bar

    void prepare (double sampleRate);
    void start (double bpm, int beatsPerBar = 4);
    void stop();
    bool isRunning() const noexcept { return running; }

    // Adds the click into every channel; leaves existing audio in place.
    void render (float* const* channels, int numChannels, int numSamples) noexcept;

private:
    double rate = 0.0;
    std::vector<float> normalClick, accentClick;
    bool running = false;
    double samplesPerBeat = 0.0;
    int beatsPerBar = 4;
    std::int64_t position = 0; // samples since start()
};

} // namespace hs
