// What the HUD reads (.claude/docs/scene.md "The HUD"), as the original keeps it: the player's aircraft, the master
// mode and the navigation; the fire control's parts are 0 until M6c. Apart from Hud.h so the overlay's list can keep
// the inputs its HUD was drawn with (the modern renderer draws the HUD's world-bound parts again from them).
#pragma once

#include "core/Types.h"

namespace reborn::scene
{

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

} // namespace reborn::scene
