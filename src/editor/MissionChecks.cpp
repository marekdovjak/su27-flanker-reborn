#include "editor/MissionChecks.h"

#include <algorithm>

namespace reborn::editor
{

namespace
{
constexpr uint8_t kPlayer = 4;         // a pilot byte
constexpr uint8_t kGroundAlert = 4;    // a task (editor.md "The tasks")
constexpr uint8_t kByChance = 0x40;    // a flag
constexpr uint8_t kAircraftTypes = 14; // above them the Su-27 again
} // namespace

bool isGrave(MissionFault fault)
{
    return fault != MissionFault::SeveralPlayers && fault != MissionFault::PlayerLater;
}

std::vector<FoundFault> checkMission(const MissionDocument& document)
{
    std::vector<FoundFault> found;
    size_t players = 0;

    for (const Item& item : document.items())
    {
        if (!item.is(data::MissionRecordType::FlightGroup))
        {
            continue;
        }

        const Group group = groupOf(item);
        const data::FlightGroupRecord& record = group.record;

        if (record.pilots[0] == kPlayer)
        {
            ++players;

            if (players > 1)
            {
                found.push_back({MissionFault::SeveralPlayers, item.id});
            }

            if (record.type != 0 && record.type < kAircraftTypes)
            {
                found.push_back({MissionFault::PlayerCannotFly, item.id});
            }
            else if (players == 1 && (record.startTime > 0 || (record.flags & kByChance) != 0))
            {
                found.push_back({MissionFault::PlayerLater, item.id});
            }
        }

        if (group.route.empty())
        {
            found.push_back({MissionFault::NoRoute, item.id});
        }

        if (group.route.size() > data::Mission::kMaxWaypoints)
        {
            found.push_back({MissionFault::RouteTooLong, item.id});
        }

        if (record.countMinus1 >= MissionDocument::kMaxGroupAircraft)
        {
            found.push_back({MissionFault::TooManyAircraft, item.id});
        }

        if (group.load.size() > data::Mission::kMaxExtras)
        {
            found.push_back({MissionFault::TooManyWeapons, item.id});
        }

        if (group.route.size() > 1 && (group.start == 0 || group.start >= group.route.size()))
        {
            found.push_back({MissionFault::StartPastRoute, item.id});
        }

        if (group.route.size() == 1 && record.task != kGroundAlert)
        {
            found.push_back({MissionFault::OnePoint, item.id});
        }

        if (group.route.size() > 1 && record.task == kGroundAlert)
        {
            found.push_back({MissionFault::GroundAlertRoute, item.id});
        }
    }

    if (players == 0)
    {
        found.insert(found.begin(), {MissionFault::NobodyPlayer, 0});
    }

    return found;
}

} // namespace reborn::editor
