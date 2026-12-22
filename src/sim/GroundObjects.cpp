#include "sim/GroundObjects.h"

#include "core/Pose.h"
#include "core/X86.h"
#include "sim/Sensors.h"
#include "sim/World.h"

#include <new>

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;

namespace
{
constexpr uint8_t kUnitDestroyed = 0x80;    // a unit record destroyed before the mission: a wreck
constexpr uint8_t kUnitByChance = 0x40;     // there by chance (7 in 8), its skill drawn
constexpr uint8_t kUnitStaticObject = 0xFF; // a unit record's type: a ground object of its kind
constexpr uint8_t kPassingRecord = 0xC;     // the record's flags of a passing ground object
constexpr uint8_t kUnitTypes = 0x1E;        // the types below it are FSIM.LBB's ground unit types

constexpr uint32_t kOwnFlags = 0xF800;     // an object's own flags (bits 11..15), never its kind's
constexpr uint32_t kPlacingSkips = 0x7000; // the kind's bits 12..14 the placing leaves out

constexpr int32_t kSensorFirstDelay = 0x50;    // a sensor's first search: up to so many steps more than its period
constexpr int32_t kChannelPeriod = 0x20;       // a fire channel tracks every so many steps
constexpr int32_t kMountFirstCountdown = 0x18; // a mount's countdown when it is given a target (or none)

constexpr uint16_t kTargetKindFlag = 0x8;    // the kind's flag a SAM site's and a target mark's search asks for
constexpr int32_t kSearchRadarReach = 0xC80; // a SAM site's search radar is the nearest ground object within it
constexpr int32_t kSystemReach = 160000;     // its radars and launchers within it
constexpr int32_t kSiteRadars = 5;           // the original's limits (its lists hold 6 and 12)
constexpr int32_t kSiteLaunchers = 11;

const data::ObjectKind& kindOf(const World& world, uint32_t kind)
{
    static const data::ObjectKind none{};
    const size_t index = kind & 0x1FF;
    return index < world.game.kinds.size() ? world.game.kinds[index] : none;
}

Antenna newAntenna(const World& world)
{
    Antenna antenna;
    antenna.clock = static_cast<int16_t>(world.clock);
    return antenna;
}

// SimObject's, GroundObject's and PlaceFromRecord's parts of a ground object of `kind` from its record: the record's
// place, side and heading (the identity turned by it), the kind's flags (but bits 12..14) with on the ground and in the
// world, the kind's health (zero-extended); the fine and the drawn poses from it.
void place(World& world, GroundObject& object, uint32_t kind, const data::UnitRecord& record)
{
    object.kind = kind & 0xFFFF;
    const data::ObjectKind& k = kindOf(world, object.kind);
    object.record = record;
    object.side = record.side;
    object.heading = record.heading;
    Axes axes = identityAxes();
    turnHeading(world.game.trigTables(), axes, record.heading);
    object.pose.axes = axes;
    object.pose.position = {record.x, record.y, record.z};
    object.flags = (uint32_t{k.flags} & ~kOwnFlags) | kObjectOnGround;
    object.flags |= (uint32_t{k.flags} & ~kPlacingSkips) | kObjectAlive | kObjectOnGround;
    object.health = static_cast<uint16_t>(k.health);
    object.poseFine.axes = toFine(axes);
    object.poseFine.position = positionToFine(object.pose.position);
    object.drawn = object.pose;
    object.velocity = {};
    object.speed = 0;
    object.aircraftVelocity = {};
}

// GroundUnit's part: the type's kind placed by the record, the class, the skill.
void makeUnit(World& world, GroundObject& unit, const data::UnitRecord& record, GroundClass unitClass, int32_t skill)
{
    const data::GroundUnitTypeData& type = world.game.groundUnits.types[record.type];
    unit.unitClass = unitClass;
    unit.type = record.type;
    unit.skill = skill;
    unit.skillDelay = x86::shl(skill, 5);
    place(world, unit, static_cast<uint16_t>(type.kind), record);
}

// FireChannel_init: tracking at once, holding its type's targets (none yet).
void initChannel(World& world, UnitChannel& channel, uint8_t radarType)
{
    channel.type = radarType;
    channel.countdown = 0;
    channel.antenna = newAntenna(world);
    channel.slots = radarType < world.game.groundUnits.radarTypes.size()
                        ? world.game.groundUnits.radarTypes[radarType].targetSlots
                        : 0;
}

// WeaponMount_init: full, no target (its countdown 0x18).
void initMount(World& world, UnitMount& mount, uint16_t index)
{
    const data::GroundUnitTables& tables = world.game.groundUnits;
    mount.mount = index;
    mount.antenna = newAntenna(world);
    mount.rounds = tables.mountTypes[tables.mounts[index].mountType].rounds;
    mount.countdown = kMountFirstCountdown;
    mount.wait = 0;
    mount.burst = 0;
    mount.target = 0;
}

bool addChannels(World& world, GroundObject& unit, const data::GroundUnitTypeData& type, size_t count)
{
    if (!world.newUnitChannels(count, unit.firstChannel))
    {
        return false;
    }
    unit.channelCount = static_cast<uint16_t>(count);
    for (size_t i = 0; i < count; ++i)
    {
        initChannel(world, world.unitChannel(unit.firstChannel + i),
                    world.game.groundUnits.channels[type.firstChannel + i]);
    }
    return true;
}

bool addMounts(World& world, GroundObject& unit, const data::GroundUnitTypeData& type, size_t count)
{
    if (!world.newUnitMounts(count, unit.firstMount))
    {
        return false;
    }
    unit.mountCount = static_cast<uint16_t>(count);
    for (size_t i = 0; i < count; ++i)
    {
        initMount(world, world.unitMount(unit.firstMount + i), static_cast<uint16_t>(type.firstMount + i));
    }
    return true;
}

// The unit of the type's class (its constructor's order: the parts, then the record's place, then the step).
bool makeOfClass(World& world, GroundObject& unit, const data::UnitRecord& record)
{
    const data::GroundUnitTypeData& type = world.game.groundUnits.types[record.type];
    const size_t firstChannel = type.channelCount > 0 ? 1 : 0;
    const size_t firstMount = type.mountCount > 0 ? 1 : 0;
    switch (type.unitClass())
    {
    case data::GroundUnitClass::Combat:
        // Skill 0: it takes every contact (M6b).
        makeUnit(world, unit, record, GroundClass::Combat, 0);
        initSensor(world, unit.sensor, type.sensor);
        if (!addMounts(world, unit, type, type.mountCount))
        {
            return false;
        }
        unit.launchDelay = 0;
        return addChannels(world, unit, type, type.channelCount);
    case data::GroundUnitClass::Launcher:
        makeUnit(world, unit, record, GroundClass::Launcher, record.skill);
        return addMounts(world, unit, type, firstMount);
    case data::GroundUnitClass::LauncherRadar:
        makeUnit(world, unit, record, GroundClass::LauncherRadar, record.skill);
        return addChannels(world, unit, type, firstChannel) && addMounts(world, unit, type, firstMount);
    case data::GroundUnitClass::SearchRadar:
        makeUnit(world, unit, record, GroundClass::SearchRadar, record.skill);
        initSensor(world, unit.sensor, type.sensor);
        return true;
    case data::GroundUnitClass::TrackRadar:
        makeUnit(world, unit, record, GroundClass::TrackRadar, record.skill);
        return addChannels(world, unit, type, firstChannel);
    case data::GroundUnitClass::SearchTrackRadar:
        makeUnit(world, unit, record, GroundClass::SearchTrackRadar, record.skill);
        if (!addChannels(world, unit, type, firstChannel))
        {
            return false;
        }
        initSensor(world, unit.sensor, type.sensor);
        return true;
    case data::GroundUnitClass::EarlyWarningRadar:
        makeUnit(world, unit, record, GroundClass::EarlyWarningRadar, record.skill);
        initSensor(world, unit.sensor, type.sensor);
        return true;
    case data::GroundUnitClass::None:
        break;
    }
    return true;
}

// FireChannel_track without targets (M6b's aim and targets): the countdown, restarted at 0x20 when it runs out.
void channelTrack(UnitChannel& channel)
{
    channel.countdown = x86::sub(channel.countdown, 1);
    if (channel.countdown > 0)
    {
        return;
    }
    channel.countdown = kChannelPeriod;
}

uint32_t systemOf(const World& world, const GroundObject& unit)
{
    return world.game.groundUnits.types[unit.type].system;
}
} // namespace

// GroundSensor_init: the first search at once in the FM10 files, else after the type's period and a draw of 0x50.
void initSensor(World& world, UnitSensor& sensor, uint8_t radarType)
{
    sensor.type = radarType;
    sensor.antenna = newAntenna(world);
    if (world.version == data::MissionVersion::FM10)
    {
        sensor.countdown = 0;
        return;
    }
    const int32_t period = radarType < world.game.groundUnits.radarTypes.size()
                               ? world.game.groundUnits.radarTypes[radarType].searchPeriod
                               : 0;
    sensor.countdown = x86::add(world.random.draw(kSensorFirstDelay) & 0xFFFF, period);
}

void GroundStore::reset(MapFiles* files, const data::ObjectKindTable* kinds, int32_t objectDetail)
{
    cells.reset(files, kinds, objectDetail);
    objectCount = 0;
    channelCount = 0;
    mountCount = 0;
    for (size_t i = 0; i < passingCount; ++i)
    {
        passing[i].holds = 0;
        passing[i].borrowedFrom = nullptr;
    }
    passingCount = 0;
    passingNotMade = 0;
    full = false;
}

GroundObject* GroundStore::newObject()
{
    if (objectCount == objects.size())
    {
        full = true;
        return nullptr;
    }
    GroundObject* object = &objects[objectCount++];
    object->~GroundObject();
    return new (object) GroundObject();
}

void GroundObject::released()
{
    if (borrowedFrom == nullptr)
    {
        return; // the mission's: the store keeps it
    }
    if (cellIndex >= 0)
    {
        if (const CellList* list = borrowedFrom->cell(cellZ, cellX, false))
        {
            CellEntry& entry = borrowedFrom->entry(*list, cellIndex);
            entry.object = nullptr;
            entry.health = static_cast<int16_t>(health);
        }
    }
    cellIndex = -1;
    borrowedFrom = nullptr;
}

bool GroundStore::newChannels(size_t count, uint16_t& first)
{
    if (count > channels.size() - channelCount)
    {
        full = true;
        return false;
    }
    first = static_cast<uint16_t>(channelCount);
    for (size_t i = 0; i < count; ++i)
    {
        channels[channelCount + i] = UnitChannel{};
    }
    channelCount += count;
    return true;
}

bool GroundStore::newMounts(size_t count, uint16_t& first)
{
    if (count > mounts.size() - mountCount)
    {
        full = true;
        return false;
    }
    first = static_cast<uint16_t>(mountCount);
    for (size_t i = 0; i < count; ++i)
    {
        mounts[mountCount + i] = UnitMount{};
    }
    mountCount += count;
    return true;
}

GroundObject* GroundStore::newPassing()
{
    size_t slot = 0;
    while (slot < passingCount && passing[slot].borrowedFrom != nullptr)
    {
        ++slot;
    }
    if (slot == passing.size())
    {
        ++passingNotMade;
        return nullptr;
    }
    passingCount = slot == passingCount ? passingCount + 1 : passingCount;
    GroundObject* object = &passing[slot];
    object->~GroundObject();
    return new (object) GroundObject();
}

bool GroundObject::hasSensor() const
{
    return unitClass == GroundClass::Combat || unitClass == GroundClass::SearchRadar ||
           unitClass == GroundClass::SearchTrackRadar || unitClass == GroundClass::EarlyWarningRadar;
}

void updateCell(World& world, GroundObject& object)
{
    const uint16_t blockZ = data::mapBlockOf(object.pose.position.z);
    const uint16_t blockX = data::mapBlockOf(object.pose.position.x);
    const int16_t z = static_cast<int16_t>(x86::sar(x86::sub(object.pose.position.z, cellCentre(blockZ)), 3));
    const int16_t x = static_cast<int16_t>(x86::sar(x86::sub(object.pose.position.x, cellCentre(blockX)), 3));
    const int16_t y = static_cast<int16_t>(x86::sar(object.pose.position.y, 3));
    CellList* list = nullptr;
    if (object.cellIndex >= 0)
    {
        list = world.groundStore->cells.cell(object.cellZ, object.cellX, true);
        if (list != nullptr && object.cellZ == blockZ && object.cellX == blockX)
        {
            CellEntry& e = world.groundStore->cells.entry(*list, object.cellIndex);
            e.z = z;
            e.x = x;
            e.y = y;
        }
        else
        {
            if (list != nullptr)
            {
                world.groundStore->cells.remove(*list, object.cellIndex);
            }
            object.cellIndex = -1;
        }
    }
    if (object.cellIndex < 0)
    {
        object.cellZ = blockZ;
        object.cellX = blockX;
        list = world.groundStore->cells.cell(blockZ, blockX, true);
        // (The entry's first heading, the nose's, is overwritten below.)
        const int32_t index =
            list != nullptr ? world.groundStore->cells.add(*list, static_cast<uint16_t>(object.kind), z, x, y, 0) : -1;
        if (index < 0)
        {
            return; // this code's limit (MapCells::lost): the object stays out of its cell
        }
        object.cellIndex = index;
        world.groundStore->cells.entry(*list, index).object = &object;
    }
    CellEntry& e = world.groundStore->cells.entry(*list, object.cellIndex);
    const data::ObjectKind& k = kindOf(world, object.kind);
    list->changed = true;
    e.heading = static_cast<int16_t>(object.heading);
    e.kind = static_cast<uint16_t>(object.kind);
    e.health = static_cast<int16_t>(object.health);
    e.y = k.height;
    object.pose.position.y = x86::shl(int32_t{k.height}, 3);
    object.poseFine.position = positionToFine(object.pose.position);
    const uint32_t kindFlags = k.flags;
    object.flags = ((object.flags ^ kindFlags) & kOwnFlags) ^ kindFlags;
}

void leaveCell(World& world, GroundObject& object)
{
    if (object.cellIndex < 0)
    {
        return;
    }
    MapCells& cells = world.groundStore->cells;
    if (CellList* list = cells.cell(object.cellZ, object.cellX, true))
    {
        cells.remove(*list, object.cellIndex);
    }
    object.cellIndex = -1;
}

void detachCell(World& world, GroundObject& object)
{
    if (object.cellIndex < 0)
    {
        return;
    }
    MapCells& cells = world.groundStore->cells;
    if (const CellList* list = cells.cell(object.cellZ, object.cellX, true))
    {
        cells.entry(*list, object.cellIndex).object = nullptr;
    }
}

namespace
{
// A passing ground object made of an entry without an object, at its place in the world, and tied to it.
GroundObject* newPassingObject(World& world, CellEntry& entry, const Vector3i& at, uint16_t cellZ, uint16_t cellX,
                               int32_t index)
{
    GroundObject* object = world.groundStore->newPassing();
    if (object == nullptr)
    {
        return nullptr;
    }
    data::UnitRecord record{};
    record.flags = kPassingRecord;
    record.type = kUnitStaticObject;
    record.kind = entry.kind;
    record.x = at.x;
    record.y = at.y;
    record.z = at.z;
    record.heading = static_cast<uint16_t>(entry.heading);
    place(world, *object, entry.kind, record);
    object->health = entry.health;
    object->heading = entry.heading;
    // (Its drawn pose keeps the first turn; the original's slip below FM15: turned back twice.)
    const int32_t back = x86::neg(int32_t{entry.heading});
    turnHeading(world.game.trigTables(), object->pose.axes, back);
    if (world.version < data::MissionVersion::FM15)
    {
        turnHeading(world.game.trigTables(), object->pose.axes, back);
    }
    object->cellZ = cellZ;
    object->cellX = cellX;
    object->cellIndex = index;
    object->borrowedFrom = &world.groundStore->cells;
    entry.object = object;
    return object;
}
} // namespace

GroundObject* holdGroundObject(World& world, const GroundQuery& query)
{
    CellEntry& entry = query.entry();
    GroundObject* object = entry.object;
    if (object == nullptr)
    {
        object = newPassingObject(world, entry, query.entryPosition(), query.blockZ(), query.blockX(), query.index());
    }
    if (object != nullptr)
    {
        holdGroundObject(*object);
    }
    return object;
}

GroundObject* heldGroundObject(World& world, const NearestGround& nearest)
{
    if (nearest.object != nullptr || nearest.entry == nullptr)
    {
        return nearest.object;
    }
    return newPassingObject(world, *nearest.entry, nearest.position, nearest.cellZ, nearest.cellX, nearest.index);
}

void holdGroundObject(GroundObject& object)
{
    object.holds = static_cast<uint16_t>(object.holds + 1);
}

void releaseGroundObject(GroundObject& object)
{
    object.holds = static_cast<uint16_t>(object.holds - 1);
    if (object.holds == 0)
    {
        object.released();
    }
}

void addGroundObject(World& world, GroundObject& object)
{
    object.flags |= kObjectAlive;
    if ((object.flags & kObjectOnGround) != 0)
    {
        updateCell(world, object);
    }
    world.objects.add(object);
}

bool readUnitRecord(World& world, const data::UnitRecord& in)
{
    if (world.groundStore == nullptr)
    {
        return false;
    }
    data::UnitRecord record = in;
    if ((record.flags & kUnitDestroyed) != 0)
    {
        // A wreck: a ground object of the record's kind in its map cell, with no health, out of the world (no id). The
        // original keeps the object it made only as its entry's; nothing reads it but a query, which lets it go: the
        // entry alone here. (Its record kept for a flight saved as a mission: M9.)
        record.type = kUnitStaticObject;
        GroundObject wreck;
        place(world, wreck, record.kind, record);
        wreck.flags &= ~kObjectAlive;
        wreck.health = 0;
        updateCell(world, wreck);
        if (wreck.cellIndex >= 0)
        {
            if (CellList* list = world.groundStore->cells.cell(wreck.cellZ, wreck.cellX, true))
            {
                world.groundStore->cells.entry(*list, wreck.cellIndex).object = nullptr;
            }
        }
        return true;
    }
    if (record.type == kUnitStaticObject)
    {
        GroundObject* object = world.newGroundObject();
        if (object == nullptr)
        {
            return false;
        }
        place(world, *object, record.kind, record);
        addGroundObject(world, *object);
        return true;
    }
    if (record.type >= kUnitTypes)
    {
        return true;
    }
    if ((record.flags & kUnitByChance) != 0)
    {
        if (static_cast<int16_t>(world.random.draw(8)) == 0)
        {
            return true;
        }
        record.skill = static_cast<uint8_t>(world.random.draw(int32_t{record.skill} + 1));
    }
    if (record.skill < world.head.minSkill)
    {
        record.skill = world.head.minSkill;
    }
    else if (record.skill >= world.head.maxSkill)
    {
        record.skill = world.head.maxSkill;
    }
    world.contacts.forSide(world, record.side);
    const data::GroundUnitTypeData& type = world.game.groundUnits.types[record.type];
    if ((type.classFlags & data::kGroundUnitSamSite) != 0)
    {
        GroundObject* site = world.newGroundObject();
        if (site == nullptr)
        {
            return false;
        }
        makeUnit(world, *site, record, GroundClass::SamSite, record.skill);
        // Not drawn, not hit: no kind, no health, only a step.
        site->health = 0;
        site->kind = 0;
        site->flags = kObjectSteps;
        addGroundObject(world, *site);
    }
    if (type.unitClass() == data::GroundUnitClass::None)
    {
        return true;
    }
    GroundObject* unit = world.newGroundObject();
    if (unit == nullptr || !makeOfClass(world, *unit, record))
    {
        return false;
    }
    unit->flags |= kObjectSteps;
    addGroundObject(world, *unit);
    return true;
}

StepResult GroundObject::step(World& world)
{
    switch (unitClass)
    {
    case GroundClass::Combat:
        return combatStep(world);
    case GroundClass::EarlyWarningRadar:
    {
        // Its search whatever its health; an early-warning type's contacts go to its side's table (the 76N6's type has
        // not the flag: its contacts go nowhere).
        SensorContacts contacts;
        sensorScan(world, sensor, *this, contacts);
        return StepResult::Going;
    }
    case GroundClass::SamSite:
        return samSiteStep(world);
    default:
        // A plain ground object takes no step; the launchers and the radars under a SAM site are its.
        return StepResult::Going;
    }
}

StepResult GroundObject::combatStep(World& world)
{
    if (health <= 0)
    {
        return StepResult::Going;
    }
    combatScan(world);
    for (size_t i = 0; i < channelCount; ++i)
    {
        channelTrack(world.unitChannel(firstChannel + i));
    }
    if (launchDelay >= 0)
    {
        launchDelay = x86::sub(launchDelay, 1);
    }
    // (Its channels' targets: the mounts chosen, the launches: M6b.)
    return StepResult::Going;
}

void GroundObject::combatScan(World& world)
{
    SensorContacts contacts;
    if (!sensorScan(world, sensor, *this, contacts) || contacts.count == 0)
    {
        return;
    }
    // (Each slot of its channels whose time ran out freed, a slot's target struck from the contacts: M6b; no slot has a
    // target before M6b engages one.) Each contact is taken with a chance of 1 in its skill + 1 (a combat unit's skill
    // is 0: always) by a channel with a free slot that reaches it (the engage: M6b).
    const int32_t chance = x86::add(skill, 1);
    for (int32_t i = 0; i < contacts.count; ++i)
    {
        if (contacts.contact[static_cast<size_t>(i)].object == nullptr ||
            static_cast<int16_t>(world.random.draw(chance)) != 0)
        {
            continue;
        }
        // (The channel chosen and its engage: M6b.)
    }
}

void GroundObject::samSiteScan(World& world)
{
    SensorContacts contacts;
    if (searchRadar == nullptr)
    {
        // Without a search radar its side's contacts every 128 steps: the enemy aircraft still in the world whose
        // reported place is within half its sensor's track range and beyond its nearest.
        const SideContacts* table = world.contacts.peek(side);
        const uint8_t sensorType = world.game.groundUnits.types[type].sensor;
        if ((world.clock & 0x7F) != 0 || table == nullptr || sensorType >= world.game.groundUnits.radarTypes.size())
        {
            return;
        }
        const data::RadarTypeData& radar = world.game.groundUnits.radarTypes[sensorType];
        const int32_t range = x86::sar(radar.trackRange, 1);
        int32_t left = table->count;
        for (size_t i = 0; i < SideContacts::kEntries && left != 0; ++i)
        {
            const SideContact& entry = table->entries[i];
            if (entry.id == 0)
            {
                continue;
            }
            --left;
            SimObject* object = world.objects.find(entry.id);
            if (object == nullptr || object->side == side || (object->flags & kObjectAircraft) == 0)
            {
                continue;
            }
            const core::fixed::Vector3i to = core::fixed::sub(entry.position, pose.position);
            const int32_t distance = core::fixed::approxLength3(to.x, to.y, to.z);
            if (distance < range && radar.trackMinimum < distance)
            {
                contacts.contact[static_cast<size_t>(contacts.count++)] = {object, x86::sar(distance, 8),
                                                                           x86::sar(object->pose.position.y, 8)};
            }
            if (contacts.count >= static_cast<int32_t>(SensorContacts::kMost))
            {
                break;
            }
        }
    }
    else
    {
        sensorScan(world, searchRadar->sensor, *searchRadar, contacts);
    }
    if (contacts.count == 0)
    {
        return;
    }
    // (Each slot of its radars whose time ran out freed, a slot's target struck from the contacts: M6b.) Each contact
    // is taken with a chance of 1 in its skill + 1 by the first radar whose channel has a free slot and engages it
    // (M6b).
    const int32_t chance = x86::add(skill, 1);
    for (int32_t i = 0; i < contacts.count; ++i)
    {
        if (contacts.contact[static_cast<size_t>(i)].object == nullptr ||
            static_cast<int16_t>(world.random.draw(chance)) != 0)
        {
            continue;
        }
        // (The radars' free slots and their engage: M6b.)
    }
}

void GroundObject::link(World& world)
{
    linked = true;
    const uint32_t system = systemOf(world, *this);
    const NearestGround nearest = findNearestGround(world.groundStore->cells, world.game.kinds, pose.position.z,
                                                    pose.position.x, kSearchRadarReach, kTargetKindFlag, 0);
    if (GroundObject* found = nearest.object;
        found != nullptr && found->side == side && systemOf(world, *found) == system)
    {
        if (found->unitClass == GroundClass::SearchRadar)
        {
            searchRadar = found;
        }
        if (found->unitClass == GroundClass::SearchTrackRadar)
        {
            searchRadar = found;
            if (radarCount < kSiteRadars)
            {
                radars[static_cast<size_t>(radarCount++)] = found;
            }
        }
    }
    GroundQuery query(world.groundStore->cells, world.game.kinds, pose.position, kSystemReach, kTargetKindFlag);
    while (query.next())
    {
        GroundObject* unit = query.object();
        if (unit == nullptr)
        {
            continue; // a map's own object: no unit
        }
        const GroundClass c = unit->unitClass;
        if (c != GroundClass::Launcher && c != GroundClass::TrackRadar && c != GroundClass::LauncherRadar)
        {
            continue;
        }
        if (unit->side != side || systemOf(world, *unit) != system)
        {
            continue;
        }
        if ((c == GroundClass::Launcher || c == GroundClass::LauncherRadar) && launcherCount < kSiteLaunchers)
        {
            launchers[static_cast<size_t>(launcherCount++)] = unit;
        }
        if ((c == GroundClass::TrackRadar || c == GroundClass::LauncherRadar) && radarCount < kSiteRadars)
        {
            radars[static_cast<size_t>(radarCount++)] = unit;
        }
    }
}

StepResult GroundObject::samSiteStep(World& world)
{
    if (!linked)
    {
        link(world);
    }
    if (launchDelay >= 0)
    {
        launchDelay = x86::sub(launchDelay, 1);
    }
    if (launcherCount != 0)
    {
        samSiteScan(world);
    }
    for (int32_t i = 0; i < radarCount; ++i)
    {
        if (GroundObject* radar = radars[static_cast<size_t>(i)]; radar != nullptr && radar->channelCount > 0)
        {
            channelTrack(world.unitChannel(radar->firstChannel));
        }
    }
    // A radar no longer in the world let go (its slots' launchers freed first: M6b).
    for (int32_t i = 0; i < radarCount; ++i)
    {
        GroundObject*& radar = radars[static_cast<size_t>(i)];
        if (radar != nullptr && (radar->flags & kObjectAlive) == 0)
        {
            radar = nullptr;
        }
    }
    // (The radars' targets: the launchers chosen, the launches: M6b.)
    if ((world.clock & 0xFF) != 0)
    {
        return StepResult::Going;
    }
    if (searchRadar != nullptr && (searchRadar->flags & kObjectAlive) == 0)
    {
        searchRadar = nullptr;
    }
    int32_t empty = 0;
    for (int32_t i = 0; i < launcherCount; ++i)
    {
        empty += launchers[static_cast<size_t>(i)] == nullptr ? 1 : 0;
    }
    if (empty == launcherCount)
    {
        launcherCount = 0;
    }
    empty = 0;
    for (int32_t i = 0; i < radarCount; ++i)
    {
        empty += radars[static_cast<size_t>(i)] == nullptr ? 1 : 0;
    }
    if (empty != radarCount)
    {
        return StepResult::Going;
    }
    // No radar left (or none linked): it lets everything go and is finished.
    radarCount = 0;
    searchRadar = nullptr;
    for (int32_t i = 0; i < launcherCount; ++i)
    {
        launchers[static_cast<size_t>(i)] = nullptr;
    }
    return StepResult::Finished;
}

uint32_t TargetMark::run(World& world)
{
    if (world.groundStore == nullptr)
    {
        return 0;
    }
    const NearestGround nearest =
        findNearestGround(world.groundStore->cells, world.game.kinds, record.z, record.x, kRadius, kTargetKindFlag, 0);
    // A map's own object found has no ground object of its own: the one the original makes for it is let go at once,
    // so the mark stays on nothing.
    if (GroundObject* object = nearest.object)
    {
        if (object->side == 0)
        {
            object->side =
                record.mode == 1 ? world.playerSide : static_cast<uint8_t>((world.playerSide == 1 ? 1 : 0) + 1);
        }
        object->flags |= kObjectMarked;
    }
    return 0;
}

} // namespace reborn::sim
