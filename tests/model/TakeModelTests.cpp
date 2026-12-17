#include "model/TakeModel.h"

#include <catch2/catch_test_macros.hpp>

#include <type_traits>

using namespace hs;

namespace
{
TakeModel sampleTake()
{
    NoteEvent a;
    a.startTick = 0;
    a.durationTick = 480;
    a.pitch = 60;
    a.centsOffset = -12.25f;

    NoteEvent b;
    b.startTick = 480;
    b.durationTick = 240;
    b.pitch = 67;
    b.velocity = 90;
    b.chordGroupId = 3;

    TakeSettings s;
    s.bpm = 97.5;
    s.divisionsPerBeat = 3;
    s.quantizeStrength = 0.75;
    return TakeModel ({ a, b }, s);
}
} // namespace

TEST_CASE ("A take has no way to change it after it's built", "[take]")
{
    // Only const accessors: notes() can't hand out a mutable reference.
    STATIC_REQUIRE (std::is_same_v<decltype (std::declval<TakeModel&>().notes()), const std::vector<NoteEvent>&>);
    STATIC_REQUIRE (std::is_same_v<decltype (std::declval<TakeModel&>().settings()), const TakeSettings&>);
}

TEST_CASE ("A take survives a serialize/deserialize round trip exactly", "[take]")
{
    const auto take = sampleTake();
    const auto restored = TakeModel::deserialize (take.serialize());

    REQUIRE (restored.has_value());
    CHECK (*restored == take);
}

TEST_CASE ("An empty take round-trips", "[take][edge]")
{
    const TakeModel empty;
    const auto restored = TakeModel::deserialize (empty.serialize());
    REQUIRE (restored.has_value());
    CHECK (restored->notes().empty());
    CHECK (*restored == empty);
}

TEST_CASE ("Serialized takes start with a magic tag and the schema version", "[take]")
{
    const auto bytes = sampleTake().serialize();
    REQUIRE (bytes.size() >= 8);
    CHECK (bytes[0] == 'H');
    CHECK (bytes[1] == 'S');
    CHECK (bytes[2] == 'T');
    CHECK (bytes[3] == 'K');
    // Little-endian uint32 version.
    CHECK (bytes[4] == TakeModel::schemaVersion);
    CHECK (bytes[5] == 0);
    CHECK (bytes[6] == 0);
    CHECK (bytes[7] == 0);
}

TEST_CASE ("A take from a newer, unknown schema version is rejected", "[take][edge]")
{
    auto bytes = sampleTake().serialize();
    REQUIRE (bytes.size() >= 8);
    bytes[4] = static_cast<std::uint8_t> (TakeModel::schemaVersion + 1);
    CHECK_FALSE (TakeModel::deserialize (bytes).has_value());
}

TEST_CASE ("Truncated, empty or foreign data is rejected without crashing", "[take][edge]")
{
    const auto bytes = sampleTake().serialize();
    REQUIRE (bytes.size() > 8);

    for (std::size_t len = 0; len < bytes.size(); ++len)
    {
        CAPTURE (len);
        CHECK_FALSE (TakeModel::deserialize ({ bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t> (len) }).has_value());
    }

    auto wrongMagic = bytes;
    wrongMagic[0] = 'X';
    CHECK_FALSE (TakeModel::deserialize (wrongMagic).has_value());

    auto trailing = bytes;
    trailing.push_back (0);
    CHECK_FALSE (TakeModel::deserialize (trailing).has_value());
}

TEST_CASE ("A note count larger than the data is rejected, not allocated", "[take][edge]")
{
    auto bytes = TakeModel{}.serialize();
    REQUIRE (bytes.size() >= 4);
    // The note count is the last field of an empty take: claim 2^32-1 notes.
    for (std::size_t i = bytes.size() - 4; i < bytes.size(); ++i)
        bytes[i] = 0xff;
    CHECK_FALSE (TakeModel::deserialize (bytes).has_value());
}
