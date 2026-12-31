// data's simulation tables read from a PE file written here, with three sections where SCE 1.5's FSIM.LBB has the
// tables; every platform. The player's own FSIM.LBB: tests/unit/sim/WorldGameTests.cpp (with the game).
#include "data/SimTables.h"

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

constexpr std::array<Section, 3> kSections{{
    {0x462000, 0x2000, 0x400},
    {0x465000, 0x3000, 0x2400},
    {0x47B000, 0x1000, 0x5400},
}};
constexpr size_t kFileSize = 0x6400;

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

constexpr uint32_t kWeaponRecords = 0x467000;   // the test's weapon type records
constexpr uint32_t kAirfieldRecords = 0x466000; // clear of the flight model's tables
constexpr uint32_t kMaxSpeeds = 0x467800;       // the test's aircraft types' speeds by height, 16 bytes each
constexpr uint32_t kPieceKinds = 0x467900;      // their pieces' kinds, 8 bytes each

// A PE file with every table: airfield n at (n, 2n, 3n) * 1000, aircraft type n of kind 0x40 + n (its AI's numbers
// 0x100 * n + their offset, its speeds 700 + 10 * band + n, its pieces' kinds 276 + piece + n), weapon types 1 and 2
// present (the others not).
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
        const uint32_t type = at(kAircraftTypesAddress + n * 0x63);

        put32(type, 0x40 + n);
        put32(type + 4, n == 0 ? 0x3B6 : n);
        put32(type + 0x3B, 100 + n);
        put16(type + 0x11, 0x1001 + n);

        for (uint32_t field = 0x13; field < 0x57; field += 4)
        {
            if (field != 0x3B)
            {
                put32(type + field, 0x100 * n + field);
            }
        }

        put32(type + 0x57, kMaxSpeeds + 0x10 * n);
        put32(type + 0x5F, kPieceKinds + 8 * n);

        for (uint32_t band = 0; band < kAircraftSpeedBands; ++band)
        {
            put16(at(kMaxSpeeds + 0x10 * n + 2 * band), 700 + 10 * band + n);
        }

        for (uint32_t piece = 0; piece < kAircraftPieces; ++piece)
        {
            put16(at(kPieceKinds + 8 * n + 2 * piece), 276 + piece + n);
        }
    }

    for (uint32_t n = 0; n < 7; ++n)
    {
        const uint32_t record = kAirfieldRecords + n * 0x80;

        if (n < kAirfieldSlots)
        {
            put32(at(kAirfieldSlotsAddress + n * 4), record);
        }

        const uint32_t base = at(n == 6 ? kOlderAirfieldAddress : record);

        put32(base + 6, n * 7);
        put32(base + 0xA, n * 1000);
        put32(base + 0xE, n * 2000);
        put32(base + 0x12, n * 3000);
        put32(base + 0x16, 30000 + n);
        put16(base + 0x1E, 0x100 * n);
    }

    for (uint32_t n = 1; n <= 2; ++n)
    {
        const uint32_t record = kWeaponRecords + n * 0x31;

        put32(at(kWeaponTypesAddress + n * 4), record);

        const uint32_t w = at(record);

        put8(w, n);
        put32(w + 1, 0x100 * n);
        put8(w + 0x22, 5 * n);
        put32(w + 0x23, 0xCE);
        put16(w + 0x2D, 0xFFFF);
        put16(w + 0x2F, n);
    }

    const uint32_t gear = at(kGearContactAddress);

    put32(gear, 162);
    put32(gear + 4, 32);
    put16(gear + 8, 32);
    put16(gear + 10, static_cast<uint32_t>(-129) & 0xFFFF);
    put16(gear + 12, 0);

    for (uint32_t i = 0; i < kSwitchParts; ++i)
    {
        put16(at(kSwitchTravelAddress) + 2 * i, 64 + i);
    }

    put16(at(kSmokeOffsetsAddress), static_cast<uint32_t>(-185) & 0xFFFF);
    put16(at(kSmokeOffsetsAddress) + 4, static_cast<uint32_t>(-464) & 0xFFFF);
    put16(at(kSmokeOffsetsAddress) + 8, static_cast<uint32_t>(-185) & 0xFFFF);
    put16(at(kSmokeOffsetsAddress) + 10, 7);
    put16(at(kSmokeOffsetsAddress) + 12, 464);
    put16(at(kEngineNozzlesAddress), static_cast<uint32_t>(-300) & 0xFFFF);
    put16(at(kEngineNozzlesAddress) + 4, static_cast<uint32_t>(-36) & 0xFFFF);
    put16(at(kEngineNozzlesAddress) + 6 + 2, 9);
    put16(at(kEngineNozzlesAddress) + 6 + 4, 36);
    put32(at(kSeatMotionsAddress), 0x12345);
    put32(at(kSeatMotionsAddress) + 4, 21);
    put16(at(kSeatMotionsAddress) + 8, 0x77);
    put32(at(kSeatMotionsAddress) + 0x10, static_cast<uint32_t>(-0x23456));
    put32(at(kSeatMotionsAddress) + 0x14, 5);
    put16(at(kSeatMotionsAddress) + 0x18, 0x888);

    for (uint32_t i = 0; i < kAiRadarModes; ++i)
    {
        put32(at(kAiRadarModesAddress) + 0x10 * i, 24 + i);
        put16(at(kAiRadarModesAddress) + 0x10 * i + 4, 0x2000 + i);
        put16(at(kAiRadarModesAddress) + 0x10 * i + 6, static_cast<uint32_t>(-0x1000) & 0xFFFF);
        put16(at(kAiRadarModesAddress) + 0x10 * i + 8, 3000 + i);
        put16(at(kAiRadarModesAddress) + 0x10 * i + 10, 2000 + i);
    }

    put16(at(kCollisionPointsAddress), 226);
    put16(at(kCollisionPointsAddress) + 6 * 4 + 4, static_cast<uint32_t>(-217) & 0xFFFF);

    // The flight model's tables: each Mach row's first value its row's number, the engines' row the third.
    for (uint32_t i = 0; i < kThrustRows; ++i)
    {
        put32(at(kThrustTableAddress + i * 0x14), 0x800 * i);
        put32(at(kThrustTableAddress + i * 0x14 + 4), 3000 + i);
    }

    for (uint32_t i = 0; i < kDragRows; ++i)
    {
        put32(at(kDragTableAddress + i * 0x1C), 0x400 * i);
        put32(at(kDragTableAddress + i * 0x1C + 0xC), 26000 + i);
    }

    for (uint32_t i = 0; i < kLimitRows; ++i)
    {
        put32(at(kLimitTableAddress + i * 0x14 + 0xC), 1300 + i);
    }

    put32(at(kSwitchEffectsAddress + 12 + 8), static_cast<uint32_t>(-327));
    put32(at(kEmptyMassAddress), 15360000);
    put32(at(kEmptyMassAddress + 4), 65);
    put16(at(kGroundAlphaMaxAddress), 591);

    const uint32_t flight = at(kFlightDataAddress);

    put32(flight, kThrustTableAddress + 2 * 0x14);
    put32(flight + 0x8, 0x305);
    put32(flight + 0x58, static_cast<uint32_t>(-0x171C));
    put32(flight + 0x68, static_cast<uint32_t>(-0x660B));
    put16(at(kAtmosphereAddress), 16384); // the default weather's density
    put32(at(kCloudGeneratorAddress), 0x456789);

    for (uint32_t i = 0; i < kCloudKinds; ++i)
    {
        put32(at(kCloudKindsAddress) + 4 * i, 0x150 + i);
    }

    for (uint32_t i = 0; i < kFrameLevels; ++i)
    {
        put32(at(kFrameLevelsAddress) + 12 * i, 31 + 8 * i);
        put32(at(kFrameLevelsAddress) + 12 * i + 4, 10 + i);
        put32(at(kFrameLevelsAddress) + 12 * i + 8, 20 + i);
    }

    put32(at(kFastTimeStepAddress), 1000);
}
} // namespace

TEST_CASE("sim tables: every table read at its place")
{
    makeFile();

    const std::optional<SimTables> tables = readSimTables(gFile);

    REQUIRE(tables.has_value());
    CHECK(tables->aircraftTypes[0].kind == 0x40);
    CHECK(tables->aircraftTypes[0].flags == 0x3B6);
    CHECK((tables->aircraftTypes[0].flags & kAircraftTypeFlightTogether) != 0);
    CHECK(tables->aircraftTypes[13].kind == 0x40 + 13);
    CHECK(tables->aircraftTypes[13].groundHeight == 113);

    const AircraftAiData& ai = tables->aircraftTypes[3].ai;

    CHECK(ai.radarKind == 0x1004);
    CHECK(ai.turnFactor == 0x313);
    CHECK(ai.rollRate == 0x317);
    CHECK(ai.climbSine == 0x31B);
    CHECK(ai.diveSine == 0x31F);
    CHECK(ai.rotateSpeed == 0x323);
    CHECK(ai.approachSpeed == 0x327);
    CHECK(ai.takeOffAcceleration == 0x32B);
    CHECK(ai.brakeAcceleration == 0x32F);
    CHECK(ai.rotateAlpha == 0x333);
    CHECK(ai.acceleration == 0x337);
    CHECK(ai.ceiling == 0x33F);
    CHECK(ai.minSpeed == 0x343);
    CHECK(ai.pitchRate == 0x347);
    CHECK(ai.cornerSpeed == 0x34B);
    CHECK(ai.fuel == 0x353);
    CHECK(ai.maxSpeeds[0] == 703);
    CHECK(ai.maxSpeeds[7] == 773);
    CHECK(ai.pieceKinds[0] == 279);
    CHECK(ai.pieceKinds[3] == 282);
    CHECK(tables->aircraftTypes[13].ai.maxSpeeds[7] == 783);
    CHECK(tables->airfields[0].position.x == 0);
    CHECK(tables->airfields[5].busyUntil == 35);
    CHECK(tables->airfields[5].position.x == 5000);
    CHECK(tables->airfields[5].position.y == 10000);
    CHECK(tables->airfields[5].position.z == 15000);
    CHECK(tables->airfields[5].length == 30005);
    CHECK(tables->airfields[5].heading == 0x500);
    CHECK(tables->olderAirfield.position.z == 18000);
    CHECK(tables->olderAirfield.heading == 0x600);
    CHECK_FALSE(tables->weaponTypes[0].present);
    CHECK(tables->weaponTypes[1].present);
    CHECK(tables->weaponTypes[2].kind == 0x200);
    CHECK(tables->weaponTypes[2].drag == 10);
    CHECK(tables->weaponTypes[2].pylonKind == 0xCE);
    CHECK(tables->weaponTypes[2].shotKind == -1);
    CHECK(tables->weaponTypes[2].shotKindWhole == 0x2FFFF);
    CHECK_FALSE(tables->weaponTypes[3].present);
    CHECK(tables->gearContact.contactHeight == 162);
    CHECK(tables->gearContact.poseHeight == 32);
    CHECK(tables->gearContact.point.y == -129);
    CHECK(tables->switchTravel[0] == 64);
    CHECK(tables->switchTravel[6] == 70);
    CHECK(tables->smokeOffsets[0].x == -185);
    CHECK(tables->smokeOffsets[0].y == 0);
    CHECK(tables->smokeOffsets[0].z == -464);
    CHECK(tables->smokeOffsets[1].y == 7);
    CHECK(tables->smokeOffsets[1].z == 464);
    CHECK(tables->engineNozzles[0].x == -300);
    CHECK(tables->engineNozzles[0].z == -36);
    CHECK(tables->engineNozzles[1].y == 9);
    CHECK(tables->engineNozzles[1].z == 36);
    CHECK(tables->seatMotions[0].thrust == 0x12345);
    CHECK(tables->seatMotions[0].rocketSteps == 21);
    CHECK(tables->seatMotions[0].drag == 0x77);
    CHECK(tables->seatMotions[1].thrust == -0x23456);
    CHECK(tables->seatMotions[1].rocketSteps == 5);
    CHECK(tables->seatMotions[1].drag == 0x888);
    CHECK(tables->aiRadarModes[5].period == 29);
    CHECK(tables->aiRadarModes[5].searchCosine == 0x2005);
    CHECK(tables->aiRadarModes[5].trackCosine == -0x1000);
    CHECK(tables->aiRadarModes[5].searchRange == 3005);
    CHECK(tables->aiRadarModes[5].trackRange == 2005);
    CHECK(tables->collisionPoints[0].x == 226);
    CHECK(tables->collisionPoints[4].z == -217);
    CHECK(tables->cloudGenerator == 0x456789u);
    CHECK(tables->cloudKinds[7] == 0x157u);

    const FlightModelTables& flight = tables->flight;

    CHECK(flight.thrustRows[7].mach == 0x800 * 7);
    CHECK(flight.thrustRows[1].maxThrust == 3001);
    CHECK(flight.dragRows[14].mach == 0x400 * 14);
    CHECK(flight.dragRows[2].liftSlope == 26002);
    CHECK(flight.limitRows[8].alphaLimit == 1308);
    CHECK(flight.switchEffects[1].pitchMoment == -327);
    CHECK(flight.emptyMass == 15360000);
    CHECK(flight.areaFactor == 65);
    CHECK(flight.groundAlphaMax == 591);
    CHECK(flight.thrustRow == 2);
    CHECK(flight.fuelFlow == 0x305);
    CHECK(flight.betaSideForce == -0x171C);
    CHECK(flight.pitchDamping == -0x660B);
    CHECK(tables->atmosphere.density == 16384);
    CHECK(tables->frameLevels[0].period == 31);
    CHECK(tables->frameLevels[17].period == 31 + 8 * 17);
    CHECK(tables->frameLevels[5].spare == 15);
    CHECK(tables->frameLevels[5].times == 25);
    CHECK(tables->fastTimeStep == 1000u);
}

TEST_CASE("sim tables: the engines' first row not a row of the thrust table")
{
    makeFile();
    put32(at(kFlightDataAddress), kThrustTableAddress + 3);
    CHECK_FALSE(readSimTables(gFile).has_value());
    makeFile();
    put32(at(kFlightDataAddress), kThrustTableAddress + 8 * 0x14);
    CHECK_FALSE(readSimTables(gFile).has_value());
}

TEST_CASE("sim tables: an aircraft type's speeds or pieces outside the image")
{
    makeFile();
    put32(at(kAircraftTypesAddress + 5 * 0x63 + 0x57), 0); // no speeds
    CHECK_FALSE(readSimTables(gFile).has_value());

    makeFile();
    put32(at(kAircraftTypesAddress + 13 * 0x63 + 0x5F), kBase + 0x500000); // past every section
    CHECK_FALSE(readSimTables(gFile).has_value());

    makeFile();
    put32(at(kAircraftTypesAddress + 0x57), 0x467FF8); // the speeds run past the end of their section's data
    CHECK_FALSE(readSimTables(gFile).has_value());
}

TEST_CASE("sim tables: an airfield or a weapon type outside the image, a file cut short")
{
    makeFile();
    put32(at(kAirfieldSlotsAddress + 8), 0x100); // below the image
    CHECK_FALSE(readSimTables(gFile).has_value());

    makeFile();
    put32(at(kWeaponTypesAddress + 4), kBase + 0x500000); // past every section
    CHECK_FALSE(readSimTables(gFile).has_value());

    makeFile();
    CHECK_FALSE(readSimTables(std::span<const uint8_t>(gFile).first(0x5400)).has_value()); // no third section
    CHECK_FALSE(readSimTables(std::span<const uint8_t>(gFile).first(0x40)).has_value());   // no PE header
}
