// What the cockpit's instruments read of a flight, and what they keep from picture to picture (.claude/docs/scene.md
// "The instruments"). A renderer that draws them again (the modern one, in a window wider than 4:3) has both from the
// list's record.
#pragma once

#include "core/Types.h"
#include "scene/RadarScreenInputs.h"

#include <array>

namespace reborn::scene
{

// The cockpit's items after its pictures and the HUD, in the original's order.
enum class Instrument : uint8_t
{
    Readouts, // the flight's data beside the front while the pilot looks far off it
    Compass,
    RadarScreen,  // from here on: chosen only without a padlock
    AlphaAndLoad,
    RadarAltimeter,
    WarningLamps,
    SelectedStationLamps,
    ReadyStationLamps,
    Attitude,
    Climb, // the variometer with the turn needle and the slip ball
    Decoys,
    Airspeed,
    Rpm,
    Altimeter,
    Hsi,
    LeftTemperature,
    RightTemperature,
    SwitchLamps,
    RightFlapLamps,
    RadarWarningLamps,
    FuelLow,
    FuelHigh,
    LeadingEdge,
    Range,
    FlagLamps,
    GroundRightLamp,
};
inline constexpr size_t kInstruments = 26;

struct InstrumentInputs
{
    int32_t alpha = 0;
    int32_t load = 0; // 0x80 = 1 g
    int32_t leastLoad = 0;
    int32_t mostLoad = 0;
    int32_t indicatedSpeed = 0;
    int32_t speed = 0;
    int32_t mach = 0;              // 0x1000 = 1
    int32_t heightAboveGround = 0; // metres
    int32_t contactHeight = 0;     // the wheels' (0x20 a metre)
    int32_t smoothedAltitude = 0;  // metres
    int32_t height = 0;            // the position's (0x20 a metre)
    int32_t climb = 0;
    int32_t turnRate = 0;
    int32_t slip = 0;
    int32_t heading = 0;
    int32_t bank = 0;
    int32_t pitch = 0;
    int32_t drift = 0;            // the flight path's angle off the nose, across
    std::array<int32_t, 2> rpm{}; // 0x1000 = 100 %
    std::array<int32_t, 2> temperature{};
    int32_t fuel = 0; // kg * 1024
    int32_t leadingEdge = 0;
    int32_t decoys = 0;
    // The navigation.
    int32_t masterMode = 0;
    int32_t navMode = 0;
    int32_t landingPhase = 0;
    int32_t courseError = 0;
    int32_t directorPitch = 0;
    int32_t targetBank = 0;
    int32_t wantedAltitude = 0; // the route's (0x20 a metre)
    int32_t heldAltitude = 0;   // the autopilot's
    bool altitudeHeld = false;  // its lamp is on
    int32_t legCourse = 0;
    int32_t wantedCourse = 0;
    int32_t distance = 0;
    int32_t localizer = 0;
    int32_t glidePath = 0;
    // The lamps' words, a bit a lamp.
    uint32_t switchLamps = 0;
    uint32_t warningLamps = 0;
    uint32_t radarWarningLamps = 0;
    uint32_t selectedStations = 0;
    uint32_t readyStations = 0;
    uint32_t cockpitFlags = 0;
    // The radar screen's own, read with these (scene.md "The radar screen").
    RadarScreenInputs screen{};
};

// The rear-view mirrors (scene.md "The mirrors"), three items of the cockpit between the compass and the radar screen.
inline constexpr size_t kCockpitMirrors = 3;

// A mirror as the cockpit's choice left it: shown when its box meets the clip (with the option on and its file read),
// its place and box from its file, and the view camera's light, sun and flags at that choice, which its own camera
// keeps until the next (the original's Mirror_syncCamera).
struct MirrorChoice
{
    bool shown = false;
    int16_t x = 0;
    int16_t y = 0;
    int16_t width = 0;
    int16_t height = 0;
    uint16_t cameraFlags = 0;
    core::fixed::Vector3s sunDirection{};
    int16_t sunLight = 0;
    int16_t ambient = 0;
};

// What the instruments keep from picture to picture: which show (chosen when the pan or the padlock changes), the
// slip balls' smoothed places and the counters' lengths (an old text is cleared by its length).
struct InstrumentState
{
    std::array<bool, kInstruments> shown{};
    int32_t climbSlip = 0;
    int32_t attitudeSlip = 0;
    int32_t machLength = 0;
    int32_t decoysLength = 0;
    int32_t rangeLength = 0;
    RadarScreenState screen{}; // the radar screen's zoom, marker and number
    std::array<MirrorChoice, kCockpitMirrors> mirrors{};
};

} // namespace reborn::scene
