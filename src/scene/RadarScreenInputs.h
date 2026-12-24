// What the cockpit's multifunction radar screen reads of a flight and keeps between pictures
// (.claude/docs/scene.md "The radar screen"). Apart from its drawing, so that the instruments' inputs can carry it.
#pragma once

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "data/Mission.h"
#include "sim/RadarScreenContacts.h"

#include <array>

namespace reborn::scene
{

// The screen's place and box on the cockpit's pictures (the original's).
inline constexpr int16_t kRadarScreenX = 0x223;
inline constexpr int16_t kRadarScreenY = 0x193;
inline constexpr int16_t kRadarScreenHalfX = 0x42;
inline constexpr int16_t kRadarScreenHalfY = 0x40;

// The frame's marks, the flags `drawFrame` takes (the scope's table in `FSIM.LBB` holds them too).
enum ScreenFrame : uint32_t
{
    kFramePlain = 0x1,      // the background in the plain colour (no picture: the screen's failure, the scope's edge)
    kFrameGrid = 0x2,       // the grid of thirds
    kFrameScale = 0x4,      // the scale at the top right
    kFrameNumber = 0x8,     // the number at the top left (the scope: the ground point's distance)
    kFrameMarker = 0x20,    // the marker glyph at the marker's place
    kFrameSquare = 0x40,    // a square of +-20 in the middle
    kFrameEdgeMarks = 0x80, // the marker's place on the top and the left edges
    kFrameCentre = 0x100,   // the marker glyph in the middle
    kFrameTopPatch = 0x200, // a five-cornered patch at the top
    kFramePicture = 0x400,  // the background in the picture's colour, under a camera's picture
    kFrameBackground = kFramePlain | kFramePicture,
};

// The locked target as the screen writes it.
struct RadarScreenTarget
{
    static constexpr size_t kMaxName = 32;

    bool held = false;
    bool ownSide = false;
    std::array<char, kMaxName> name{};
    uint8_t nameLength = 0;
    core::fixed::Vector3i position{};
    int32_t speed = 0;
    int32_t distance = 0;
    int32_t closingSpeed = 0;
};

// A waypoint of the player's route as the map draws it.
struct RadarScreenWaypoint
{
    core::fixed::Vector3i position{};
    int16_t kind = 0;
};

// An airfield's runway as the map draws it.
struct RadarScreenAirfield
{
    core::fixed::Vector3i position{};
    int16_t heading = 0;
};

// What the radar screen reads of a flight.
struct RadarScreenInputs
{
    static constexpr size_t kAirfields = 6;
    static constexpr size_t kEmitters = 10;

    bool failed = false; // the screen's own failure: its background alone
    int32_t zoom = 0;    // the keys', already clamped by this picture's drawing
    int32_t masterMode = 0;
    int32_t navMode = 0;
    int32_t heading = 0;
    core::fixed::Vector3i position{};
    // The fire control.
    bool radarOn = false;
    bool eosOn = false;
    bool radarSearching = false;
    bool eosSearching = false;
    int32_t aimMode = 0;
    int32_t groundStep = 0;
    int32_t cursorX = 0;
    int32_t cursorY = 0;
    int32_t azimuth = 0; // the TV's look, the direction to the aim point
    int32_t elevation = 0;
    bool pointSeen = false;
    core::fixed::Vector3i point{}; // the ground radar's
    int32_t pointAzimuth = 0;
    int32_t pointElevation = 0;
    int32_t scopeHalfX = 0; // the ground radar's cursor limits
    int32_t scopeHalfY = 0;
    bool tvPicture = false;        // the TV's picture is on (the fire control's line of sight)
    bool groundTargetHeld = false; // the aim point's object
    int32_t contactCount = 0;      // the fire control's own
    int32_t currentContact = 0;
    bool launchBlink = false; // the HUD's launch blink hides the target's texts
    RadarScreenTarget target{};
    // The route.
    std::array<RadarScreenWaypoint, data::Mission::kMaxWaypoints> waypoints{};
    int32_t waypointCount = 0;
    int32_t waypoint = 0;
    // The airfields and, in ВОЗВ or ПОС, the home approach.
    std::array<RadarScreenAirfield, kAirfields> airfields{};
    bool approachShown = false;
    core::fixed::Vector3i approachAirfield{}; // the home airfield's reference point
    core::fixed::Vector3i approachEntry{};    // the approach's first point, 20 km out
    // The radar warning's emitters.
    std::array<core::fixed::Vector3i, kEmitters> emitters{};
    int32_t emitterCount = 0;
    // The screen's contacts, as the simulation's step and the pictures keep them.
    sim::RadarScreenContacts contacts{};
};

// What the screen keeps from picture to picture: the marker's place and the frame's number, which the two looks with a
// camera's picture set before the frame is drawn. The zoom is the keys' (`sim::KeyState::radarZoom`), which the
// drawing clamps there, as the original clamps its own global.
struct RadarScreenState
{
    int32_t markerX = 0; // 14-bit fractions of the box's half
    int32_t markerY = 0;
    int32_t number = 0;
};

} // namespace reborn::scene
