// The cockpit's instruments' tables of the player's FSIM.LBB (.claude/docs/scene.md "The instruments"): the colours,
// the lamps with their boxes, the needles' curves, the slip balls, the attitude ball's points and lines, the formats
// and the files' names; and the HSI's file hkurs.dat. Nothing of the original is copied: each is read at its place.
#pragma once

#include "core/Types.h"
#include "data/HudLayout.h"
#include "data/OverlayTables.h"
#include "data/Symbol.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace reborn::data
{

// The places in SCE 1.5's FSIM.LBB.
inline constexpr uint32_t kCompassGlyphNameAddress = 0x462CB0; // "heye.dat"
inline constexpr uint32_t kInstrumentColoursAddress = 0x462DB0;
inline constexpr uint32_t kSwitchLampsAddress = 0x462DC0;
inline constexpr uint32_t kRightFlapLampsAddress = 0x462DE8;
inline constexpr uint32_t kWarningLampsAddress = 0x462E00;
inline constexpr uint32_t kRadarWarningLampsAddress = 0x462E98;
inline constexpr uint32_t kSelectedStationLampsAddress = 0x462F38;
inline constexpr uint32_t kReadyStationLampsAddress = 0x462FA8;
inline constexpr uint32_t kFlagLampsAddress = 0x463018;
inline constexpr uint32_t kGroundRightLampAddress = 0x463040;
inline constexpr uint32_t kAlphaCurveAddress = 0x463058;
inline constexpr uint32_t kLoadCurveAddress = 0x463080;
inline constexpr uint32_t kTemperatureCurveAddress = 0x4630D0;
inline constexpr uint32_t kRpmCurveAddress = 0x4630F8;
inline constexpr uint32_t kHeightCurveAddress = 0x463110;
inline constexpr uint32_t kAirspeedCurveAddress = 0x463140;
inline constexpr uint32_t kDecoysFormatAddress = 0x463314;
inline constexpr uint32_t kRangeFormatAddress = 0x463318;
inline constexpr uint32_t kAttitudeSlipBallAddress = 0x463770; // a symbol
inline constexpr uint32_t kAttitudeScaleAddress = 0x463788;    // a symbol
inline constexpr uint32_t kBankDirectorPointAddress = 0x46379C;
inline constexpr uint32_t kAttitudePointsAddress = 0x4637A0; // the bank's symbol: its points, then its lines
inline constexpr uint32_t kAttitudeLinesAddress = 0x4637C8;
inline constexpr uint32_t kAttitudeSlipRowsAddress = 0x4637E8;
inline constexpr uint32_t kAttitudeTapeNameAddress = 0x46380C; // "htan.img"
inline constexpr uint32_t kSlipBallAddress = 0x463F00;         // a symbol
inline constexpr uint32_t kClimbCurveAddress = 0x463F10;
inline constexpr uint32_t kTurnCurveAddress = 0x463F40;
inline constexpr uint32_t kSlipRowsAddress = 0x463F50;
inline constexpr uint32_t kHsiNameAddress = 0x4645B8; // "hkurs.dat"
inline constexpr uint32_t kHsiDistanceFormatAddress = 0x4645C4;
inline constexpr uint32_t kReadoutsShapeAddress = 0x4657E0;     // a shape: its head and its points
inline constexpr uint32_t kReadoutsGlyphNameAddress = 0x4657FC; // "hminihud.dat"
inline constexpr uint32_t kReadoutPitchFormatAddress = 0x46580C;
inline constexpr uint32_t kReadoutSpeedFormatAddress = 0x465810;
inline constexpr uint32_t kReadoutHeightFormatAddress = 0x465814;
inline constexpr uint32_t kReadoutAltitudeFormatAddress = 0x46581C;
inline constexpr uint32_t kReadoutLeftRpmFormatAddress = 0x465820;
inline constexpr uint32_t kReadoutRightRpmFormatAddress = 0x465824;
// The radar screen's (`scene.md` "The radar screen").
inline constexpr uint32_t kRadarScreenColourAddress = 0x46304C;
inline constexpr uint32_t kRadarRouteColourAddress = 0x463050;
inline constexpr uint32_t kScopeDistancesAddress = 0x465660;  // the scope camera's distance by the ground step
inline constexpr uint32_t kScopeFrameFlagsAddress = 0x465668; // its frame's flags by the ground step
inline constexpr uint32_t kRadarScaleFormatAddress = 0x465670;
inline constexpr uint32_t kRadarCornerNumberFormatAddress = 0x465674;
inline constexpr uint32_t kRadarScreenGlyphNameAddress = 0x465678; // "tv.dat"
inline constexpr uint32_t kRadarOwnSideTextAddress = 0x465680;     // the one letter of a target of the player's side
inline constexpr uint32_t kRadarAltitudeFormatAddress = 0x465684;
inline constexpr uint32_t kRadarSpeedFormatAddress = 0x46568C;
inline constexpr uint32_t kRadarDistanceFormatAddress = 0x465690;
inline constexpr uint32_t kRadarClosingSpeedFormatAddress = 0x465698;

inline constexpr size_t kInstrumentColours = 6;
// The ground radar's steps the scope's two tables hold a value for (FireControl::groundStep is 0..2; the fourth is the
// original's own spare).
inline constexpr size_t kGroundSteps = 4;
// The radar screen's glyph file tv.dat: its offsets, counted as the HUD's layout's from 4 bytes before the file.
inline constexpr size_t kRadarScreenGlyphs = 48;
inline constexpr uint16_t kRadarScreenOffsetBase = 4;

#pragma pack(push, 1)

// An instrument's colours: what it draws in, and what its text is cleared with before (the same: not cleared).
struct REBORN_PACKED InstrumentColour
{
    uint8_t colour;
    uint8_t background;
};

// A lamp: within its box the pixels of the panel's colour `unlit` become `lit` (engine colours; the same: no lamp).
struct REBORN_PACKED Lamp
{
    uint8_t unlit;
    uint8_t lit;
    int16_t left;
    int16_t top;
    int16_t right;
    int16_t bottom;
};

// A point of a needle's curve: the value shown and the needle's angle (14-bit).
struct REBORN_PACKED CurvePoint
{
    int16_t value;
    int16_t angle;
};

#pragma pack(pop)

static_assert(sizeof(InstrumentColour) == 2);
static_assert(sizeof(Lamp) == 10);
static_assert(offsetof(Lamp, left) == 2);
static_assert(sizeof(CurvePoint) == 4);

template <size_t kPoints>
using Curve = std::array<CurvePoint, kPoints>;

// A shape of points drawn as lines, a line per pair, turned by an angle.
struct InstrumentShape
{
    static constexpr size_t kMaxPoints = 64;

    int32_t count = 0; // of its points
    int32_t width = 0; // of its lines
    std::array<HudPlace, kMaxPoints> points{};
};

struct InstrumentTables
{
    std::array<InstrumentColour, kInstrumentColours> colours{};
    std::array<Lamp, 4> switchLamps{};
    std::array<Lamp, 2> rightFlapLamps{};
    std::array<Lamp, 15> warningLamps{};
    std::array<Lamp, 16> radarWarningLamps{};
    std::array<Lamp, 11> selectedStationLamps{};
    std::array<Lamp, 11> readyStationLamps{};
    std::array<Lamp, 4> flagLamps{};
    std::array<Lamp, 1> groundRightLamp{};
    Curve<10> alpha{};
    Curve<13> load{};
    Curve<2> temperature{};
    Curve<2> rpm{};
    Curve<12> height{};
    Curve<14> airspeed{};
    Curve<11> climb{};
    Curve<2> turn{};
    std::array<uint8_t, 16> slipBall{};
    std::array<uint8_t, 18> attitudeSlipBall{};
    std::array<uint8_t, 17> attitudeScale{};
    std::array<uint8_t, 15> slipRows{};         // the slip ball's row by its columns off the middle
    std::array<uint8_t, 26> attitudeSlipRows{}; // the attitude ball's
    HudPlace bankDirector{};
    std::array<HudPlace, 10> attitudePoints{};
    std::array<std::array<int16_t, 2>, 8> attitudeLines{}; // each from a point to a point (0..9)
    InstrumentShape readoutsAircraft;
    OverlayText compassGlyphName;
    OverlayText attitudeTapeName;
    OverlayText hsiName;
    OverlayText readoutsGlyphName;
    OverlayText decoysFormat;
    OverlayText rangeFormat;
    OverlayText hsiDistanceFormat;
    OverlayText readoutPitch;
    OverlayText readoutSpeed;
    OverlayText readoutHeight;
    OverlayText readoutAltitude;
    std::array<OverlayText, 2> readoutRpm{};
    // The radar screen's: its colours, the scope's table by the ground step, its texts.
    uint8_t radarScreenColour = 0;
    uint8_t radarRouteColour = 0;
    std::array<int16_t, kGroundSteps> scopeDistances{};
    std::array<uint16_t, kGroundSteps> scopeFrameFlags{};
    OverlayText radarScaleFormat;
    OverlayText radarCornerNumberFormat;
    OverlayText radarScreenGlyphName;
    OverlayText radarOwnSideText;
    OverlayText radarAltitudeFormat;
    OverlayText radarSpeedFormat;
    OverlayText radarDistanceFormat;
    OverlayText radarClosingSpeedFormat;
};

// The tables from FSIM.LBB's bytes; nothing when a place or a text's end is not in the file, a line of the attitude
// ball names a point it has not, or the readouts' shape has more points than kMaxPoints or fewer than none.
std::optional<InstrumentTables> readInstrumentTables(std::span<const uint8_t> fsim);

// A curve's angle at the value: straight between its points (truncated toward 0), the first and the last beyond them.
int16_t curveAngle(std::span<const CurvePoint> curve, int16_t value);

// The HSI's file (hkurs.dat): 64 words, then the glyphs, the shapes and two tables of bytes they name by offsets.
#pragma pack(push, 1)
struct REBORN_PACKED HsiRecord
{
    int16_t distanceX; // the distance's text
    int16_t distanceY;
    int16_t cardRadius;     // of the card's numbers
    int16_t localizerScale; // the bars' columns and rows at their full deflection
    int16_t glidePathScale;
    uint16_t localizerLengths; // tables of bytes: a bar's half length by its place off the middle
    uint16_t glidePathLengths;
    uint16_t wantedCourseShape;
    uint16_t legCourseShape;
    uint16_t driftShape;
    std::array<uint16_t, 6> cardGlyphs;                   // the card's ticks, turned by one step each
    std::array<std::array<uint16_t, 12>, 4> numberGlyphs; // each of the four quarters' numbers
};
#pragma pack(pop)
static_assert(sizeof(HsiRecord) == 0x80);
static_assert(offsetof(HsiRecord, wantedCourseShape) == 2 * 7);
static_assert(offsetof(HsiRecord, cardGlyphs) == 2 * 10);
static_assert(offsetof(HsiRecord, numberGlyphs) == 2 * 16);

// The offsets in hkurs.dat count from 4 bytes before it, as the HUD's layout's.
inline constexpr uint16_t kHsiOffsetBase = 4;

class HsiLayout
{
public:
    // The file's bytes, which must live while it is used; false when a glyph, a shape or a table's first byte is not
    // in it.
    bool open(std::span<const uint8_t> file);

    const HsiRecord& head() const
    {
        return head_;
    }

    const InstrumentShape& wantedCourse() const
    {
        return wantedCourse_;
    }

    const InstrumentShape& legCourse() const
    {
        return legCourse_;
    }

    const InstrumentShape& drift() const
    {
        return drift_;
    }

    // The byte `index` of the table at an offset (0 past the file's end, where the original reads on).
    uint8_t length(uint16_t table, int32_t index) const;

private:
    std::span<const uint8_t> file_;
    HsiRecord head_{};
    InstrumentShape wantedCourse_;
    InstrumentShape legCourse_;
    InstrumentShape drift_;
};

} // namespace reborn::data
