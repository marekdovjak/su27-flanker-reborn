// The mission edited without a window: the commands taken back and done again, the weapons' bytes, copying between two
// documents, the checks. The game's own missions with REBORN_GAME_DIR (without it that case says so and passes).
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "editor/Commands.h"
#include "editor/MissionChecks.h"
#include "editor/MissionDocument.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <map>
#include <random>
#include <string>
#include <vector>

using namespace reborn;
using namespace reborn::editor;
using data::MissionRecordType;

namespace
{
using Bytes = std::vector<uint8_t>;

Group someGroup(int32_t x, int32_t z, size_t points, std::vector<uint32_t> load = {0x00050002, 0, 0x00080001})
{
    Group group;

    group.record.side = 1;
    group.record.countMinus1 = 1;
    group.record.task = 2;
    group.record.pilots = {1, 1, 0, 0, 0x88, 0x13, 0, 0};
    group.load = std::move(load);

    for (size_t i = 0; i < points; ++i)
    {
        data::WaypointRecord point{};

        point.x = x + static_cast<int32_t>(i) * 1000;
        point.y = 32000;
        point.z = z;
        point.speed = 500;
        group.route.push_back(point);
    }

    return group;
}

data::UnitRecord someUnit(int32_t x, int32_t z)
{
    data::UnitRecord unit{};

    unit.flags = 0x3D;
    unit.side = 2;
    unit.type = 5;
    unit.x = x;
    unit.z = z;

    return unit;
}

// A document with a player's group, two others, units, a mark and a record nobody knows, saved and opened again.
Bytes someMission()
{
    MissionDocument document;

    document.startNew();

    Group player = someGroup(0, 0, 4);

    player.record.pilots[0] = 4;
    REQUIRE(addGroup(document, player) != 0);
    REQUIRE(addGroup(document, someGroup(5000, 5000, 6, {0x00010004})) != 0);
    REQUIRE(addGroup(document, someGroup(-5000, 9000, 2, {})) != 0);
    REQUIRE(addUnit(document, someUnit(100, 100)) != 0);
    REQUIRE(addUnit(document, someUnit(200, 200)) != 0);
    REQUIRE(addTargetMark(document, {1, 300, 0, 300}) != 0);
    Command(document, CommandKind::Add).insert(2, 0x77, {1, 2, 3});

    return document.save();
}

// Every group's weapons by its item: the value count and the values, as they lie in the bytes.
std::map<ItemId, Bytes> weapons(const MissionDocument& document)
{
    std::map<ItemId, Bytes> all;

    for (const Item& item : document.items())
    {
        if (item.is(MissionRecordType::FlightGroup))
        {
            Bytes& bytes = all[item.id];
            const size_t count = item.body[7];

            bytes.push_back(item.body[7]);
            bytes.insert(bytes.end(), item.body.begin() + 20,
                         item.body.begin() + 20 + static_cast<std::ptrdiff_t>(4 * count));
        }
    }

    return all;
}

class Dice
{
public:
    explicit Dice(uint32_t seed) : engine_(seed) {}
    size_t below(size_t count)
    {
        return count == 0 ? 0 : engine_() % count;
    }

    int32_t place()
    {
        return static_cast<int32_t>(engine_());
    }

private:
    std::mt19937 engine_;
};

// One change of any kind but the weapons', with a selection of any sort.
void changeSomething(MissionDocument& document, Dice& dice)
{
    Selection selection;

    for (const Item& item : document.items())
    {
        if (item.hasPlace() && dice.below(6) == 0)
        {
            const bool point = item.is(MissionRecordType::FlightGroup) && dice.below(2) == 0;

            selection.push_back({item.id, point ? static_cast<int32_t>(dice.below(5)) : -1});
        }
    }

    document.select(selection);

    const Item* item = document.items().empty() ? nullptr : &document.items()[dice.below(document.items().size())];
    const ItemId id = item != nullptr ? item->id : 0;

    switch (dice.below(15))
    {
    case 0:
    case 1:
        moveSelected(document, dice.place(), dice.place());
        break;

    case 2:
        moveSelected(document, 10, -10, 1 + static_cast<uint32_t>(dice.below(2)));
        break;

    case 3:
        deleteSelected(document);
        break;

    case 4:
        addGroup(document, someGroup(dice.place() / 4, dice.place(), 1 + dice.below(32)));
        break;

    case 5:
        addUnit(document, someUnit(dice.place(), dice.place()));
        break;

    case 6:
        paste(document, copySelected(document), dice.place(), 5);
        break;

    case 7:
        if (item != nullptr && item->is(MissionRecordType::FlightGroup))
        {
            data::FlightGroupRecord record = groupOf(*item).record;

            record.type = static_cast<uint8_t>(dice.below(0x28));
            record.countMinus1 = static_cast<uint8_t>(dice.below(4));
            record.extraCount = 7; // not taken: the weapons are not this command's
            record.waypoints = 0;
            setGroup(document, id, record);
        }

        break;

    case 8:
        addPoint(document, id, dice.below(8), {1, 2, 3, 4, 0, 0});
        break;

    case 9:
        setPoint(document, id, dice.below(8), {dice.place(), 2, 3, 4, 0, 0});
        break;

    case 10:
        setStart(document, id, static_cast<uint16_t>(dice.below(8)));
        break;

    case 11:
    {
        data::WeatherRecord weather{};

        weather.density = static_cast<int16_t>(dice.place());
        setWeather(document, dice.below(3) == 0 ? std::nullopt : std::optional(weather));

        break;
    }

    case 12:
        setTitle(document, std::string(dice.below(200), 't'));
        break;

    case 13:
        setBriefing(document, std::string(dice.below(300), 'b'));
        break;

    default:
    {
        data::MissionHeadRecord head = document.head();

        head.clock = static_cast<uint32_t>(dice.place());
        setHead(document, head);

        break;
    }
    }
}

// What the document would write, whatever it was opened from.
Bytes written(const MissionDocument& document)
{
    MissionDocument copy = document;

    copy.saved({});

    data::MissionHeadRecord head = copy.head();

    head.clock ^= 1;
    setHead(copy, head);
    head.clock ^= 1;
    setHead(copy, head);

    return copy.save();
}

void editAtRandom(const Bytes& file, uint32_t seed, size_t changes)
{
    MissionDocument document;

    REQUIRE(document.open(file) == data::MissionError::None);

    if (document.readOnly())
    {
        return;
    }

    const Bytes before = written(document);
    Dice dice(seed);
    std::map<ItemId, Bytes> all = weapons(document);
    bool kept = true;

    for (size_t i = 0; i < changes; ++i)
    {
        changeSomething(document, dice);

        for (const auto& [id, bytes] : weapons(document))
        {
            const auto [at, isNew] = all.emplace(id, bytes);

            kept = kept && (isNew || at->second == bytes);
        }

        if (dice.below(8) == 0)
        {
            document.undo();
        }

        if (dice.below(8) == 0)
        {
            document.redo();
        }
    }

    CHECK(kept);

    const Bytes after = written(document);

    while (document.redo())
    {
    }

    const Bytes last = written(document);
    size_t undone = 0;

    while (document.undo())
    {
        ++undone;
    }

    CHECK(undone > 0);
    CHECK(written(document) == before);
    CHECK_FALSE(document.changed());
    CHECK(document.save() == file); // the file's own bytes

    while (document.redo())
    {
    }

    CHECK(written(document) == last);
    CHECK((after == last || document.canUndo()));

    data::Mission mission;

    CHECK(mission.open(last, data::MissionStart::Fly) == data::MissionError::None);
}
} // namespace

TEST_CASE("editor: random changes all taken back give the first bytes, all done again the last")
{
    const Bytes file = someMission();

    for (uint32_t seed = 1; seed <= 60; ++seed)
    {
        INFO("seed ", seed);
        editAtRandom(file, seed, 120);
    }
}

TEST_CASE("editor: a mission opened and saved, changed and saved")
{
    const Bytes file = someMission();
    MissionDocument document;

    REQUIRE(document.open(file) == data::MissionError::None);
    CHECK(document.items().size() == 7);
    CHECK(document.items()[2].type == 0x77);
    CHECK_FALSE(document.changed());
    CHECK_FALSE(document.canUndo());
    CHECK(document.save() == file);
    CHECK(setTitle(document, "Another"));
    CHECK(document.changed());
    CHECK(document.undoKind() == CommandKind::ChangeMission);
    CHECK(setTitle(document, "Another")); // nothing new: nothing in the history

    const Bytes changed = document.save();

    CHECK(changed != file);
    document.saved(changed);
    CHECK_FALSE(document.changed());
    CHECK(document.undo());
    CHECK(document.changed());
    CHECK_FALSE(document.undo());
    CHECK(document.save() == file);
    CHECK(document.redo());
    CHECK_FALSE(document.changed());

    // Something else after a command taken back: the file's place is gone for good.
    CHECK(document.undo());
    CHECK(setBriefing(document, "Fly."));
    CHECK(document.undo());
    CHECK(document.changed());
    CHECK(document.canRedo());
}

TEST_CASE("editor: an older mission saved changed is FM15, its groups starting at 1; a tail behind it")
{
    Bytes file = someMission();

    // The same as FM10: each group without its starting waypoint.
    MissionDocument document;

    REQUIRE(document.open(file) == data::MissionError::None);

    Bytes old(file.begin(), file.begin() + 4 + 2 + 0x27 + 4); // empty texts

    old[3] = '0';

    for (const Item& item : document.items())
    {
        const size_t size = item.body.size() - (item.is(MissionRecordType::FlightGroup) ? 2 : 0);

        old.push_back(static_cast<uint8_t>(size + 2));
        old.push_back(static_cast<uint8_t>((size + 2) >> 8));
        old.push_back(static_cast<uint8_t>(item.type));
        old.push_back(0);
        old.insert(old.end(), item.body.begin(), item.body.begin() + static_cast<std::ptrdiff_t>(size));
    }

    old.insert(old.end(), {0, 0});
    REQUIRE(document.open(old) == data::MissionError::None);
    CHECK_FALSE(document.hasTail());
    old.insert(old.end(), {0xD, 0, 1, 2, 3});
    REQUIRE(document.open(old) == data::MissionError::None);
    CHECK(document.hasTail());
    CHECK_FALSE(document.losesTail());
    CHECK(document.save() == old);
    CHECK(groupOf(document.items()[0]).start == 1);
    CHECK(setTitle(document, "x"));
    CHECK(document.losesTail());
    CHECK(document.undo());
    CHECK_FALSE(document.losesTail());
    CHECK(document.redo());

    const Bytes changed = document.save();

    CHECK(changed[3] == '5');
    document.saved(changed);
    CHECK_FALSE(document.hasTail());

    data::Mission mission;

    REQUIRE(mission.open(changed, data::MissionStart::Play) == data::MissionError::None);
    CHECK(mission.afterRecords().empty());
    CHECK(mission.recordCount() == 7);
}

TEST_CASE("editor: a mission that is damaged")
{
    const Bytes file = someMission();
    MissionDocument document;

    CHECK(document.open(std::span(file).first(40)) == data::MissionError::HeadCutShort);
    CHECK(document.items().empty());

    // A record nobody knows that runs past the end: looked at, never changed.
    Bytes past(file.begin(), file.end() - 2);

    past.insert(past.end(), {0xFF, 0x7F, 0x78, 0, 1});
    REQUIRE(document.open(past) == data::MissionError::None);
    CHECK(document.readOnly());
    document.selectAll();
    CHECK_FALSE(moveSelected(document, 1, 1));
    CHECK_FALSE(deleteSelected(document));
    CHECK(addUnit(document, someUnit(0, 0)) == 0);
    CHECK_FALSE(paste(document, copySelected(document), 1, 1));
    CHECK_FALSE(setTitle(document, "x"));
    CHECK_FALSE(setWeather(document, data::WeatherRecord{}));
    CHECK_FALSE(document.changed());
    CHECK(document.save() == past);
}

TEST_CASE("editor: the selection")
{
    MissionDocument document;

    REQUIRE(document.open(someMission()) == data::MissionError::None);
    document.selectAll();
    CHECK(document.selection().size() == 6); // all but the record nobody knows

    const ItemId group = document.items()[0].id;
    const ItemId second = document.items()[1].id;
    const ItemId third = document.items()[2].id;

    document.selectThings({second, third}, false);
    CHECK(document.selection() == Selection{{second}, {third}});
    document.select({{group, 2}});
    document.selectThings({second, second}, true);
    CHECK(document.selection() == Selection{{group}, {second}}); // whole things
    document.selectThings({}, true);
    CHECK(document.selection().size() == 2);
    document.select({{group, 2}});
    document.toggle(second);
    CHECK(document.selection() == Selection{{group}, {second}});
    document.toggle(second);
    CHECK(document.selection() == Selection{{group}});
    document.select({{group, 2}, {second}});
    document.toggle(group);
    CHECK(document.selection() == Selection{{second}});
    document.selectThings({}, false);
    CHECK(document.selection().empty());
    document.select({{group, 9}, {999}, {group}, {group}});
    CHECK(document.selection() == Selection{{group}});

    // Taken back, a deletion has what it deleted selected.
    CHECK(deleteSelected(document));
    CHECK(document.selection().empty());
    CHECK(document.find(group) == nullptr);
    CHECK(document.undo());
    CHECK(document.selection() == Selection{{group}});
    CHECK(document.items()[0].id == group);
}

TEST_CASE("editor: moved; a drag is one command; the numbers' end")
{
    MissionDocument document;

    REQUIRE(document.open(someMission()) == data::MissionError::None);

    const ItemId group = document.items()[0].id;
    const ItemId unit = document.items()[4].id;

    document.select({{group}, {unit}});

    for (int i = 0; i < 10; ++i)
    {
        CHECK(moveSelected(document, 5, -3, 7));
    }

    CHECK(groupOf(*document.find(group)).route[3].x == 3050);
    CHECK(document.find(unit)->as<data::UnitRecord>().z == 70);
    CHECK(moveSelected(document, 1, 0, 8)); // the next drag
    CHECK(document.undo());
    CHECK(document.undo());
    CHECK_FALSE(document.canUndo());
    CHECK(groupOf(*document.find(group)).route[3].x == 3000);
    CHECK_FALSE(document.changed());

    document.select({{group, 1}});
    CHECK(moveSelected(document, 11, 0));
    CHECK(groupOf(*document.find(group)).route[0].x == 0);
    CHECK(groupOf(*document.find(group)).route[1].x == 1011);

    // The farthest point stops all of them, none turns round to the other side.
    document.select({{group}, {unit}});
    CHECK(moveSelected(document, std::numeric_limits<int32_t>::max(), 0));
    CHECK(groupOf(*document.find(group)).route[3].x == std::numeric_limits<int32_t>::max());
    CHECK(document.find(unit)->as<data::UnitRecord>().x == std::numeric_limits<int32_t>::max() - 2900);
}

TEST_CASE("editor: a route's points and its start")
{
    MissionDocument document;

    REQUIRE(document.open(someMission()) == data::MissionError::None);

    const ItemId id = document.items()[1].id;
    const auto group = [&] { return groupOf(*document.find(id)); };

    CHECK(group().route.size() == 6);
    CHECK_FALSE(setStart(document, id, 0));
    CHECK_FALSE(setStart(document, id, 6));
    CHECK(setStart(document, id, 3));
    CHECK(addPoint(document, id, 1, {}));
    CHECK(group().start == 4);
    CHECK(addPoint(document, id, 7, {}));
    CHECK(group().start == 4);
    document.select({{id, 0}, {id, 7}, {id, 1}});
    CHECK(deleteSelected(document));
    CHECK(group().route.size() == 5);
    CHECK(group().start == 2);

    while (group().route.size() < 32)
    {
        REQUIRE(addPoint(document, id, 0, {}));
    }

    CHECK_FALSE(addPoint(document, id, 0, {}));

    Selection all;

    for (int32_t i = 0; i < 32; ++i)
    {
        all.push_back({id, i});
    }

    document.select(all);
    CHECK(deleteSelected(document));
    CHECK(document.find(id) == nullptr); // no route: no group
}

TEST_CASE("editor: weapons are changed by their own command only")
{
    MissionDocument document;

    REQUIRE(document.open(someMission()) == data::MissionError::None);

    const ItemId id = document.items()[0].id;
    const std::vector<uint32_t> first = groupOf(*document.find(id)).load;
    data::FlightGroupRecord record = groupOf(*document.find(id)).record;

    record.type = 0x10;
    record.extraCount = 0;
    CHECK(setGroup(document, id, record));
    CHECK(groupOf(*document.find(id)).load == first);

    const std::vector<uint32_t> other{1, 2, 3, 4, 5};

    CHECK(setWeapons(document, id, other));
    CHECK(groupOf(*document.find(id)).load == other);
    CHECK(groupOf(*document.find(id)).route.size() == 4);
    CHECK(document.undoKind() == CommandKind::ChangeWeapons);
    CHECK(document.undo());
    CHECK(groupOf(*document.find(id)).load == first);
    CHECK_FALSE(setWeapons(document, id, std::vector<uint32_t>(13)));
    record.countMinus1 = 4; // no pilot byte for a fifth: it would be the fuel
    CHECK_FALSE(setGroup(document, id, record));
}

TEST_CASE("editor: copied into another document, with its weapons; one player")
{
    MissionDocument from;

    REQUIRE(from.open(someMission()) == data::MissionError::None);
    from.selectAll();

    const Clipboard things = copySelected(from);

    CHECK(things.size() == 6);

    MissionDocument to;

    to.startNew();
    CHECK(paste(to, things, 100, 0));
    CHECK(to.selection().size() == 6);
    CHECK(groupOf(to.items()[0]).record.pilots[0] == 4);
    CHECK(groupOf(to.items()[0]).load == groupOf(from.items()[0]).load);
    CHECK(groupOf(to.items()[0]).route[0].x == 100);
    CHECK(paste(to, things, 0, 0)); // a second time: the player stays one
    CHECK(to.items().size() == 12);
    CHECK(checkMission(to).empty());

    size_t players = 0;

    for (const Item& item : to.items())
    {
        players += item.is(MissionRecordType::FlightGroup) && groupOf(item).record.pilots[0] == 4 ? 1 : 0;
    }

    CHECK(players == 1);
    CHECK(to.undo());
    CHECK(to.undo());
    CHECK(to.items().empty());
}

TEST_CASE("editor: one weather")
{
    MissionDocument document;

    document.startNew();

    data::WeatherRecord weather{};

    weather.clouds = 1;
    CHECK(setWeather(document, weather));
    weather.clouds = 0;
    CHECK(setWeather(document, weather));
    CHECK(document.items().size() == 1);
    CHECK(document.items()[0].as<data::WeatherRecord>().clouds == 0);
    Command(document, CommandKind::Add).insert(0, 10, bytesOf(weather)); // a file with two
    CHECK(setWeather(document, weather));
    CHECK(document.items().size() == 1);
    CHECK(setWeather(document, std::nullopt));
    CHECK(document.items().empty());
}

TEST_CASE("editor: one system's failure; the others of its record stay")
{
    MissionDocument document;

    document.startNew();
    addFailure(document, {0x0003, 100, 0});
    addFailure(document, {0x0001, 200, 0});
    setSystemFailure(document, 0x0001, data::FailureRecord{0x0001, 300, 0});
    REQUIRE(document.items().size() == 2);
    CHECK(document.items()[0].as<data::FailureRecord>().failures == 0x0002);
    CHECK(document.items()[0].as<data::FailureRecord>().time == 100);
    CHECK(document.items()[1].as<data::FailureRecord>().time == 300);
    setSystemFailure(document, 0x0002, std::nullopt);
    setSystemFailure(document, 0x0004, data::FailureRecord{0x0004, 0, 400});
    REQUIRE(document.items().size() == 2);
    CHECK(document.items()[1].as<data::FailureRecord>().upTo == 400);
    document.undo();
    document.undo();
    CHECK(document.items()[0].as<data::FailureRecord>().failures == 0x0002);
}

TEST_CASE("editor: the mission begins with the player's flight")
{
    MissionDocument document;

    document.startNew();

    constexpr int32_t kMinute = 960;

    const auto add = [&document](uint8_t pilot, int32_t comes, uint8_t flags)
    {
        Group group = someGroup(0, 0, 3);

        group.record.pilots[0] = pilot;
        group.record.startTime = comes;
        group.record.flags = flags;

        return addGroup(document, group);
    };

    const ItemId player = add(4, 88 * kMinute, 0x50);
    const ItemId sooner = add(1, 10 * kMinute, 0x40);
    const ItemId later = add(1, 100 * kMinute, 0);
    const ItemId there = add(1, 0, 0);
    data::FailureRecord failure{0x1, 90 * kMinute, 0};

    CHECK(setSystemFailure(document, 0x1, failure));
    CHECK(setSystemFailure(document, 0x4, data::FailureRecord{0x4, 5 * kMinute, 0}));
    CHECK(setSystemFailure(document, 0x8, data::FailureRecord{0x8, 0, 30 * kMinute}));

    const std::vector<uint8_t> before = document.save();
    const auto recordOf = [&document](ItemId id) { return groupOf(*document.find(id)).record; };

    const auto failureAt = [&document](size_t index)
    {
        std::vector<uint32_t> times;

        for (const Item& item : document.items())
        {
            if (item.is(data::MissionRecordType::Failure))
            {
                times.push_back(item.as<data::FailureRecord>().time);
            }
        }

        return times.at(index);
    };

    const uint32_t clock = 20 * 60 * kMinute;

    CHECK(beginWithFlight(document, player, clock));
    CHECK(document.head().clock == clock);
    CHECK(recordOf(player).startTime == 0);
    CHECK(recordOf(player).flags == 0x10);
    CHECK(recordOf(sooner).startTime == 0);
    CHECK(recordOf(sooner).flags == 0x40);
    CHECK(recordOf(later).startTime == 12 * kMinute);
    CHECK(recordOf(there).startTime == 0);
    CHECK(failureAt(0) == 2 * kMinute);
    CHECK(failureAt(1) == 1); // 0 would be a random time
    CHECK(failureAt(2) == 0);
    CHECK(document.undo());
    CHECK(document.save() == before);

    // Again, with nobody waiting: the clock alone.
    CHECK(document.redo());
    CHECK(beginWithFlight(document, player, 0));
    CHECK(document.head().clock == 0);
    CHECK(recordOf(later).startTime == 12 * kMinute);
    CHECK(failureAt(0) == 2 * kMinute);
    CHECK_FALSE(beginWithFlight(document, 999, 0));
}

TEST_CASE("editor: the checks before a flight")
{
    using enum MissionFault;
    MissionDocument document;

    document.startNew();
    CHECK(checkMission(document) == std::vector<FoundFault>{{NobodyPlayer, 0}});

    Group group = someGroup(0, 0, 3);

    group.record.pilots[0] = 4;
    group.record.type = 3;

    const ItemId first = addGroup(document, group);

    CHECK(checkMission(document) == std::vector<FoundFault>{{PlayerCannotFly, first}});
    group.record.type = 0;
    CHECK(setGroup(document, first, group.record));
    CHECK(checkMission(document).empty());

    const ItemId second = addGroup(document, group);

    CHECK(checkMission(document) == std::vector<FoundFault>{{SeveralPlayers, second}});
    group.record.startTime = 1;
    CHECK(setGroup(document, first, group.record));
    CHECK(checkMission(document) == std::vector<FoundFault>{{PlayerLater, first}, {SeveralPlayers, second}});
    CHECK_FALSE(isGrave(PlayerLater));
    group.record.startTime = 0;
    group.record.flags = 0x40;
    CHECK(setGroup(document, first, group.record));
    CHECK(checkMission(document).front() == FoundFault{PlayerLater, first});
    group.record.flags = 0;
    CHECK(setGroup(document, first, group.record));

    const ItemId third = addGroup(document, someGroup(0, 0, 1));

    CHECK(checkMission(document).back() == FoundFault{OnePoint, third});

    // What no command makes but a file may hold.
    Group odd = someGroup(0, 0, 3);

    odd.start = 3;
    odd.record.countMinus1 = 5;

    const ItemId fourth = Command(document, CommandKind::Add).insert(99, 1, bytesOf(odd));

    odd.route.clear();

    const ItemId fifth = Command(document, CommandKind::Add).insert(99, 1, bytesOf(odd));
    const std::vector<FoundFault> found = checkMission(document);
    const auto has = [&found](MissionFault fault, ItemId id)
    { return std::find(found.begin(), found.end(), FoundFault{fault, id}) != found.end(); };

    CHECK(has(TooManyAircraft, fourth));
    CHECK(has(StartPastRoute, fourth));
    CHECK(has(NoRoute, fifth));
    CHECK(isGrave(NoRoute));
    CHECK(isGrave(OnePoint)); // the simulation makes no aircraft of it
}

TEST_CASE("editor (game): the game's missions edited at random and taken back")
{
#if defined(REBORN_GAME_DIR_STRING)
    size_t files = 0;
    size_t onlyLookedAt = 0;
    size_t faults[static_cast<size_t>(MissionFault::PlayerLater) + 1] = {};

    for (const auto& entry : std::filesystem::recursive_directory_iterator(REBORN_GAME_DIR_STRING))
    {
        std::string extension = entry.path().extension().string();

        std::transform(extension.begin(), extension.end(), extension.begin(),
                       [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });

        if (!entry.is_regular_file() || extension != ".MIS")
        {
            continue;
        }

        INFO(entry.path().string());

        Bytes bytes(static_cast<size_t>(entry.file_size()));
        std::FILE* file = std::fopen(entry.path().string().c_str(), "rb");

        REQUIRE(file != nullptr);

        const size_t got = std::fread(bytes.data(), 1, bytes.size(), file);

        std::fclose(file);
        REQUIRE(got == bytes.size());

        MissionDocument document;

        REQUIRE(document.open(bytes) == data::MissionError::None);
        CHECK(document.save() == bytes);
        onlyLookedAt += document.readOnly() ? 1 : 0;

        for (const FoundFault& fault : checkMission(document))
        {
            ++faults[static_cast<size_t>(fault.fault)];
        }

        editAtRandom(bytes, static_cast<uint32_t>(++files), 25);
    }

    CHECK(files >= 52); // the CD's own MISSION folder
    MESSAGE(files, " missions, ", onlyLookedAt, " only to be looked at; the checks: ", faults[0], " without a player, ",
            faults[1], " a player who cannot fly, ", faults[2], " more players, ", faults[3], " no route, ", faults[7],
            " start past the route, ", faults[8], " one point, ",
            faults[static_cast<size_t>(MissionFault::GroundAlertRoute)], " on ground alert with a route, ",
            faults[static_cast<size_t>(MissionFault::PlayerLater)], " with the player coming later");

    // The original's editor leaves a group on ground alert its one point.
    CHECK(faults[static_cast<size_t>(MissionFault::GroundAlertRoute)] == 0);
#else
    MESSAGE("REBORN_GAME_DIR not given: the game's missions are not edited");
#endif
}
