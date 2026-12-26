// What a flight can be (.claude/docs/editor.md "The aircraft types" to "The route"): an aircraft's tasks, loads, fuel,
// speeds and heights of the player's own SU27.EXE, and what the original's editor puts right in a route. Used only on
// a flight the player changes; what is not touched stays the file's.
#pragma once

#include "data/EditorTables.h"
#include "editor/MissionDocument.h"

#include <span>
#include <string>
#include <vector>

namespace reborn::editor
{

struct AirfieldFacts
{
    double north = 0.0; // metres
    double east = 0.0;
    double half = 1500.0; // of its runway's length
    double course = 0.0;  // the runway's, radians from north to the east
};

inline constexpr int16_t kPointTurn = 0;
inline constexpr int16_t kPointTakeOff = 1;
inline constexpr int16_t kPointLand = 2;
inline constexpr uint8_t kPilotYou = 4;
inline constexpr uint8_t kPilotOther = 5; // another player of a network game
inline constexpr int kLeastFuel = 2;      // tenths of the full fuel
inline constexpr int kMostFuel = 10;

struct AircraftFacts : data::EditorAircraft
{
    std::vector<data::EditorLoad> loads;
    uint16_t kind = 0; // the object kind it is seen as; 0: not known
};

struct FlightRules
{
    std::vector<AircraftFacts> aircraft; // empty: the player's file has none that can be read
    std::vector<data::EditorWeapon> weapons;
    std::vector<AirfieldFacts> airfields;

    // The aircraft and the weapons of the player's SU27.EXE.
    void read(std::span<const uint8_t> exe);

    // The types past the table are the Su-27 again; null without the table.
    const AircraftFacts* typeOf(uint8_t type) const;
    // The object kind of a flight's aircraft: past the table the Su-27s in the paint of one regiment; 0: not known.
    uint16_t kindOf(uint8_t type) const;
    bool isPlayers(uint8_t type) const; // the player can fly it
    bool canTask(uint8_t type, uint8_t task) const;

    // The load first offered for a task, else any for it; null: none.
    const data::EditorLoad* usualLoad(uint8_t type, uint8_t task) const;
    // The type's load of just these values, one for the task before others; null: none.
    const data::EditorLoad* loadOf(uint8_t type, uint8_t task, std::span<const uint32_t> values) const;
    uint32_t loadKg(std::span<const uint32_t> values) const;
    // "4 R-77, 2 R-73", without the gun.
    std::string loadWords(std::span<const uint32_t> values) const;

    // The highest speed at a height, in 1/2 m/s.
    int32_t fastestAt(const data::EditorAircraft& type, double metres) const;
    // The nearest airfield's place, height and speed 0; nothing changes without airfields.
    void putOnAirfield(data::WaypointRecord& point) const;
    // A point in the air held between the type's heights and speeds.
    void holdPoint(uint8_t type, data::WaypointRecord& point) const;
    // Take-off first only, landing last only and both on an airfield; a point left on the ground by that gets the
    // type's usual height and speed. The other numbers stay.
    void settle(uint8_t type, std::vector<data::WaypointRecord>& route) const;

    data::WaypointRecord usualPoint(uint8_t type, int32_t x, int32_t z) const;
    // A flight of one point, two aircraft on patrol where the type can; the usual load, half the fuel, the skill 1.
    Group newFlight(uint8_t type, uint8_t side, int32_t x, int32_t z) const;
    // Another type: its task kept where it can have it, the same tenths of fuel; the type's usual load of the task.
    void changeType(Group& group, uint8_t type) const;
};

uint32_t fuelOf(const data::FlightGroupRecord& record); // kg
void setFuel(data::FlightGroupRecord& record, uint32_t kg);
// The load's values as a flight group has them: the zeros at the end left out.
std::vector<uint32_t> valuesOf(const data::EditorLoad& load);

} // namespace reborn::editor
