// The weapons' and the avionics' tables of the player's game (the desktop, with the game folder given to CMake as
// REBORN_GAME_DIR; without it the cases say so and pass): every weapon type of SCE 1.5's FSIM.LBB with its tail and
// motor table, the stations' layouts, the crash's warhead, the player's radar's numbers and the approach speeds
// (.claude/docs/data.md "The weapons' and the avionics' tables").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/SimTables.h"
#include "data/WeaponTables.h"

#include <doctest/doctest.h>

#include <cstdio>
#include <optional>
#include <string>
#include <vector>

using namespace reborn::data;

namespace
{
#if defined(REBORN_GAME_DIR_STRING)
const char* const kGameDir = REBORN_GAME_DIR_STRING;
#else
const char* kGameDir = nullptr; // not const: MSVC 14.44 (VS 2022) warns C4127 on a constant test
#endif

std::optional<std::vector<uint8_t>> readFsim()
{
    if (kGameDir == nullptr)
    {
        return std::nullopt;
    }

    const std::string path = std::string(kGameDir) + "/FSIM.LBB";
    std::FILE* file = std::fopen(path.c_str(), "rb");

    if (file == nullptr)
    {
        return std::nullopt;
    }

    std::vector<uint8_t> bytes;
    std::vector<uint8_t> buffer(65536);
    size_t got = 0;

    while ((got = std::fread(buffer.data(), 1, buffer.size(), file)) > 0)
    {
        bytes.insert(bytes.end(), buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(got));
    }

    const bool failed = std::ferror(file) != 0;

    std::fclose(file);

    if (failed)
    {
        return std::nullopt;
    }

    return bytes;
}

// Whether an offset's entry and the one after it lie inside the motor tables (what a walk reads).
bool inside(int32_t offset)
{
    return offset >= 0 && static_cast<size_t>(offset) + 2 * kMotorStepSize <= kMotorTablesSize;
}

// A missile's walk through its motor table at every age it flies at (to its flight time, one more for an infrared one
// flying at the sun, weapons.md "Missiles"), as the step walks it (back while the age is below the entry's, on while
// the next entry's is below the age), and its walk past the burning entries when it goes off at any of them: false
// when a walk leaves the tables.
bool walksInside(const MotorTables& motors, int32_t start, const WeaponType& type)
{
    const bool infrared = type.kind == 0x411 || type.kind == 0x412;
    const int32_t lastAge = type.flightTime + (infrared ? 1 : 0);
    int32_t offset = start;

    for (int32_t age = 0; age <= lastAge; ++age)
    {
        while (inside(offset) && age < motors.at(offset).fromAge)
        {
            offset -= static_cast<int32_t>(kMotorStepSize);
        }

        while (inside(offset) && motors.at(offset + static_cast<int32_t>(kMotorStepSize)).fromAge < age)
        {
            offset += static_cast<int32_t>(kMotorStepSize);
        }

        if (!inside(offset))
        {
            return false;
        }

        // Going off reads only each entry's acceleration.
        int32_t burnt = offset;

        while (burnt >= 0 && static_cast<size_t>(burnt) + kMotorStepSize <= kMotorTablesSize &&
               motors.at(burnt).acceleration > 0)
        {
            burnt += static_cast<int32_t>(kMotorStepSize);
        }

        if (static_cast<size_t>(burnt) + kMotorStepSize > kMotorTablesSize)
        {
            return false;
        }
    }

    return true;
}
} // namespace

TEST_CASE("weapon tables: every weapon type of SCE 1.5")
{
    const std::optional<std::vector<uint8_t>> fsim = readFsim();

    if (!fsim)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const std::optional<WeaponTables> read = readWeaponTables(*fsim);
    const std::optional<SimTables> sim = readSimTables(*fsim);

    REQUIRE(read.has_value());
    REQUIRE(sim.has_value());

    const WeaponTables& tables = *read;

    // Slots 1..68 hold a type (data.md "The weapon types").
    CHECK_FALSE(tables.types[0].present);
    CHECK_FALSE(tables.types[kWeaponTypes - 1].present);

    int missiles = 0;

    for (size_t slot = 1; slot + 1 < kWeaponTypes; ++slot)
    {
        const WeaponType& type = tables.types[slot];
        const WeaponTypeData& stations = sim->weaponTypes[slot];

        INFO("slot " << slot << " " << std::string(type.nameText()));
        REQUIRE(type.present);
        CHECK_FALSE(type.nameText().empty());

        // What the stations' loading reads (data/SimTables.h) is the same.
        CHECK(stations.kind == type.kind);
        CHECK(stations.mass == type.mass);
        CHECK(stations.drag == type.drag);
        CHECK(stations.pylonKind == type.pylonKind);
        CHECK(stations.shotKind == type.shotKind);
        CHECK(stations.shotKindWhole == type.shotKindWhole());

        switch (type.category())
        {
        case WeaponCategory::Gun:
            CHECK(type.warhead.kind >= 1);
            CHECK(type.warhead.kind <= 2);
            CHECK(type.muzzleSpeed() > 0);
            CHECK(type.farRange() > type.nearRange());
            CHECK(type.nearRange() > 0);
            CHECK(type.groundFarRange() > type.groundNearRange());
            break;

        case WeaponCategory::Rocket:
            CHECK(type.warhead.kind == 6);
            CHECK(type.muzzleSpeed() > 0);
            CHECK(type.farRange() > type.nearRange());
            CHECK(type.nearRange() > 0);
            break;

        case WeaponCategory::Bomb:
            CHECK(type.warhead.kind >= 5);
            CHECK(type.warhead.kind <= 9);
            CHECK(type.burstHeight() >= 0);
            break;

        case WeaponCategory::Missile:
            ++missiles;
            CHECK(type.warhead.kind >= 3);
            CHECK(type.warhead.kind <= 5);
            CHECK(type.minRange() < type.range());
            CHECK(type.meanSpeed() > 0);
            CHECK(type.maxSpeed() >= type.meanSpeed());
            CHECK(type.flightTime > type.guideAfter);
            CHECK(type.turnLimit > 0);
            REQUIRE(type.motor != kNoMotor);
            CHECK(tables.motors.at(type.motor).fromAge == 0);
            CHECK(walksInside(tables.motors, type.motor, type));
            break;

        case WeaponCategory::FuelTank:
        case WeaponCategory::Jammer:
            CHECK(type.warhead.damage == 0);
            break;

        default:
            FAIL("a category of no weapon");
        }

        if (type.category() != WeaponCategory::Missile)
        {
            CHECK(type.motor == kNoMotor);
        }
    }

    CHECK(missiles > 0);

    // The later motor table: the Kh-15's two types (weapons.md "Missiles").
    REQUIRE(tables.laterMotor != kNoMotor);
    CHECK(tables.motors.at(tables.laterMotor).fromAge == 0);

    for (const uint8_t slot : tables.laterMotorTypes)
    {
        REQUIRE(slot != kNoWeaponSlot);
        CHECK(tables.types[slot].nameText() == "Kh-15");
        CHECK(walksInside(tables.motors, tables.laterMotor, tables.types[slot]));
    }

    CHECK(tables.laterMotorTypes[0] != tables.laterMotorTypes[1]);

    // The crash's warhead (weapons.md "Hits").
    CHECK(tables.crashWarhead.kind == 10);
    CHECK(tables.crashWarhead.damage == 100);
    CHECK(tables.crashWarhead.radius == 25);
}

TEST_CASE("weapon tables: the stations' layouts, the radar and the approach speeds of SCE 1.5")
{
    const std::optional<std::vector<uint8_t>> fsim = readFsim();

    if (!fsim)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const std::optional<WeaponTables> read = readWeaponTables(*fsim);
    const std::optional<SimTables> sim = readSimTables(*fsim);

    REQUIRE(read.has_value());
    REQUIRE(sim.has_value());

    const WeaponTables& tables = *read;

    // Every aircraft type has a layout of at most twelve stations, its count the one the picture reads.
    for (size_t i = 0; i < kAircraftTypes; ++i)
    {
        INFO("aircraft type " << i);
        CHECK(tables.stationLayouts[i].present);
        CHECK(tables.stationLayouts[i].count > 0);
        CHECK(tables.stationLayouts[i].count <= static_cast<int16_t>(kStations));
        CHECK(tables.stationLayouts[i].count == sim->aircraftTypes[i].stationCount);
    }

    CHECK(tables.stationLayouts[0].count == 11); // the Su-27: the gun and ten pylons

    // The player's radar (avionics.md "The radar and the EOS").
    const PlayerRadar& radar = tables.radar;

    CHECK(radar.kind == 1);
    CHECK(radar.searchRange == 150000 * 32);
    CHECK(radar.trackRange == 135000 * 32);
    CHECK(radar.searchHalfWidth == 0xAAA);
    CHECK(radar.searchHalfHeight == 0xAAA);
    CHECK(radar.scanHalfHeight == 0x1C7);
    CHECK(radar.searchPeriod == 0x50);
    CHECK(radar.closeCombatRange == 15000 * 32);
    CHECK(radar.closeCombatHalfWidth == 0x238);
    CHECK(radar.closeCombatTop == 0x238);
    CHECK(radar.closeCombatBottom == -0x1C7);
    CHECK(radar.closeCombatPeriod == 0x20);
    CHECK(radar.helmetLockCone == 0x88);
    CHECK(radar.groundHalfWidth == 0xAAA);
    CHECK(radar.groundHalfHeight == 0xAAA);
    CHECK(radar.contactLimit == 10);

    // The approach speeds fall band by band, lower nearer the runway.
    for (const std::array<int16_t, kApproachBands>& speeds : tables.approachSpeeds)
    {
        CHECK(speeds[kApproachBands - 1] > 0);

        for (size_t band = 1; band < kApproachBands; ++band)
        {
            CHECK(speeds[band] < speeds[band - 1]);
        }
    }
}
