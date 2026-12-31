// sim's ground units that fire, on tables written here (.claude/docs/ai.md "A ground unit's fire"): the targets a fire
// channel takes, tracks and lets go; a combat unit's gun with its burst and reload, its launchers with the choice of
// one and the launch; a SAM site's launchers; what the file's version changes; the aim's limits; every platform.
#include "sim/Sensors.h"
#include "sim/Trail.h"
#include "sim/WeaponStore.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <cstdint>

using namespace reborn;
using namespace reborn::sim;
using core::fixed::Vector3i;
using core::fixed::Vector3s;
using Phase = ChannelTarget::Phase;

namespace
{
constexpr uint16_t kTargetFlags = 0x8 | 0x2; // the kind's flags of a target the radars see
constexpr uint16_t kLargeKind = 30;
constexpr uint16_t kUnitKind = 32;

enum : uint8_t
{
    kGunType,      // a combat unit with a gun
    kLauncherPair, // a combat unit with two launchers, the second's place 500 ahead, the first's 1000
    kSiteType,     // a search radar under a SAM site
    kTrackType,    // the site's track radar
    kLauncherType, // its launcher
};

enum : uint8_t
{
    kGun = 1, // weapon types
    kGuided = 2,
};

constexpr uint8_t kRadar = 0;   // the one radar type
constexpr int32_t kHold = 0x60; // its targets' hold time

GameData& testGame()
{
    static GameData* game = nullptr;

    if (game != nullptr)
    {
        return *game;
    }

    game = new GameData();

    GameData& g = *game;

    const auto kind = [&](uint16_t index, int16_t halfLength, uint16_t flags)
    {
        data::ObjectKind& k = g.kinds[index];

        k.hasShape = true;
        k.flags = flags;
        k.health = 50;
        k.halfLength = halfLength;
    };

    kind(kLargeKind, 2000, kTargetFlags);
    kind(kUnitKind, 100, 0x8);

    data::RadarTypeData& radar = g.groundUnits.radarTypes[kRadar];

    radar.flags = 0x12; // a radar, its warning's kind 2
    radar.targetSlots = 2;
    radar.searchRange = 3200000;
    radar.trackRange = 3200000;
    radar.fastest = 3000;
    radar.highest = 640000;
    radar.searchPeriod = 20;
    radar.holdTime = kHold;
    radar.beamCosine = 0x3000;
    radar.elevationSine = 0x4000;
    radar.handOffRange = 90;

    data::WeaponType& gun = g.weapons.types[kGun];

    gun.present = true;
    gun.kind = 0x100;
    gun.tail[0] = 1600; // the muzzle speed
    gun.tail[1] = 1500; // the far range

    data::WeaponType& guided = g.weapons.types[kGuided];

    guided.present = true;
    guided.kind = 0x400;
    guided.shotKind = 1400; // the range
    guided.tail[0] = 20;    // the shortest
    guided.tail[3] = 800;   // the mean speed
    guided.tail[4] = 1600;
    guided.flightTime = 400;
    guided.motor = 0;

    data::GroundUnitTables& t = g.groundUnits;

    t.mountTypes[0].reach = 40 | data::kMountGun;
    t.mountTypes[0].weaponType = kGun;
    t.mountTypes[0].rounds = 20;
    t.mountTypes[0].delay = 30;
    t.mountTypes[0].highestSine = 0x3F00;
    t.mountTypes[0].reloadTime = 40;
    t.mountTypes[1].reach = 40;
    t.mountTypes[1].weaponType = kGuided;
    t.mountTypes[1].rounds = 4;
    t.mountTypes[1].delay = 32;
    t.mountTypes[1].highestSine = 0x3F00;
    t.mountTypes[1].reloadTime = 100;

    const auto type = [&](uint8_t index, uint16_t classFlags, uint8_t sensor)
    {
        data::GroundUnitTypeData& d = t.types[index];

        d.kind = kUnitKind;
        d.classFlags = classFlags;
        d.sensor = sensor;
        d.system = 1;
        d.firstMount = static_cast<uint16_t>(t.mountCount);
        d.firstChannel = static_cast<uint16_t>(t.channelCount);
    };

    const auto mount = [&](uint8_t index, uint8_t mountType, int16_t x)
    {
        ++t.types[index].mountCount;

        data::UnitMountData& m = t.mounts[t.mountCount++];

        m.mountType = mountType;
        m.place = {x, 0, 0};
        m.radarType = kRadar;
    };

    const auto channel = [&](uint8_t index)
    {
        ++t.types[index].channelCount;
        t.channels[t.channelCount++] = kRadar;
    };

    type(kGunType, 1, kRadar);
    mount(kGunType, 0, 0);
    channel(kGunType);
    type(kLauncherPair, 1, kRadar);
    mount(kLauncherPair, 1, 1000);
    mount(kLauncherPair, 1, 500);
    channel(kLauncherPair);
    type(kSiteType, 4 | data::kGroundUnitSamSite, kRadar);
    type(kTrackType, 5, data::kNoRadarType);
    channel(kTrackType);
    type(kLauncherType, 2, data::kNoRadarType);
    mount(kLauncherType, 1, 0);

    return g;
}

// A target of the test's own.
class Mover final : public SimObject
{
};

// A world and its stores for one case, freed after it.
class TestWorld
{
public:
    explicit TestWorld(data::MissionVersion version = data::MissionVersion::FM10)
        : ground_(new GroundStore()), weapons_(new WeaponStore()), trails_(new TrailStore()),
          world_(new World(testGame()))
    {
        World& w = *world_;

        w.version = version;
        w.playerSide = 1;
        w.clock = 1000;
        ground_->reset(nullptr, &testGame().kinds, 3);
        w.groundStore = ground_;
        w.weaponStore = weapons_;
        w.trailStore = trails_;
    }

    ~TestWorld()
    {
        delete world_;
        delete trails_;
        delete weapons_;
        delete ground_;
    }

    TestWorld(const TestWorld&) = delete;
    TestWorld& operator=(const TestWorld&) = delete;

    World& world()
    {
        return *world_;
    }

private:
    GroundStore* ground_;
    WeaponStore* weapons_;
    TrailStore* trails_;
    World* world_;
};

// The unit of a record at (x, z), its nose along x (the last ground object; a SAM site is the one before it).
GroundObject& placeUnit(World& world, uint8_t type, int32_t x, int32_t z)
{
    data::UnitRecord r{};

    r.side = 2;
    r.type = type;
    r.x = x;
    r.z = z;
    CHECK(readUnitRecord(world, r));

    GroundObject& unit = world.groundObject(world.groundObjectCount() - 1);

    unit.pose.axes = core::fixed::identityAxes(); // (the test's game has no sines to turn them by)

    return unit;
}

// A still target of side 1 at (x, 1500, z), its nose along z, in the world.
void place(World& world, SimObject& object, int32_t x, int32_t z)
{
    object.side = 1;
    object.kind = kLargeKind;
    object.health = 50;
    object.flags = kTargetFlags | kObjectMovingParts;
    object.pose.axes = core::fixed::identityAxes();
    object.pose.axes.axis[0] = {0, 0, 0x4000};
    object.pose.axes.axis[2] = {-0x4000, 0, 0};
    object.pose.position = {x, 1500, z};
    world.objects.add(object);
}

// The messages sent since the last look: how many of a kind went to the object, the last one's argument.
struct Heard
{
    int32_t count = 0;
    int16_t arg = 0;
};

Heard heard(World& world, const SimObject& to, int16_t kind)
{
    Heard h;

    while (!world.messages.empty())
    {
        const Message m = world.messages.take();

        if (m.to == to.id && m.kind == kind)
        {
            ++h.count;
            h.arg = m.arg;
        }
    }

    return h;
}

void run(World& world, GroundObject& unit, int32_t steps)
{
    for (int32_t i = 0; i < steps; ++i)
    {
        unit.step(world);
        world.messages.clear();
        ++world.clock;
    }
}

int32_t shellsIn(const World& world)
{
    int32_t count = 0;

    for (SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        count += object->weapon() != nullptr && object->weapon()->shell() != nullptr ? 1 : 0;
    }

    return count;
}
} // namespace

TEST_CASE("unit fire: the targets a channel takes, tracks and lets go")
{
    TestWorld fixture;
    World& world = fixture.world();
    GroundObject& radar = placeUnit(world, kTrackType, 0, 0);
    UnitChannel& channel = world.unitChannel(radar.firstChannel);
    Mover first;
    Mover beside; // in the first one's direction
    Mover apart;  // 17 degrees off it, within the beam
    Mover third;

    place(world, first, 200000, 0);
    place(world, beside, 200000, 200);
    place(world, apart, 200000, 60000);
    place(world, third, 200000, -60000);

    CHECK(channel.engage(world, radar, first));
    CHECK(channel.targets[0].target.get() == &first);
    CHECK(channel.targets[0].tracked);
    CHECK(channel.targets[0].phase == Phase::Choose);
    CHECK_FALSE(channel.engage(world, radar, beside));

    const Heard emission = heard(world, beside, kMessageEmission);

    CHECK(emission.count == 1);
    CHECK(emission.arg == 2);
    CHECK(channel.engage(world, radar, apart));
    CHECK(channel.targets[1].target.get() == &apart);
    CHECK(channel.freePlace() == nullptr);
    CHECK_FALSE(channel.engage(world, radar, third));

    // The track at once, then every 32 steps: both seen, both told.
    channel.track(world, radar);
    CHECK(channel.countdown == 0x20);
    CHECK(channel.targets[0].seen == kHold);
    CHECK(channel.targets[1].seen == kHold);
    CHECK(heard(world, apart, kMessageLocked).count == 1);

    // Out of the beam it is held on for its time, 32 steps of it at each track.
    apart.pose.position.x = -200000;

    for (int32_t i = 0; i < 0x1F; ++i)
    {
        channel.track(world, radar);
    }

    CHECK(channel.targets[1].seen == kHold);
    channel.track(world, radar);
    CHECK(channel.targets[1].seen == kHold - 0x20);
    CHECK(channel.targets[1].tracked);

    for (int32_t i = 0; i < 2 * 0x20; ++i)
    {
        channel.track(world, radar);
    }

    CHECK(channel.targets[1].seen == 0);
    CHECK_FALSE(channel.targets[1].tracked);
    CHECK(channel.targets[0].tracked);

    // Let go, its shot is told that nothing guides it.
    world.messages.clear();
    channel.targets[0].shot.set(&third);
    channel.targets[0].clear(world);
    CHECK(heard(world, third, kMessageGuidanceLost).count == 1);
    CHECK_FALSE(channel.targets[0].used());
    CHECK(third.holds == 0);
    CHECK(first.holds == 0);
    channel.targets[1].clear(world);
}

TEST_CASE("unit fire: a gun's burst, its pause and its reload")
{
    TestWorld fixture;
    World& world = fixture.world();
    GroundObject& unit = placeUnit(world, kGunType, 0, 0);
    Mover target;

    place(world, target, 200000, 0);

    const ChannelTarget& held = world.unitChannel(unit.firstChannel).targets[0];
    UnitMount& gun = world.unitMount(unit.firstMount);

    // Step 1: found, taken, tracked, the gun chosen (its first try in 0x18 steps).
    run(world, unit, 1);
    REQUIRE(held.target.get() == &target);
    CHECK(held.phase == Phase::Fire);
    CHECK(held.mount == 0);
    CHECK(held.mountOwner == unit.id);
    CHECK(gun.target.get() == &target);
    CHECK(gun.countdown == 0x18);

    // Its countdown below 0 at step 26: a shell a step, 16 of them.
    run(world, unit, 24);
    CHECK(shellsIn(world) == 0);
    run(world, unit, 1);
    CHECK(shellsIn(world) == 1);
    CHECK((gun.antenna.bits & Antenna::kGunFiring) != 0);
    CHECK(gun.burst == 1);
    CHECK(gun.rounds == 20);
    run(world, unit, 15);
    CHECK(shellsIn(world) == 16);
    CHECK(gun.rounds == 4);
    CHECK(gun.burst == 0);
    CHECK(gun.countdown == 30);
    CHECK(held.phase == Phase::Flying);
    CHECK(held.timer == 30);

    // The pause over (step 72), the next search (step 85) frees it and takes the target anew: the gun fires from step
    // 110, its rounds run below 0 and it is full again 40 steps after the burst.
    run(world, unit, 84 - 41);
    CHECK(held.timer < 0);
    run(world, unit, 1);
    CHECK(held.phase == Phase::Fire);
    CHECK(held.timer == 0);
    run(world, unit, 40);
    CHECK(shellsIn(world) == 32);
    CHECK(gun.rounds == -12);
    REQUIRE(world.events.first() != nullptr);
    CHECK(world.events.first()->type() == EventType::MountReload);
    CHECK(world.groundStore->reloads[0].going);
    CHECK(world.events.firstDue() == world.clock - 1 + 40);
    world.clock += 39;
    world.events.runDue(world);
    CHECK(gun.rounds == 20);
    CHECK(gun.antenna.bits == Antenna::kMissiles);
    CHECK_FALSE(world.groundStore->reloads[0].going);
}

TEST_CASE("unit fire: a launcher chosen and its launch")
{
    TestWorld fixture;
    World& world = fixture.world();
    GroundObject& unit = placeUnit(world, kLauncherPair, 0, 0);
    Mover target;

    place(world, target, 256000, 0);

    const ChannelTarget& held = world.unitChannel(unit.firstChannel).targets[0];

    // The first launcher is the nearer one, yet the second is chosen: its place is taken off what the first's left.
    run(world, unit, 1);
    CHECK(held.phase == Phase::Fire);
    CHECK(held.mount == 1);
    CHECK(world.unitMount(unit.firstMount).ready());

    UnitMount& launcher = world.unitMount(unit.firstMount + size_t{1});

    CHECK_FALSE(launcher.ready());

    // Ready from clock 1025 on, it launches at the next clock of 16: 1040.
    run(world, unit, 1040 - 1001);
    CHECK(launcher.rounds == 4);
    CHECK(held.timer == 1040 - 1001);
    run(world, unit, 1);
    CHECK(launcher.rounds == 3);
    CHECK(launcher.antenna.bits == (Antenna::kMissiles ^ 0x10));
    CHECK(unit.launchDelay == 0x10);

    // Its next try: the time of flight at the mean speed and a 32nd of that speed.
    CHECK(launcher.countdown == launcher.distance / 800 + 25);
    CHECK(held.phase == Phase::Flying);
    CHECK(held.timer == launcher.countdown);
    REQUIRE(held.shot.get() != nullptr);
    REQUIRE(held.shot.get()->weapon() != nullptr);

    const GuidedBody* body = held.shot.get()->weapon()->guidedBody();

    REQUIRE(body != nullptr);
    CHECK(body->target.get() == &target);
    CHECK(body->owner.get() == &unit);
    REQUIRE(world.objects.first() != nullptr);
    CHECK(world.objects.first()->trail() != nullptr);

    // Corrected: the first, the nearer one.
    TestWorld corrected;

    corrected.world().corrections = {static_cast<uint32_t>(data::Correction::NearestMount)};

    GroundObject& same = placeUnit(corrected.world(), kLauncherPair, 0, 0);
    Mover aim;

    place(corrected.world(), aim, 256000, 0);
    run(corrected.world(), same, 1);
    CHECK(corrected.world().unitChannel(same.firstChannel).targets[0].mount == 0);

    // Beyond its range nothing leaves; after 0xA0 tries it waits.
    TestWorld other;
    World& far = other.world();
    GroundObject& second = placeUnit(far, kLauncherPair, 0, 0);
    Mover away;

    place(far, away, 400000, 0);
    away.pose.position.y = 32000;

    const ChannelTarget& tried = far.unitChannel(second.firstChannel).targets[0];

    run(far, second, 1 + 0xA0);
    CHECK(tried.phase == Phase::Fire);
    CHECK(tried.timer == 0xA0);
    run(far, second, 1);
    CHECK(tried.phase == Phase::Wait);
    CHECK(tried.shot.get() == nullptr);
}

TEST_CASE("unit fire: a SAM site's launchers")
{
    TestWorld fixture;
    World& world = fixture.world();

    placeUnit(world, kSiteType, 0, 0);

    GroundObject& site = world.groundObject(world.groundObjectCount() - 2);

    REQUIRE(site.unitClass == GroundClass::SamSite);

    GroundObject& radar = placeUnit(world, kTrackType, 5000, 0);
    GroundObject& farther = placeUnit(world, kLauncherType, 9000, 0);
    GroundObject& nearer = placeUnit(world, kLauncherType, 6000, 0);
    Mover target;

    place(world, target, 256000, 0);

    const ChannelTarget& held = world.unitChannel(radar.firstChannel).targets[0];

    // The launcher nearest the radar.
    run(world, site, 1);
    REQUIRE(site.launcherCount == 2);
    REQUIRE(held.target.get() == &target);
    REQUIRE(held.mount >= 0);
    CHECK(site.launchers[static_cast<size_t>(held.mount)] == &nearer);
    CHECK(held.mountOwner == site.id);

    // Gone before it fired: another one at the next step.
    nearer.flags &= ~kObjectAlive;
    run(world, site, 1);
    CHECK(held.phase == Phase::Choose);
    CHECK(held.mount == -1);
    CHECK(held.mountOwner == 0);
    run(world, site, 1);
    REQUIRE(held.mount >= 0);
    CHECK(site.launchers[static_cast<size_t>(held.mount)] == &farther);

    // Its launch, the radar its guide: chosen at clock 1002, ready from 1027 on, at 1040.
    UnitMount& launcher = world.unitMount(farther.firstMount);

    run(world, site, 1040 - 1003);
    CHECK(launcher.rounds == 4);
    run(world, site, 1);
    CHECK(launcher.rounds == 3);
    REQUIRE(held.shot.get() != nullptr);
    REQUIRE(held.shot.get()->weapon() != nullptr);
    REQUIRE(held.shot.get()->weapon()->guidedBody() != nullptr);
    CHECK(held.shot.get()->weapon()->guidedBody()->owner.get() == &radar);

    // The launcher stays on the target 49 steps more; the 50th frees it, the rest of the time waited without it.
    const int32_t flight = held.timer;

    run(world, site, 49);
    CHECK(held.phase == Phase::Flying);
    CHECK(held.timer == flight);
    CHECK_FALSE(launcher.ready());
    run(world, site, 1);
    CHECK(held.phase == Phase::Wait);
    CHECK(held.timer == flight - 0x30);
    CHECK(held.mount == -1);
    CHECK(launcher.ready());

    // Its radar gone: the target let go, the radar no longer its.
    radar.flags &= ~kObjectAlive;
    run(world, site, 1);
    CHECK_FALSE(held.used());
    CHECK(site.radars[0] == nullptr);
}

TEST_CASE("unit fire: another's mount, by the file's version")
{
    for (const data::MissionVersion version : {data::MissionVersion::FM12, data::MissionVersion::FM15})
    {
        const bool newest = version == data::MissionVersion::FM15;
        TestWorld fixture(version);
        World& world = fixture.world();
        GroundObject& unit = placeUnit(world, kGunType, 0, 0);
        Mover target;

        place(world, target, 200000, 0);

        UnitChannel& channel = world.unitChannel(unit.firstChannel);
        UnitMount& gun = world.unitMount(unit.firstMount);
        ChannelTarget& held = channel.targets[0];

        unit.sensor.countdown = 1000;
        channel.countdown = 1000;
        held.take(world, target);
        held.mount = 0;
        held.mountOwner = 0x123;
        held.phase = Phase::Wait;
        held.timer = 5;
        gun.giveTarget(&target);

        // From FM15 on it is left to the one that chose the mount; before, whoever steps counts it down.
        run(world, unit, 1);
        CHECK(held.timer == (newest ? 5 : 4));

        // No longer tracked: its place is free, the mount in the files before FM15 only.
        held.tracked = false;
        run(world, unit, 1);
        CHECK_FALSE(held.used());
        CHECK(gun.ready() == !newest);
        gun.giveTarget(nullptr);
        CHECK(target.holds == 0);
    }
}

TEST_CASE("unit fire: the aim kept off a side and out of a cone")
{
    TestWorld fixture;
    World& world = fixture.world();
    data::UnitMountData& gunPlace = testGame().groundUnits.mounts[testGame().groundUnits.types[kGunType].firstMount];
    data::UnitMountData& launcherPlace =
        testGame().groundUnits.mounts[testGame().groundUnits.types[kLauncherType].firstMount];
    GroundObject& unit = placeUnit(world, kGunType, 0, 0);
    GroundObject& rail = placeUnit(world, kLauncherType, 0, 0);
    UnitMount& gun = world.unitMount(unit.firstMount);
    UnitMount& launcher = world.unitMount(rail.firstMount);
    Mover target;

    place(world, target, 200000, 100000);
    gun.giveTarget(&target);
    launcher.giveTarget(&target);
    launcher.distance = 220000;

    Vector3s direction{};
    Vector3i muzzle{};

    CHECK(gun.aimGun(world, unit, direction, muzzle) > 3);
    CHECK(launcher.aimLauncher(world, rail, direction) == 220000 >> 13);
    CHECK(direction.z > 0x1000);

    // The target on the side it is kept off: the gun does not fire, the launcher points ahead.
    gunPlace.side = 1;
    launcherPlace.side = 1;
    CHECK(gun.aimGun(world, unit, direction, muzzle) == 0);
    launcher.aimLauncher(world, rail, direction);
    CHECK(direction.z == 0);
    CHECK(direction.x > 0x3FF0);
    gunPlace.side = -1;
    CHECK(gun.aimGun(world, unit, direction, muzzle) > 3);

    // A cone about the nose (its size the difference of two unit vectors: 1/2), the target in it: the gun does not
    // fire, the launcher is pushed out to its edge, dead ahead along the unit's third axis.
    gunPlace.side = 0;
    launcherPlace.side = 0;
    gunPlace.coneCosine = 0x2000;
    launcherPlace.coneCosine = 0x2000;
    CHECK(gun.aimGun(world, unit, direction, muzzle) == 0);
    target.pose.position = {200000, 0, 0};
    launcher.aimLauncher(world, rail, direction);

    // (0x4000, 0, 0x2000) made a unit vector.
    CHECK(direction.x > 14640);
    CHECK(direction.x < 14670);
    CHECK((direction.z < 0 ? -direction.z : direction.z) > 7315);
    CHECK((direction.z < 0 ? -direction.z : direction.z) < 7340);

    // A cone about the tail lets a target abeam by, yet not one dead ahead: twice a unit vector does not fit the
    // difference's 16 bits (the original's slip).
    gunPlace.coneCosine = -0x2000;
    CHECK(gun.aimGun(world, unit, direction, muzzle) == 0);
    world.corrections = {static_cast<uint32_t>(data::Correction::GunCone)};
    CHECK(gun.aimGun(world, unit, direction, muzzle) > 3);
    target.pose.position = {-200000, 0, 0}; // in the cone
    CHECK(gun.aimGun(world, unit, direction, muzzle) == 0);
    world.corrections = {};
    target.pose.position = {0, 0, 200000};
    CHECK(gun.aimGun(world, unit, direction, muzzle) > 3);
    gunPlace.coneCosine = 0;
    launcherPlace.coneCosine = 0;
    gun.giveTarget(nullptr);
    launcher.giveTarget(nullptr);
}

TEST_CASE("unit fire: a channel's antenna with two targets looks at the first, corrected between them")
{
    TestWorld fixture;
    World& world = fixture.world();
    GroundObject& unit = placeUnit(world, kGunType, 0, 0);
    Mover first;
    Mover second;

    place(world, first, 200000, 0);
    place(world, second, 160000, 120000); // 37 degrees aside

    UnitChannel& channel = world.unitChannel(unit.firstChannel);

    channel.targets[0].take(world, first);

    Vector3s direction{};

    REQUIRE(channel.aim(unit, direction, true));
    CHECK(direction.x > 0x3FF0); // one alone
    channel.targets[1].take(world, second);
    REQUIRE(channel.aim(unit, direction));
    CHECK(direction.x > 0x3FF0);
    CHECK(direction.z < 0x10);
    REQUIRE(channel.aim(unit, direction, true));
    CHECK(direction.x > 15900); // 12 degrees: the second weighs half
    CHECK(direction.x < 16100);
    CHECK(direction.z > 3300);
    CHECK(direction.z < 3600);

    // More than 60 degrees aside: the first alone.
    second.pose.position = {50000, 1500, 200000};
    REQUIRE(channel.aim(unit, direction, true));
    CHECK(direction.x > 0x3FF0);
    channel.targets[0].clear(world);
    channel.targets[1].clear(world);
}

TEST_CASE("unit fire: a channel with two targets takes a third by where its antenna looks, corrected between them")
{
    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        TestWorld fixture;
        World& world = fixture.world();

        world.corrections = {corrected ? static_cast<uint32_t>(data::Correction::AntennaAim) : 0u};

        GroundObject& radar = placeUnit(world, kTrackType, 0, 0);
        UnitChannel& channel = world.unitChannel(radar.firstChannel);

        channel.slots = 3;

        Mover first;
        Mover second; // 37 degrees aside: the antenna between them looks 12 degrees aside
        Mover wide;   // 48 degrees aside: out of the beam about the first one, within it about where the antenna looks

        place(world, first, 200000, 0);
        place(world, second, 160000, 120000);
        place(world, wide, 133826, 148629);
        REQUIRE(channel.engage(world, radar, first));
        REQUIRE(channel.engage(world, radar, second));
        CHECK(channel.engage(world, radar, wide) == corrected);
    }
}

TEST_CASE("unit fire: a target's claim goes with its attacker, its end past 65535 steps")
{
    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        TestWorld fixture;
        World& world = fixture.world();

        world.corrections = {corrected ? static_cast<uint32_t>(data::Correction::GroundClaim) : 0u};
        world.clock = 0x10000 + 1000;

        GroundObject& unit = placeUnit(world, kGunType, 0, 0);

        unit.flags |= kObjectTarget;

        Mover attacker;

        place(world, attacker, 100000, 0);
        unit.claim(world, attacker);
        CHECK(unit.claimEnd == -1);
        world.clock += TargetClaim::kPeriod;
        world.events.runDue(world);
        CHECK(unit.claimEnd == -1);

        // Let go with 500 steps to hold: the original's 16 bits against the whole clock are long past.
        unit.releaseClaim(world, 500);
        world.clock += TargetClaim::kPeriod;
        world.events.runDue(world);
        CHECK((unit.claimEnd != 0) == corrected);

        for (int32_t n = 0; n < 500; ++n)
        {
            ++world.clock;
            world.events.runDue(world);
        }

        CHECK(unit.claimEnd == 0);
    }
}
