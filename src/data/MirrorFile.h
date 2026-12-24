// The rear-view mirrors' files of the game (mirror1.bin .. mirror3.bin in FS.LBB; .claude/docs/data.md "The mirrors'
// files"): a mirror's place and size on the cockpit's picture, its spans, the eye's offset and angles in the aircraft,
// its field's half size and whether it shows the player's own aircraft. Their names are read from FSIM.LBB.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::data
{

// The three mirrors, in the cockpit's order of items.
inline constexpr size_t kMirrors = 3;
// Where SCE 1.5's FSIM.LBB keeps their names ("mirror1.bin" ..., each ended by a 0 byte).
inline constexpr std::array<uint32_t, kMirrors> kMirrorNameAddresses{0x46331C, 0x463328, 0x463334};
// The most spans a mirror holds here (SCE 1.5's have 82, 297 and 296).
inline constexpr size_t kMirrorSpansMax = 512;
// Where the spans start in a file.
inline constexpr size_t kMirrorSpansAt = 0x1A;

#pragma pack(push, 1)

// A file's head (words 0 to 0xC, little-endian).
struct REBORN_PACKED MirrorHead
{
    int16_t x;           // the place on the cockpit's picture (from its offset)
    int16_t y;           //
    int16_t width;       // the mirror's box and its own picture's size
    int16_t height;      //
    int16_t spanCount;   // the spans after the head
    int16_t eyeX;        // the eye in the aircraft's axes
    int16_t eyeY;        //
    int16_t eyeZ;        //
    int16_t pitch;       // the eye's turns: about the pitch axis, then the heading
    int16_t heading;     //
    int16_t word10;      // not read by the simulator
    int16_t halfSize;    // the longer side's half size of the field at the corners' distance
    int16_t showsPlayer; // 0: the player's own aircraft is not drawn in it
};

// A span of the mirror's picture copied into the frame: a row and its first and last column, inclusive.
struct REBORN_PACKED MirrorSpan
{
    int16_t y;
    int16_t x1;
    int16_t x2;
};

#pragma pack(pop)

static_assert(sizeof(MirrorHead) == kMirrorSpansAt);
static_assert(offsetof(MirrorHead, x) == 0);
static_assert(offsetof(MirrorHead, y) == 2);
static_assert(offsetof(MirrorHead, width) == 4);
static_assert(offsetof(MirrorHead, height) == 6);
static_assert(offsetof(MirrorHead, spanCount) == 8);
static_assert(offsetof(MirrorHead, eyeX) == 0xA);
static_assert(offsetof(MirrorHead, eyeY) == 0xC);
static_assert(offsetof(MirrorHead, eyeZ) == 0xE);
static_assert(offsetof(MirrorHead, pitch) == 0x10);
static_assert(offsetof(MirrorHead, heading) == 0x12);
static_assert(offsetof(MirrorHead, word10) == 0x14);
static_assert(offsetof(MirrorHead, halfSize) == 0x16);
static_assert(offsetof(MirrorHead, showsPlayer) == 0x18);
static_assert(sizeof(MirrorSpan) == 6);
static_assert(offsetof(MirrorSpan, y) == 0);
static_assert(offsetof(MirrorSpan, x1) == 2);
static_assert(offsetof(MirrorSpan, x2) == 4);

struct MirrorFile
{
    MirrorHead head{};
    std::array<MirrorSpan, kMirrorSpansMax> spans{};
    size_t spanCount = 0; // the head's count

    // A row of the mirror's own picture: its width rounded up to 4 (the original's buffer).
    int32_t stride() const
    {
        return (int32_t{head.width} + 3) & 0xFFFC;
    }
};

// A file's mirror; nothing when it is shorter than its head and its spans, its size is not positive, or it holds more
// spans than kept here.
std::optional<MirrorFile> readMirrorFile(std::span<const uint8_t> file);

// A mirror's name as FSIM.LBB keeps it (at most 15 characters).
struct MirrorName
{
    std::array<char, 16> bytes{};
    uint8_t length = 0;

    std::string_view view() const
    {
        return {bytes.data(), length};
    }
};

// The three names from FSIM.LBB's bytes; nothing when one is not there.
std::optional<std::array<MirrorName, kMirrors>> readMirrorNames(std::span<const uint8_t> fsim);

} // namespace reborn::data
