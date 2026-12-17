#include "capture/TakeRecorder.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace hs;
using Catch::Matchers::WithinAbs;

namespace
{
// Feeds one block the way an audio device callback would.
void feed (TakeRecorder& r, std::vector<float> left, std::vector<float> right = {})
{
    const float* chans[2] = { left.data(), right.data() };
    r.write (chans, right.empty() ? 1 : 2, static_cast<int> (left.size()));
}
} // namespace

TEST_CASE ("prepare allocates the whole take buffer up front", "[recorder]")
{
    TakeRecorder r;
    r.prepare (48000.0, 60.0);
    CHECK (r.capacity() == 48000u * 60u);
    CHECK (r.sampleRate() == 48000.0);
    CHECK (r.numRecorded() == 0);
}

TEST_CASE ("Nothing is kept until recording starts, or after it stops", "[recorder]")
{
    TakeRecorder r;
    r.prepare (1000.0, 1.0);
    feed (r, { 0.1f, 0.2f });
    CHECK (r.numRecorded() == 0);

    r.start();
    feed (r, { 0.1f, 0.2f });
    r.stop();
    feed (r, { 0.3f, 0.4f });

    CHECK (r.numRecorded() == 2);
    CHECK_FALSE (r.isRecording());
}

TEST_CASE ("Stereo input is averaged to mono, blocks are appended in order", "[recorder]")
{
    TakeRecorder r;
    r.prepare (1000.0, 1.0);
    r.start();
    feed (r, { 1.0f, 0.0f }, { 0.0f, 0.5f });
    feed (r, { 0.2f }, { 0.4f });

    const auto s = r.samples();
    REQUIRE (s.size() == 3);
    CHECK_THAT (s[0], WithinAbs (0.5, 1e-6));
    CHECK_THAT (s[1], WithinAbs (0.25, 1e-6));
    CHECK_THAT (s[2], WithinAbs (0.3, 1e-6));
    CHECK_THAT (r.recordedSeconds(), WithinAbs (0.003, 1e-9));
}

TEST_CASE ("Mono input is stored unchanged", "[recorder]")
{
    TakeRecorder r;
    r.prepare (1000.0, 1.0);
    r.start();
    feed (r, { 0.1f, -0.2f, 0.3f });
    CHECK (r.samples() == std::vector<float> { 0.1f, -0.2f, 0.3f });
}

TEST_CASE ("A full buffer keeps what fits and flags the overflow", "[recorder][edge]")
{
    TakeRecorder r;
    r.prepare (1000.0, 0.01); // 10 samples
    r.start();
    feed (r, std::vector<float> (6, 0.1f));
    CHECK_FALSE (r.overflowed());
    feed (r, std::vector<float> (6, 0.2f));

    CHECK (r.numRecorded() == 10);
    CHECK (r.overflowed());
    const auto s = r.samples();
    REQUIRE (s.size() == 10);
    CHECK (s[5] == 0.1f);
    CHECK (s[6] == 0.2f);
}

TEST_CASE ("Starting again discards the previous take and the overflow flag", "[recorder]")
{
    TakeRecorder r;
    r.prepare (1000.0, 0.01);
    r.start();
    feed (r, std::vector<float> (20, 0.1f));
    r.stop();
    REQUIRE (r.overflowed());

    r.start();
    CHECK (r.numRecorded() == 0);
    CHECK_FALSE (r.overflowed());
}

TEST_CASE ("Bad blocks from the device are ignored safely", "[recorder][edge]")
{
    TakeRecorder r;
    r.prepare (1000.0, 1.0);
    r.start();
    r.write (nullptr, 2, 64);
    const float* none[1] = { nullptr };
    r.write (none, 1, 64);
    float x[4] = {};
    const float* one[1] = { x };
    r.write (one, 0, 4);
    r.write (one, 1, -3);
    CHECK (r.numRecorded() == 0);
}

TEST_CASE ("Writing before prepare does nothing", "[recorder][edge]")
{
    TakeRecorder r;
    r.start();
    feed (r, { 0.1f });
    CHECK (r.numRecorded() == 0);
}
