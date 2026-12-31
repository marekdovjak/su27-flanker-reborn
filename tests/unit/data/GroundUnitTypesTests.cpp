// data's ground unit types, radar types and mount types read from a PE file written here, with one section where SCE
// 1.5's FSIM.LBB has the tables; every platform. The player's own FSIM.LBB: GroundUnitTypesGameTests.cpp (with the
// game).
#include "data/GroundUnitTypes.h"
#include "data/SimTables.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>

using namespace reborn::data;

namespace
{
constexpr uint32_t kBase = 0x400000;
constexpr size_t kPe = 0x80;
constexpr uint32_t kSectionAddress = 0x467000;
constexpr uint32_t kSectionSize = 0x2000;
constexpr uint32_t kSectionOffset = 0x400;
constexpr size_t kFileSize = kSectionOffset + kSectionSize;

constexpr uint32_t kWeaponRecords = 0x467000; // the test's weapon type records, 0x40 bytes apart
constexpr uint32_t kMountLists = 0x4684C0;    // type t's mounts at + 0x24 t
constexpr uint32_t kChannelLists = 0x468900;  // type t's fire channels at + 8 t

using File = std::array<uint8_t, kFileSize>;

// Static: too large for a phone's stack.
File gFile{};

void put16(uint32_t offset, uint32_t value)
{
    gFile[offset] = static_cast<uint8_t>(value);
    gFile[offset + 1] = static_cast<uint8_t>(value >> 8);
}

void put32(uint32_t offset, uint32_t value)
{
    put16(offset, value & 0xFFFF);
    put16(offset + 2, value >> 16);
}

uint32_t at(uint32_t address)
{
    return kSectionOffset + (address - kSectionAddress);
}

uint32_t radarAddress(uint32_t n)
{
    return kRadarTypesAddress + 0x40 * n;
}

uint32_t mountTypeAddress(uint32_t n)
{
    return kMountTypesAddress + 0x28 * n;
}

uint32_t unitType(uint32_t t)
{
    return at(kGroundUnitTypesAddress + 0x24 * t);
}

// A mount of a list: its type, its place (t, j, -t), its cone and side, the radar type that directs it (0: none).
void putMount(uint32_t address, uint32_t type, int32_t t, int32_t j, uint32_t radar)
{
    const uint32_t m = at(address);

    put32(m, mountTypeAddress(type));
    put16(m + 4, static_cast<uint32_t>(t));
    put16(m + 6, static_cast<uint32_t>(j));
    put16(m + 8, static_cast<uint32_t>(-t));
    put16(m + 0xA, static_cast<uint32_t>(0x1000 * j));
    put16(m + 0xC, static_cast<uint32_t>(j - 1));
    put32(m + 0xE, radar);
}

// A PE file with the three tables. Radar type n: flags 0x10 + n, its fields 100 n + the field's number. Mount type m:
// the reach 2 m (a gun for odd m), the weapon of slot 50 + m % 3, its fields 10 m + the field's number. Unit type t:
// kind 100 + t, the name "Unit t", the class t % 8 (with a SAM site for 4), its sensor radar type t % 14 (none for
// t % 3 = 0), t % 3 mounts (mount j: type (t + j) % 19, directed by radar type (t + j) % 14, none for j = 1) and t % 3
// fire channels (radar types t % 14 and (t + 1) % 14); type 29 has type 28's fire channels' list.
void makeFile()
{
    gFile = File{};
    put16(0, 0x5A4D);
    put32(0x3C, kPe);
    put32(kPe, 0x4550);
    put16(kPe + 4, 0x14C);
    put16(kPe + 6, 1);
    put16(kPe + 20, 0xE0);

    const uint32_t optional = kPe + 24;

    put16(optional, 0x10B);
    put32(optional + 28, kBase);

    const uint32_t header = optional + 0xE0;

    put32(header + 8, kSectionSize);
    put32(header + 12, kSectionAddress - kBase);
    put32(header + 16, kSectionSize);
    put32(header + 20, kSectionOffset);

    for (uint32_t slot = 50; slot < 53; ++slot)
    {
        put32(at(kWeaponTypesAddress + 4 * slot), kWeaponRecords + 0x40 * slot);
    }

    for (uint32_t n = 0; n < kRadarTypes; ++n)
    {
        const uint32_t r = at(radarAddress(n));

        put16(r, 0x10 + n);

        for (uint32_t field = 0; field < 14; ++field)
        {
            put32(r + 2 + 4 * field, 100 * n + field);
        }
    }

    for (uint32_t m = 0; m < kMountTypes; ++m)
    {
        const uint32_t r = at(mountTypeAddress(m));

        put32(r, 2 * m + (m & 1));
        put32(r + 4, kWeaponRecords + 0x40 * (50 + m % 3));

        for (uint32_t field = 2; field < 7; ++field)
        {
            put32(r + 4 * field, 10 * m + field);
        }

        put16(r + 0x1C, 10 * m + 7);
    }

    for (uint32_t t = 0; t < kGroundUnitTypes; ++t)
    {
        const uint32_t u = unitType(t);

        put16(u, 100 + t);

        const char name[] = {'U', 'n', 'i', 't', ' ', static_cast<char>('0' + t / 10), static_cast<char>('0' + t % 10)};

        for (uint32_t i = 0; i < sizeof name; ++i)
        {
            gFile[u + 2 + i] = static_cast<uint8_t>(name[i]);
        }

        put16(u + 0x12, (t % 8) | (t == 4 ? kGroundUnitSamSite : 0));
        put32(u + 0x14, t % 3 == 0 ? 0 : radarAddress(t % 14));
        put16(u + 0x18, t % 3);
        put32(u + 0x1A, kMountLists + 0x24 * t);

        for (uint32_t j = 0; j < t % 3; ++j)
        {
            putMount(kMountLists + 0x24 * t + 0x12 * j, (t + j) % 19, static_cast<int32_t>(t), static_cast<int32_t>(j),
                     j == 1 ? 0 : radarAddress((t + j) % 14));
        }

        put16(u + 0x1E, t % 3);
        put32(u + 0x20, kChannelLists + 8 * (t == 29 ? 28 : t));
        put32(at(kChannelLists + 8 * t), radarAddress(t % 14));
        put32(at(kChannelLists + 8 * t + 4), radarAddress((t + 1) % 14));
    }
}
} // namespace

TEST_CASE("ground unit types: every table read at its place")
{
    makeFile();

    const std::optional<GroundUnitTables> tables = readGroundUnitTables(gFile);

    REQUIRE(tables.has_value());

    const RadarTypeData& radar = tables->radarTypes[13];

    CHECK(radar.flags == 0x1D);
    CHECK(radar.targetSlots == 1300);
    CHECK(radar.searchRange == 1301);
    CHECK(radar.searchMinimum == 1302);
    CHECK(radar.highest == 1303);
    CHECK(radar.lowest == 1304);
    CHECK(radar.trackRange == 1305);
    CHECK(radar.trackMinimum == 1306);
    CHECK(radar.fastest == 1307);
    CHECK(radar.slowest == 1308);
    CHECK(radar.searchPeriod == 1309);
    CHECK(radar.holdTime == 1310);
    CHECK(radar.beamCosine == 1311);
    CHECK(radar.elevationSine == 1312);
    CHECK(radar.handOffRange == 1313);

    const MountTypeData& mount = tables->mountTypes[7];

    CHECK(mount.reach == 15);
    CHECK((mount.reach & kMountGun) != 0);
    CHECK(mount.weaponType == 51);
    CHECK(mount.rounds == 72);
    CHECK(mount.delay == 73);
    CHECK(mount.highestSine == 74);
    CHECK(mount.lowestSine == 75);
    CHECK(mount.reloadTime == 76);
    CHECK(mount.muzzle == 77);
    CHECK(tables->mountTypes[18].weaponType == 50);
    CHECK((tables->mountTypes[18].reach & kMountGun) == 0);

    // Every type's mounts and channels, one after another: t % 3 of each.
    CHECK(tables->mountCount == 30);
    CHECK(tables->channelCount == 30);

    const GroundUnitTypeData& combat = tables->types[17];

    CHECK(combat.kind == 117);
    CHECK(combat.nameText() == "Unit 17");
    CHECK(combat.unitClass() == GroundUnitClass::Combat);
    CHECK(combat.sensor == 3);
    CHECK(combat.mountCount == 2);
    CHECK(combat.firstMount == 16); // types 0..16 have 16
    CHECK(combat.channelCount == 2);
    CHECK(combat.firstChannel == 16);
    CHECK(combat.system == kChannelLists + 8 * 17);

    const UnitMountData& first = tables->mounts[combat.firstMount];

    CHECK(first.mountType == 17);
    CHECK(first.place.x == 17);
    CHECK(first.place.y == 0);
    CHECK(first.place.z == -17);
    CHECK(first.coneCosine == 0);
    CHECK(first.side == -1);
    CHECK(first.radarType == 3);

    const UnitMountData& second = tables->mounts[combat.firstMount + 1];

    CHECK(second.mountType == 18);
    CHECK(second.coneCosine == 0x1000);
    CHECK(second.side == 0);
    CHECK(second.radarType == kNoRadarType);
    CHECK(tables->channels[combat.firstChannel] == 3);
    CHECK(tables->channels[combat.firstChannel + 1] == 4);

    const GroundUnitTypeData& none = tables->types[0];

    CHECK(none.unitClass() == GroundUnitClass::None);
    CHECK(none.sensor == kNoRadarType);
    CHECK(none.mountCount == 0);
    CHECK(none.channelCount == 0);
    CHECK((tables->types[4].classFlags & kGroundUnitSamSite) != 0);
    CHECK(tables->types[4].unitClass() == GroundUnitClass::SearchRadar);
    CHECK(tables->types[7].unitClass() == GroundUnitClass::EarlyWarningRadar);
    CHECK(tables->types[29].system == tables->types[28].system);
    CHECK(tables->types[29].system != tables->types[27].system);
    CHECK(tables->types[29].firstMount + tables->types[29].mountCount == 30);
}

TEST_CASE("ground unit types: a type without lists reads; a list with a count must read")
{
    makeFile();
    put32(unitType(3) + 0x1A, 0); // no mounts' list with no mounts, as an early-warning radar's
    put32(unitType(3) + 0x20, 0);

    const std::optional<GroundUnitTables> tables = readGroundUnitTables(gFile);

    REQUIRE(tables.has_value());
    CHECK(tables->types[3].system == 0u);

    makeFile();
    put32(unitType(4) + 0x1A, 0x100); // below the image, with one mount
    CHECK_FALSE(readGroundUnitTables(gFile).has_value());

    makeFile();
    put32(unitType(5) + 0x20, kBase + 0x500000); // past the section, with two channels
    CHECK_FALSE(readGroundUnitTables(gFile).has_value());
}

TEST_CASE("ground unit types: a pointer that is not a record of its table")
{
    makeFile();
    put32(unitType(1) + 0x14, radarAddress(1) + 4); // inside a radar type
    CHECK_FALSE(readGroundUnitTables(gFile).has_value());

    makeFile();
    put32(unitType(1) + 0x14, radarAddress(14)); // past the radar types
    CHECK_FALSE(readGroundUnitTables(gFile).has_value());

    makeFile();
    put32(at(kMountLists + 0x24 * 2), mountTypeAddress(19)); // a mount past the mount types
    CHECK_FALSE(readGroundUnitTables(gFile).has_value());

    makeFile();
    put32(at(kMountLists + 0x24 * 2 + 0xE), kRadarTypesAddress - 0x40); // a mount's radar before the radar types
    CHECK_FALSE(readGroundUnitTables(gFile).has_value());

    makeFile();
    put32(at(kChannelLists + 8 * 2 + 4), 0); // a fire channel without a radar type
    CHECK_FALSE(readGroundUnitTables(gFile).has_value());

    makeFile();
    put32(at(mountTypeAddress(4) + 4), kWeaponRecords + 0x40 * 53); // a weapon no slot holds
    CHECK_FALSE(readGroundUnitTables(gFile).has_value());

    makeFile();
    put32(at(mountTypeAddress(4) + 4), 0); // no weapon
    CHECK_FALSE(readGroundUnitTables(gFile).has_value());
}

TEST_CASE("ground unit types: more mounts or fire channels than are kept")
{
    // Every type with the same list of 4 mounts (120 kept), then of 5 (150).
    makeFile();

    for (int32_t j = 0; j < 5; ++j)
    {
        putMount(kMountLists + 0x12 * static_cast<uint32_t>(j), 0, 1, j, radarAddress(0));
    }

    for (uint32_t t = 0; t < kGroundUnitTypes; ++t)
    {
        put32(unitType(t) + 0x1A, kMountLists);
        put16(unitType(t) + 0x18, 4);
    }

    std::optional<GroundUnitTables> tables = readGroundUnitTables(gFile);

    REQUIRE(tables.has_value());
    CHECK(tables->mountCount == 120);

    for (uint32_t t = 0; t < kGroundUnitTypes; ++t)
    {
        put16(unitType(t) + 0x18, 5);
    }

    CHECK_FALSE(readGroundUnitTables(gFile).has_value());

    // Every type with 3 channels (90) of one list.
    makeFile();
    put32(at(kChannelLists + 8), radarAddress(2));

    for (uint32_t t = 0; t < kGroundUnitTypes; ++t)
    {
        put32(unitType(t) + 0x20, kChannelLists);
        put16(unitType(t) + 0x1E, 2);
    }

    tables = readGroundUnitTables(gFile);
    REQUIRE(tables.has_value());
    CHECK(tables->channelCount == 60);

    for (uint32_t t = 0; t < kGroundUnitTypes; ++t)
    {
        put16(unitType(t) + 0x1E, 3);
    }

    CHECK_FALSE(readGroundUnitTables(gFile).has_value());
}

TEST_CASE("ground unit types: a file cut short or not a PE file")
{
    makeFile();
    CHECK_FALSE(readGroundUnitTables(std::span<const uint8_t>(gFile).first(kFileSize - 0x100)).has_value());
    CHECK_FALSE(readGroundUnitTables(std::span<const uint8_t>(gFile).first(0x40)).has_value());
}
