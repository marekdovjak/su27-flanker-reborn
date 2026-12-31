#include "editor/MissionRules.h"

#include "data/EditorTables.h"

#include <algorithm>
#include <bit>
#include <cmath>

namespace reborn::editor
{

namespace
{
constexpr double kPi = 3.14159265358979323846;
constexpr int32_t kUnits = 32; // of the world in a metre
constexpr int32_t kCloudsThick = 1200;

// What the original's editor keeps of the player's numbers in the bytes nothing else reads.
struct Kept
{
    int16_t temperature;
    int16_t pressure;
    int16_t windHigh;
    int16_t windHighFrom;
    int16_t windLow;
    int16_t windLowFrom;
};

static_assert(sizeof(Kept) == sizeof(data::WeatherRecord::unused28));

struct Wind
{
    int16_t x;
    int16_t z;
};

Wind windOf(int32_t speed, int32_t from)
{
    const double way = (from + 180) * kPi / 180.0;

    // Down to a whole number; what is whole but for the arithmetic's last digits stays it.
    const auto part = [speed](double of) { return static_cast<int16_t>(std::floor(speed * of + 1e-6)); };

    return {part(std::cos(way)), part(std::sin(way))};
}

// The atmosphere the simulation reads of a temperature and a pressure.
void setAir(data::WeatherRecord& record, int32_t temperature, int32_t pressure)
{
    const int32_t t = (temperature - 15) * 0x4000 / 288;
    const int32_t p = pressure * 0x4000 / 1013;
    const int32_t density = p - t;
    const int32_t sound = t / 2 + 0x4000;

    record.density = static_cast<int16_t>(density);
    record.thrustScale = static_cast<int16_t>(density);
    record.soundSpeed = static_cast<int16_t>(sound);
    record.fuelScale = static_cast<int16_t>(density != 0 ? sound * p / density : 0x4000);
}
} // namespace

WeatherValues weatherOf(const data::WeatherRecord& record)
{
    const auto kept = std::bit_cast<Kept>(record.unused28);
    WeatherValues values;

    values.temperature = kept.temperature;
    values.pressure = kept.pressure;
    values.windHigh = kept.windHigh;
    values.windHighFrom = kept.windHighFrom;
    values.windLow = kept.windLow;
    values.windLowFrom = kept.windLowFrom;
    values.gusts = {record.turbulenceLimit / 2, record.turbulenceMid / 2, record.turbulenceHigh / 2};
    values.clouds = record.clouds == 1;
    values.cloudBase = record.cloudHeight / kUnits;

    return values;
}

void setWeatherValues(data::WeatherRecord& record, const WeatherValues& values)
{
    const WeatherValues before = weatherOf(record);
    auto kept = std::bit_cast<Kept>(record.unused28);

    if (values.temperature != before.temperature || values.pressure != before.pressure)
    {
        kept.temperature = static_cast<int16_t>(values.temperature);
        kept.pressure = static_cast<int16_t>(values.pressure);
        setAir(record, values.temperature, values.pressure);
    }

    if (values.windHigh != before.windHigh || values.windHighFrom != before.windHighFrom)
    {
        kept.windHigh = static_cast<int16_t>(values.windHigh);
        kept.windHighFrom = static_cast<int16_t>(values.windHighFrom);

        const Wind wind = windOf(values.windHigh, values.windHighFrom);

        record.windHighX = wind.x;
        record.windHighY = 0;
        record.windHighZ = wind.z;
    }

    if (values.windLow != before.windLow || values.windLowFrom != before.windLowFrom)
    {
        kept.windLow = static_cast<int16_t>(values.windLow);
        kept.windLowFrom = static_cast<int16_t>(values.windLowFrom);

        const Wind wind = windOf(values.windLow, values.windLowFrom);

        record.windLowX = wind.x;
        record.windLowY = 0;
        record.windLowZ = wind.z;
    }

    record.unused28 = std::bit_cast<std::array<uint8_t, 12>>(kept);

    // Given back, not written through a reference: the record is packed, and GCC binds none to its fields.
    const auto gust = [](int16_t now, int32_t was, int32_t wanted)
    { return wanted != was ? static_cast<int16_t>(wanted * 2) : now; };

    record.turbulenceLimit = gust(record.turbulenceLimit, before.gusts[0], values.gusts[0]);
    record.turbulenceMid = gust(record.turbulenceMid, before.gusts[1], values.gusts[1]);
    record.turbulenceHigh = gust(record.turbulenceHigh, before.gusts[2], values.gusts[2]);

    if (values.clouds != before.clouds)
    {
        record.clouds = values.clouds ? 1 : 0;
    }

    if (values.cloudBase != before.cloudBase)
    {
        const int32_t top = std::bit_cast<int32_t>(record.unused44) - record.cloudHeight;

        record.cloudHeight = values.cloudBase * kUnits;
        record.unused44 = std::bit_cast<std::array<uint8_t, 4>>(record.cloudHeight + top);
    }
}

data::WeatherRecord usualWeather()
{
    data::WeatherRecord record{};
    const WeatherValues usual;
    const auto kept = Kept{static_cast<int16_t>(usual.temperature), static_cast<int16_t>(usual.pressure), 0, 0, 0, 0};

    record.unused28 = std::bit_cast<std::array<uint8_t, 12>>(kept);
    setAir(record, usual.temperature, usual.pressure);
    record.cloudHeight = usual.cloudBase * kUnits;
    record.unused44 = std::bit_cast<std::array<uint8_t, 4>>(record.cloudHeight + kCloudsThick * kUnits);

    return record;
}

int32_t courseOf(int16_t heading)
{
    const int32_t angle = -heading & 0x3FFF;

    return static_cast<int32_t>(std::lround(angle * 360.0 / 16384.0)) % 360;
}

int16_t headingOf(int32_t course)
{
    return static_cast<int16_t>(-static_cast<int32_t>(std::lround(course * 16384.0 / 360.0)) & 0x3FFF);
}

UnitSign UnitRules::signOf(const data::UnitRecord& unit) const
{
    if (unit.type < units.size())
    {
        return units[unit.type].sign;
    }

    const uint8_t places = unit.kind < objects.size() ? objects[unit.kind].places : uint8_t{0};

    return (places & data::kEditorAircraftKind) != 0 ? UnitSign::Parked
           : (places & data::kEditorShip) != 0       ? UnitSign::Ship
                                                     : UnitSign::Object;
}

double UnitRules::reachOf(const data::UnitRecord& unit) const
{
    return unit.type < units.size() ? units[unit.type].reach : 0.0;
}

UnitPart UnitRules::partOf(const data::UnitRecord& unit) const
{
    return unit.type < units.size() ? units[unit.type].part : UnitPart::Whole;
}

UnitSign UnitRules::listOf(const data::UnitRecord& unit) const
{
    if (unit.type >= units.size())
    {
        return UnitSign::Object;
    }

    const uint8_t places = unit.kind < objects.size() ? objects[unit.kind].places : uint8_t{0};

    return (places & data::kEditorAirDefence) != 0 ? UnitSign::AirDefence
           : (places & data::kEditorShip) != 0     ? UnitSign::Ship
           : (places & data::kEditorRadar) != 0    ? UnitSign::Radar
                                                   : units[unit.type].sign;
}

uint16_t UnitRules::firstKind(UnitSign sign) const
{
    const std::vector<uint16_t> kinds = kindsFor(sign);

    const auto alone = [&](uint16_t kind)
    {
        data::UnitRecord unit{};

        setKind(unit, sign, kind);

        return partOf(unit) == UnitPart::Whole;
    };

    const auto first = std::find_if(kinds.begin(), kinds.end(), alone);

    return first != kinds.end() ? *first : kinds.empty() ? uint16_t{0} : kinds.front();
}

std::string UnitRules::nameOf(const data::UnitRecord& unit) const
{
    if (unit.kind < objects.size() && !objects[unit.kind].name.empty())
    {
        return objects[unit.kind].name;
    }

    return unit.type < units.size() ? units[unit.type].name : "Object " + std::to_string(unit.kind);
}

std::vector<uint16_t> UnitRules::kindsFor(UnitSign sign) const
{
    std::vector<uint16_t> kinds;

    const auto add = [&](uint8_t wanted, uint8_t among)
    {
        for (size_t kind = 1; kind < objects.size(); ++kind)
        {
            if ((objects[kind].places & among) == wanted)
            {
                kinds.push_back(static_cast<uint16_t>(kind));
            }
        }
    };

    constexpr uint8_t kStands = data::kEditorStanding;
    constexpr uint8_t kSorts =
        data::kEditorAirDefence | data::kEditorShip | data::kEditorRadar | data::kEditorAircraftKind;

    switch (sign)
    {
    case UnitSign::AirDefence:
        add(data::kEditorAirDefence, data::kEditorAirDefence);
        break;

    case UnitSign::Ship:
        add(data::kEditorShip, data::kEditorShip);
        break;

    case UnitSign::Radar:
        add(data::kEditorRadar, data::kEditorRadar);
        break;

    case UnitSign::Object:
    case UnitSign::Parked:
        // First what is nothing else: vehicles and posts; then aircraft; then what would fight with its crew.
        add(kStands, kStands | kSorts);
        add(kStands | data::kEditorAircraftKind, kStands | kSorts);
        add(kStands | data::kEditorAirDefence, kStands | kSorts);
        add(kStands | data::kEditorRadar, kStands | kSorts);
        add(kStands | data::kEditorShip, kStands | kSorts);
        break;
    }

    return kinds;
}

void UnitRules::setKind(data::UnitRecord& unit, UnitSign sign, uint16_t kind) const
{
    const bool stands = sign == UnitSign::Object || sign == UnitSign::Parked;

    unit.kind = kind;
    unit.type = stands || kind >= objects.size() ? kUnitObject : objects[kind].unitType;
}

data::UnitRecord UnitRules::newUnit(UnitSign sign, uint16_t kind, uint8_t side, int32_t x, int32_t z) const
{
    constexpr uint8_t kAlways = 0x0C; // in every record of the game's missions
    constexpr uint8_t kNoSkill = 0xFF;
    data::UnitRecord unit{};

    unit.flags = kAlways;
    unit.side = side;
    unit.x = x;
    unit.z = z; // the height stays 0: the simulation puts it on the ground
    setKind(unit, sign, kind);
    unit.skill = unit.type == kUnitObject ? kNoSkill : uint8_t{1};

    return unit;
}

} // namespace reborn::editor
