// The 2D overlay's tables of the player's FSIM.LBB (.claude/docs/scene.md "The 2D overlay"): the status line's format
// and its texts (the views' names, the sides'), the HUD's formats, letters and modes' names, its colour and its
// angles' scale, the fonts' and the cockpit pictures' file names, the wingmen's radio's calls. Nothing of the original
// is copied: each is read at its place, the formats as the original's C library would get them.
#pragma once

#include "core/Types.h"

#include <array>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::data
{

// The places in SCE 1.5's FSIM.LBB.
inline constexpr uint32_t kStatusLineFormatAddress = 0x4640F0; // the status line's format
inline constexpr uint32_t kViewNamesAddress = 0x464068;        // 12 addresses: each view's name, by its index
inline constexpr uint32_t kSideTextsAddress = 0x4640D8;        // "Me", "Friend", "Enemy": 3 texts 8 bytes apart
inline constexpr uint32_t kNoSideTextAddress = 0x4659C0;       // the side and the name of no object
inline constexpr uint32_t kNoNameTextAddress = 0x4659C4;
inline constexpr uint32_t kBlankNameAddress = 0x4621D0; // the name of an object of no class with a name of its own
inline constexpr uint32_t kHudFormatsAddress = 0x462978;      // the HUD's formats, 4 bytes apart (kHudFormat*)
inline constexpr uint32_t kMasterModeNamesAddress = 0x4628F0; // 6 addresses: the master modes' names
inline constexpr uint32_t kNavModeNamesAddress = 0x462908;    // 4 addresses: the navigation's modes' names
inline constexpr uint32_t kHudAngleScaleAddress = 0x463184;   // the HUD's pixels for 0x472 of angle: x, then y 4 on
inline constexpr uint32_t kHudColourAddress = 0x46318C;       // the HUD's colour (an engine colour)
inline constexpr uint32_t kFont8x8NameAddress = 0x47E370;
inline constexpr uint32_t kFont8x16NameAddress = 0x47E360;
inline constexpr uint32_t kStatusFontNameAddress = 0x462D34;
inline constexpr uint32_t kCockpitPictureNameAddress = 0x4631E0; // "sw00.img": its two digits count the pictures
inline constexpr uint32_t kRadioTextsAddress = 0x464090;         // 17 addresses: the radio's calls' texts (sim/Radio.h)
inline constexpr size_t kRadioTexts = 17;

// The HUD's formats by their place after kHudFormatsAddress (4 bytes each).
enum HudFormat : uint8_t
{
    kHudFormatHeadingLabel = 0,      // the heading tape's labels (tens of degrees)
    kHudFormatRouteSpeed = 2,        // the route's speed and altitude (navigation)
    kHudFormatRouteAltitude = 3,     //
    kHudFormatSpeed = 4,             // the speed (km/h)
    kHudFormatHeight = 5,            // the height above the ground (below 600 m)
    kHudFormatAltitude = 7,          // the altitude
    kHudLetterSensor = 8,            // А: a sensor on
    kHudLetterRadarSearch = 9,       // И
    kHudLetterEosSearch = 10,        // Т
    kHudLetterC = 11,                // С
    kHudLetterLaunchBlink = 12,      // ПР, blinking while the weapon can fire
    kHudLetterLaunch = 13,           // ПР
    kHudLetterBreakAway = 14,        // ОТВ
    kHudFormatPitch = 15,            // the pitch line's degrees
    kHudFormatRangeScale = 16,       // the range scale's length (km)
    kHudFormatTargetSpeed = 17,      // the target's speed (km/h)
    kHudFormatTargetAltitude = 18,   // the target's altitude (tens of metres)
    kHudFormatFlightTime = 20,       // the time of flight (seconds and tenths)
    kHudFormatWaypointDistance = 22, // the waypoint's distance (km and tenths)
    kHudFormatGunRounds = 24,        // the gun's rounds
    kHudFormatStationRounds = 25,    // a station's weapon: its rounds and its label
    kHudFormats = 26,
};

inline constexpr size_t kViewNames = 12;
inline constexpr size_t kMasterModes = 6;
inline constexpr size_t kNavModes = 4;
// The bytes of a mode's name the HUD draws (from its place, its 0 byte included when it is shorter).
inline constexpr size_t kModeNameBytes = 5;

// A text of the file: its bytes up to its first 0 byte (at most kMaxText).
struct OverlayText
{
    static constexpr size_t kMaxText = 96;

    std::array<char, kMaxText> bytes{};
    uint8_t length = 0;

    std::string_view view() const
    {
        return {bytes.data(), length};
    }
};

struct OverlayTables
{
    OverlayText statusLineFormat;
    std::array<OverlayText, kViewNames> viewNames{}; // a view without a name: empty
    std::array<OverlayText, 3> sideTexts{};          // me, a friend, an enemy
    OverlayText noSide;
    OverlayText noName;
    OverlayText blankName; // a still ground object's (the objects' own name)
    std::array<OverlayText, kHudFormats> hudFormats{};
    std::array<std::array<char, kModeNameBytes>, kMasterModes> masterModeNames{};
    std::array<std::array<char, kModeNameBytes>, kNavModes> navModeNames{};
    int16_t hudAngleScaleX = 0;
    int16_t hudAngleScaleY = 0;
    uint8_t hudColour = 0;
    OverlayText font8x8Name;
    OverlayText font8x16Name;
    OverlayText statusFontName;
    OverlayText cockpitPictureName;
    std::array<OverlayText, kRadioTexts> radioTexts{}; // by the call (sim::RadioCall)
};

// The tables from FSIM.LBB's bytes; nothing when a place, or a text's end, is not in the file.
std::optional<OverlayTables> readOverlayTables(std::span<const uint8_t> fsim);

} // namespace reborn::data
