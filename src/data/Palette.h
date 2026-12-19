// The game's palette, read from the player's FSIM.LBB at its place, and the original's mapping of a colour (RGB) to
// it: the nearest colour and the cockpit pictures' colour with the cockpit's light (.claude/docs/pictures.md).
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>

namespace reborn::data
{

// The places in SCE 1.5's FSIM.LBB: addresses of its loaded image.
inline constexpr uint32_t kGameColoursAddress = 0x47E380;  // the game's 236 colours, 3 bytes each (R, G, B)
inline constexpr uint32_t kNearestCountAddress = 0x462418; // how many of them the nearest colour looks at, 32 bits
inline constexpr uint32_t kKeptColoursAddress = 0x4632A0;  // the cockpit's colours that keep their index

// The frame index of the game's colour 0: the frame's (and the Windows palette's) entries 0..9 and 246..255 are the
// system's, the game's 236 colours are 10..245.
inline constexpr uint8_t kGameColourBase = 10;
// The frame indices after the game's colours: the system's last ten.
inline constexpr uint16_t kSystemColoursHigh = 246;

#pragma pack(push, 1)
// A cockpit colour that keeps its index while the cockpit's pictures are mapped again for its light.
struct REBORN_PACKED KeptColourRecord
{
    uint32_t r;
    uint32_t g;
    uint32_t b;
    uint8_t index; // the game's colour (from kGameColourBase)
    std::array<uint8_t, 3> unused;
};
#pragma pack(pop)

static_assert(sizeof(KeptColourRecord) == 16);
static_assert(offsetof(KeptColourRecord, r) == 0);
static_assert(offsetof(KeptColourRecord, g) == 4);
static_assert(offsetof(KeptColourRecord, b) == 8);
static_assert(offsetof(KeptColourRecord, index) == 12);

struct Rgb
{
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;

    friend bool operator==(const Rgb&, const Rgb&) = default;
};

// The colours of a whole 8-bit frame, by frame index.
using FramePalette = std::array<Rgb, 256>;

// The colour of a system entry of the frame (0..9, 246..255): Windows' twenty static colours, as the original's
// frame has them; black for the game's entries 10..245.
Rgb systemColour(uint8_t frameIndex);

struct KeptColour
{
    uint32_t r = 0;
    uint32_t g = 0;
    uint32_t b = 0;
    uint8_t index = 0;
};

struct GamePalette
{
    static constexpr size_t kColours = 236;
    // The day's colours: 160..235 follow the time of day (planned with it); the nearest colour of SCE 1.5 looks only
    // at those before them.
    static constexpr size_t kFirstDayColour = 160;
    static constexpr size_t kKeptColours = 7;

    std::array<Rgb, kColours> colours{};
    int32_t nearestCount = 0; // 1..kColours (readGamePalette refuses others)
    std::array<KeptColour, kKeptColours> kept{};

    // The colour of a frame index: the game's colour for 10..245, the system's colour (systemColour) for the others.
    Rgb frameColour(uint8_t frameIndex) const;
    // The colours of all 256 frame indices (frameColour of each): the frame's palette while the game's is shown.
    FramePalette framePalette() const;
};

// The palette from the bytes of FSIM.LBB; nothing when the file is not a PE file holding it, or its count of colours
// for the nearest colour is not 1..236.
std::optional<GamePalette> readGamePalette(std::span<const uint8_t> fsim);

// The original's nearest colour: the game's colour (0..nearestCount - 1) whose components are nearest to (r, g, b) by
// the sum of the differences, every component's low 2 bits (and all above bit 7) ignored on both sides; the first
// exact one at once, else the first of the least sum.
uint8_t nearestColour(const GamePalette& palette, uint32_t r, uint32_t g, uint32_t b);

// The cockpit's light as the original keeps it while it maps a picture's colours: the first `kept` of the kept
// colours keep their index, the others are darkened by `brightness` (0x4000 is full) before the nearest colour. With
// `kept` 0 neither (a picture's first mapping).
struct PictureLight
{
    int32_t brightness = 0x4000;
    uint8_t kept = 0; // at most GamePalette::kKeptColours
};

// The cockpit's light by day (full brightness) as its pictures are mapped again after their first mapping: the
// cockpit's pictures (SW00.IMG..SW07.IMG) keep all the kept colours, the ADI's tape (htan.img) the first.
inline constexpr PictureLight kCockpitDayLight{0x4000, static_cast<uint8_t>(GamePalette::kKeptColours)};
inline constexpr PictureLight kAdiTapeDayLight{0x4000, 1};

// The original's colour of a picture's RGB with the light: the game's colour (from 0; add kGameColourBase for the
// frame).
uint8_t pictureColour(const GamePalette& palette, const PictureLight& light, uint32_t r, uint32_t g, uint32_t b);

} // namespace reborn::data
