// The navigation computer of the master mode НАВ (.claude/docs/avionics.md "The navigation"): its submodes (none, the
// route, the return home, the landing and its three phases), the next mode, the director, and the autopilot's targets
// it sets each step in НАВ; the player's aircraft runs it from its update (.claude/docs/flight-model.md "The step").
#pragma once

#include "core/FixedMath.h"
#include "core/Types.h"
#include "sim/Airfields.h"

namespace reborn::sim
{

class PlayerAircraft;
class World;

// What the avionics ask the HUD to show (PlayerAircraft::hudSymbols): the navigation's two and the fire control's.
enum HudSymbol : uint32_t
{
    kHudSymbolWaypoint = 0x2,     // the waypoint's circle at the director
    kHudSymbolMayFire = 0x10,     // ПР: the target inside the weapon's zone
    kHudSymbolFlightTime = 0x80,  // the weapon's time of flight
    kHudSymbolTooNear = 0x100,    // ОТВ: the target nearer than the weapon's shortest range
    kHudSymbolOwnSide = 0x800,    // С: the target is the player's side's
    kHudSymbolNoRange = 0x1000,   // the target's distance is not known: no zone
    kHudSymbolRouteData = 0x8000, // the wanted speed and altitude
};

class Navigation
{
public:
    // НАВ's submodes, the HUD's names: НАВ, МАРШ, ВОЗВ, ПОС.
    enum Mode : int32_t
    {
        kNone = 0,
        kRoute = 1,
        kReturn = 2,
        kLanding = 3,
    };
    // The landing's phases.
    enum Phase : uint8_t
    {
        kToThreshold = 1, // to the threshold, then onto the localizer
        kGlidePath = 2,   // on the glide path: the runway lined up, the height along its slope
        kFlare = 3,       // past the touchdown: the runway's course held until on the wheels
    };
    static constexpr int16_t kNoAirfield = 6; // `airfield` when the home is none of the six slots

    // As the aircraft is placed: НАВ, the landing's first phase, home the airfield nearest to the route's last point
    // and its approach.
    void start(const PlayerAircraft& player, const World& world);
    // The next submode (the "next" button in НАВ, a route's or a return's end, the master-mode button in НАВ, the
    // gear lowered): the autopilot's functions and targets set again, then НАВ → МАРШ (or ВОЗВ without a waypoint to
    // fly to) → ВОЗВ → ПОС → НАВ.
    void nextMode(PlayerAircraft& player, const World& world);
    // Each step in НАВ: the HUD's symbols, the submode's step; on the wheels no pitch or bank wanted.
    void step(PlayerAircraft& player, World& world);

    // The parts, also for the tests.
    // To a point: the course error from the flight path's level direction, the wanted course, the level distance.
    void toPoint(const PlayerAircraft& player, const core::fixed::TrigTables& trig,
                 const core::fixed::Vector3i& point);
    // The pitch the autopilot wants for `wantedAltitude`.
    // (`whole`: Correction::Rounding, here and below.)
    void holdAltitude(PlayerAircraft& player, const core::fixed::TrigTables& trig, bool whole = false);
    // The bank (or the rudder's trim when nearly on course) the autopilot wants for `courseError`.
    void holdCourse(PlayerAircraft& player);
    // On the glide path: the bank against the side offset and the drift across the runway.
    void alignRunway(PlayerAircraft& player, bool whole = false);
    // The HSI's leg: the route's leg from the previous waypoint in МАРШ, else the runway's heading.
    void setLegCourse(const PlayerAircraft& player, const core::fixed::TrigTables& trig);

    int32_t mode = kNone;
    uint8_t landingPhase = kToThreshold;
    int16_t airfield = 0;     // the home airfield's slot (the return's key steps through them)
    int32_t approachSlot = 0; // the slot whose approach is flown to (the nearest to `airfield`'s)
    Approach approach{};      // its approach
    size_t speedTable = 0;    // the approach speeds' table, chosen by the mass on the glide path
    uint16_t legCourse = 0;   // the HSI's leg, a compass course
    int16_t directorBank = 0;
    int16_t directorPitch = 0;
    int16_t wantedSpeed = 0;
    int16_t wantedAltitudeM = 0; // metres
    uint16_t wantedCourse = 0;   // in the heading's convention
    int32_t wantedAltitude = 0;
    int32_t altitudeError = 0; // the altitude hold's integral
    int32_t distance = 0;      // to the point or the threshold, level
    int16_t courseError = 0;
    int16_t localizer = 0; // the deviation bars on the glide path
    int16_t glidePath = 0;
    int32_t lateral = 0; // the side offset from the runway's axis
    int32_t flareTimer = 0;

private:
    void route(PlayerAircraft& player, World& world);
    void returnHome(PlayerAircraft& player, World& world);
    void landing(PlayerAircraft& player, World& world);
    void stepDirectorPitch(const PlayerAircraft& player);
};

} // namespace reborn::sim
