#include "capture/ClickTrack.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

using namespace hs;

namespace
{
constexpr double sr = 48000.0;

std::vector<float> renderMono (ClickTrack& c, int numSamples, int blockSize, float fill = 0.0f)
{
    std::vector<float> out (static_cast<std::size_t> (numSamples), fill);
    for (int pos = 0; pos < numSamples; pos += blockSize)
    {
        float* ch[1] = { out.data() + pos };
        c.render (ch, 1, std::min (blockSize, numSamples - pos));
    }
    return out;
}

// Start of each click: the first non-silent sample after at least 10 ms of silence.
std::vector<int> onsets (const std::vector<float>& s, float base = 0.0f)
{
    std::vector<int> found;
    int quiet = 1 << 30;
    for (int i = 0; i < static_cast<int> (s.size()); ++i)
    {
        if (std::abs (s[static_cast<std::size_t> (i)] - base) > 1e-6f)
        {
            if (quiet >= 480)
                found.push_back (i);
            quiet = 0;
        }
        else
        {
            ++quiet;
        }
    }
    return found;
}

int zeroCrossings (const std::vector<float>& s, int from, int count)
{
    int n = 0;
    for (int i = from + 1; i < from + count; ++i)
        if ((s[static_cast<std::size_t> (i - 1)] < 0.0f) != (s[static_cast<std::size_t> (i)] < 0.0f))
            ++n;
    return n;
}
} // namespace

TEST_CASE ("Clicks fall exactly on the beats from record start", "[click]")
{
    ClickTrack c;
    c.prepare (sr);
    c.start (120.0);
    const auto out = renderMono (c, 96000, 512); // 2 s

    CHECK (onsets (out) == std::vector<int> { 0, 24000, 48000, 72000 });
}

TEST_CASE ("Rendering in different block sizes gives identical output", "[click]")
{
    ClickTrack a, b;
    a.prepare (sr);
    b.prepare (sr);
    a.start (97.0);
    b.start (97.0);
    CHECK (renderMono (a, 100000, 100000) == renderMono (b, 100000, 37));
}

TEST_CASE ("The click is mixed in, not written over existing audio", "[click]")
{
    ClickTrack c;
    c.prepare (sr);
    c.start (120.0);
    const auto out = renderMono (c, 30000, 256, 0.1f);

    CHECK (out[5000] == 0.1f);      // between clicks: untouched
    CHECK (out[24000 + 1] != 0.1f); // in a click: changed
    CHECK (onsets (out, 0.1f).size() == 2);
}

TEST_CASE ("The first beat of each bar has the higher accent click", "[click]")
{
    ClickTrack c;
    c.prepare (sr);
    c.start (120.0, 4);
    const auto out = renderMono (c, 120000, 512);

    // 10 ms at 1500 Hz has ~30 zero crossings; at 1000 Hz ~20.
    const int accent = zeroCrossings (out, 0, 480);
    const int normal = zeroCrossings (out, 24000, 480);
    const int nextBar = zeroCrossings (out, 96000, 480);
    CHECK (accent >= 28);
    CHECK (normal <= 21);
    CHECK (nextBar >= 28);
}

TEST_CASE ("Stopping silences it and starting again restarts at beat 1", "[click]")
{
    ClickTrack c;
    c.prepare (sr);
    c.start (120.0);
    renderMono (c, 10000, 512);
    c.stop();
    CHECK_FALSE (c.isRunning());
    CHECK (onsets (renderMono (c, 50000, 512)).empty());

    c.start (120.0);
    CHECK (onsets (renderMono (c, 30000, 512)) == std::vector<int> { 0, 24000 });
}

TEST_CASE ("Click output stays within a safe level", "[click]")
{
    ClickTrack c;
    c.prepare (sr);
    c.start (120.0);
    for (float s : renderMono (c, 48000, 512))
        REQUIRE (std::abs (s) <= 0.5f);
}

TEST_CASE ("Rendering before prepare, with no channels, or zero samples is safe", "[click][edge]")
{
    ClickTrack c;
    c.start (120.0);
    const auto out = renderMono (c, 1000, 100);
    CHECK (onsets (out).empty());

    c.prepare (sr);
    c.start (120.0);
    c.render (nullptr, 0, 64);
    float x[4] = {};
    float* ch[1] = { x };
    c.render (ch, 1, 0);
    CHECK (x[0] == 0.0f);
}
