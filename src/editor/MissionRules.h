// The mission's own numbers as a player sets them (.claude/docs/editor.md, mission.md "The weather's own numbers"): the
// weather, the systems that can fail, a unit's course; and what can be put on the map.
#pragma once

#include "data/Mission.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reborn::editor
{

// ---- the weather

struct WeatherValues
{
    int32_t temperature = 15; // degrees Celsius
    int32_t pressure = 1013;  // hPa
    int32_t windHigh = 0;     // 1/2 m/s
    int32_t windHighFrom = 0; // degrees: where it blows from
    int32_t windLow = 0;
    int32_t windLowFrom = 0;
    std::array<int32_t, 3> gusts{}; // m/s: the most over hills, at 2,200 to 2,600 m, at 8,300 to 8,500 m
    bool clouds = false;
    int32_t cloudBase = 2000; // m

    bool operator==(const WeatherValues&) const = default;
};

inline constexpr int32_t kLeastCloudBase = 2000; // the simulation holds the clouds between them
inline constexpr int32_t kMostCloudBase = 4000;

WeatherValues weatherOf(const data::WeatherRecord& record);
// The player's numbers changed, and of those the simulation reads what comes of them; the rest stays as it is.
void setWeatherValues(data::WeatherRecord& record, const WeatherValues& values);
// A mission's without a record of its own.
data::WeatherRecord usualWeather();

// ---- the failures

struct SystemFacts
{
    uint16_t bit = 0; // of FailureRecord::failures
    std::string_view name;
};

// Those the original's editor offers.
inline constexpr std::array<SystemFacts, 13> kFailingSystems{{{0x0001, "Radar"},
                                                              {0x0004, "Optical sensor"},
                                                              {0x0008, "Missile warning"},
                                                              {0x0010, "Hydraulics"},
                                                              {0x0020, "Autopilot"},
                                                              {0x0040, "Left engine"},
                                                              {0x0080, "Right engine"},
                                                              {0x0100, "Pitot tube"},
                                                              {0x0400, "Helmet sight"},
                                                              {0x0800, "Flight control"},
                                                              {0x1000, "Jammer"},
                                                              {0x2000, "Head-up display"},
                                                              {0x4000, "Radar screen"}}};

// ---- a unit

// Degrees from north to the east; the file's angle goes against the clock, 0x4000 a turn.
int32_t courseOf(int16_t heading);
int16_t headingOf(int32_t course);

enum class UnitSign : uint8_t
{
    AirDefence,
    Ship,
    Radar,
    Object,
    Parked, // an aircraft that only stands there
};

// A part of an air defence system: alone it does nothing.
enum class UnitPart : uint8_t
{
    Whole,
    Launcher,
    Guide, // the system's radar
};

struct UnitKindFacts
{
    std::string name;
    UnitSign sign = UnitSign::Object;
    double reach = 0.0; // metres its weapons reach
    UnitPart part = UnitPart::Whole;
};

// An object kind as the original's editor offers it (editor.md "The units and the objects").
struct ObjectFacts
{
    std::string name; // empty: none
    uint8_t unitType = 0xFF;
    uint8_t places = 0; // data::EditorPlaces
};

inline constexpr uint8_t kUnitObject = 0xFF;   // UnitRecord::type: an object of its kind that only stands there
inline constexpr uint8_t kUnitByChance = 0x40; // of the flags

struct UnitRules
{
    std::vector<UnitKindFacts> units; // the ground unit types
    std::vector<ObjectFacts> objects; // by the kind; empty: the player's file has none that can be read

    UnitSign signOf(const data::UnitRecord& unit) const;
    double reachOf(const data::UnitRecord& unit) const;
    UnitPart partOf(const data::UnitRecord& unit) const;
    // Which of the lists it is in: a unit that fights by its sort, any other Object.
    UnitSign listOf(const data::UnitRecord& unit) const;
    // The first offered for a sign: one that fights by itself where there is one.
    uint16_t firstKind(UnitSign sign) const;
    std::string nameOf(const data::UnitRecord& unit) const;
    // The kinds that can be put for a sign, in the order they are offered.
    std::vector<uint16_t> kindsFor(UnitSign sign) const;
    // The record of that kind: a unit that fights, or for Object one that only stands.
    void setKind(data::UnitRecord& unit, UnitSign sign, uint16_t kind) const;
    data::UnitRecord newUnit(UnitSign sign, uint16_t kind, uint8_t side, int32_t x, int32_t z) const;
};

} // namespace reborn::editor
