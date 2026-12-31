// What the HUD reads (.claude/docs/scene.md "The HUD"), as the original keeps it: the player's aircraft, the master
// mode, the navigation and the fire control. Apart from Hud.h so the overlay's list can keep the inputs its HUD was
// drawn with (the modern renderer draws the HUD's world-bound parts again from them).
#pragma once

#include "core/Types.h"

#include <array>
#include <string_view>

namespace reborn::scene
{

// The navigation's modes (the HUD's names of them).
enum HudNavMode : int32_t
{
    kNavNone = 0,
    kNavLanding = 3,
};

// The master modes as the keys count them (the HUD's part of each).
enum HudMasterMode : int32_t
{
    kHudModeNavigation = 0,
    kHudModeLongRange = 1,   // ДВБ
    kHudModeCloseCombat = 2, // БВБ
    kHudModeGround = 3,      // ЗЕМЛЯ
    kHudModeBoresight = 4,   // ФИ0
    kHudModeHelmet = 5,      // ШЛЕМ
};

// A contact of the radar's or the EOS's search.
struct HudContact
{
    int16_t across = 0; // its place in the scan
    int16_t range = 0;  // the distance >> 8 (the EOS's: its elevation in the scan)
};

// A direction as the fire control keeps it: across and up.
struct HudAngles
{
    int16_t azimuth = 0;
    int16_t elevation = 0;
};

// The fire control's part of the HUD's inputs.
struct HudFireControl
{
    static constexpr int32_t kMaxContacts = 10;

    bool radarOn = false; // the radar holds a target
    bool eosOn = false;   // the EOS does
    bool radarSearching = false;
    bool eosSearching = false;
    bool gunMode = false;
    bool ripple = false;
    bool lockKey = false; // the lock button held
    bool canFire = false;
    int16_t contactCount = 0;
    int16_t currentContact = 0;
    std::array<HudContact, kMaxContacts> contacts{};
    int32_t distance = 0;
    int16_t minRange = 0; // the weapon's zone, distance >> 8
    int16_t maxRange = 0;
    int16_t aspect = 0;     // the target's, 14 bits
    HudAngles direction{};  // to the target
    HudAngles zone{};       // the target's place in the search zone
    HudAngles mark{};       // the aim mark
    HudAngles gunMark{};    // the gun's and the bombs' mark
    HudAngles point{};      // the ground radar's point
    HudAngles look{};       // where the pilot looks
    bool seekerAim = false; // the aim mode of the infrared missiles' own seeker
    int16_t flightTime = 0; // 1/16 s
    int16_t rounds = 0;
    uint16_t readyStations = 0;
    uint16_t selectedStations = 0;
    // The weapon chosen: a gun, else the station it was chosen at and its label.
    bool gun = false;
    int16_t station = 0;
    std::array<char, 12> label{};
    uint8_t labelLength = 0;
    // The locked target's.
    int32_t targetSpeed = 0;
    int32_t targetHeight = 0; // world units

    bool sensorOn() const
    {
        return radarOn || eosOn;
    }

    std::string_view labelText() const
    {
        return {label.data(), labelLength};
    }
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
    // The fire control.
    HudFireControl fire{};
    // The funnel's (the gun mode with no target): the accelerations and the axes they are taken against.
    int16_t liftAccel = 0;
    int16_t sideAccel = 0;
    int16_t flightUpY = 0; // the flight path's up axis' y
    int16_t pathUpZ = 0;   // the z of the second row of the path's axes transposed
};

} // namespace reborn::scene
