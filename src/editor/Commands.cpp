#include "editor/Commands.h"

#include <algorithm>
#include <limits>
#include <utility>

namespace reborn::editor
{

namespace
{
using data::MissionRecordType;

constexpr uint8_t kPlayer = 4;       // a pilot byte: the player
constexpr uint8_t kByChance = 0x40;  // a flight group's flag
constexpr uint8_t kHighestSkill = 3; // a computer's pilot

// The x and z of a record with a place, by its type.
template <typename Record>
std::vector<uint8_t> movedRecord(const Item& item, int32_t dx, int32_t dz)
{
    Record record = item.as<Record>();

    record.x = record.x + dx;
    record.z = record.z + dz;

    return bytesOf(record);
}

template <typename Record>
void takeIn(const Item& item, std::vector<std::pair<int32_t, int32_t>>& places)
{
    const Record record = item.as<Record>();

    places.emplace_back(record.x, record.z);
}

// Every place of the item that moves with it (a group: its points, or the one).
void placesOf(const Item& item, int32_t point, std::vector<std::pair<int32_t, int32_t>>& places)
{
    switch (static_cast<MissionRecordType>(item.type))
    {
    case MissionRecordType::FlightGroup:
    {
        const Group group = groupOf(item);

        for (size_t i = 0; i < group.route.size(); ++i)
        {
            if (point < 0 || static_cast<size_t>(point) == i)
            {
                places.emplace_back(group.route[i].x, group.route[i].z);
            }
        }

        break;
    }

    case MissionRecordType::Unit:
        takeIn<data::UnitRecord>(item, places);
        break;

    case MissionRecordType::TargetMark:
        takeIn<data::TargetMarkRecord>(item, places);
        break;

    case MissionRecordType::MapHit:
        takeIn<data::MapHitRecord>(item, places);
        break;

    case MissionRecordType::Crater:
        takeIn<data::CraterRecord>(item, places);
        break;

    case MissionRecordType::Failure:
    case MissionRecordType::Weather:
    case MissionRecordType::Callsign:
        break;
    }
}

// The item's bytes moved; `points`: which of a group's points (empty: all).
std::vector<uint8_t> moved(const Item& item, const std::vector<int32_t>& points, int32_t dx, int32_t dz)
{
    switch (static_cast<MissionRecordType>(item.type))
    {
    case MissionRecordType::FlightGroup:
    {
        Group group = groupOf(item);

        for (size_t i = 0; i < group.route.size(); ++i)
        {
            if (points.empty() || std::find(points.begin(), points.end(), static_cast<int32_t>(i)) != points.end())
            {
                group.route[i].x = group.route[i].x + dx;
                group.route[i].z = group.route[i].z + dz;
            }
        }

        return bytesOf(group);
    }

    case MissionRecordType::Unit:
        return movedRecord<data::UnitRecord>(item, dx, dz);

    case MissionRecordType::TargetMark:
        return movedRecord<data::TargetMarkRecord>(item, dx, dz);

    case MissionRecordType::MapHit:
        return movedRecord<data::MapHitRecord>(item, dx, dz);

    case MissionRecordType::Crater:
        return movedRecord<data::CraterRecord>(item, dx, dz);

    case MissionRecordType::Failure:
    case MissionRecordType::Weather:
    case MissionRecordType::Callsign:
        break;
    }

    return item.body;
}

// How far of `by` every value can go within 32 bits.
int32_t within(int32_t by, int32_t lowest, int32_t highest)
{
    const int64_t least = static_cast<int64_t>(std::numeric_limits<int32_t>::min()) - lowest;
    const int64_t most = static_cast<int64_t>(std::numeric_limits<int32_t>::max()) - highest;

    return static_cast<int32_t>(std::clamp<int64_t>(by, least, most));
}

void cutToNumbers(const std::vector<std::pair<int32_t, int32_t>>& places, int32_t& dx, int32_t& dz)
{
    for (const auto& [x, z] : places)
    {
        dx = within(dx, x, x);
        dz = within(dz, z, z);
    }
}

// The selection by item: its whole (no points) or its points.
struct PickedItem
{
    ItemId id = 0;
    std::vector<int32_t> points;
    bool whole = false;
};

std::vector<PickedItem> byItem(const Selection& selection)
{
    std::vector<PickedItem> items;

    for (const Picked& picked : selection)
    {
        auto at =
            std::find_if(items.begin(), items.end(), [&picked](const PickedItem& one) { return one.id == picked.id; });

        if (at == items.end())
        {
            items.push_back({picked.id, {}, false});
            at = items.end() - 1;
        }

        at->whole = at->whole || picked.point < 0;

        if (picked.point >= 0)
        {
            at->points.push_back(picked.point);
        }
    }

    for (PickedItem& one : items)
    {
        if (one.whole)
        {
            one.points.clear();
        }
    }

    return items;
}

const Item* groupItem(const MissionDocument& document, ItemId id)
{
    const Item* item = document.find(id);

    return item != nullptr && item->is(MissionRecordType::FlightGroup) ? item : nullptr;
}

// The starting waypoint between the second point and the last, as the original's editor holds it (a route of one: 1).
void holdStart(Group& group)
{
    const size_t last = group.route.size() > 1 ? group.route.size() - 1 : 1;

    group.start = static_cast<uint16_t>(std::clamp<size_t>(group.start, 1, last));
}

bool isWithinLimits(const data::FlightGroupRecord& record)
{
    return record.side <= data::Mission::kMaxSide && record.type <= data::Mission::kMaxGroupType &&
           record.countMinus1 < MissionDocument::kMaxGroupAircraft;
}

bool hasPlayer(const data::FlightGroupRecord& record)
{
    const auto end = record.pilots.begin() + MissionDocument::kMaxGroupAircraft;

    return std::find(record.pilots.begin(), end, kPlayer) != end;
}

// After the last item of the type; none: the end.
size_t placeFor(const MissionDocument& document, int16_t type)
{
    const std::vector<Item>& items = document.items();

    for (size_t i = items.size(); i-- > 0;)
    {
        if (items[i].type == type)
        {
            return i + 1;
        }
    }

    return items.size();
}

ItemId add(MissionDocument& document, MissionRecordType type, std::vector<uint8_t> body)
{
    const int16_t number = static_cast<int16_t>(type);
    Command command(document, CommandKind::Add);
    const ItemId id = command.insert(placeFor(document, number), number, std::move(body));

    if (id != 0)
    {
        command.select({{id}});
    }

    return id;
}

bool change(MissionDocument& document, CommandKind kind, ItemId id, MissionRecordType type, std::vector<uint8_t> body,
            uint32_t joins = 0)
{
    const Item* item = document.find(id);

    if (document.readOnly() || item == nullptr || !item->is(type))
    {
        return false;
    }

    Command(document, kind, joins).replace(id, std::move(body));

    return true;
}

// The mission's side is that of the group with the player.
void takeSide(const MissionDocument& document, Command& command, const data::FlightGroupRecord& record)
{
    if (hasPlayer(record) && record.side != document.head().playerSide)
    {
        data::MissionHeadRecord head = document.head();

        head.playerSide = record.side;
        command.setHead(head);
    }
}

bool changeGroup(MissionDocument& document, ItemId id, const Group& group, uint32_t joins)
{
    if (document.readOnly())
    {
        return false;
    }

    Command command(document, CommandKind::ChangeGroup, joins);

    command.replace(id, bytesOf(group));
    takeSide(document, command, group.record);

    return true;
}
} // namespace

bool moveSelected(MissionDocument& document, int32_t dx, int32_t dz, uint32_t joins)
{
    const std::vector<PickedItem> picked = byItem(document.selection());
    std::vector<std::pair<int32_t, int32_t>> places;

    for (const PickedItem& one : picked)
    {
        const Item& item = *document.find(one.id);

        if (one.points.empty())
        {
            placesOf(item, -1, places);
        }

        for (const int32_t point : one.points)
        {
            placesOf(item, point, places);
        }
    }

    if (document.readOnly() || places.empty())
    {
        return false;
    }

    cutToNumbers(places, dx, dz);

    Command command(document, CommandKind::Move, joins);

    for (const PickedItem& one : picked)
    {
        command.replace(one.id, moved(*document.find(one.id), one.points, dx, dz));
    }

    return true;
}

bool deleteSelected(MissionDocument& document, uint32_t joins)
{
    const std::vector<PickedItem> picked = byItem(document.selection());

    if (document.readOnly() || picked.empty())
    {
        return false;
    }

    Command command(document, CommandKind::Delete, joins);

    for (const PickedItem& one : picked)
    {
        if (one.points.empty())
        {
            command.remove(one.id);
            continue;
        }

        Group group = groupOf(*document.find(one.id));
        std::vector<int32_t> points = one.points;

        std::sort(points.begin(), points.end());

        const uint16_t start = group.start;

        for (size_t i = points.size(); i-- > 0;)
        {
            group.route.erase(group.route.begin() + points[i]);
            group.start = static_cast<uint16_t>(group.start - (points[i] < start && group.start > 1 ? 1 : 0));
        }

        holdStart(group);

        if (group.route.empty())
        {
            command.remove(one.id);
        }
        else
        {
            command.replace(one.id, bytesOf(group));
        }
    }

    command.select({});

    return true;
}

ItemId addGroup(MissionDocument& document, const Group& group)
{
    if (!isWithinLimits(group.record) || group.load.size() > data::Mission::kMaxExtras || group.route.empty() ||
        group.route.size() > data::Mission::kMaxWaypoints)
    {
        return 0;
    }

    Command command(document, CommandKind::Add);
    constexpr int16_t kType = static_cast<int16_t>(MissionRecordType::FlightGroup);
    const ItemId id = command.insert(placeFor(document, kType), kType, bytesOf(group));

    if (id != 0)
    {
        takeSide(document, command, group.record);
        command.select({{id}});
    }

    return id;
}

ItemId addUnit(MissionDocument& document, const data::UnitRecord& unit)
{
    return unit.side > data::Mission::kMaxSide ? 0 : add(document, MissionRecordType::Unit, bytesOf(unit));
}

ItemId addTargetMark(MissionDocument& document, const data::TargetMarkRecord& mark)
{
    return add(document, MissionRecordType::TargetMark, bytesOf(mark));
}

ItemId addFailure(MissionDocument& document, const data::FailureRecord& failure)
{
    return add(document, MissionRecordType::Failure, bytesOf(failure));
}

Clipboard copySelected(const MissionDocument& document)
{
    Clipboard things;

    // In the mission's order, not the selection's.
    for (const Item& item : document.items())
    {
        if (std::any_of(document.selection().begin(), document.selection().end(),
                        [&item](const Picked& picked) { return picked.id == item.id; }))
        {
            things.push_back(item);
        }
    }

    return things;
}

bool wouldCover(const MissionDocument& document, const Clipboard& things, int32_t dx, int32_t dz, int32_t reach)
{
    std::vector<std::pair<int32_t, int32_t>> places;
    std::vector<std::pair<int32_t, int32_t>> there;

    const auto close = [reach](int32_t from, int32_t by, int32_t to)
    {
        const int64_t away = static_cast<int64_t>(from) + by - to;

        return away <= reach && away >= -static_cast<int64_t>(reach);
    };

    for (const Item& item : document.items())
    {
        there.clear();
        placesOf(item, -1, there);

        for (const Item& thing : things)
        {
            if (thing.type != item.type)
            {
                continue;
            }

            places.clear();
            placesOf(thing, -1, places);

            for (size_t i = 0; i < std::min(places.size(), there.size()); ++i)
            {
                if (close(places[i].first, dx, there[i].first) && close(places[i].second, dz, there[i].second))
                {
                    return true;
                }
            }
        }
    }

    return false;
}

bool paste(MissionDocument& document, const Clipboard& things, int32_t dx, int32_t dz, uint32_t joins)
{
    if (document.readOnly() || things.empty())
    {
        return false;
    }

    std::vector<std::pair<int32_t, int32_t>> places;

    for (const Item& item : things)
    {
        placesOf(item, -1, places);
    }

    cutToNumbers(places, dx, dz);

    bool player = std::any_of(document.items().begin(), document.items().end(), [](const Item& item)
                              { return item.is(MissionRecordType::FlightGroup) && hasPlayer(groupOf(item).record); });
    Command command(document, CommandKind::Paste, joins);
    Selection pasted;

    for (const Item& item : things)
    {
        Item copy = item;

        copy.body = moved(item, {}, dx, dz);

        if (copy.is(MissionRecordType::FlightGroup))
        {
            Group group = groupOf(copy);

            if (hasPlayer(group.record))
            {
                if (player)
                {
                    std::replace(group.record.pilots.begin(),
                                 group.record.pilots.begin() + MissionDocument::kMaxGroupAircraft, kPlayer,
                                 kHighestSkill);
                    copy.body = bytesOf(group);
                }

                player = true;
            }
        }

        pasted.push_back({command.insert(placeFor(document, copy.type), copy.type, std::move(copy.body))});
    }

    command.select(pasted);

    return true;
}

bool setGroup(MissionDocument& document, ItemId id, const data::FlightGroupRecord& record, uint32_t joins)
{
    const Item* item = groupItem(document, id);

    if (item == nullptr || !isWithinLimits(record))
    {
        return false;
    }

    Group group = groupOf(*item);

    group.record = record;

    return changeGroup(document, id, group, joins);
}

bool setAircraft(MissionDocument& document, ItemId id, const Group& flight)
{
    if (groupItem(document, id) == nullptr || !isWithinLimits(flight.record) ||
        flight.load.size() > data::Mission::kMaxExtras || flight.route.empty() ||
        flight.route.size() > data::Mission::kMaxWaypoints)
    {
        return false;
    }

    Group group = flight;

    holdStart(group);

    return changeGroup(document, id, group, 0);
}

bool setPlayer(MissionDocument& document, ItemId id)
{
    const Item* chosen = groupItem(document, id);

    if (chosen == nullptr || document.readOnly())
    {
        return false;
    }

    Command command(document, CommandKind::ChangeGroup);

    for (const Item& item : document.items())
    {
        if (!item.is(MissionRecordType::FlightGroup))
        {
            continue;
        }

        Group group = groupOf(item);

        std::replace(group.record.pilots.begin(), group.record.pilots.begin() + MissionDocument::kMaxGroupAircraft,
                     kPlayer, kHighestSkill);

        if (item.id == id)
        {
            group.record.pilots[0] = kPlayer;
            takeSide(document, command, group.record);
        }

        command.replace(item.id, bytesOf(group));
    }

    return true;
}

bool setWeapons(MissionDocument& document, ItemId id, std::span<const uint32_t> load)
{
    const Item* item = groupItem(document, id);

    if (item == nullptr || load.size() > data::Mission::kMaxExtras)
    {
        return false;
    }

    Group group = groupOf(*item);

    group.load.assign(load.begin(), load.end());

    return change(document, CommandKind::ChangeWeapons, id, MissionRecordType::FlightGroup, bytesOf(group));
}

bool addPoint(MissionDocument& document, ItemId id, size_t before, const data::WaypointRecord& point)
{
    const Item* item = groupItem(document, id);

    if (item == nullptr)
    {
        return false;
    }

    Group group = groupOf(*item);

    if (before > group.route.size() || group.route.size() >= data::Mission::kMaxWaypoints)
    {
        return false;
    }

    group.route.insert(group.route.begin() + static_cast<std::ptrdiff_t>(before), point);
    group.start = static_cast<uint16_t>(group.start + (before < group.start ? 1 : 0));
    holdStart(group);

    return change(document, CommandKind::ChangeRoute, id, MissionRecordType::FlightGroup, bytesOf(group));
}

bool setPoint(MissionDocument& document, ItemId id, size_t index, const data::WaypointRecord& point, uint32_t joins)
{
    const Item* item = groupItem(document, id);

    if (item == nullptr)
    {
        return false;
    }

    Group group = groupOf(*item);

    if (index >= group.route.size())
    {
        return false;
    }

    group.route[index] = point;

    return change(document, CommandKind::ChangeRoute, id, MissionRecordType::FlightGroup, bytesOf(group), joins);
}

bool setRoute(MissionDocument& document, ItemId id, std::span<const data::WaypointRecord> route, uint32_t joins,
              CommandKind kind)
{
    const Item* item = groupItem(document, id);

    if (item == nullptr || route.empty() || route.size() > data::Mission::kMaxWaypoints)
    {
        return false;
    }

    Group group = groupOf(*item);

    group.route.assign(route.begin(), route.end());
    holdStart(group);

    return change(document, kind, id, MissionRecordType::FlightGroup, bytesOf(group), joins);
}

bool setStart(MissionDocument& document, ItemId id, uint16_t start)
{
    const Item* item = groupItem(document, id);

    if (item == nullptr)
    {
        return false;
    }

    Group group = groupOf(*item);

    if (start == 0 || start >= group.route.size())
    {
        return false;
    }

    group.start = start;

    return change(document, CommandKind::ChangeRoute, id, MissionRecordType::FlightGroup, bytesOf(group));
}

bool setUnit(MissionDocument& document, ItemId id, const data::UnitRecord& unit, uint32_t joins)
{
    return unit.side <= data::Mission::kMaxSide &&
           change(document, CommandKind::ChangeUnit, id, MissionRecordType::Unit, bytesOf(unit), joins);
}

bool setTargetMark(MissionDocument& document, ItemId id, const data::TargetMarkRecord& mark)
{
    return change(document, CommandKind::ChangeRecord, id, MissionRecordType::TargetMark, bytesOf(mark));
}

bool setFailure(MissionDocument& document, ItemId id, const data::FailureRecord& failure)
{
    return change(document, CommandKind::ChangeRecord, id, MissionRecordType::Failure, bytesOf(failure));
}

bool setWeather(MissionDocument& document, const std::optional<data::WeatherRecord>& weather, uint32_t joins)
{
    if (document.readOnly())
    {
        return false;
    }

    std::vector<ItemId> there;

    for (const Item& item : document.items())
    {
        if (item.is(MissionRecordType::Weather))
        {
            there.push_back(item.id);
        }
    }

    Command command(document, CommandKind::ChangeWeather, joins);

    if (weather && there.empty())
    {
        command.insert(0, static_cast<int16_t>(MissionRecordType::Weather), bytesOf(*weather));
    }

    // The last one in the file is the one that holds.
    for (size_t i = 0; i < there.size(); ++i)
    {
        if (weather && i + 1 == there.size())
        {
            command.replace(there[i], bytesOf(*weather));
        }
        else
        {
            command.remove(there[i]);
        }
    }

    return true;
}

bool setSystemFailure(MissionDocument& document, uint16_t system, const std::optional<data::FailureRecord>& failure,
                      uint32_t joins)
{
    if (document.readOnly())
    {
        return false;
    }

    std::vector<ItemId> there;
    size_t after = 0; // the last failure's place

    for (size_t i = 0; i < document.items().size(); ++i)
    {
        const Item& item = document.items()[i];

        if (item.is(MissionRecordType::Failure))
        {
            after = i + 1;

            if ((item.as<data::FailureRecord>().failures & system) != 0)
            {
                there.push_back(item.id);
            }
        }
    }

    Command command(document, CommandKind::ChangeRecord, joins);
    bool written = !failure;

    for (const ItemId id : there)
    {
        auto record = document.find(id)->as<data::FailureRecord>();

        if (record.failures != system)
        {
            record.failures = static_cast<uint16_t>(record.failures & ~system);
            command.replace(id, bytesOf(record));
        }
        else if (written)
        {
            command.remove(id);
            --after;
        }
        else
        {
            command.replace(id, bytesOf(*failure));
            written = true;
        }
    }

    if (!written)
    {
        command.insert(after != 0 ? after : document.items().size(), static_cast<int16_t>(MissionRecordType::Failure),
                       bytesOf(*failure));
    }

    return true;
}

bool beginWithFlight(MissionDocument& document, ItemId id, uint32_t clock, uint32_t joins)
{
    const Item* flown = groupItem(document, id);

    if (flown == nullptr || document.readOnly())
    {
        return false;
    }

    const int32_t waited = std::max(groupOf(*flown).record.startTime, 0);
    Command command(document, CommandKind::ChangeMission, joins);

    for (const Item& item : document.items())
    {
        if (item.is(MissionRecordType::FlightGroup))
        {
            Group group = groupOf(item);
            const data::FlightGroupRecord before = group.record;

            group.record.startTime = item.id == id ? 0 : std::max(before.startTime - waited, 0);
            group.record.flags = static_cast<uint8_t>(item.id == id ? before.flags & ~kByChance : before.flags);

            if (group.record.startTime != before.startTime || group.record.flags != before.flags)
            {
                command.replace(item.id, bytesOf(group));
            }
        }
        else if (item.is(MissionRecordType::Failure) && waited != 0)
        {
            auto failure = item.as<data::FailureRecord>();

            if (failure.time != 0) // 0: at a random time, counted from the beginning
            {
                const auto wait = static_cast<uint32_t>(waited);

                failure.time = failure.time > wait ? failure.time - wait : 1;
                command.replace(item.id, bytesOf(failure));
            }
        }
    }

    data::MissionHeadRecord head = document.head();

    head.clock = clock;
    command.setHead(head);

    return true;
}

bool setHead(MissionDocument& document, const data::MissionHeadRecord& head, uint32_t joins)
{
    Command(document, CommandKind::ChangeMission, joins).setHead(head);
    return !document.readOnly();
}

bool setTitle(MissionDocument& document, std::string_view title)
{
    Command(document, CommandKind::ChangeMission).setTitle(title);
    return !document.readOnly();
}

bool setBriefing(MissionDocument& document, std::string_view briefing)
{
    Command(document, CommandKind::ChangeMission).setBriefing(briefing);
    return !document.readOnly();
}

bool setTexts(MissionDocument& document, const std::optional<std::string>& title,
              const std::optional<std::string>& briefing)
{
    Command command(document, CommandKind::ChangeMission);

    if (title)
    {
        command.setTitle(*title);
    }

    if (briefing)
    {
        command.setBriefing(*briefing);
    }

    return !document.readOnly();
}

} // namespace reborn::editor
