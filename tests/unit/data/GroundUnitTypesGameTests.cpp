// The world's tables of the player's game (the desktop, with the game folder given to CMake as REBORN_GAME_DIR;
// without it the cases say so and pass): every ground unit type, radar type and mount type of SCE 1.5's FSIM.LBB, the
// aircraft types' AI numbers, and the object kinds they name kept by SHPLIB.LBB's list (.claude/docs/data.md "The
// ground unit types").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/FileLookup.h"
#include "data/GroundUnitTypes.h"
#include "data/Library.h"
#include "data/ObjectKinds.h"
#include "data/SimTables.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <span>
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

std::optional<std::vector<uint8_t>> readGameFile(std::string_view name)
{
    if (kGameDir == nullptr)
    {
        return std::nullopt;
    }

    const std::string path = std::string(kGameDir) + "/" + std::string(name);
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

// The models of SHPLIB.LBB by their names, as the kinds' lookup finds them.
class LibraryShapes final : public ShapeLookup
{
public:
    explicit LibraryShapes(const std::set<std::string>& names) : names_(names) {}

    Result find(std::string_view fileName, uint8_t& byte7) override
    {
        std::string name(fileName);

        std::transform(name.begin(), name.end(), name.begin(),
                       [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
        byte7 = 0;

        return names_.count(name) != 0 ? Result::Found : Result::Missing;
    }

private:
    const std::set<std::string>& names_;
};

// The object kinds SHPLIB.LBB's list keeps (the models only found, not read).
bool readKinds(ObjectKindTable& kinds)
{
    const std::optional<std::vector<uint8_t>> bytes = readGameFile(kShapeLibraryName);
    Library library;

    if (!bytes || library.open(*bytes) != LibraryError::None)
    {
        return false;
    }

    std::set<std::string> names;
    std::vector<uint8_t> list;

    for (uint16_t i = 0; i < library.count(); ++i)
    {
        const LibraryEntry entry = library.entry(i);

        names.insert(std::string(entry.nameView()));

        if (entry.nameView() == kShapeListName)
        {
            list.resize(entry.size);

            if (library.read(entry, list) != LibraryRead::Ok)
            {
                return false;
            }
        }
    }

    LibraryShapes shapes(names);

    return readObjectKinds(list, shapes, kinds).error == ObjectKindsError::None;
}

// The weapon type's category (its kind's bits 8..15).
uint32_t category(const WeaponTypeData& weapon)
{
    return (weapon.kind >> 8) & 0xFF;
}
} // namespace

TEST_CASE("ground unit types: every type of SCE 1.5")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const std::optional<std::vector<uint8_t>> fsim = readGameFile("FSIM.LBB");

    REQUIRE(fsim.has_value());

    const std::optional<GroundUnitTables> read = readGroundUnitTables(*fsim);
    const std::optional<SimTables> sim = readSimTables(*fsim);

    REQUIRE(read.has_value());
    REQUIRE(sim.has_value());

    const GroundUnitTables& tables = *read;
    static ObjectKindTable kinds{};

    REQUIRE(readKinds(kinds));

    // The classes (data.md "The ground unit types").
    std::map<GroundUnitClass, int> classes;
    int samSites = 0;

    for (const GroundUnitTypeData& type : tables.types)
    {
        ++classes[type.unitClass()];

        if ((type.classFlags & kGroundUnitSamSite) != 0)
        {
            ++samSites;
            CHECK((type.unitClass() == GroundUnitClass::SearchRadar ||
                   type.unitClass() == GroundUnitClass::SearchTrackRadar));
        }

        CHECK(!type.nameText().empty());
        REQUIRE(type.kind > 0);
        REQUIRE(static_cast<size_t>(type.kind) < kObjectKinds);
        CHECK_MESSAGE(kinds[static_cast<size_t>(type.kind)].hasShape, type.nameText());
    }

    CHECK(classes[GroundUnitClass::Combat] == 19);
    CHECK(classes[GroundUnitClass::Launcher] == 3);
    CHECK(classes[GroundUnitClass::LauncherRadar] == 1);
    CHECK(classes[GroundUnitClass::SearchRadar] == 2);
    CHECK(classes[GroundUnitClass::TrackRadar] == 1);
    CHECK(classes[GroundUnitClass::SearchTrackRadar] == 1);
    CHECK(classes[GroundUnitClass::EarlyWarningRadar] == 3);
    CHECK(samSites == 3);
    CHECK(tables.mountCount == 82);
    CHECK(tables.channelCount == 45);

    // Each class has the parts its load reads.
    int earlyWarningSensors = 0;

    for (const GroundUnitTypeData& type : tables.types)
    {
        INFO(type.nameText());

        const bool sensor = type.sensor != kNoRadarType;

        switch (type.unitClass())
        {
        case GroundUnitClass::Combat:
            CHECK(sensor);
            CHECK(type.mountCount > 0);
            CHECK(type.channelCount > 0);
            break;

        case GroundUnitClass::Launcher:
            CHECK(type.mountCount == 1);
            CHECK(type.channelCount == 0);
            break;

        case GroundUnitClass::LauncherRadar:
            CHECK(type.mountCount == 1);
            CHECK(type.channelCount == 1);
            break;

        case GroundUnitClass::SearchRadar:
            CHECK(sensor);
            break;

        case GroundUnitClass::TrackRadar:
            CHECK(type.channelCount == 1);
            break;

        case GroundUnitClass::SearchTrackRadar:
            CHECK(sensor);
            CHECK(type.channelCount == 1);
            break;

        case GroundUnitClass::EarlyWarningRadar:
            REQUIRE(sensor);
            earlyWarningSensors += (tables.radarTypes[type.sensor].flags & kRadarEarlyWarning) != 0 ? 1 : 0;
            CHECK(type.mountCount == 0);
            CHECK(type.channelCount == 0);
            CHECK(type.system == 0u);
            break;

        default:
            FAIL("a class SCE 1.5 has not");
        }

        // A mount's radar is the radar type of a fire channel of its system (the launchers' of their SAM site's).
        for (size_t m = type.firstMount; m < size_t{type.firstMount} + type.mountCount; ++m)
        {
            const uint8_t radar = tables.mounts[m].radarType;

            REQUIRE(radar != kNoRadarType);

            bool directed = false;

            for (const GroundUnitTypeData& other : tables.types)
            {
                for (size_t c = other.firstChannel; c < size_t{other.firstChannel} + other.channelCount; ++c)
                {
                    directed = directed || (other.system == type.system && tables.channels[c] == radar);
                }
            }

            CHECK(directed);
        }
    }

    // Two of the three early-warning radars report to their side's contacts; the 76N6's sensor is the S-300's search
    // radar's, which does not.
    CHECK(earlyWarningSensors == 2);
    CHECK(tables.types[29].nameText() == "76N6 EWR");
    CHECK(tables.types[18].nameText() == "S300 s.rad");
    CHECK(tables.types[29].sensor == tables.types[18].sensor);

    // Every radar type a radar or a sight, its fire channel holding 1 to 6 targets.
    for (const RadarTypeData& radar : tables.radarTypes)
    {
        CHECK(((radar.flags & kRadarEmits) != 0) != ((radar.flags & kRadarOptical) != 0));
        CHECK(radar.targetSlots >= 1);
        CHECK(radar.targetSlots <= 6);
        CHECK(radar.searchPeriod > 0);
    }

    // Every mount type's weapon a weapon type of FSIM.LBB: a gun's a gun (category 1), a launcher's a missile (4).
    for (const MountTypeData& mount : tables.mountTypes)
    {
        const WeaponTypeData& weapon = sim->weaponTypes[mount.weaponType];

        REQUIRE(weapon.present);
        CHECK(category(weapon) == ((mount.reach & kMountGun) != 0 ? 1u : 4u));
        CHECK(mount.rounds > 0);
    }
}

TEST_CASE("aircraft types: the AI's numbers of SCE 1.5")
{
    if (kGameDir == nullptr)
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    const std::optional<std::vector<uint8_t>> fsim = readGameFile("FSIM.LBB");

    REQUIRE(fsim.has_value());

    const std::optional<SimTables> sim = readSimTables(*fsim);

    REQUIRE(sim.has_value());

    static ObjectKindTable kinds{};

    REQUIRE(readKinds(kinds));

    // The radars: the Su-27, MiG-29 and F-15 the medium range's, the MiG-31 the long range's.
    CHECK(sim->aircraftTypes[0].ai.radarKind == 0x1001);
    CHECK(sim->aircraftTypes[1].ai.radarKind == 0x1001);
    CHECK(sim->aircraftTypes[3].ai.radarKind == 0x1001);
    CHECK(sim->aircraftTypes[13].ai.radarKind == 0x2001);

    // The Su-27's ceiling: 13.5 km.
    CHECK(sim->aircraftTypes[0].ai.ceiling * 192 == 432000);

    for (size_t i = 0; i < kAircraftTypes; ++i)
    {
        const AircraftAiData& ai = sim->aircraftTypes[i].ai;

        INFO("aircraft type ", i);
        CHECK(ai.turnFactor > 0);
        CHECK(ai.rollRate > 0);
        CHECK(ai.climbSine > 0);
        CHECK(ai.diveSine < 0);
        CHECK(ai.rotateSpeed > 0);
        CHECK(ai.approachSpeed > 0);
        CHECK(ai.takeOffAcceleration > 0);
        CHECK(ai.brakeAcceleration < 0);
        CHECK(ai.acceleration > 0);
        CHECK(ai.minSpeed < ai.cornerSpeed);
        CHECK(ai.pitchRate > 0);
        CHECK(ai.fuel > 0);

        for (size_t band = 0; band < kAircraftSpeedBands; ++band)
        {
            CHECK(ai.maxSpeeds[band] > ai.cornerSpeed);
        }

        for (const int16_t piece : ai.pieceKinds)
        {
            REQUIRE(piece > 0);
            REQUIRE(static_cast<size_t>(piece) < kObjectKinds);
            CHECK(kinds[static_cast<size_t>(piece)].hasShape);
        }
    }
}
