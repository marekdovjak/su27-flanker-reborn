// The time of day as the original computes it once a picture (.claude/docs/sim.md "The time of day"): every 9th
// picture its keys interpolated by the time: the sun's light and direction, the ambient light, the day's colours, the
// camera's flags by the time windows and the scene's slots they set, the cockpit's light. Kept in the simulation's
// frame, since the simulation reads the sun (sim.md "What the simulation reads from the picture"); the palette's fade
// and glare made from it are the picture's (scene).
#pragma once

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "core/Types.h"
#include "data/FsimTables.h"
#include "data/Palette.h"
#include "data/TimeOfDay.h"

#include <array>

namespace reborn::sim
{

// The camera's flags the original names (the camera's +0x14; sim.md "The time of day").
enum CameraFlag : uint16_t
{
    kCameraDay = 0x1,        // 6:30..19:30: the models' shadows
    kCameraSun = 0x2,        // 5:00..21:00: the sun drawn
    kCameraDusk = 0x40,      // its scene slot 0x1E
    kCameraTwilight = 0x80,  // its scene slot 0x1F
    kCameraTimeBits = 0x1FF, // the bits the time windows set
    kCameraMapView = 0x8000, // the map and the clock views: the fixed palette, no time of day's colours
};

// What the time of day sets when the flight starts: the sun's object made (its light, the ambient, the sun above and
// towards -z, the camera's flags), the counts the original's data start with.
inline constexpr int16_t kStartSunLight = 0x3333;
inline constexpr int16_t kStartAmbient = 0x2999;
inline constexpr uint16_t kStartCameraFlags = 0x3E01;
// The pictures between two refreshes: the countdown is set to this and a refresh runs when it falls below 0.
inline constexpr int32_t kTimeOfDayCountdown = 8;
// The night's scene slot is 7 before this time and after the next (steps from midnight, exclusive), else 0.
inline constexpr int32_t kNightEnds = 0x46500;    // 5:00
inline constexpr int32_t kNightStarts = 0x127500; // 21:00
// The cockpit's light: full and at night, and the bits it keeps.
inline constexpr int32_t kCockpitLightFull = 0x4000;
inline constexpr int32_t kCockpitLightNight = 0x2000;

// The game's colours the time of day keeps (the day's, 160..235) as R, G, B bytes.
using DayColours = std::array<uint8_t, 3 * data::kDayColours>;

// The time of day's state (the original's globals and the view camera's fields it writes).
struct TimeOfDayState
{
    int32_t countdown = 0;       // pictures until the next refresh: a refresh when it falls below 0
    int32_t flagsCountdown = -1; // the flags' own countdown (set to -1 by every look at the windows)
    // The keys around the time: their table times and files.
    int32_t beforeTime = 0;
    int32_t afterTime = 0;
    data::TimeKeyRecord before{};
    data::TimeKeyRecord after{};
    int16_t sunLight = kStartSunLight;
    int16_t ambient = kStartAmbient;
    core::fixed::Vector3s sunDirection{}; // towards the sun, 1.14, y up
    int32_t sunHeight = 0;                // sin^2 of the sun's elevation (the glare's most), at most 0x4000
    uint16_t cameraFlags = kStartCameraFlags;
    // The scene's slots the time sets: the night's (7 or 0), the dusk's (0x1E or 0) and the twilight's (0x1F or 0).
    int16_t nightSlot = 0;
    int16_t duskSlot = 0;
    int16_t twilightSlot = 0;
    DayColours dayColours{};       // the game's colours 160..235 now
    int32_t cockpitLight = 0;      // the cockpit's brightness (0x2000..0x4000, bits 0x7F00)
    bool cockpitLightHeld = false; // the original's flag that stops the cockpit's light (never set in a flight)
    uint32_t refreshTime = 0;      // the steps' time of the last refresh
    uint32_t refreshes = 0;        // refreshes since the flight began
};

class TimeOfDay
{
public:
    // The tables and the keys' files (indexed as the tables' entries), the trigonometry and the game's colours
    // 160..235 the day's colours start as (FSIM.LBB's).
    void setData(const data::TimeOfDayTables* tables, const data::TimeKeyRecord* keys, const data::TrigTableData* trig,
                 const DayColours& startColours);

    // The flight starts: the sun's object made (its light, the ambient, the direction normalised from (0, 1, -1), the
    // camera's flags) and the original's start values.
    void start();

    // The part of the original's UpdateSunNow at a picture's end before its palette: the countdown, and a refresh
    // when it runs out. True when the refresh changed a byte of the day's colours.
    bool pictureEnd(uint32_t timeSteps);

    // UpdateTimeOfDay: the countdown set again, the keys found when the time left them, the light, the ambient and
    // the sun interpolated, the sun's height, the cockpit's light, then the camera's flags and the slots by the time
    // windows and the day's colours. The count of the day's colours' bytes that changed.
    int32_t refresh(uint32_t timeSteps);

    // The time of day of a steps' time: past the first day (t - 1) % day + 1.
    static int32_t dayTime(uint32_t timeSteps);
    // The cockpit's brightness at a steps' time, before its bits are kept (& 0x7F00).
    static int32_t cockpitBrightness(const data::TimeOfDayTables& tables, uint32_t timeSteps);

    TimeOfDayState state;

    bool hasData() const
    {
        return tables_ != nullptr;
    }

private:
    void loadKeys(int32_t time);
    void updateCockpitLight(uint32_t timeSteps);

    const data::TimeOfDayTables* tables_ = nullptr;
    const data::TimeKeyRecord* keys_ = nullptr;
    const data::TrigTableData* trig_ = nullptr;
    DayColours startColours_{};
};

// Noon in the time of day's steps: the time the data viewer shows the day's colours at.
inline constexpr uint32_t kNoonSteps = 12 * 3600 * 16;

// The game's colours as the frame shows them at a time of the day: FSIM.LBB's, the day's colours those of the time of
// day refreshed at that time (steps from midnight, past days too).
data::GamePalette paletteAt(const data::GamePalette& game, const data::TimeOfDayTables& tables,
                            const data::TimeKeyRecord* keys, const data::TrigTableData& trig, uint32_t timeSteps);

} // namespace reborn::sim
