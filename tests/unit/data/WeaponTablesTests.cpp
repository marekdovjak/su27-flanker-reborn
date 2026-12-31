// data's weapons' and avionics' tables read from a PE file written here, with two sections where SCE 1.5's FSIM.LBB
// has the tables; every platform. The player's own FSIM.LBB: WeaponTablesGameTests.cpp (with the game).
#include "data/WeaponTables.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>

using namespace reborn::data;

namespace
{
constexpr uint32_t kBase = 0x400000;
constexpr size_t kPe = 0x80;

struct Section
{
    uint32_t address; // of the image
    uint32_t size;
    uint32_t offset; // in the file
};

constexpr std::array<Section, 2> kSections{{
    {0x462000, 0x2000, 0x400},
    {0x465000, 0x3000, 0x2400},
}};
constexpr size_t kFileSize = 0x5400;

using File = std::array<uint8_t, kFileSize>;

// Static: too large for a phone's stack.
File gFile{};

void put8(uint32_t offset, uint32_t value)
{
    gFile[offset] = static_cast<uint8_t>(value);
}

void put16(uint32_t offset, uint32_t value)
{
    put8(offset, value & 0xFF);
    put8(offset + 1, (value >> 8) & 0xFF);
}

void put32(uint32_t offset, uint32_t value)
{
    put16(offset, value & 0xFFFF);
    put16(offset + 2, value >> 16);
}

uint32_t at(uint32_t address)
{
    for (const Section& section : kSections)
    {
        if (address >= section.address && address < section.address + section.size)
        {
            return section.offset + (address - section.address);
        }
    }

    return 0;
}

uint32_t u16(int32_t value)
{
    return static_cast<uint32_t>(value) & 0xFFFF;
}

constexpr uint32_t kLayouts = 0x465F40; // the test's aircraft types' layouts, 0x50 bytes apart
constexpr uint32_t kGunRecord = 0x467400;
constexpr uint32_t kBombRecord = 0x467440;
constexpr uint32_t kTankRecord = 0x467480;
constexpr uint32_t kMissileRecord = 0x466BA8;

// A missile's record: kind 0x413, its motor table at `motor`, its numbers by `n`.
void putMissile(uint32_t record, uint32_t n, uint32_t motor)
{
    const uint32_t w = at(record);

    put32(w + 1, 0x413);
    put8(w + 0x11, 'R');
    put8(w + 0x1D, 0x20);
    put32(w + 0x1E, 253 + n);
    put16(w + 0x27, 3);
    put16(w + 0x29, 45);
    put16(w + 0x2B, 12);
    put16(w + 0x2D, 2750 + n);
    put16(w + 0x2F, 62);
    put16(w + 0x31, 0x376C);
    put16(w + 0x33, 0x3106);
    put16(w + 0x35, 1000);
    put16(w + 0x37, 2000);
    put8(w + 0x39, 4);
    put32(w + 0x3A, 760 + n);
    put16(w + 0x3E, 0x151);
    put32(w + 0x40, motor);
    put16(w + 0x44, 0x11);
    put8(w + 0x46, 2);
}

// A PE file with every table: a gun in slot 1, a bomb in 3, a tank in 37, missiles in 2 (the first motor table), 26
// and 49 (at the later motor table's types' records); aircraft types with a layout of n + 1 stations at
// (n, s, -s), but type 1 without one; the crash's warhead (10, 100, 25); the radar's numbers by their offsets; the
// approach speeds 300 - 10 * the index.
void makeFile()
{
    gFile = File{};
    put16(0, 0x5A4D);
    put32(0x3C, kPe);
    put32(kPe, 0x4550);
    put16(kPe + 4, 0x14C);
    put16(kPe + 6, static_cast<uint32_t>(kSections.size()));
    put16(kPe + 20, 0xE0);

    const uint32_t optional = kPe + 24;

    put16(optional, 0x10B);
    put32(optional + 28, kBase);

    for (size_t i = 0; i < kSections.size(); ++i)
    {
        const uint32_t header = optional + 0xE0 + static_cast<uint32_t>(i * 40);

        put32(header + 8, kSections[i].size);
        put32(header + 12, kSections[i].address - kBase);
        put32(header + 16, kSections[i].size);
        put32(header + 20, kSections[i].offset);
    }

    for (uint32_t n = 0; n < kAircraftTypes; ++n)
    {
        const uint32_t layout = kLayouts + 0x50 * n;

        put32(at(kAircraftTypesAddress + n * 0x63 + 0x5B), n == 1 ? 0 : layout);
        put16(at(layout), n + 1);

        for (uint32_t s = 0; s < kStations; ++s)
        {
            put16(at(layout + 2 + 6 * s), n);
            put16(at(layout + 4 + 6 * s), s);
            put16(at(layout + 6 + 6 * s), u16(-static_cast<int32_t>(s)));
        }
    }

    // The motor tables: (0, 22), (64, -2), (764, 0) from the first byte, (0, -1), (16, 7) from 0x160.
    const uint32_t motors = at(kMotorTablesAddress);

    put32(motors, 0);
    put16(motors + 4, 22);
    put32(motors + 6, 64);
    put16(motors + 10, u16(-2));
    put32(motors + 12, 764);
    put32(motors + 0x160, 0);
    put16(motors + 0x164, u16(-1));
    put32(motors + 0x166, 16);
    put16(motors + 0x16A, 7);

    put32(at(kWeaponTypesAddress + 4), kGunRecord);

    const uint32_t gun = at(kGunRecord);

    put32(gun + 1, 0x100);
    put8(gun + 5, 0x83); // a letter of the game's font
    put8(gun + 6, '3');

    for (uint32_t i = 0; i < 12; ++i)
    {
        put8(gun + 0x11 + i, 'G'); // a name of all 12 bytes, without its 0
    }

    put8(gun + 0x1D, 1);
    put32(gun + 0x1E, 1);
    put16(gun + 0x27, 1);
    put16(gun + 0x29, 4);
    put16(gun + 0x2B, 1);
    put16(gun + 0x2D, 87);
    put16(gun + 0x2F, 1720);
    put16(gun + 0x31, 100);
    put16(gun + 0x33, 25);
    put16(gun + 0x35, 300);
    put16(gun + 0x37, 100);
    put32(gun + 0x40, 0x12345678); // a gun's record ends before: not a motor table

    put32(at(kWeaponTypesAddress + 2 * 4), kMissileRecord);
    putMissile(kMissileRecord, 0, kMotorTablesAddress);
    put32(at(kWeaponTypesAddress + 26 * 4), kLaterMotorTypeAddresses[0]);
    putMissile(kLaterMotorTypeAddresses[0], 26, kMotorTablesAddress + 0x160);
    put32(at(kWeaponTypesAddress + 49 * 4), kLaterMotorTypeAddresses[1]);
    putMissile(kLaterMotorTypeAddresses[1], 49, kMotorTablesAddress + 0x160);

    put32(at(kWeaponTypesAddress + 3 * 4), kBombRecord);

    const uint32_t bomb = at(kBombRecord);

    put32(bomb + 1, 0x224);
    put32(bomb + 0x23, 237);
    put16(bomb + 0x2D, 237);
    put16(bomb + 0x2F, 0);
    put32(bomb + 0x31, 0x12080); // a burst height past 16 bits

    put32(at(kWeaponTypesAddress + 37 * 4), kTankRecord);
    put32(at(kTankRecord) + 1, 0x800);
    put32(at(kTankRecord) + 0x1E, 624);

    const uint32_t crash = at(kCrashWarheadAddress);

    put16(crash, 10);
    put16(crash + 2, 100);
    put16(crash + 4, 25);

    const uint32_t radar = at(kPlayerRadarAddress);

    for (uint32_t offset = 0; offset < 0x2C; offset += 2)
    {
        put16(radar + offset, 0x100 + offset);
    }

    put32(radar + 0x02, 4800000);
    put32(radar + 0x06, 4320000);
    put16(radar + 0x1C, u16(-0x1C7));
    put32(radar + 0x1E, 0x20);

    for (uint32_t i = 0; i < kApproachTables * kApproachBands; ++i)
    {
        put16(at(kApproachSpeedsAddress + 2 * i), 300 - 10 * i);
    }
}
} // namespace

TEST_CASE("weapon tables: every table read at its place")
{
    makeFile();

    const std::optional<WeaponTables> tables = readWeaponTables(gFile);

    REQUIRE(tables.has_value());

    CHECK_FALSE(tables->types[0].present);

    const WeaponType& gun = tables->types[1];

    CHECK(gun.present);
    CHECK(gun.category() == WeaponCategory::Gun);
    CHECK(gun.labelText() == "\x83"
                             "3");
    CHECK(gun.nameText() == "GGGGGGGGGGGG");
    CHECK(gun.fireInterval == 1);
    CHECK(gun.mass == 1);
    CHECK(gun.warhead.kind == 1);
    CHECK(gun.warhead.damage == 4);
    CHECK(gun.warhead.radius == 1);
    CHECK(gun.shotKind == 87);
    CHECK(gun.muzzleSpeed() == 1720);
    CHECK(gun.farRange() == 100);
    CHECK(gun.nearRange() == 25);
    CHECK(gun.groundFarRange() == 300);
    CHECK(gun.groundNearRange() == 100);
    CHECK(gun.motor == kNoMotor);

    const WeaponType& missile = tables->types[2];

    CHECK(missile.category() == WeaponCategory::Missile);
    CHECK(missile.kind == 0x413u);
    CHECK(missile.nameText() == "R");
    CHECK(missile.fireInterval == 0x20);
    CHECK(missile.mass == 253);
    CHECK(missile.warhead.damage == 45);
    CHECK(missile.range() == 2750);
    CHECK(missile.minRange() == 62);
    CHECK(missile.launchCosine() == 0x376C);
    CHECK(missile.seekerCosine() == 0x3106);
    CHECK(missile.meanSpeed() == 1000);
    CHECK(missile.maxSpeed() == 2000);
    CHECK(missile.guideAfter == 4);
    CHECK(missile.flightTime == 760);
    CHECK(missile.turnLimit == 0x151);
    CHECK(missile.motor == 0);
    CHECK(missile.guidance == 0x11);
    CHECK(missile.collisionFlags == 2);
    CHECK(tables->types[26].flightTime == 786);
    CHECK(tables->types[26].motor == 0x160);
    CHECK(tables->types[49].range() == 2750 + 49);

    const WeaponType& bomb = tables->types[3];

    CHECK(bomb.category() == WeaponCategory::Bomb);
    CHECK(bomb.pylonKind == 237);
    CHECK(bomb.burstHeight() == 0x12080);
    CHECK(bomb.shotKindWhole() == 237);
    CHECK(tables->types[37].category() == WeaponCategory::FuelTank);
    CHECK(tables->types[37].mass == 624);
    CHECK_FALSE(tables->types[69].present);

    CHECK(tables->laterMotor == 0x160);
    CHECK(tables->laterMotorTypes[0] == 26);
    CHECK(tables->laterMotorTypes[1] == 49);
    CHECK(tables->crashWarhead.kind == 10);
    CHECK(tables->crashWarhead.damage == 100);
    CHECK(tables->crashWarhead.radius == 25);

    CHECK(tables->stationLayouts[0].present);
    CHECK(tables->stationLayouts[0].count == 1);
    CHECK_FALSE(tables->stationLayouts[1].present);
    CHECK(tables->stationLayouts[1].count == 0);

    const StationLayout& layout = tables->stationLayouts[13];

    CHECK(layout.count == 14);
    CHECK(layout.places[0].x == 13);
    CHECK(layout.places[11].x == 13);
    CHECK(layout.places[11].y == 11);
    CHECK(layout.places[11].z == -11);

    const PlayerRadar& radar = tables->radar;

    CHECK(radar.kind == 0x100);
    CHECK(radar.searchRange == 4800000);
    CHECK(radar.trackRange == 4320000);
    CHECK(radar.searchHalfWidth == 0x10A);
    CHECK(radar.searchHalfHeight == 0x10C);
    CHECK(radar.scanHalfHeight == 0x10E);
    CHECK(radar.searchPeriod == 0x01120110);
    CHECK(radar.closeCombatRange == 0x01160114);
    CHECK(radar.closeCombatHalfWidth == 0x118);
    CHECK(radar.closeCombatTop == 0x11A);
    CHECK(radar.closeCombatBottom == -0x1C7);
    CHECK(radar.closeCombatPeriod == 0x20);
    CHECK(radar.helmetLockCone == 0x122);
    CHECK(radar.helmetLookLimit == 0x124);
    CHECK(radar.groundHalfWidth == 0x126);
    CHECK(radar.groundHalfHeight == 0x128);
    CHECK(radar.contactLimit == 0x12A);

    CHECK(tables->approachSpeeds[0][0] == 300);
    CHECK(tables->approachSpeeds[0][3] == 270);
    CHECK(tables->approachSpeeds[2][0] == 220);
    CHECK(tables->approachSpeeds[2][3] == 190);
}

TEST_CASE("weapon tables: the motor tables' entries by their offsets")
{
    makeFile();

    const std::optional<WeaponTables> tables = readWeaponTables(gFile);

    REQUIRE(tables.has_value());

    const MotorTables& motors = tables->motors;

    CHECK(motors.at(0).fromAge == 0);
    CHECK(motors.at(0).acceleration == 22);
    CHECK(motors.at(6).fromAge == 64);
    CHECK(motors.at(6).acceleration == -2);
    CHECK(motors.at(12).fromAge == 764);
    CHECK(motors.at(0x166).fromAge == 16);
    CHECK(motors.at(0x166).acceleration == 7);

    // Off the entries' grid it reads what lies there; outside the tables nothing.
    CHECK(motors.at(4).fromAge == (64 << 16 | 22));
    CHECK(motors.at(-1).fromAge == 0);
    CHECK(motors.at(-1).acceleration == 0);
    CHECK(motors.at(static_cast<int32_t>(kMotorTablesSize - kMotorStepSize)).fromAge == 0);
    put32(at(kMotorTablesAddress + kMotorTablesSize - 6), 1234);
    CHECK(readWeaponTables(gFile)->motors.at(static_cast<int32_t>(kMotorTablesSize - kMotorStepSize)).fromAge == 1234);
    CHECK(readWeaponTables(gFile)->motors.at(static_cast<int32_t>(kMotorTablesSize - kMotorStepSize + 1)).fromAge == 0);
}

TEST_CASE("weapon tables: a missile's motor table outside the motor tables")
{
    makeFile();
    put32(at(kMissileRecord + 0x40), kMotorTablesAddress - 6);
    CHECK_FALSE(readWeaponTables(gFile).has_value());

    makeFile();
    put32(at(kMissileRecord + 0x40), kMotorTablesAddress + kMotorTablesSize - 6); // no room for the next entry
    CHECK_FALSE(readWeaponTables(gFile).has_value());

    makeFile();
    put32(at(kMissileRecord + 0x40), kMotorTablesAddress + kMotorTablesSize - 12);

    const std::optional<WeaponTables> last = readWeaponTables(gFile);

    REQUIRE(last.has_value());
    CHECK(last->types[2].motor == kMotorTablesSize - 12);

    // A type that is no missile has no motor table, whatever its bytes there.
    makeFile();
    put32(at(kMissileRecord + 1), 0x320);
    put32(at(kMissileRecord + 0x40), 0);

    const std::optional<WeaponTables> rockets = readWeaponTables(gFile);

    REQUIRE(rockets.has_value());
    CHECK(rockets->types[2].category() == WeaponCategory::Rocket);
    CHECK(rockets->types[2].motor == kNoMotor);
}

TEST_CASE("weapon tables: the later motor table's types not found")
{
    makeFile();
    put32(at(kWeaponTypesAddress + 49 * 4), 0);
    put32(at(kWeaponTypesAddress + 26 * 4), kMissileRecord); // a second slot of the first missile's record

    const std::optional<WeaponTables> tables = readWeaponTables(gFile);

    REQUIRE(tables.has_value());
    CHECK(tables->laterMotorTypes[0] == kNoWeaponSlot);
    CHECK(tables->laterMotorTypes[1] == kNoWeaponSlot);
    CHECK(tables->types[26].motor == 0);
}

TEST_CASE("weapon tables: a slot, a record or a layout outside the image, a file cut short")
{
    makeFile();
    put32(at(kWeaponTypesAddress + 5 * 4), kBase + 0x500000); // past every section
    CHECK_FALSE(readWeaponTables(gFile).has_value());

    makeFile();
    put32(at(kWeaponTypesAddress + 5 * 4), 0x467FC0); // its 0x48 bytes run past the end of the section's data
    CHECK_FALSE(readWeaponTables(gFile).has_value());

    makeFile();
    put32(at(kAircraftTypesAddress + 7 * 0x63 + 0x5B), 0x100); // below the image
    CHECK_FALSE(readWeaponTables(gFile).has_value());

    makeFile();
    put32(at(kAircraftTypesAddress + 7 * 0x63 + 0x5B), 0x467FC0); // the layout runs past the section's data
    CHECK_FALSE(readWeaponTables(gFile).has_value());

    makeFile();
    CHECK_FALSE(readWeaponTables(std::span<const uint8_t>(gFile).first(0x2400)).has_value()); // no second section
    CHECK_FALSE(readWeaponTables(std::span<const uint8_t>(gFile).first(0x40)).has_value());   // no PE header
}
