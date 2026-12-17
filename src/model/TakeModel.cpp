#include "model/TakeModel.h"

#include <bit>
#include <cstddef>

namespace hs
{
namespace
{
constexpr std::uint8_t magic[4] = { 'H', 'S', 'T', 'K' };
constexpr std::size_t headerBytes = 4 + 4 + 8 + 4 + 8 + 4; // magic, version, bpm, divisions, strength, count
constexpr std::size_t noteBytes = 8 + 8 + 4 + 4 + 4 + 4;   // start, duration, pitch, velocity, cents, chord group

// Explicit little-endian so a project saved on one machine loads on another.
struct Writer
{
    std::vector<std::uint8_t>& out;

    void u32 (std::uint32_t v)
    {
        for (int i = 0; i < 4; ++i)
            out.push_back (static_cast<std::uint8_t> (v >> (8 * i)));
    }
    void u64 (std::uint64_t v)
    {
        for (int i = 0; i < 8; ++i)
            out.push_back (static_cast<std::uint8_t> (v >> (8 * i)));
    }
    void i32 (std::int32_t v) { u32 (static_cast<std::uint32_t> (v)); }
    void i64 (std::int64_t v) { u64 (static_cast<std::uint64_t> (v)); }
    void f32 (float v) { u32 (std::bit_cast<std::uint32_t> (v)); }
    void f64 (double v) { u64 (std::bit_cast<std::uint64_t> (v)); }
};

struct Reader
{
    const std::vector<std::uint8_t>& in;
    std::size_t pos = 0;

    std::size_t remaining() const { return in.size() - pos; }

    std::uint32_t u32()
    {
        std::uint32_t v = 0;
        for (int i = 0; i < 4; ++i)
            v |= static_cast<std::uint32_t> (in[pos++]) << (8 * i);
        return v;
    }
    std::uint64_t u64()
    {
        std::uint64_t v = 0;
        for (int i = 0; i < 8; ++i)
            v |= static_cast<std::uint64_t> (in[pos++]) << (8 * i);
        return v;
    }
    std::int32_t i32() { return static_cast<std::int32_t> (u32()); }
    std::int64_t i64() { return static_cast<std::int64_t> (u64()); }
    float f32() { return std::bit_cast<float> (u32()); }
    double f64() { return std::bit_cast<double> (u64()); }
};
} // namespace

TakeModel::TakeModel (std::vector<NoteEvent> n, TakeSettings s) : notes_ (std::move (n)), settings_ (s) {}

std::vector<std::uint8_t> TakeModel::serialize() const
{
    std::vector<std::uint8_t> out;
    out.reserve (headerBytes + notes_.size() * noteBytes);
    out.insert (out.end(), std::begin (magic), std::end (magic));

    Writer w { out };
    w.u32 (schemaVersion);
    w.f64 (settings_.bpm);
    w.i32 (settings_.divisionsPerBeat);
    w.f64 (settings_.quantizeStrength);
    w.u32 (static_cast<std::uint32_t> (notes_.size()));

    for (const auto& n : notes_)
    {
        w.i64 (n.startTick);
        w.i64 (n.durationTick);
        w.i32 (n.pitch);
        w.i32 (n.velocity);
        w.f32 (n.centsOffset);
        w.i32 (n.chordGroupId);
    }
    return out;
}

std::optional<TakeModel> TakeModel::deserialize (const std::vector<std::uint8_t>& bytes)
{
    if (bytes.size() < headerBytes)
        return std::nullopt;
    for (std::size_t i = 0; i < 4; ++i)
        if (bytes[i] != magic[i])
            return std::nullopt;

    Reader r { bytes, 4 };
    if (r.u32() != schemaVersion) // the only version so far; older versions get migrated here
        return std::nullopt;

    TakeSettings s;
    s.bpm = r.f64();
    s.divisionsPerBeat = r.i32();
    s.quantizeStrength = r.f64();
    const std::uint32_t count = r.u32();

    // Check the size before allocating, so a corrupt count can't ask for gigabytes.
    if (r.remaining() != static_cast<std::size_t> (count) * noteBytes)
        return std::nullopt;

    std::vector<NoteEvent> notes (count);
    for (auto& n : notes)
    {
        n.startTick = r.i64();
        n.durationTick = r.i64();
        n.pitch = r.i32();
        n.velocity = r.i32();
        n.centsOffset = r.f32();
        n.chordGroupId = r.i32();
    }
    return TakeModel (std::move (notes), s);
}

} // namespace hs
