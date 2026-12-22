// An aircraft's weapon stations as its flight group's extra values load them (.claude/docs/sim.md "The player's
// aircraft"): what hangs on each and how many. Firing and dropping come with the weapons (M6c).
#pragma once

#include "data/SimTables.h"

#include <array>

namespace reborn::sim
{

struct Station
{
    int32_t weapon = -1; // the weapon type's index, -1: nothing
    int16_t count = 0;
};

struct Stations
{
    static constexpr size_t kCount = 12;
    static constexpr uint32_t kMaxWeaponType = 0x45; // a higher index is the original's fatal error 6

    std::array<Station, kCount> station{};
    uint16_t emptied = 0; // a bit per station that holds nothing more to fire or drop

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

    // The drag of the stores of the first `count` stations: each weapon's drag times its count.
    int32_t storesDrag(size_t count, const data::SimTables& tables) const;
    // The mass of the same stores, << 10 per weapon's mass times its count, summed in 32 bits.
    int32_t storesMass(size_t count, const data::SimTables& tables) const;
};

} // namespace reborn::sim
