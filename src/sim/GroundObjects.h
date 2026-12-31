// The mission's ground objects and units (.claude/docs/sim.md "Ground objects and units"): a ground object placed
// from its unit record in its map cell, a ground unit of a type of FSIM.LBB by its class (a combat unit, a launcher, a
// radar of four kinds, a SAM site over a system's radars and launchers) with its sensor, fire channels and weapon
// mounts (sim/UnitFire.h), their steps (sim/GroundUnitSteps.cpp); the target marks (.claude/docs/sim.md "The mission's
// targets, hits and craters").
#pragma once

#include "data/GroundUnitTypes.h"
#include "data/Mission.h"
#include "sim/Events.h"
#include "sim/MapCells.h"
#include "sim/ObjectHold.h"
#include "sim/SimObject.h"
#include "sim/UnitFire.h"

#include <array>
#include <cstddef>

namespace reborn::sim
{

// What a ground object is: a plain one (a building, a static object of the mission) or a unit of a class.
enum class GroundClass : uint8_t
{
    Object,
    Combat,            // a sensor, weapon mounts and fire channels: the guns, the short-range SAMs, every ship
    Launcher,          // a mount
    LauncherRadar,     // a fire channel and a mount
    SearchRadar,       // a sensor (its SAM site searches with it)
    TrackRadar,        // a fire channel
    SearchTrackRadar,  // a fire channel and a sensor
    EarlyWarningRadar, // a sensor whose search is its step
    SamSite,           // no kind, no health: links the radars and launchers of its system and directs them
    Remote,            // another computer's unit in a network game: its own computer steps it (network.md)
};

// A search radar or sight.
struct UnitSensor
{
    uint8_t type = data::kNoRadarType; // its radar type
    int32_t countdown = 0;             // steps to the next search
    Antenna antenna{};
};

class GroundObject final : public SimObject
{
public:
    // A passing ground object let go by the last that held it: its cell's entry gets its health back and has no object.
    void released() override;
    // The 1/16 s step of a unit (a plain ground object takes none): sim.md "Ground objects and units".
    StepResult step(World& world) override;

    GroundObject* groundObject() override
    {
        return this;
    }

    const GroundObject* groundObject() const override
    {
        return this;
    }

    bool isUnit() const
    {
        return unitClass != GroundClass::Object;
    }

    // The class has a sensor, fire channels, weapon mounts, a launch delay (what the trace's unit fields hold).
    bool hasSensor() const;

    // A unit with a fire channel guides by itself: it answers with itself.
    SimObject* radarTarget(World&) override
    {
        const bool guides = unitClass == GroundClass::Combat || unitClass == GroundClass::LauncherRadar ||
                            unitClass == GroundClass::TrackRadar || unitClass == GroundClass::SearchTrackRadar;

        return guides ? this : nullptr;
    }

    bool hasLaunchDelay() const
    {
        return unitClass == GroundClass::Combat || unitClass == GroundClass::SamSite;
    }

    // An attacker's claim on it as its target (.claude/docs/ai.md "A ground target's claim"): when it has none, marked
    // claimed with no end and its event made, every 0x40 steps, which frees it once it is no target or the attacker
    // has left the world (`attacker` is the one named: the answer to an attacker on the ground names the object
    // itself, the original's slip). With no room for the event (this code's limit) it stays claimed.
    void claim(World& world, SimObject& attacker);
    // A claim with no end let go after `hold` steps: its end the clock's low 16 bits on by it (0 or -1 there: 1).
    void releaseClaim(World& world, int16_t hold);

    // Its record as read (the original writes it back into a flight saved as a mission; this program saves none).
    data::UnitRecord record{};
    int32_t heading = 0; // the record's (14 bits a turn)
    // An attacker's claim on it: 0 free, -1 claimed with no end yet, else the clock's low 16 bits it ends at.
    int16_t claimEnd = 0;
    // Its entry in its map cell (-1: none).
    uint16_t cellZ = 0;
    uint16_t cellX = 0;
    int32_t cellIndex = -1;
    // A passing ground object (GroundStore::passing), a map's own object while something holds it: the cells its entry
    // is in (null: an object of the mission, or a free slot).
    MapCells* borrowedFrom = nullptr;

    // A unit.
    GroundClass unitClass = GroundClass::Object;
    uint8_t type = 0;       // its ground unit type
    int32_t skill = 0;      // the record's skill as the load drew and held it (0 for a combat unit)
    int32_t skillDelay = 0; // skill << 5: added to a mount's countdown after a launch or a burst
    UnitSensor sensor{};
    // Its fire channels and mounts in the world's lists (World::unitChannel, World::unitMount).
    uint16_t firstChannel = 0;
    uint16_t channelCount = 0;
    uint16_t firstMount = 0;
    uint16_t mountCount = 0;
    int32_t launchDelay = 0; // a combat unit's or a SAM site's: steps to its next launch (counted down to -1)

    // A SAM site.
    bool linked = false;
    GroundObject* searchRadar = nullptr;
    std::array<GroundObject*, 6> radars{};
    int32_t radarCount = 0;
    std::array<GroundObject*, 12> launchers{};
    int32_t launcherCount = 0;

private:
    StepResult combatStep(World& world);
    StepResult samSiteStep(World& world);
    // The search's contacts: those that are no channel's target yet each given to one, by chance.
    void combatScan(World& world);
    void samSiteScan(World& world);
    // The channel a contact at `distance` (>> 15) goes to; null: none.
    UnitChannel* channelFor(World& world, int32_t distance);
    // A combat unit's mount for its channel's target; false: none ready.
    bool chooseMount(World& world, uint8_t radarType, ChannelTarget& target);
    // The target's place emptied, its mount or launcher free again when this one chose it or the file is older than
    // `sharedBefore`.
    void freeTarget(World& world, ChannelTarget& target, data::MissionVersion sharedBefore);
    void combatTargetStep(World& world, const UnitChannel& channel, ChannelTarget& target);
    // A SAM site's targets, one after another; a radar no longer in the world is let go, its places emptied.
    template <typename Visit>
    void eachSiteTarget(World& world, Visit visit);
    void siteTargetStep(World& world, GroundObject& radar, ChannelTarget& target);
    bool chooseLauncher(World& world, const GroundObject& radar, ChannelTarget& target);
    void link(World& world);
};

// A claim's event (GroundObject::claim): run every 0x40 steps while its target is one (kObjectTarget) and its attacker
// in the world: a claim with no end is run again in 0x40 steps, one with an end when it is still to come (the clock
// against its 16 bits, as the original reads it); else the claim is gone and both are let go.
class TargetClaim final : public Event
{
public:
    static constexpr uint32_t kPeriod = 0x40;

    uint32_t run(World& world) override;

    EventType type() const override
    {
        return EventType::TargetClaim;
    }

    ObjectHold attacker;
    ObjectHold target;  // its ground object
    bool going = false; // false: the slot is free
};

// The ground objects of one flight, their units' fire channels and weapon mounts, and the map's cells they are in:
// this code's lists, apart from the world (from the host's memory: LoadOptions::groundStore; about 4.5 MB, most of it
// the map's cells).
struct GroundStore
{
    // This code's limits (the game's files at most: 843 ground objects, 216 fire channels, 366 weapon mounts).
    static constexpr size_t kMaxObjects = 2048;
    static constexpr size_t kMaxChannels = 1024;
    static constexpr size_t kMaxMounts = 2048;
    // The map's own objects held at once: one of a query's, the aim point's, a missile's target, each destruction's.
    static constexpr size_t kMaxPassing = 1024;
    // The reloads waited for at once (a gun fires on while it waits and asks for another).
    static constexpr size_t kMaxReloads = 1024;
    // The claims on ground targets at once (one an object at most).
    static constexpr size_t kMaxClaims = 1024;

    // A new flight over the map's blocks of `files` (MapCells::reset): every list empty.
    void reset(MapFiles* files, const data::ObjectKindTable* kinds, int32_t objectDetail);
    // A new ground object (null when the list is full); `count` channels or mounts in a row, the first's index (false
    // when full).
    GroundObject* newObject();
    bool newChannels(size_t count, uint16_t& first);
    bool newMounts(size_t count, uint16_t& first);
    // A free passing ground object's slot (counted in passingNotMade when none is).
    GroundObject* newPassing();

    MapCells cells;
    std::array<GroundObject, kMaxObjects> objects;
    size_t objectCount = 0;
    std::array<UnitChannel, kMaxChannels> channels;
    size_t channelCount = 0;
    std::array<UnitMount, kMaxMounts> mounts;
    size_t mountCount = 0;
    // The map's own objects while something holds them (holdGroundObject, heldGroundObject): a slot is used again once
    // its object is let go; those before passingCount have been used.
    std::array<GroundObject, kMaxPassing> passing;
    size_t passingCount = 0;
    uint32_t passingNotMade = 0;
    std::array<MountReload, kMaxReloads> reloads;
    uint32_t reloadsNotMade = 0;
    std::array<TargetClaim, kMaxClaims> claims;
    uint32_t claimsNotMade = 0;
    bool full = false; // an object, channel or mount found no room (the load fails)
};

// A unit record read as the load reads it (World::load): a wreck, a static object or a unit of its type's class,
// each added in the file's order (its id) and into its map cell. False when this code's lists are full or the world
// has no ground store.
bool readUnitRecord(World& world, const data::UnitRecord& record);

// The ground object of the nearest one found, for a counted reference that takes it at once (sim/ObjectHold.h): its
// own, or for a map's own object the passing ground object made of its entry (as holdGroundObject's, held by nothing
// yet). Null for none found, or with every slot held (this code's limit).
GroundObject* heldGroundObject(World& world, const NearestGround& nearest);

// A unit's sensor made (GroundSensor_init): its radar type, its antenna at rest at the clock, its first search at once
// in the FM10 files, else after its radar type's search period and a draw of 0x50 (the simulation's generator).
void initSensor(World& world, UnitSensor& sensor, uint8_t radarType);

// A ground object into the world (ObjectList::add for an object on the ground): alive, its map cell's entry made or
// moved (GroundObject_updateCell), then onto its list.
void addGroundObject(World& world, GroundObject& object);

// A still object another computer tells of (a network game), of `kind` at `position` turned by `heading`: into the
// world and its map cell. Nothing when this code's list is full or the world has no ground store.
void addStillObject(World& world, uint16_t kind, const core::fixed::Vector3i& position, int16_t heading, uint8_t side);

// GroundObject_updateCell: the entry of its cell at its place (a new one in the cell its position falls in, the old
// one removed when it moved to another cell), the entry's heading, kind and health its own; the object on its kind's
// height, its flags' low 11 bits the kind's.
void updateCell(World& world, GroundObject& object);

// The entry taken out of the object's map cell (GroundObject_leaveCell: a destroyed object without a wreck).
void leaveCell(World& world, GroundObject& object);
// The entry stays without the object, which still knows it (GroundObject_detachCell).
void detachCell(World& world, GroundObject& object);

// The ground object of the query's entry, held until releaseGroundObject: the mission's own, or for a map's object
// without one a passing ground object made of the entry (side 0, no id, in no list, its health the entry's, its axes
// as the original leaves them: turned by the heading, then back by it once from FM15 on and twice below) and tied to
// it. Null when every slot is held (this code's limit).
GroundObject* holdGroundObject(World& world, const GroundQuery& query);
// Held once more by something else; let go (SimObject::holds, ObjectHold's count too): a passing ground object nothing
// holds any more leaves its health in its entry and is gone (GroundObject::released).
void holdGroundObject(GroundObject& object);
void releaseGroundObject(GroundObject& object);

// A target mark (record 0xC): 3 steps after the load the nearest ground object with the target flag within 96,000 of
// its point is marked (0x40000) and given a side if it had none.
class TargetMark final : public Event
{
public:
    static constexpr uint32_t kDelay = 3;
    static constexpr int32_t kRadius = 96000;

    uint32_t run(World& world) override;

    EventType type() const override
    {
        return EventType::TargetMark;
    }

    data::TargetMarkRecord record{};
};

} // namespace reborn::sim
