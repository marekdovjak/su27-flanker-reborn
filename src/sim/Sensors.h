// What a ground unit's sensor sees (.claude/docs/sim.md "A sensor's search"): a radar type's reach for a target (its
// size, its aspect, its jamming), the limits of what it sees (range, speed, height, elevation, the ground between),
// and the search every period: the radar warning to the aircraft it paints, the contacts it gives its unit or, an
// early-warning radar's, its side's contacts.
#pragma once

#include "core/Pose.h"
#include "data/GroundUnitTypes.h"

#include <array>
#include <cstddef>

namespace reborn::sim
{

class World;
class SimObject;
class GroundObject;
struct UnitSensor;

// The kinds of the messages between objects the sensors and the player's fire control send (Message::kind; an
// aircraft's own and its flight's: AircraftMessage, sim/Aircraft.h).
enum MessageKind : int16_t
{
    kMessageLocked = 0x1,       // a radar tracks it (the argument: the radar warning's kind)
    kMessageGuidanceLost = 0x2, // to a guided body: its guide holds its target no more
    kMessageSearched = 0x3,     // a search radar paints it
    kMessageEmission = 0x4,     // it is in a radar's beam
    kMessageLaunched = 0x7,     // a guided body goes for it (the argument: its id, from FM12)
    kMessageTracked = 0x8,      // the player's EOS tracks it
};

// A contact of a search: the object, its distance >> 8 (16 bits) and its height >> 8.
struct SensorContact
{
    SimObject* object = nullptr;
    int32_t distance = 0;
    int32_t height = 0;
};

struct SensorContacts
{
    static constexpr size_t kMost = 20;
    std::array<SensorContact, kMost> contact{};
    int32_t count = 0;
};

// The direction from `from` to `to` (normalised, 1.14) and its length: the difference brought to 14 bits, normalised,
// the length shifted back (Geometry's directionTo).
int32_t directionTo(core::fixed::Vector3s& direction, const core::fixed::Vector3i& to,
                    const core::fixed::Vector3i& from);

// A radar's reach for the target at `range`: the range times its size (by its kind's half length) and its aspect
// along `direction` less its jamming (unless ignored), at most 45, / 45.
int32_t radarReach(const World& world, const SimObject& target, int32_t range, const core::fixed::Vector3s& direction,
                   bool ignoreJamming);

// Does the ground leave the line between the two points free (the world's ground; none: free)?
bool lineOfSight(World& world, const core::fixed::Vector3i& from, const core::fixed::Vector3i& to);

// RadarType_canSee: the target within the type's reach (a radar's by radarReach, a sight's by the target's jamming)
// and range (the search's or the track's), fast and high enough (the search also not too fast), the ground between
// leaving it free; with `checkElevation` not above the type's elevation and height. The direction and the distance
// to it are set whatever the answer.
bool radarSees(World& world, const data::RadarTypeData& type, const SimObject& owner, const SimObject& target,
               core::fixed::Vector3s& direction, int32_t& distance, bool checkElevation, bool search,
               bool ignoreJamming);

// GroundSensor_scan: the countdown counted; when it was not above 0 the sensor searches (the radar warning to each
// enemy it paints within half its search range; an early-warning radar reports what it sees to its side's
// contacts, any other gives its unit the contacts within its track's reach, the most pressing first) and waits its
// period again. False while it waits.
bool sensorScan(World& world, UnitSensor& sensor, GroundObject& owner, SensorContacts& contacts);

} // namespace reborn::sim
