// The HUD (.claude/docs/scene.md "The HUD"): the original's head-up display drawn into the overlay as its HUD draws
// it from hsu27hud.dat: the navigation mode's elements (the mode's name, the heading tape, the speed, the altitude or
// the height above the ground, the pitch line, the aircraft symbol turned by the bank, the fixed symbols, the
// waypoint's circle and distance, the route's speed and altitude, the landing's scale and cross), the letters, the
// cross near the ground; nothing with the HUD's failure. The other master modes' own elements come with the fire
// control (M6c): in them only the speed, the altitude, the tape and the mode's name are drawn.
#pragma once

#include "core/FixedMath.h"
#include "core/Types.h"
#include "data/HudLayout.h"
#include "scene/Overlay.h"

#include <span>

namespace reborn::scene
{

class OverlayData;

// The HUD's place on the cockpit's picture and its box around it (the original's code sets them).
inline constexpr int16_t kHudCentreX = 0x13F;
inline constexpr int16_t kHudBoxLeft = -0x7F;
inline constexpr int16_t kHudBoxTop = -0x7F;
inline constexpr int16_t kHudBoxRight = 0x7F;
inline constexpr int16_t kHudBoxBottom = 0x74;

// The failure that leaves the HUD dark, the cockpit's flag of the ground's nearness, the HUD's symbols (the fire
// control's and the navigation's words).
inline constexpr uint32_t kHudFailure = 0x2000;
inline constexpr uint16_t kHudNearGround = 0x2000;
enum HudSymbol : uint32_t
{
    kHudWaypoint = 0x2,       // the waypoint's circle (navigation)
    kHudLaunch = 0x10,        // ПР
    kHudRangeReadout = 0x80,  // the time of flight
    kHudBreakAway = 0x100,    // ОТВ
    kHudLetterS = 0x800,      // С
    kHudLaunchBlink = 0x1000, // ПР blinking while the weapon can fire
    kHudRouteData = 0x8000,   // the route's speed and altitude (navigation)
};

// The navigation's modes (the HUD's names of them).
enum HudNavMode : int32_t
{
    kNavNone = 0,
    kNavLanding = 3,
};

// What the HUD reads, as the original keeps it.
struct HudInputs
{
    // The player's aircraft.
    int32_t speed = 0;
    bool onWheels = false;         // regime 0
    int32_t airDensity = 1;        // the least speed in the air is that of the dynamic pressure 0x1E at it
    int32_t heightAboveGround = 0; // metres
    int32_t contactHeight = 0;     // the gear's contact height, 1/32 m
    int32_t smoothedAltitude = 0;
    int32_t heading = 0; // 14 bits
    int32_t bank = 0;
    int32_t pitch = 0;
    int16_t sinkRate = 0; // the flight path's step's y (the landing's scale)
    uint32_t failures = 0;
    uint16_t cockpitFlags = 0;
    uint32_t simClock = 0; // the blinking letters
    // The master mode and the navigation.
    int16_t masterMode = 0;
    int32_t navMode = kNavNone;
    uint32_t hudSymbols = 0;
    int32_t directorBank = 0; // the waypoint's circle's place (angles)
    int32_t directorPitch = 0;
    int32_t wantedSpeed = 0;
    int16_t wantedAltitude = 0;
    int32_t waypointDistance = 0;
    int32_t landingPhase = 0; // 2: the landing cross instead of the pitch line
    int32_t localizer = 0;
    int32_t glidePath = 0;
    // The fire control's (M6c; 0 until then).
    bool sensorOn = false;
    bool lockHeld = false;
    bool radarSearching = false;
    bool eosSearching = false;
    bool searchBlocked = false;
    bool canFire = false;
    int16_t flightTime = 0;
};

// The HUD into the list at the cockpit's view centre (the list's centre is the cockpit picture's offset): the view
// moved to the HUD's centre and clipped to its box, the HUD's colour, its parts in the original's order.
void drawHud(OverlayList& list, const OverlayData& data, const HudInputs& in, const core::fixed::TrigTables& trig);

// A tape (the heading's) at its place: the view centre moved there, the clip narrowed to the tape's box; when any
// of it shows, its frame, its ticks slid by the value's part of a step, and its labels each side of the value's step.
void drawTape(OverlayList& list, const OverlayData& data, const data::HudPlace& place, const data::HudTapeRecord& tape,
              int32_t value);

// Whether the HUD's box meets the clip around the view centre (the original's item test; the sums in 16 bits).
bool hudInView(int16_t centreX, int16_t centreY, const OverlayClip& clip);

// The original's turn of points (x, y pairs) by an angle with the screen's aspect: below 0x2D either way a copy;
// else x' = (x cos >> 14) - (y sinA >> 14), y' = (x sinB >> 14) + (y cos >> 14), sinA and sinB the sine scaled by
// a / b and b / a, each term cut to 16 bits. A count of 0 or less turns nothing.
void rotatePoints(std::span<int16_t> out, std::span<const int16_t> in, int32_t count, int32_t angle, int16_t aspectA,
                  int16_t aspectB, const core::fixed::TrigTables& trig);

// The heading tape's label (the original's): the value's tens, brought into 0..36 (36 kept, a slip), in the format.
size_t headingLabel(std::span<char> out, std::string_view format, int32_t value);

} // namespace reborn::scene
