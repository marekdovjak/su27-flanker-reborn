// An aircraft's weapon stations as its flight group's extra values load them (.claude/docs/sim.md "The player's
// aircraft"): what hangs on each and how many; the stores jettisoned (.claude/docs/weapons.md "Stations and their
// release") and those fired, dropped and launched.
#pragma once

#include "data/SimTables.h"

#include <array>

namespace reborn::sim
{

class World;
class Aircraft;
class SimObject;

struct Station
{
    int32_t weapon = -1; // the weapon type's index, -1: nothing
    int16_t count = 0;
};

struct Stations
{
    static constexpr size_t kCount = 12;
    static constexpr uint32_t kMaxWeaponType = 0x45; // a higher index is the original's fatal error 6
    // A weapon kind's family (its category and guidance), and two of the guided bodies': at aircraft, at radars.
    static constexpr uint32_t kFamily = 0x7F0;
    static constexpr uint32_t kFamilyAtAircraft = 0x410;
    static constexpr uint32_t kFamilyAtRadars = 0x480;

    std::array<Station, kCount> station{};
    uint16_t emptied = 0; // a bit per station that holds nothing more to fire or drop
    // The weapon chosen and the station it was chosen at (the player's: the fire control's, sim/FireControl.h; a load
    // leaves both). No weapon: -1.
    int32_t selectedWeapon = -1;
    int16_t selectedStation = 0;
    // The clock after the step the gun fired last in (0: not yet): the picture shows it firing (scene.md "The
    // model's state words"); no step reads it.
    uint32_t gunFired = 0;

    // Each extra value: its low 16 bits the count, its high 16 bits the weapon type (0: none). A station whose count
    // is 0 is empty as its category leaves it after its last shot: guns and rockets when the shot is the pylon's own
    // store or the pylon is 0xCE (station 0 is marked emptied whatever), a bomb when the shot is the pylon's store,
    // missiles and the categories 8 and 0x10 always. False when a weapon type is past kMaxWeaponType or not in the
    // table.
    bool load(const std::array<uint32_t, kCount>& extra, const data::SimTables& tables);

    // Stations_select's choice among the first `count` stations (the aircraft type's): the first that holds the
    // weapon type `weapon` with a count left, else the first holding one of its family (its kind & 0x7F0); -1 for
    // none or a weapon type not in the table. (The fire control's selection it makes: M6c.)
    int32_t select(uint32_t weapon, size_t count, const data::SimTables& tables) const;
    // The same made the weapon chosen (an AI aircraft's): none first, then what select finds. False for none.
    bool choose(int32_t weapon, size_t count, const data::SimTables& tables);
    // The weapon of the family of the largest range (its shot's kind; the first of equals) among the first `count`
    // stations made the one chosen; none there: false, the choice kept.
    bool chooseBest(uint32_t family, size_t count, const data::SimTables& tables);

    // The drag of the stores of the first `count` stations: each weapon's drag times its count.
    int32_t storesDrag(size_t count, const data::SimTables& tables) const;
    // The mass of the same stores, << 10 per weapon's mass times its count, summed in 32 bits.
    int32_t storesMass(size_t count, const data::SimTables& tables) const;

    // The stores jettisoned (Ctrl+W in the air): those of the first loaded pair of the aircraft's layout's stations
    // (an odd station and the even one after it; the search stops at station 3, one further for each empty station
    // passed). Each: a jammer pod's jamming off (to send); its count added to `rounds` and 0, its bit in the result; a
    // store jettisoned at its place (an effect of the pylon's kind moving with the aircraft's velocity less its up axis
    // >> 10, 0x140 steps, drag 0x23D, a weapon's: finished on the ground); one store's mass and drag off the player's
    // (the original's: one whatever the count); the station empty.
    uint32_t jettison(World& world, Aircraft& aircraft, int16_t& rounds);

    // The trigger's last act (weapons.md "Stations and their release"), for any aircraft: a gun's shell, a rocket or a
    // bomb released from station `n`, at `target` (a bomb's aim point; null: none); a missile launched from it at
    // `target`. The count less one, the weapon made at the station's place and added to the world, one store's mass
    // and drag off the player's; the station emptied when its weapon says so. Nothing from an empty station.
    void release(World& world, Aircraft& aircraft, int32_t n, SimObject* target);
    void launch(World& world, Aircraft& aircraft, int32_t n, SimObject* target);

private:
    // One store of the weapon type off the player's mass and drag (another aircraft's: nothing).
    static void spend(World& world, Aircraft& aircraft, int32_t weapon);
};

} // namespace reborn::sim
