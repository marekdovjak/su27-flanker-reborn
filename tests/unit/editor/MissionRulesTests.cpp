// The mission's own numbers (src/editor/MissionRules.h; .claude/docs/editor.md): a weather changed and set back is the
// one before, in the game's missions the bytes they have; every unit of theirs is one the editor offers. With
// REBORN_GAME_DIR; without it the game's part says so.
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "editor/MissionRules.h"

#include "data/EditorTables.h"
#include "editor/Commands.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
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

// Everything another, then everything back.
data::WeatherRecord changedAndBack(const data::WeatherRecord& record)
{
    const WeatherValues values = weatherOf(record);
    WeatherValues other = values;

    other.temperature += 7;
    other.windHigh += 9;
    other.windHighFrom = (other.windHighFrom + 90) % 360;
    other.windLow += 4;
    other.windLowFrom = (other.windLowFrom + 45) % 360;
    other.gusts[0] += 3;
    other.clouds = !other.clouds;
    other.cloudBase += 500;

    data::WeatherRecord changed = record;

    setWeatherValues(changed, other);
    CHECK(weatherOf(changed) == other);
    setWeatherValues(changed, values);

    return changed;
}
} // namespace

TEST_CASE("mission rules: the usual weather, what the simulation reads of a temperature and a wind")
{
    data::WeatherRecord record = usualWeather();

    CHECK(weatherOf(record) == WeatherValues{});
    CHECK(record.density == 0x4000);
    CHECK(record.soundSpeed == 0x4000);
    CHECK(record.fuelScale == 0x4000);

    WeatherValues values;

    values.temperature = -15;
    values.windLow = 20;
    values.windLowFrom = 180; // from the south: it blows to the north, along x
    values.clouds = true;
    setWeatherValues(record, values);
    CHECK(record.density == 0x4000 + 1706);
    CHECK(record.thrustScale == int32_t{record.density});
    CHECK(record.soundSpeed == 0x4000 - 853);
    CHECK(record.windLowX == 20);
    CHECK(record.windLowZ == 0);
    CHECK(record.windHighX == 0);
    CHECK(record.clouds == 1);
    CHECK(changedAndBack(record).density == int32_t{record.density});
}

TEST_CASE("mission rules: a unit's course is there and back the same")
{
    for (int32_t course = 0; course < 360; ++course)
    {
        CHECK(courseOf(headingOf(course)) == course);
    }

    CHECK(headingOf(90) == 0x3000); // against the clock
}

TEST_CASE("mission rules (game): the missions' weather and units are what the editor makes")
{
#if defined(REBORN_GAME_DIR_STRING)
    const std::string game = REBORN_GAME_DIR_STRING;
    auto table = std::make_unique<data::EditorObjectTable>();

    REQUIRE(data::readEditorObjects(readAll(game + "/SU27.EXE"), *table));

    UnitRules rules;

    rules.units.resize(30);

    for (const data::EditorObject& object : *table)
    {
        rules.objects.push_back({std::string(object.nameText()), object.unitType, object.places});
    }

    CHECK(rules.kindsFor(UnitSign::AirDefence).size() == 14);
    CHECK(rules.kindsFor(UnitSign::Ship).size() == 13);
    CHECK(rules.kindsFor(UnitSign::Radar).size() == 2);

    const std::vector<uint16_t> standing = rules.kindsFor(UnitSign::Object);

    CHECK(standing.size() > 60);

    size_t weathers = 0;
    size_t units = 0;

    for (const auto& entry : std::filesystem::recursive_directory_iterator(game))
    {
        std::string extension = entry.path().extension().string();

        std::transform(extension.begin(), extension.end(), extension.begin(),
                       [](char c) { return static_cast<char>(c >= 'a' && c <= 'z' ? c - 32 : c); });

        MissionDocument document;

        if (extension != ".MIS" || document.open(readAll(entry.path().string())) != data::MissionError::None)
        {
            continue;
        }

        CAPTURE(entry.path().filename().string());

        for (const Item& item : document.items())
        {
            if (item.is(data::MissionRecordType::Weather))
            {
                const auto record = item.as<data::WeatherRecord>();
                const data::WeatherRecord again = changedAndBack(record);

                // The clouds' word has more in it than on and off; all the others come back.
                const size_t upTo = offsetof(data::WeatherRecord, clouds);

                CHECK(std::memcmp(&record, &again, upTo) == 0);
                ++weathers;
            }
            else if (item.is(data::MissionRecordType::Unit))
            {
                const auto record = item.as<data::UnitRecord>();
                const bool fights = record.type != kUnitObject;
                const uint8_t places = rules.objects[record.kind].places;
                const UnitSign sign = !fights                                   ? UnitSign::Object
                                      : (places & data::kEditorAirDefence) != 0 ? UnitSign::AirDefence
                                      : (places & data::kEditorShip) != 0       ? UnitSign::Ship
                                                                                : UnitSign::Radar;
                const std::vector<uint16_t> kinds = rules.kindsFor(sign);

                CHECK(std::find(kinds.begin(), kinds.end(), record.kind) != kinds.end());

                data::UnitRecord same = record;

                rules.setKind(same, sign, record.kind);
                CHECK(same.type == record.type);
                CHECK_FALSE(rules.nameOf(record).empty());
                ++units;
            }
        }
    }

    CHECK(weathers > 50);
    CHECK(units > 10000);
#else
    MESSAGE("no game folder: not read");
#endif
}
