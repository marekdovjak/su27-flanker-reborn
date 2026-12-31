#include "editor/FlightRules.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace reborn::editor
{

namespace
{
constexpr double kUnits = 32.0; // of the world in a metre
constexpr uint8_t kPatrol = 2;  // a task

std::span<const uint32_t> withoutEnd(std::span<const uint32_t> values)
{
    while (!values.empty() && values.back() == 0)
    {
        values = values.first(values.size() - 1);
    }

    return values;
}

int64_t roughly(double value)
{
    return static_cast<int64_t>(std::llround(value));
}
} // namespace

uint32_t fuelOf(const data::FlightGroupRecord& record)
{
    uint32_t kg = 0;

    for (size_t i = 0; i < 4; ++i)
    {
        kg |= static_cast<uint32_t>(record.pilots[4 + i]) << (8 * i);
    }

    return kg;
}

void setFuel(data::FlightGroupRecord& record, uint32_t kg)
{
    for (size_t i = 0; i < 4; ++i)
    {
        record.pilots[4 + i] = static_cast<uint8_t>(kg >> (8 * i));
    }
}

std::vector<uint32_t> valuesOf(const data::EditorLoad& load)
{
    const std::span<const uint32_t> values = withoutEnd(load.values);

    return {values.begin(), values.end()};
}

void FlightRules::read(std::span<const uint8_t> exe)
{
    aircraft.clear();
    weapons.clear();

    if (const auto types = data::readEditorAircraft(exe))
    {
        std::vector<data::EditorLoad> loads(data::kEditorMostLoads);

        for (const data::EditorAircraft& type : *types)
        {
            const size_t count = data::readEditorLoads(exe, type, loads);

            aircraft.push_back({type, {loads.begin(), loads.begin() + static_cast<std::ptrdiff_t>(count)}});
        }
    }

    if (const auto table = data::readEditorWeapons(exe))
    {
        weapons.assign(table->begin(), table->end());
    }
}

uint16_t FlightRules::kindOf(uint8_t type) const
{
    constexpr uint8_t kLastPaint = 0x27;
    constexpr uint16_t kKindAboveTypes = 0x141;

    if (aircraft.empty() || type < aircraft.size() || type > kLastPaint)
    {
        return aircraft.empty() ? uint16_t{0} : aircraft[type < aircraft.size() ? type : 0].kind;
    }

    return static_cast<uint16_t>(type + kKindAboveTypes);
}

const AircraftFacts* FlightRules::typeOf(uint8_t type) const
{
    if (aircraft.empty())
    {
        return nullptr;
    }

    return &aircraft[type < aircraft.size() ? type : 0];
}

bool FlightRules::isPlayers(uint8_t type) const
{
    return type == 0 || type >= data::kEditorAircraft;
}

bool FlightRules::canTask(uint8_t type, uint8_t task) const
{
    const AircraftFacts* of = typeOf(type);

    return task == 0 || (of != nullptr && task < 16 && (of->tasks >> task & 1) != 0);
}

const data::EditorLoad* FlightRules::usualLoad(uint8_t type, uint8_t task) const
{
    const AircraftFacts* of = typeOf(type);

    if (of == nullptr || task >= 16)
    {
        return nullptr;
    }

    const data::EditorLoad* any = nullptr;

    for (const data::EditorLoad& load : of->loads)
    {
        if ((load.usual >> task & 1) != 0)
        {
            return &load;
        }

        any = any == nullptr && (load.tasks >> task & 1) != 0 ? &load : any;
    }

    return any;
}

const data::EditorLoad* FlightRules::loadOf(uint8_t type, uint8_t task, std::span<const uint32_t> values) const
{
    const AircraftFacts* of = typeOf(type);
    const std::span<const uint32_t> wanted = withoutEnd(values);
    const data::EditorLoad* other = nullptr;

    for (const data::EditorLoad& load : of != nullptr ? std::span(of->loads) : std::span<const data::EditorLoad>())
    {
        const std::span<const uint32_t> its = withoutEnd(load.values);

        if (!std::equal(its.begin(), its.end(), wanted.begin(), wanted.end()))
        {
            continue;
        }

        if (task < 16 && (load.tasks >> task & 1) != 0)
        {
            return &load;
        }

        other = other == nullptr ? &load : other;
    }

    return other;
}

uint32_t FlightRules::loadKg(std::span<const uint32_t> values) const
{
    uint32_t kg = 0;

    for (const uint32_t value : values)
    {
        const size_t weapon = value >> 16;

        kg += weapon < weapons.size() ? (value & 0xFFFF) * weapons[weapon].kg : 0;
    }

    return kg;
}

std::string FlightRules::loadWords(std::span<const uint32_t> values) const
{
    std::string words;

    for (size_t i = 0; i < values.size(); ++i)
    {
        const size_t weapon = values[i] >> 16;
        const auto same = [weapon](uint32_t value) { return value >> 16 == weapon; };

        if (weapon == 0 || std::any_of(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(i), same))
        {
            continue;
        }

        if (weapon < weapons.size() && (weapons[weapon].kind & data::kEditorWeaponGun) != 0)
        {
            continue;
        }

        uint32_t count = 0;

        for (const uint32_t value : values)
        {
            count += same(value) ? value & 0xFFFF : 0;
        }

        if (count != 0)
        {
            words += (words.empty() ? "" : ", ") + std::to_string(count) + " ";
            words += weapon < weapons.size() ? std::string(weapons[weapon].nameText())
                                             : "of weapon " + std::to_string(weapon);
        }
    }

    return words.empty() ? "the gun alone" : words;
}

int32_t FlightRules::fastestAt(const data::EditorAircraft& type, double metres) const
{
    // The standard atmosphere: the pressure of the air against the aircraft as near the ground, and the type's Mach.
    const double height = std::clamp(metres, 0.0, 20000.0);
    const double warmth = 1.0 - 2.25577e-5 * std::min(height, 11000.0);
    const double thin = std::pow(warmth, 4.2559) * std::exp(-std::max(height - 11000.0, 0.0) / 6341.6);
    const double sound = 2.0 * 340.29 * std::sqrt(warmth);

    return static_cast<int32_t>(
        roughly(std::min(type.fastest / std::sqrt(thin), type.fastestMach > 0 ? sound * type.fastestMach / 1024.0
                                                                              : std::numeric_limits<int16_t>::max())));
}

void FlightRules::putOnAirfield(data::WaypointRecord& point) const
{
    double nearest = std::numeric_limits<double>::max();
    const double north = point.x / kUnits;
    const double east = point.z / kUnits;

    for (const AirfieldFacts& field : airfields)
    {
        const double away = std::hypot(field.north - north, field.east - east);

        if (away < nearest)
        {
            nearest = away;
            point.x = static_cast<int32_t>(roughly(field.north * kUnits));
            point.z = static_cast<int32_t>(roughly(field.east * kUnits));
        }
    }

    point.y = 0;
    point.speed = 0;
}

void FlightRules::holdPoint(uint8_t type, data::WaypointRecord& point) const
{
    const AircraftFacts* of = typeOf(type);

    if (of == nullptr || point.kind == kPointTakeOff || point.kind == kPointLand)
    {
        return;
    }

    const int32_t metres =
        std::clamp(static_cast<int32_t>(std::lround(point.y / kUnits)), of->lowest, std::max(of->lowest, of->highest));

    point.y = metres * 32;
    point.speed = static_cast<int16_t>(
        std::clamp<int32_t>(point.speed, of->slowest, std::max(of->slowest, fastestAt(*of, metres))));
}

void FlightRules::settle(uint8_t type, std::vector<data::WaypointRecord>& route) const
{
    const AircraftFacts* of = typeOf(type);

    for (size_t i = 0; i < route.size(); ++i)
    {
        data::WaypointRecord& point = route[i];
        const bool first = i == 0;
        const bool last = i + 1 == route.size();

        if (first ? point.kind != kPointTakeOff : point.kind == kPointTakeOff || (point.kind == kPointLand && !last))
        {
            point.kind = kPointTurn;
        }

        if (point.kind == kPointTakeOff || point.kind == kPointLand)
        {
            putOnAirfield(point);
        }
        else if (of != nullptr && point.y <= 10 * 32 && point.speed < 10)
        {
            point.y = of->usualHeight * 32;
            point.speed = static_cast<int16_t>(of->usualSpeed);
        }
    }
}

data::WaypointRecord FlightRules::usualPoint(uint8_t type, int32_t x, int32_t z) const
{
    const AircraftFacts* of = typeOf(type);
    data::WaypointRecord point{};

    point.x = x;
    point.y = (of != nullptr ? of->usualHeight : 2000) * 32;
    point.z = z;
    point.speed = static_cast<int16_t>(of != nullptr ? of->usualSpeed : 444);

    return point;
}

Group FlightRules::newFlight(uint8_t type, uint8_t side, int32_t x, int32_t z) const
{
    Group group;

    group.record.side = side;
    group.record.type = type;
    group.record.countMinus1 = 1;
    group.record.pilots = {1, 1, 1, 1, 0, 0, 0, 0};

    if (const AircraftFacts* of = typeOf(type))
    {
        while (group.record.task < 15 && (group.record.task == 0 || !canTask(type, group.record.task)))
        {
            ++group.record.task;
        }

        group.record.task = canTask(type, kPatrol) ? kPatrol : canTask(type, group.record.task) ? group.record.task : 0;
        setFuel(group.record, of->fuelKg / 10 * 5);

        if (const data::EditorLoad* load = usualLoad(type, group.record.task))
        {
            group.load = valuesOf(*load);
        }
    }

    group.route.push_back(usualPoint(type, x, z));

    return group;
}

void FlightRules::changeType(Group& group, uint8_t type) const
{
    const AircraftFacts* from = typeOf(group.record.type);
    const AircraftFacts* to = typeOf(type);

    if (to == nullptr || from == nullptr)
    {
        return;
    }

    const double part = from->fuelKg != 0 ? 10.0 * fuelOf(group.record) / from->fuelKg : 5.0;
    const auto tenths = static_cast<uint32_t>(std::clamp<int64_t>(roughly(part), kLeastFuel, kMostFuel));

    group.record.type = type;

    if (!canTask(type, group.record.task))
    {
        group.record.task = newFlight(type, group.record.side, 0, 0).record.task;
    }

    setFuel(group.record, to->fuelKg / 10 * tenths);

    const data::EditorLoad* load = usualLoad(type, group.record.task);

    group.load = load != nullptr ? valuesOf(*load) : std::vector<uint32_t>();

    if (!isPlayers(type))
    {
        std::replace_if(
            group.record.pilots.begin(), group.record.pilots.begin() + MissionDocument::kMaxGroupAircraft,
            [](uint8_t pilot) { return pilot > 3; }, uint8_t{3});
    }

    for (data::WaypointRecord& point : group.route)
    {
        holdPoint(type, point);
    }

    settle(type, group.route);
}

} // namespace reborn::editor
