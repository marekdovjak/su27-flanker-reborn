// The HUD's layout hsu27hud.dat of FS.LBB: where the HUD's elements go (pixels from the HUD's centre, y down), its
// tapes and scales, the aircraft symbol's points and the glyphs, found by 16-bit offsets that count from 4 bytes
// before the file's first byte (.claude/docs/models.md "The HUD's layout"). Every glyph and the symbol are checked
// when the layout is opened. Holds a view of the bytes given.
#pragma once

#include "core/Types.h"
#include "data/Symbol.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::data
{

inline constexpr std::string_view kHudLayoutName = "hsu27hud.dat";
// The layout's offsets count from this many bytes before the file's first byte.
inline constexpr uint32_t kHudOffsetBase = 4;
// The gun's range rings: 16-bit offsets of the rings' glyphs from 4 bytes before the file's first byte, the glyphs.
inline constexpr std::string_view kRangeRingsName = "hrdist.dat";
inline constexpr size_t kRangeRings = 13;
// The helmet's sight: one glyph.
inline constexpr std::string_view kHelmetGlyphName = "hhelmet.dat";

#pragma pack(push, 1)

struct REBORN_PACKED HudPlace
{
    int16_t x;
    int16_t y;
};

// A tape (the heading's): its clip rectangle, the value's scale, its labels and glyphs (0x24 bytes).
struct REBORN_PACKED HudTapeRecord
{
    int16_t clipLeft;
    int16_t clipTop;
    int16_t clipRight;
    int16_t clipBottom;
    int16_t scale; // the value times this, divided by unit (the heading in tenths of a degree)
    int16_t unit;
    int16_t labelStep; // a label at every multiple of it
    int16_t minimum;   // the value's range
    int16_t maximum;
    uint16_t frameGlyph;
    uint16_t ticksGlyph;
    int16_t labelSpacing; // pixels between two labels
    int16_t labelsLeft;   // the labels drawn on each side
    int16_t labelsRight;
    int16_t labelX; // a label's place from its tick
    int16_t labelY;
    uint32_t labelFormat; // 0 in the file: the original puts its routine there as it loads the layout
};

// A scale: the value's range over a length in pixels (up when negative), its glyph.
struct REBORN_PACKED HudScaleRecord
{
    int16_t minimum;
    int16_t maximum;
    int16_t length;
    uint16_t glyph;
};

// The pitch line: from x left to right at the pitch's height (scaled), its number at its right end.
struct REBORN_PACKED HudPitchLineRecord
{
    int16_t left;
    int16_t right;
    int16_t scale;
    int16_t labelX;
    int16_t labelY;
};

// The layout's head (0x9E bytes, 79 words). The glyphs' and the symbol's offsets are 0 when there is none.
struct REBORN_PACKED HudLayoutRecord
{
    std::array<uint16_t, 16> glyphs; // see kHudGlyph*
    uint16_t aircraftSymbol;         // the aircraft symbol's points (HudShapeHead)
    HudPlace speed;
    HudPlace altitude;
    HudPlace targetSpeed;
    HudPlace targetAltitude;
    HudPlace weapon;
    HudPlace range;
    HudPlace waypointDistance;
    HudPlace modeName;
    HudPlace headingTape;
    HudTapeRecord headingTapeLayout;
    HudPitchLineRecord pitchLine;
    HudPlace rangeScale;
    HudPlace rangeLabel;
    HudScaleRecord rangeScaleLayout;
    uint16_t rangeMarkGlyph;
    HudPlace landingScale;
    HudScaleRecord landingScaleLayout;
    uint16_t landingMarkGlyph;
    HudPlace aspectArrow;
    int16_t aspectArrowLength;
    uint16_t stationGlyphPlaces;  // lists of places for the stations' glyphs and numbers: 0 in the file, not read
    uint16_t stationNumberPlaces; // here
};

// A shape of points drawn as lines (the aircraft symbol): its count of points and its line's width; the points
// (HudPlace) follow.
struct REBORN_PACKED HudShapeHead
{
    int16_t count;
    int16_t width;
};

#pragma pack(pop)

static_assert(sizeof(HudPlace) == 4);
static_assert(sizeof(HudTapeRecord) == 0x24);
static_assert(offsetof(HudTapeRecord, scale) == 0x8);
static_assert(offsetof(HudTapeRecord, frameGlyph) == 0x12);
static_assert(offsetof(HudTapeRecord, labelFormat) == 0x20);
static_assert(sizeof(HudScaleRecord) == 8);
static_assert(offsetof(HudScaleRecord, glyph) == 6);
static_assert(sizeof(HudPitchLineRecord) == 10);
static_assert(sizeof(HudLayoutRecord) == 0x9E);
static_assert(offsetof(HudLayoutRecord, glyphs) == 0x0);
static_assert(offsetof(HudLayoutRecord, aircraftSymbol) == 2 * 0x10);
static_assert(offsetof(HudLayoutRecord, speed) == 2 * 0x11);
static_assert(offsetof(HudLayoutRecord, altitude) == 2 * 0x13);
static_assert(offsetof(HudLayoutRecord, targetSpeed) == 2 * 0x15);
static_assert(offsetof(HudLayoutRecord, targetAltitude) == 2 * 0x17);
static_assert(offsetof(HudLayoutRecord, weapon) == 2 * 0x19);
static_assert(offsetof(HudLayoutRecord, range) == 2 * 0x1B);
static_assert(offsetof(HudLayoutRecord, waypointDistance) == 2 * 0x1D);
static_assert(offsetof(HudLayoutRecord, modeName) == 2 * 0x1F);
static_assert(offsetof(HudLayoutRecord, headingTape) == 2 * 0x21);
static_assert(offsetof(HudLayoutRecord, headingTapeLayout) == 2 * 0x23);
static_assert(offsetof(HudLayoutRecord, headingTapeLayout) + offsetof(HudTapeRecord, labelFormat) == 0x66);
static_assert(offsetof(HudLayoutRecord, pitchLine) == 2 * 0x35);
static_assert(offsetof(HudLayoutRecord, rangeScale) == 2 * 0x3A);
static_assert(offsetof(HudLayoutRecord, rangeLabel) == 2 * 0x3C);
static_assert(offsetof(HudLayoutRecord, rangeScaleLayout) == 2 * 0x3E);
static_assert(offsetof(HudLayoutRecord, rangeMarkGlyph) == 2 * 0x42);
static_assert(offsetof(HudLayoutRecord, landingScale) == 2 * 0x43);
static_assert(offsetof(HudLayoutRecord, landingScaleLayout) == 2 * 0x45);
static_assert(offsetof(HudLayoutRecord, landingMarkGlyph) == 2 * 0x49);
static_assert(offsetof(HudLayoutRecord, aspectArrow) == 2 * 0x4A);
static_assert(offsetof(HudLayoutRecord, aspectArrowLength) == 2 * 0x4C);
static_assert(offsetof(HudLayoutRecord, stationGlyphPlaces) == 2 * 0x4D);
static_assert(offsetof(HudLayoutRecord, stationNumberPlaces) == 2 * 0x4E);
static_assert(sizeof(HudShapeHead) == 4);
static_assert(offsetof(HudShapeHead, width) == 2);

// The glyphs of HudLayoutRecord::glyphs by their use.
enum HudGlyph : uint8_t
{
    kHudGlyphBoresight = 0,      // the boresight cross
    kHudGlyphFixedLines = 1,     // the fixed lines below the centre
    kHudGlyphCircle = 2,         // the waypoint, the aim point, the locked target
    kHudGlyphGroundAim = 3,      // a circle with a dot: the ground mode's aim point
    kHudGlyphBlip = 4,           // a contact on the range scale
    kHudGlyphDash = 5,           // not drawn by the HUD
    kHudGlyphLockedFrame = 6,    // the current contact when locked
    kHudGlyphGroundPoint = 7,    // the ground mode's locked point
    kHudGlyphGroundPointOff = 8, // the same off the scale
    kHudGlyphBigCircle = 9,      // the gun mode with no station ready
    kHudGlyphHeadingCaret = 10,  // the heading tape's caret
    kHudGlyphDash2 = 11,         // not drawn by the HUD
    kHudGlyphLaunchMark = 12,    // the range scale's launch range marks
    kHudGlyphPitchNumber = 13,   // 0: the pitch line drawn as a line and a number
    kHudGlyphStations = 14,      // 0: no stations' glyphs
    kHudGlyphContactFrame = 15,  // the current contact
};

enum class HudLayoutError : uint8_t
{
    None,
    CutShort, // fewer bytes than the layout's head
    Glyph,    // a glyph's offset before the file, or the glyph not read (badOffset: the word naming it)
    Shape,    // the aircraft symbol past the file or with a count below 0
};

std::string_view hudLayoutErrorText(HudLayoutError error);

class HudLayout
{
public:
    // The file's bytes; on an error badOffset() is the byte of the word or the part that is wrong. The bytes must
    // live while it is used.
    HudLayoutError open(std::span<const uint8_t> file);

    const HudLayoutRecord& head() const
    {
        return head_;
    }

    // A glyph by its offset (one of the layout's, not 0).
    Symbol glyph(uint16_t offset) const;
    HudShapeHead aircraftSymbolHead() const;
    HudPlace aircraftSymbolPoint(int32_t index) const; // index < aircraftSymbolHead().count

    size_t badOffset() const
    {
        return badOffset_;
    }

private:
    std::span<const uint8_t> file_;
    HudLayoutRecord head_{};
    size_t badOffset_ = 0;
};

} // namespace reborn::data
