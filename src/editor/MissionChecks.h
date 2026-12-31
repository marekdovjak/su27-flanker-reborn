// What is wrong with a mission before it is flown (.claude/docs/mission-editor.md "The checks"): faults to be said,
// each with the thing it is about. Nothing is put right here.
#pragma once

#include "editor/MissionDocument.h"

namespace reborn::editor
{

enum class MissionFault : uint8_t
{
    // It cannot be flown, or not as meant.
    NobodyPlayer,     // no group is the player's
    PlayerCannotFly,  // the player's group is of a type the player does not fly
    SeveralPlayers,   // more than one group has the player: the first is flown (worth a word)
    NoRoute,          // a group without a point
    RouteTooLong,     // more than 32 points
    TooManyAircraft,  // more than the record has pilots for
    TooManyWeapons,   // more than 12 extra values
    StartPastRoute,   // the starting waypoint is not one of the route's
    OnePoint,         // a group with one point that is not on the ground alert: the simulation makes no aircraft of it
    GroundAlertRoute, // a group on the ground alert with a route: the simulation waits only with a group of one point
                      // Worth a word.
    PlayerLater,      // the player's group comes after the mission begins, or by chance: nothing is seen until then
};

struct FoundFault
{
    MissionFault fault = MissionFault::NobodyPlayer;
    ItemId item = 0; // 0: the mission's own

    bool operator==(const FoundFault&) const = default;
};

bool isGrave(MissionFault fault); // the mission is better not flown so
std::vector<FoundFault> checkMission(const MissionDocument& document);

} // namespace reborn::editor
