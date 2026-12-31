// The original's bugs fixed in the simulation (.claude/docs/corrections.md): each a bit, all off in the
// faithful game. A track recorded with some on names them in a record of this program's own, so it plays back the same.
#pragma once

#include "core/Types.h"

#include <array>
#include <string_view>

namespace reborn::data
{

// A bit once given keeps its meaning (tracks hold it): a new correction takes the next one.
enum class Correction : uint32_t
{
    DropScatter = 1u << 0,    // an AI's drop bodies scattered to every side of the aim, not to one
    SearchReach = 1u << 1,    // an AI with a radar sees off its nose as far as its radar's search
    WingmanWeapon = 1u << 2,  // a wingman without a task keeps its leader's weapon as the leader chose it
    ReloadDrag = 1u << 3,     // the stores' drag counted anew at a reload, not added to the drag there
    AlphaLimit = 1u << 4,     // the limits of the angle of attack and the roll by the Mach number of their own table
    SystemFailure = 1u << 5,  // a system whose strength a hit takes to exactly 0 fails
    RouteRound = 1u << 6,     // after the route's last waypoint the first that is no take-off or landing
    NearestMount = 1u << 7,   // a ground unit fires from the mount nearest to its target
    LockSearch = 1u << 8,     // the player's seeker and close combat radar lock the first that fits, not the last
    GroundPoint = 1u << 9,    // the radar holds a point of the ground only when its beam meets the ground
    SpentStations = 1u << 10, // an emptied station is never fired from, nor counted
    AimMarks = 1u << 11,      // the gun's and rockets' aim at the ground puts its mark where it is
    Rounding = 1u << 12,      // no bits lost before a shift, no value taken for another at its edge
    TakeoffLoad = 1u << 13,   // the stick's load on the ground without the steps of its lost bits
    WarningLamp = 1u << 14,   // the lamp of a lock goes out though the radar still searches
    WingmanHit = 1u << 15,    // a wingman's hit does not damage the player's systems
    FlightOrders = 1u << 16,  // a flight's orders: one aircraft a target, the leaders asked too, one "no"
    GunnerWait = 1u << 17,    // a tail gunner looks again after a while by the distance
    GroundClaim = 1u << 18,   // a target on the ground is free again when its attacker is gone
    FirstTurn = 1u << 19,     // a guided body turns into its flight by its own angle to it
    AntennaAim = 1u << 20,    // an antenna with several targets looks between them
    GunCone = 1u << 21,       // a ground unit's gun fires away from the side it is kept off
    Destruction = 1u << 22,   // a ground object is destroyed once, with one explosion
    HighGround = 1u << 23,    // an object on high ground is run into as one at the sea's level
};

struct Corrections
{
    uint32_t bits = 0;

    constexpr bool has(Correction correction) const
    {
        return (bits & static_cast<uint32_t>(correction)) != 0;
    }

    constexpr bool any() const
    {
        return bits != 0;
    }

    bool operator==(const Corrections&) const = default;
};

inline constexpr Corrections kAllCorrections{0xFFFFFF};

struct CorrectionName
{
    Correction correction;
    std::string_view name;
};

// Each correction's name, in the bits' order.
extern const std::array<CorrectionName, 24> kCorrectionNames;

// `none`, `all`, or names with commas between them; false (and nothing set) for anything else.
bool readCorrections(std::string_view text, Corrections& corrections);

} // namespace reborn::data
