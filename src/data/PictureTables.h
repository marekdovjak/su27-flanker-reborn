// The picture's tables in the player's FSIM.LBB, read at their places (.claude/docs/models.md "The picture's
// tables"): the sky's and the ground's bands, the ground polygons' and the meshes' styles, the colour ramps in use at
// the start and the colours' default brightness and ramp, the dots' symbols, the fill patterns and the models'
// default colours, the ground's dots' points and the tile tree's radii. Nothing of the original is copied.
#pragma once

#include "core/Types.h"
#include "data/Symbol.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>

namespace reborn::data
{

// The places in SCE 1.5's FSIM.LBB.
inline constexpr uint32_t kColourTablesAddress = 0x47BAC8;        // the view camera's tables: addresses, see below
inline constexpr uint32_t kColourRampsAddress = 0x464830;         // the address of the colour ramps in use
inline constexpr uint32_t kDefaultBrightnessAddress = 0x464838;   // 16 brightnesses (16 bits)
inline constexpr uint32_t kDefaultRampsAddress = 0x464858;        // 16 ramps (8 bits)
inline constexpr uint32_t kDotSymbolsAddress = 0x4658A8;          // 8 addresses of symbols
inline constexpr uint32_t kFillPatternsAddress = 0x465EA8;        // the fill patterns, 8 bytes each
// The radar screen's camera has its own tables (`scene.md` "The radar screen"): the ground polygons' styles of each of
// its two looks and the colour ramps it draws with; its sky's bands and its meshes' styles are none (it draws only the
// terrain) and its brightnesses are the view's.
inline constexpr uint32_t kTvGroundStylesAddress = 0x4646B0;    // the TV picture's
inline constexpr uint32_t kScopeGroundStylesAddress = 0x464718; // the ground radar's scope's
inline constexpr uint32_t kRadarColourRampsAddress = 0x4646F8;  // the ramps of both
// 0x4647E0: the ramps in force while they are not remapped, the identity of a colour's low 4 bits; 0x464820: each
// ramp's own brightness, which a remapped table's shading is scaled by.
inline constexpr uint32_t kIdentityRampsAddress = 0x4647E0;
inline constexpr uint32_t kRampScaleAddress = 0x464820;
inline constexpr uint32_t kShadowPatternAddress = 0x465EE8;       // the shadow's pattern: one of the fill patterns
inline constexpr uint32_t kDefaultModelColoursAddress = 0x465E20; // 64 colour words (16 bits)
inline constexpr uint32_t kGroundDotPointsAddress = 0x462A90;     // the ground's dots: 24 points of two coordinates
inline constexpr uint32_t kTileRadiiAddress = 0x465750;           // the tile tree's spheres: a radius (16 bits) a level
inline constexpr uint32_t kSceneSlotsAddress = 0x462C88;          // the scene's 64 slots (16 bits) the models read
inline constexpr uint32_t kModelLodShiftAddress = 0x47BAB0;       // the shift of a model's distance (8 bits)
inline constexpr uint32_t kDrawSeedAddress = 0x462D04;            // the drawing's random generator's seed (32 bits)
inline constexpr uint32_t kObjectDetailAddress = 0x4659C8;        // the object detail before the settings (32 bits)

// The view camera's tables are addresses: the sky's bands at +0, the ground polygons' styles at +4, the meshes'
// styles at +0x14.
inline constexpr uint32_t kSkyBandsSlot = 0x0;
inline constexpr uint32_t kGroundStylesSlot = 0x4;
inline constexpr uint32_t kMeshStylesSlot = 0x14;

// The ground polygons' styles up to the table after them (the maps use 1..9), the meshes' styles (the low faces' at
// 0, the far faces' by the distance at 1..8, the near faces' by their number & 7 at 9..16), the colour ramps, the
// default brightnesses and ramps (by a colour word's low 4 bits), the dots' symbols, the fill patterns (0: clear to
// 16: solid), the models' colour slots.
inline constexpr size_t kGroundStyles = 10;
inline constexpr size_t kMeshStyles = 17;
inline constexpr size_t kColourRamps = 32;
inline constexpr size_t kDefaultColours = 16;
inline constexpr size_t kDotSymbols = 8;
inline constexpr size_t kFillPatterns = 17;
inline constexpr size_t kModelColourSlots = 64;
// The ground's dots near the camera (two coordinates of the tile's frame each) and the tile tree's levels 0..6.
inline constexpr size_t kGroundDotPoints = 24;
inline constexpr size_t kTileLevels = 7;
// The scene's slots a model's colour word or a part's command may name (.claude/docs/models.md "The scene's slots").
inline constexpr size_t kSceneSlots = 64;
// The ground's points (a points item at the lowest detail) are drawn with the third of the dots' symbols (its address
// in SCE 1.5 is the third entry's: the same symbol).
inline constexpr size_t kTerrainPointSymbol = 2;
// The most bands the sky's table may hold here (SCE 1.5's has 26), and the most bytes of a dot's symbol (its rows).
inline constexpr size_t kSkyBandsMax = 64;
inline constexpr size_t kDotSymbolRowBytes = 6;
// The shadow's fill pattern's number.
inline constexpr size_t kShadowPattern = (kShadowPatternAddress - kFillPatternsAddress) / 8;
static_assert((kShadowPatternAddress - kFillPatternsAddress) % 8 == 0 && kShadowPattern < kFillPatterns);

#pragma pack(push, 1)

// The bands' table head: the ground's bands are groundCount bands from groundFirst on; the bands before them are
// the sky's.
struct REBORN_PACKED SkyBandsHead
{
    int16_t groundFirst;
    int16_t groundCount;
};

// A band: from its level down to the next band's (the levels falling); the ground's levels are set from the
// altitude as the sky is drawn.
struct REBORN_PACKED SkyBandRecord
{
    int16_t level;
    uint8_t colour;
    uint8_t colour2;
    uint8_t pattern; // a fill pattern's number
};

// A ground polygon's style (7 bytes).
struct REBORN_PACKED GroundStyleRecord
{
    uint8_t fillMode;
    uint8_t colour;
    uint8_t colour2;
    uint8_t outlineColour; // 0xFF: none
    uint8_t pattern;
    int16_t depth; // its polygons' depth in the draw list
};

// A mesh's style (4 bytes).
struct REBORN_PACKED MeshStyleRecord
{
    uint8_t colour;
    uint8_t colour2;
    int16_t pattern;
};

#pragma pack(pop)

static_assert(sizeof(SkyBandsHead) == 4);
static_assert(offsetof(SkyBandsHead, groundFirst) == 0);
static_assert(offsetof(SkyBandsHead, groundCount) == 2);
static_assert(sizeof(SkyBandRecord) == 5);
static_assert(offsetof(SkyBandRecord, level) == 0);
static_assert(offsetof(SkyBandRecord, colour) == 2);
static_assert(offsetof(SkyBandRecord, colour2) == 3);
static_assert(offsetof(SkyBandRecord, pattern) == 4);
static_assert(sizeof(GroundStyleRecord) == 7);
static_assert(offsetof(GroundStyleRecord, fillMode) == 0);
static_assert(offsetof(GroundStyleRecord, colour) == 1);
static_assert(offsetof(GroundStyleRecord, colour2) == 2);
static_assert(offsetof(GroundStyleRecord, outlineColour) == 3);
static_assert(offsetof(GroundStyleRecord, pattern) == 4);
static_assert(offsetof(GroundStyleRecord, depth) == 5);
static_assert(sizeof(MeshStyleRecord) == 4);
static_assert(offsetof(MeshStyleRecord, colour) == 0);
static_assert(offsetof(MeshStyleRecord, colour2) == 1);
static_assert(offsetof(MeshStyleRecord, pattern) == 2);

// A dot's symbol as FSIM.LBB holds it (its head and its rows).
struct DotSymbolBytes
{
    std::array<uint8_t, sizeof(SymbolHeadRecord) + kDotSymbolRowBytes> bytes{};

    Symbol symbol() const // a view of these bytes: the DotSymbolBytes must live while it is used
    {
        Symbol view;
        view.open(bytes);
        return view;
    }
};

struct PictureTables
{
    SkyBandsHead skyBandsHead{};
    // groundFirst + groundCount of them, then (when the file holds it) the record after the table
    std::array<SkyBandRecord, kSkyBandsMax> skyBands{};
    std::array<GroundStyleRecord, kGroundStyles> groundStyles{};
    std::array<MeshStyleRecord, kMeshStyles> meshStyles{};
    std::array<uint8_t, kColourRamps> colourRamps{}; // a colour's ramp (its low 5 bits) to the ramp drawn
    // The radar screen's camera's own (see the addresses above).
    std::array<GroundStyleRecord, kGroundStyles> tvGroundStyles{};
    std::array<GroundStyleRecord, kGroundStyles> scopeGroundStyles{};
    std::array<uint8_t, kColourRamps> radarColourRamps{};
    std::array<uint8_t, kColourRamps> rampScale{}; // each ramp's brightness, used while the ramps are remapped
    // The ramps in force are not the identity (the radar screen's camera): a shade is scaled by its ramp's brightness
    // and the ramp remapped through `colourRamps`, as the original does while its table is not the identity one.
    bool rampsRemapped = false;
    std::array<int16_t, kDefaultColours> defaultBrightness{};
    std::array<uint8_t, kDefaultColours> defaultRamps{};
    std::array<DotSymbolBytes, kDotSymbols> dotSymbols{};
    std::array<std::array<uint8_t, 8>, kFillPatterns> fillPatterns{};
    std::array<uint16_t, kModelColourSlots> defaultModelColours{};
    std::array<std::array<int16_t, 2>, kGroundDotPoints> groundDotPoints{};
    std::array<uint16_t, kTileLevels> tileRadii{};
    std::array<int16_t, kSceneSlots> sceneSlots{}; // as the file holds them (the picture writes its first 8)
    uint8_t modelLodShift = 0;
    uint32_t drawSeed = 0;
    int32_t objectDetail = 0; // the cells' objects kept when su27.ini's settings are not read (its low 2 bits)

    size_t skyBandCount() const
    {
        return static_cast<size_t>(skyBandsHead.groundFirst) + static_cast<size_t>(skyBandsHead.groundCount);
    }
};

// The tables from FSIM.LBB's bytes; nothing when a place is not in the file, the bands' counts are below 0 or more
// than kSkyBandsMax, or a dot's symbol does not read or is larger than its room.
std::optional<PictureTables> readPictureTables(std::span<const uint8_t> fsim);

} // namespace reborn::data
