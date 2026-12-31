// What a flight can be (src/editor/FlightRules.h; .claude/docs/editor.md): the rules of the original's editor on the
// game's own missions change nothing there, and every type's new flight is one the file can hold. With
// REBORN_GAME_DIR; without it the case says so and passes.
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "editor/FlightRules.h"

#include "data/SimTables.h"
#include "editor/Commands.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

using namespace reborn;
using namespace reborn::editor;

namespace
{
[[maybe_unused]] std::vector<uint8_t> readAll(const std::string& path)
{
    std::FILE* file = std::fopen(path.c_str(), "rb");

    REQUIRE(file != nullptr);

    std::vector<uint8_t> bytes(static_cast<size_t>(std::filesystem::file_size(path)));
    const size_t got = std::fread(bytes.data(), 1, bytes.size(), file);

    std::fclose(file);
    REQUIRE(got == bytes.size());

    return bytes;
}
} // namespace

TEST_CASE("editor (game): the flights' rules change nothing in the game's missions; each type's new flight")
{
#if defined(REBORN_GAME_DIR_STRING)
    const std::string game = REBORN_GAME_DIR_STRING;
    const std::vector<uint8_t> exe = readAll(game + "/SU27.EXE");
    const auto tables = data::readSimTables(readAll(game + "/FSIM.LBB"));

    REQUIRE(tables);

    FlightRules rules;

    rules.read(exe);
    REQUIRE(rules.aircraft.size() == data::kEditorAircraft);
    REQUIRE(rules.weapons.size() == data::kEditorWeapons);

    for (const data::AirfieldData& field : tables->airfields)
    {
        rules.airfields.push_back({field.position.x / 32.0, field.position.z / 32.0, field.length / 32.0, 0.0});
    }

    size_t flights = 0;
    size_t routes = 0; // that the rules change
    size_t held = 0;   // points outside the type's heights and speeds
    size_t noTask = 0;
    size_t loads = 0; // that are no whole load of the type

    for (const auto& entry : std::filesystem::directory_iterator(game + "/MISSION"))
    {
        std::string name = entry.path().filename().string();

        std::transform(name.begin(), name.end(), name.begin(),
                       [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });

        if (!name.ends_with(".MIS"))
        {
            continue;
        }

        MissionDocument document;

        REQUIRE(document.open(readAll(entry.path().string())) == data::MissionError::None);

        for (const Item& item : document.items())
        {
            if (!item.is(data::MissionRecordType::FlightGroup))
            {
                continue;
            }

            CAPTURE(name);
            ++flights;

            const Group group = groupOf(item);
            Group settled = group;

            rules.settle(group.record.type, settled.route);

            if (bytesOf(settled) != bytesOf(group))
            {
                ++routes;

                for (size_t i = 0; i < group.route.size(); ++i)
                {
                    const data::WaypointRecord& a = group.route[i];
                    const data::WaypointRecord& b = settled.route[i];

                    if (a.x != b.x || a.y != b.y || a.z != b.z || a.speed != b.speed || a.kind != b.kind)
                    {
                        MESSAGE(name, " point ", i, " of ", group.route.size(), ": kind ", a.kind, " at ", a.x / 32,
                                " ", a.y / 32, " ", a.z / 32, " speed ", a.speed, " -> kind ", b.kind, " at ", b.x / 32,
                                " ", b.y / 32, " ", b.z / 32, " speed ", b.speed);
                    }
                }
            }

            for (data::WaypointRecord point : group.route)
            {
                const data::WaypointRecord before = point;

                rules.holdPoint(group.record.type, point);

                // A height is a whole metre here, in the files also the 1/32 beside it.
                held += std::abs(point.y - before.y) > 32 || std::abs(point.speed - before.speed) > 1 ? 1 : 0;
            }

            noTask += rules.canTask(group.record.type, group.record.task) ? 0 : 1;
            loads += rules.loadOf(group.record.type, group.record.task, group.load) != nullptr ? 0 : 1;
        }
    }

    MESSAGE(flights, " flights: ", routes, " routes changed, ", held, " points held, ", noTask, " other tasks, ", loads,
            " other loads");
    CHECK(flights > 100);
    CHECK(routes == 0);
    CHECK(held == 0);
    CHECK(loads == 0);
    CHECK(noTask == 0);

    for (uint8_t type = 0; type < rules.aircraft.size(); ++type)
    {
        CAPTURE(std::string(rules.aircraft[type].nameText()));

        Group flight = rules.newFlight(type, 1, 3200, 6400);

        CHECK(rules.canTask(type, flight.record.task));
        CHECK(fuelOf(flight.record) == rules.aircraft[type].fuelKg / 2);
        CHECK(rules.loadOf(type, flight.record.task, flight.load) != nullptr);

        data::WaypointRecord point = flight.route[0];

        rules.holdPoint(type, point);
        CHECK(point.y == int32_t{flight.route[0].y});
        CHECK(point.speed == int32_t{flight.route[0].speed});

        for (uint8_t task = 1; task < 14; ++task)
        {
            CHECK((!rules.canTask(type, task) || rules.usualLoad(type, task) != nullptr));
        }

        for (uint8_t other = 0; other < rules.aircraft.size(); ++other)
        {
            Group changed = flight;

            rules.changeType(changed, other);
            CHECK(rules.canTask(other, changed.record.task));
            CHECK(rules.loadOf(other, changed.record.task, changed.load) != nullptr);
            CHECK(fuelOf(changed.record) == rules.aircraft[other].fuelKg / 2);
        }

        MissionDocument document;

        document.startNew();
        CHECK(addGroup(document, flight) != 0);
    }
#else
    MESSAGE("REBORN_GAME_DIR not given: the game's missions are not read");
#endif
}
