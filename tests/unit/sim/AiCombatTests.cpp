// sim's AI aircraft that fight, on tables written here (.claude/docs/ai.md): the target it finds and the attackers it
// answers, its radar's mode, the lock and the guided body it launches, the gun, the air combat and its flight's share
// of it, the orders and a member free again, a missile evaded, what the player tells and is told; every platform. The
// original's own routines over random states: tests/unit/fsimcode/AiCombatOriginalTests.cpp (Windows x86); its flights
// against the references: the sim-* tests.
#include "sim/AiAircraft.h"
#include "sim/Effect.h"
#include "sim/GuidedBody.h"
#include "sim/Sensors.h"
#include "sim/Trail.h"
#include "sim/WeaponStore.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>

using namespace reborn;
using namespace reborn::sim;
using core::fixed::Vector3i;
using core::fixed::Vector3s;
using data::MissionVersion;

namespace
{
enum : uint8_t
{
    kFighter,      // a radar of the second kind
    kLarge,        // a large aircraft without a radar or weapons
    kFirstFighter, // a radar of the first kind, its near mode the third
};

enum : int8_t
{
    kGun = 1, // weapon types
    kLong = 2,
    kShort = 3,
    kDrop = 4,
};

constexpr int32_t kHeight = 100000;
constexpr uint32_t kSeen = uint32_t{kObjectSeenByRadar} | kObjectTarget | kObjectAircraft | kObjectMovingParts;
constexpr uint32_t kIntercept = 0x8; // its group's task

GameData& testGame()
{
    static GameData* game = nullptr;

    if (game != nullptr)
    {
        return *game;
    }

    game = new GameData();

    data::SimTables& t = game->tables;

    t.aircraftTypes[kFighter].flags = 0x4;
    t.aircraftTypes[kFighter].stationCount = 3;
    t.aircraftTypes[kFighter].ai.radarKind = 0x1001;
    t.aircraftTypes[kFighter].ai.cornerSpeed = 500;
    t.aircraftTypes[kLarge].flags = 0x1;
    t.aircraftTypes[kFirstFighter] = t.aircraftTypes[kFighter];
    t.aircraftTypes[kFirstFighter].flags = 0x205;
    t.aircraftTypes[kFirstFighter].ai.radarKind = 0x2001;
    t.aiRadarModes.fill({16, 0x2000, 0x1000, 3000, 2000});

    const auto weapon = [&](int8_t slot, uint32_t kind, int16_t shotKind, const std::array<int16_t, 5>& tail)
    {
        data::WeaponType& w = game->weapons.types[static_cast<size_t>(slot)];

        w.present = true;
        w.kind = kind;
        w.shotKind = shotKind;
        w.tail = tail;
        w.motor = 0;

        data::WeaponTypeData& store = t.weaponTypes[static_cast<size_t>(slot)];

        store.present = true;
        store.kind = kind;
        store.shotKind = shotKind;
    };

    weapon(kGun, 0x101, 0, {1600, 1500, 0, 0, 0});                // its muzzle speed, its far range
    weapon(kLong, 0x410, 1400, {20, 0x1000, 0x1000, 1000, 1600}); // its range; the seeker's cone, the mean speed
    weapon(kShort, 0x410, 800, {20, 0x1000, 0x1000, 800, 1600});
    weapon(kDrop, 0x200, 0, {0, 0, 0, 0, 0});

    return *game;
}

// A world and its stores for one case, freed after it.
class Sky
{
public:
    explicit Sky(MissionVersion version = MissionVersion::FM15)
        : ai_(new AiStore()), weapons_(new WeaponStore()), trails_(new TrailStore()), world_(new World(testGame()))
    {
        ai_->reset();

        for (Waypoint& point : points_)
        {
            point.position = {4000000, kHeight, 0};
        }

        world_->version = version;
        world_->clock = 1001;
        world_->aiStore = ai_;
        world_->weaponStore = weapons_;
        world_->trailStore = trails_;
    }

    ~Sky()
    {
        delete world_;
        delete trails_;
        delete weapons_;
        delete ai_;
    }

    Sky(const Sky&) = delete;
    Sky& operator=(const Sky&) = delete;

    World& world()
    {
        return *world_;
    }

    // An aircraft of the side at (x, z), its nose along x, a gun and two guided bodies; its route far ahead.
    AiAircraft& add(uint8_t side, int32_t x, int32_t z = 0, uint8_t type = kFighter)
    {
        AiAircraft& a = *world_->newAiAircraft();

        a.typeIndex = type;
        a.side = side;
        a.flags = kSeen;
        a.health = 50;
        a.fuel = 1000;
        a.speed = 400;
        a.pose.axes = core::fixed::identityAxes();
        a.pose.position = {x, kHeight, z};
        a.waypointCount = 3;
        a.waypoint = 1;
        a.route = points_.data();
        a.phase = 1;
        a.modeStep = 1;
        a.turnStep = 1;

        if (type != kLarge)
        {
            a.stations.station[0] = {kGun, 100};
            a.stations.station[1] = {kLong, 2};
            a.stations.station[2] = {kShort, 2};
        }

        world_->objects.add(a);

        return a;
    }

    // A guided body going for `at`, `x` ahead of it.
    GuidedBody& launchedAt(AiAircraft& at, int32_t x)
    {
        GuidedBody& body = *world_->newGuidedBody();

        body.flags = kObjectWeapon | kObjectMovingParts;
        body.pose.axes = core::fixed::identityAxes();
        body.pose.position = at.pose.position;
        body.pose.position.x += x;
        body.target.set(&at);
        world_->objects.add(body);

        return body;
    }

private:
    AiStore* ai_;
    WeaponStore* weapons_;
    TrailStore* trails_;
    World* world_;
    std::array<Waypoint, 3> points_{};
};

// Three of side 1 in formation, 200 m apart, the first leading.
std::array<AiAircraft*, 3> flightOfThree(Sky& sky)
{
    std::array<AiAircraft*, 3> flight{&sky.add(1, 0, 0), &sky.add(1, 0, 6400), &sky.add(1, 0, 12800)};

    for (size_t n = 1; n < flight.size(); ++n)
    {
        flight[n]->leader = flight[n - 1];
        flight[n]->flightFlags = kFlightCanLead | kFlightJoined;
        flight[n]->mode = kAiFormation;
    }

    flight[0]->flightFlags = kFlightCanLead;
    flight[0]->tailId = static_cast<int16_t>(flight[2]->id);

    return flight;
}

// The messages sent since the last look: how many of a kind went to the object, the last one's sender and argument.
struct Heard
{
    int32_t count = 0;
    uint16_t from = 0;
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
            h.from = m.from;
            h.arg = m.arg;
        }
    }

    return h;
}
} // namespace

TEST_CASE("AI combat: a weapon chosen: by its type, else its family; the family's of the largest range")
{
    const data::SimTables& tables = testGame().tables;
    Stations s;

    s.station[0] = {kGun, 10};
    s.station[1] = {kShort, 1};
    s.station[2] = {kLong, 1};
    CHECK(s.chooseBest(Stations::kFamilyAtAircraft, 3, tables));
    CHECK(s.selectedWeapon == kLong);
    CHECK(s.selectedStation == 2);

    // The empty one is none; without any of the family the choice stays.
    s.station[2].count = 0;
    CHECK(s.chooseBest(Stations::kFamilyAtAircraft, 3, tables));
    CHECK(s.selectedWeapon == kShort);
    CHECK_FALSE(s.chooseBest(Stations::kFamilyAtRadars, 3, tables));
    CHECK(s.selectedWeapon == kShort);

    // Asked for the long one, the other of its family; for none, none is chosen.
    CHECK(s.choose(kLong, 3, tables));
    CHECK(s.selectedWeapon == kShort);
    CHECK_FALSE(s.choose(-1, 3, tables));
    CHECK(s.selectedWeapon == -1);
}

TEST_CASE("AI combat: the search: the nearest enemy no member has, within its task's reach")
{
    Sky sky(MissionVersion::FM10);
    World& world = sky.world();
    const auto flight = flightOfThree(sky);
    AiAircraft& a = *flight[0];
    AiAircraft& far = sky.add(2, 700000);
    AiAircraft& near = sky.add(2, 500000);

    sky.add(1, 10000); // (its own side's)
    CHECK(a.findTarget(world, nullptr, 0) == &near);
    flight[2]->targetId = near.id;
    CHECK(a.findTarget(world, nullptr, 0) == &far);

    // 25 km the farthest; for a group that intercepts 70 km without its side's contacts. Below 15 m never.
    far.pose.position.x = 900000;
    CHECK(a.findTarget(world, nullptr, 0) == nullptr);
    a.taskMask = kIntercept;
    CHECK(a.findTarget(world, nullptr, 0) == &far);
    far.pose.position.x = 2250000;
    CHECK(a.findTarget(world, nullptr, 0) == nullptr);
    far.pose.position = {900000, 0x1DF, 0};
    CHECK(a.findTarget(world, nullptr, 0) == nullptr);

    // Just hit: 10 km.
    far.pose.position = {310000, kHeight, 0};
    CHECK(a.findTarget(world, nullptr, kMessageDamaged) == &far);
    far.pose.position.x = 330000;
    CHECK(a.findTarget(world, nullptr, kMessageDamaged) == nullptr);
}

TEST_CASE("AI combat: the search behind: 15 km, from FM12 on hardly at all")
{
    Sky sky(MissionVersion::FM11);
    World& world = sky.world();
    AiAircraft& a = sky.add(1, 0);
    AiAircraft& behind = sky.add(2, -470000);

    CHECK(a.findTarget(world, nullptr, 0) == &behind);
    behind.pose.position.x = -490000;
    CHECK(a.findTarget(world, nullptr, 0) == nullptr);

    // The radar mode's range (a distance >> 8) taken as a distance: the original's slip.
    world.version = MissionVersion::FM12;
    behind.pose.position.x = -470000;
    CHECK(a.findTarget(world, nullptr, 0) == nullptr);
    behind.pose.position.x = -2900;
    CHECK(a.findTarget(world, nullptr, 0) == &behind);

    // Corrected: 3,000 of them 768,000.
    world.corrections = {static_cast<uint32_t>(data::Correction::SearchReach)};
    behind.pose.position.x = -760000;
    CHECK(a.findTarget(world, nullptr, 0) == &behind);
    behind.pose.position.x = -780000;
    CHECK(a.findTarget(world, nullptr, 0) == nullptr);
    world.corrections = {};

    // Its side's contacts: all round.
    world.contacts.forSide(world, 1).count = 1;
    behind.pose.position.x = -470000;
    CHECK(a.findTarget(world, nullptr, 0) == &behind);
}

TEST_CASE("AI combat: an attacker answered: near enough behind, farther handed on or the player, ordered always")
{
    Sky sky;
    World& world = sky.world();
    AiAircraft& a = sky.add(1, 0);
    AiAircraft& attacker = sky.add(2, -380000);

    CHECK(a.findTarget(world, &attacker, kMessageLocked) == &attacker);
    CHECK(a.findTarget(world, &attacker, kMessageTracked) == nullptr);
    attacker.pose.position.x = -390000;
    CHECK(a.findTarget(world, &attacker, kMessageLocked) == nullptr);
    CHECK(a.findTarget(world, &attacker, kMessageHandedOn) == &attacker);
    attacker.flags |= kObjectPlayer;
    CHECK(a.findTarget(world, &attacker, kMessageLocked) == &attacker);
    attacker.flags &= ~uint32_t{kObjectPlayer};

    // Dead ahead 16 km are added: only an order takes it.
    attacker.pose.position.x = 20000;
    CHECK(a.findTarget(world, &attacker, kMessageLocked) == nullptr);
    CHECK(a.findTarget(world, &attacker, kMessageAttack) == &attacker);
}

TEST_CASE("AI combat: the radar's mode by its kind, the range and the file's version")
{
    Sky sky(MissionVersion::FM10);
    World& world = sky.world();
    AiAircraft& second = sky.add(1, 0);
    AiAircraft& first = sky.add(1, 0, 0, kFirstFighter);
    AiAircraft& large = sky.add(1, 0, 0, kLarge);
    AiAircraft& at = sky.add(2, 320000);

    const auto mode = [&](AiAircraft& a)
    {
        CHECK(a.findTarget(world, &at, kMessageAttack) == &at);
        return a.radarMode;
    };

    CHECK(mode(second) == 4);
    CHECK(mode(first) == 3);
    CHECK(mode(large) == 5);
    at.pose.position.x = 320100;
    CHECK(mode(second) == 2);
    CHECK(mode(first) == 2);
    world.version = MissionVersion::FM12;
    CHECK(mode(second) == 1);
    CHECK(mode(first) == 0);
}

TEST_CASE("AI combat: the lock, then the guided body that reaches launched, its time of flight waited")
{
    // Nose to nose 401 off: (range / 4) x 4, both reach, the shorter one goes: 401 x 256 / (800 - 150) steps. The same
    // way as its target flies: (range / 4) x 2, only the longer: 401 x 256 / (1000 - 150).
    for (const bool facing : {true, false})
    {
        INFO("nose to nose ", facing);

        Sky sky;
        World& world = sky.world();
        AiAircraft& a = sky.add(1, 0);
        AiAircraft& at = sky.add(2, 102400);

        if (facing)
        {
            at.pose.axes.axis[0] = {-0x4000, 0, 0};
            at.pose.axes.axis[2] = {0, 0, -0x4000};
        }

        a.target.set(&at);
        REQUIRE(a.chooseGuided(world));
        a.measureAspect(at);
        a.rangeRate = 0;
        REQUIRE(a.targetRange == 401);

        // Locked at the first look (the best pilot always), the target told at each one after.
        a.lockAndLaunch(world);
        CHECK(a.lockTime == 1);
        CHECK(a.radarIn == 16);
        CHECK(world.messages.empty());
        a.lockAndLaunch(world);
        CHECK(a.radarIn == 15);
        CHECK(a.lockTime == 1);
        a.radarIn = 0;
        a.lockAndLaunch(world);
        CHECK(a.lockTime == 25);

        const Heard locked = heard(world, at, kMessageLocked);

        CHECK(locked.count == 1);
        CHECK(locked.from == a.id);
        CHECK(locked.arg == 1);
        CHECK(a.missileTime == 0);

        const size_t before = world.objects.count();

        a.radarIn = 0;
        a.lockAndLaunch(world);
        CHECK(a.lockTime == 49);
        CHECK(a.missileTime == (facing ? 157 : 120));
        CHECK(a.stations.station[1].count == (facing ? 2 : 1));
        CHECK(a.stations.station[2].count == (facing ? 1 : 2));
        CHECK(world.objects.count() == before + 2); // it and its trail

        // One on its way: no other.
        a.radarIn = 0;
        a.lockAndLaunch(world);
        CHECK(world.objects.count() == before + 2);
    }
}

TEST_CASE("AI combat: painted beyond the track's range, the lock lost with a target too slow")
{
    Sky sky;
    World& world = sky.world();
    AiAircraft& a = sky.add(1, 0);
    AiAircraft& at = sky.add(2, 2500 * 256);

    a.target.set(&at);
    REQUIRE(a.chooseGuided(world));
    a.targetCos = 0x4000;
    a.targetRange = 2500;
    a.lockAndLaunch(world);
    CHECK(a.lockTime == 0);
    CHECK(heard(world, at, kMessageSearched).count == 1);

    // Known to its side already: not again.
    at.reportedTo = 1u << 1;
    a.radarIn = 0;
    a.lockAndLaunch(world);
    CHECK(world.messages.empty());
    a.targetRange = 1500;
    a.radarIn = 0;
    a.lockAndLaunch(world);
    CHECK(a.lockTime == 1);
    at.speed = 0x27;
    a.radarIn = 0;
    a.lockAndLaunch(world);
    CHECK(a.lockTime == 0);
    CHECK(heard(world, at, kMessageGuidanceLost).count == 1);
}

TEST_CASE("AI combat: the gun: a shell every fourth step, the lock told every 32nd")
{
    Sky sky;
    World& world = sky.world();
    AiAircraft& a = sky.add(1, 0);
    AiAircraft& at = sky.add(2, 20000);

    a.target.set(&at);

    const size_t before = world.objects.count();

    for (uint32_t clock = 32; clock < 64; ++clock)
    {
        world.clock = clock;
        a.fireGun(world);
    }

    CHECK(world.objects.count() == before + 8);
    CHECK(heard(world, at, kMessageLocked).count == 1);
    CHECK(a.stations.station[0].count == 100); // (never counted)
    CHECK(a.missileTime == 2);
}

TEST_CASE("AI combat: a target found is taken, in a flight offered from its tail to one with a guided body")
{
    {
        Sky sky;
        AiAircraft& a = sky.add(1, 0);
        AiAircraft& at = sky.add(2, 300000);

        a.mode = kAiAirCombat;
        CHECK(a.modeAirCombat(sky.world()) == 0);
        CHECK(a.phase == kCombatBegin);
        CHECK(a.target.get() == &at);
        CHECK(a.searchIn == 0xA0);
        CHECK(a.modeAirCombat(sky.world()) == 0);
        CHECK(a.phase == kCombatFight);
        CHECK(a.targetId == at.id);
    }

    Sky sky;
    World& world = sky.world();
    const auto flight = flightOfThree(sky);
    AiAircraft& at = sky.add(2, 300000);
    AiAircraft& top = *flight[0];

    top.mode = kAiAirCombat;
    CHECK(top.modeAirCombat(world) == 0);

    Heard order = heard(world, *flight[2], kMessageAttack);

    CHECK(order.count == 1);
    CHECK(order.arg == static_cast<int16_t>(at.id));
    CHECK(top.phase == kCombatRoute);

    // The tail without one: the member before it; nobody else: itself, from FM11 on alone.
    flight[2]->stations = {};
    top.searchIn = 0;
    top.modeAirCombat(world);
    CHECK(heard(world, *flight[1], kMessageAttack).count == 1);
    flight[1]->stations = {};
    world.version = MissionVersion::FM10;
    top.searchIn = 0;
    top.modeAirCombat(world);
    CHECK(top.target.get() == nullptr);
    CHECK(world.messages.empty());
    world.version = MissionVersion::FM11;
    top.searchIn = 0;
    top.modeAirCombat(world);
    CHECK(top.target.get() == &at);
    CHECK(top.phase == kCombatBegin);
}

TEST_CASE("AI combat: a target gone: the fight's end, below FM12 a waypoint back")
{
    for (const MissionVersion version : {MissionVersion::FM11, MissionVersion::FM12})
    {
        Sky sky(version);
        World& world = sky.world();
        AiAircraft& a = sky.add(1, 0);
        AiAircraft& at = sky.add(2, 300000);

        a.mode = kAiAirCombat;
        a.phase = kCombatFight;
        a.waypoint = 2;
        a.target.set(&at);
        a.targetId = at.id;
        a.lockTime = 25;
        at.flags &= ~uint32_t{kObjectTarget}; // (destroyed)
        CHECK(a.modeAirCombat(world) == 0);
        CHECK(a.phase == kCombatEnd);
        a.modeAirCombat(world);
        CHECK(a.phase == kCombatOver);
        CHECK(a.target.get() == nullptr);
        CHECK(a.targetId == 0);
        CHECK(a.lockTime == 0);
        CHECK(a.manoeuvre == kManoeuvreLevelOff);
        CHECK(a.waypoint == (version == MissionVersion::FM11 ? 1 : 2));
        CHECK(((a.aiFlags & kAiBusy) != 0) == (version == MissionVersion::FM11));

        const Heard free = heard(world, a, kMessageFree);

        CHECK(free.count == 1);
        CHECK(free.arg == static_cast<int16_t>(a.id));
    }
}

TEST_CASE("AI combat: no target at all (a tail gunner let it go): the fight's end, where the original faults")
{
    for (const int32_t begin : {kCombatBegin, kCombatFight})
    {
        Sky sky(MissionVersion::FM15);
        World& world = sky.world();
        AiAircraft& a = sky.add(1, 0);

        a.mode = kAiAirCombat;
        a.phase = begin;
        a.manoeuvre = kManoeuvreLevelOff;
        a.target.set(nullptr);
        CHECK(a.modeAirCombat(world) == 0);
        CHECK(a.phase == kCombatEnd);
        CHECK(a.targetId == 0);
        a.modeAirCombat(world);
        CHECK(a.phase == kCombatOver);
        CHECK(heard(world, a, kMessageFree).count == 1);
    }
}

TEST_CASE("AI combat: an order to attack: the formation broken off for it, one at a time")
{
    Sky sky;
    World& world = sky.world();
    const auto flight = flightOfThree(sky);
    AiAircraft& at = sky.add(2, 100000);
    AiAircraft& other = sky.add(2, 200000);
    AiAircraft& wingman = *flight[1];

    wingman.receive(world, {flight[0]->id, wingman.id, kMessageAttack, static_cast<int16_t>(at.id)});
    CHECK((wingman.flightFlags & kFlightOrderAttack) != 0);
    CHECK(wingman.mode == kAiFormation);
    CHECK(wingman.phase == kFormationBreak);
    CHECK(wingman.target.get() == &at);
    wingman.receive(world, {flight[0]->id, wingman.id, kMessageAttack, static_cast<int16_t>(other.id)});
    CHECK(wingman.target.get() == &at);
}

TEST_CASE("AI combat: a lock answered: fought, by a large aircraft not, with a target handed to its wingman")
{
    Sky sky;
    World& world = sky.world();
    const auto flight = flightOfThree(sky);
    AiAircraft& top = *flight[0];
    AiAircraft& attacker = sky.add(2, -200000);
    const Message locked{attacker.id, top.id, kMessageLocked, 1};
    AiAircraft& current = sky.add(2, 100000);

    top.target.set(&current);
    top.receive(world, locked);

    const Heard handed = heard(world, *flight[1], kMessageHandedOn);

    CHECK(handed.count == 1);
    CHECK(handed.from == attacker.id);
    CHECK(top.target.get() == &current);

    // The wingman it is handed to sends the first of its way with a guided body: itself.
    flight[1]->receive(world, {attacker.id, flight[1]->id, kMessageHandedOn, 0});
    CHECK(heard(world, *flight[1], kMessageAttack).arg == static_cast<int16_t>(attacker.id));

    top.target.set(nullptr);
    top.receive(world, locked);
    CHECK(top.target.get() == &attacker);
    CHECK(top.mode == kAiAirCombat);
    CHECK(top.phase == kCombatBegin);
    CHECK((top.aiFlags & kAiOffRoute) != 0);

    AiAircraft& large = sky.add(1, 0, 0, kLarge);

    large.receive(world, {attacker.id, large.id, kMessageLocked, 1});
    CHECK(large.target.get() == nullptr);
    CHECK(large.mode == kAiRoute);
}

TEST_CASE("AI combat: a member free again: sent at the nearest enemy no other has, else back")
{
    Sky sky;
    World& world = sky.world();
    const auto flight = flightOfThree(sky);
    AiAircraft& top = *flight[0];
    AiAircraft& member = *flight[1];
    AiAircraft& near = sky.add(2, 100000);
    AiAircraft& far = sky.add(2, 200000);

    REQUIRE(member.chooseGuided(world));

    const Message free{member.id, top.id, kMessageFree, static_cast<int16_t>(member.id)};

    top.receive(world, free);
    CHECK(heard(world, member, kMessageAttack).arg == static_cast<int16_t>(near.id));
    flight[2]->targetId = near.id;
    top.receive(world, free);
    CHECK(heard(world, member, kMessageAttack).arg == static_cast<int16_t>(far.id));
    member.stations.selectedWeapon = -1;
    top.receive(world, free);
    CHECK(heard(world, member, kMessageRejoin).count == 1);
}

TEST_CASE("AI combat: a member free again with nothing to launch: whose stations choose again")
{
    // The member has the gun alone and the enemy is far: it goes back. The original then makes the member's choice, the
    // gun, in its leader's stations; corrected in the member's.
    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        Sky sky;
        World& world = sky.world();

        world.corrections = {corrected ? static_cast<uint32_t>(data::Correction::WingmanWeapon) : 0u};

        const auto flight = flightOfThree(sky);
        AiAircraft& top = *flight[0];
        AiAircraft& member = *flight[1];

        sky.add(2, 250000);
        REQUIRE(top.stations.choose(kShort, 3, world.game.tables));
        REQUIRE(member.stations.choose(kLong, 3, world.game.tables));
        member.stations.station[1].count = 0;
        member.stations.station[2].count = 0;

        const int32_t leaders = top.stations.selectedWeapon;

        top.receive(world, {member.id, top.id, kMessageFree, static_cast<int16_t>(member.id)});
        CHECK(heard(world, member, kMessageRejoin).count == 1);
        CHECK((top.stations.selectedWeapon == leaders) == corrected);
    }
}

TEST_CASE("AI combat: a drop body's aim scattered to one side, corrected to every side")
{
    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        int32_t before = 0;
        int32_t beyond = 0;

        for (uint32_t seed = 1; seed <= 64; ++seed)
        {
            Sky sky;
            World& world = sky.world();

            world.corrections = {corrected ? static_cast<uint32_t>(data::Correction::DropScatter) : 0u};

            AiAircraft& a = sky.add(1, 0);

            a.stations.station[1] = {kDrop, 4};
            REQUIRE(a.stations.choose(kDrop, 3, world.game.tables));
            a.mode = kAiAttack;
            a.phase = 4;    // the climb to the run's height, there already
            a.turnStep = 4; // the nose level

            for (size_t i = 0; i < 3; ++i)
            {
                a.poseFine.axes.axis[i] = core::fixed::toFine(a.pose.axes.axis[i]);
            }

            a.startHeight = kHeight;
            a.aimPoint = {4000000, kHeight, 0};
            world.random.seed(seed * 7919);

            for (int32_t n = 0; n < 200 && a.phase == 4; ++n)
            {
                a.step(world);
            }

            REQUIRE(a.phase == 5);
            before += (a.aimPoint.x < 4000000 ? 1 : 0) + (a.aimPoint.z < 0 ? 1 : 0);
            beyond += (a.aimPoint.x > 4000000 ? 1 : 0) + (a.aimPoint.z > 0 ? 1 : 0);
        }

        CHECK(beyond > 30);
        CHECK((before > 30) == corrected);
        CHECK((before == 0) == !corrected);
    }
}

TEST_CASE("AI combat: a missile told of: its near leader's, its own to evade, or kept in mind")
{
    Sky sky;
    World& world = sky.world();
    const auto flight = flightOfThree(sky);
    AiAircraft& top = *flight[0];
    GuidedBody& body = sky.launchedAt(top, 200000);
    const int16_t id = static_cast<int16_t>(body.id);

    flight[1]->evade(world, body);
    CHECK(heard(world, top, kMessageLaunched).arg == id);
    top.evade(world, body);
    CHECK(heard(world, top, kMessageDefend).arg == id);

    // An aircraft within 5 km fought on, one farther not.
    AiAircraft& at = sky.add(2, 150000);

    top.target.set(&at);
    top.evade(world, body);
    CHECK(world.messages.empty());
    at.pose.position.x = 170000;
    top.evade(world, body);
    CHECK(heard(world, top, kMessageDefend).arg == id);

    // On an errand: from FM15 on kept in mind, before it nothing.
    top.target.set(nullptr);
    top.aiFlags |= kAiBusy;
    world.version = MissionVersion::FM12;
    top.evade(world, body);
    CHECK(world.messages.empty());
    CHECK(top.threat.get() == nullptr);
    world.version = MissionVersion::FM15;
    top.evade(world, body);
    CHECK(top.threat.get() == &body);

    top.receive(world, {top.id, top.id, kMessageDefend, id});
    CHECK(top.mode == kAiMissileDefence);
    CHECK(top.target2.get() == &body);
    CHECK((top.aiFlags & (kAiBusy | kAiOffRoute)) == (kAiBusy | kAiOffRoute));
}

TEST_CASE("AI combat: up to FM11 a launch only draws the time to its decoys")
{
    Sky sky(MissionVersion::FM11);
    World& world = sky.world();
    AiAircraft& a = sky.add(1, 0);

    a.reactionTime = 0x10;
    world.random.seed(77);

    core::random::SimRandom expected(77);
    const int32_t steps = static_cast<int32_t>(expected.draw(0x40)) + 0x20;

    a.receive(world, {0, a.id, kMessageLaunched, 0});
    CHECK(a.decoyIn == steps);
    CHECK(a.mode == kAiRoute);
    CHECK(world.messages.empty());
}

TEST_CASE("AI combat: the missile defence: alone by a draw, in a flight each place to its own side, then parted")
{
    {
        Sky sky;
        World& world = sky.world();
        AiAircraft& a = sky.add(1, 0);

        a.defendAgainst(world, &sky.launchedAt(a, 200000));
        world.random.seed(5);

        core::random::SimRandom expected(5);
        constexpr std::array<int32_t, 3> kDrawn{kManoeuvreBeamNoseSide, kManoeuvreBeamLevelB, kManoeuvreBeamLevelA};
        const int32_t manoeuvre = kDrawn[static_cast<size_t>(expected.draw(3))];

        CHECK(a.modeDefence(world) == 0);
        CHECK(a.manoeuvre == manoeuvre);
        CHECK(a.wantedSpeed == 500);
        CHECK(world.random.state() == expected.state());
    }

    constexpr std::array<int32_t, 3> kAhead{kManoeuvreBeamLevelB, kManoeuvreBeamClimbB, kManoeuvreBeamClimbA};
    constexpr std::array<int32_t, 3> kBehind{kManoeuvreBeamLevelA, kManoeuvreBeamClimbA, kManoeuvreBeamClimbB};

    for (const bool ahead : {true, false})
    {
        Sky sky;
        World& world = sky.world();
        const auto flight = flightOfThree(sky);
        GuidedBody& body = sky.launchedAt(*flight[0], ahead ? 200000 : -200000);

        for (size_t n = 0; n < flight.size(); ++n)
        {
            INFO("the place ", n);

            AiAircraft& a = *flight[n];

            a.defendAgainst(world, &body);
            CHECK(a.modeDefence(world) == 0);
            CHECK(a.manoeuvre == (ahead ? kAhead : kBehind)[n]);
            CHECK((a.flightFlags & kFlightJoined) == 0);

            if (n + 1 < flight.size())
            {
                CHECK(heard(world, *flight[n + 1], kMessageDefend).arg == static_cast<int16_t>(body.id));
            }
        }

        // 10 steps on the leader's wingman leads, itself behind the tail.
        AiAircraft& top = *flight[0];

        top.manoeuvreTime = 0x136;
        top.modeDefence(world);
        CHECK(flight[1]->leader == nullptr);
        CHECK(flight[1]->tailId == static_cast<int16_t>(top.id));
        CHECK(top.leader == flight[2]);
        CHECK(top.topLeader() == flight[1]);
    }
}

TEST_CASE("AI combat: the missile gone: the nearest enemy within 10 km fought, none: free again")
{
    Sky sky;
    World& world = sky.world();
    AiAircraft& a = sky.add(1, 0);
    AiAircraft& at = sky.add(2, 310000);
    GuidedBody& body = sky.launchedAt(a, 200000);

    a.defendAgainst(world, &body);
    a.modeDefence(world);
    body.flags &= ~uint32_t{kObjectAlive};
    a.modeDefence(world);
    CHECK(a.phase == 3);
    a.modeDefence(world);
    CHECK(a.mode == kAiAirCombat);
    CHECK(a.phase == kCombatBegin);
    CHECK(a.target.get() == &at);
    CHECK((a.aiFlags & kAiBusy) == 0);

    at.pose.position.x = 330000;
    a.defendAgainst(world, &body);
    a.phase = 3;
    a.modeDefence(world);
    CHECK(a.phase == 4);
    a.decoyIn = 20;
    a.modeDefence(world);
    CHECK(a.phase == 5);
    CHECK(a.decoyIn == 0);
    CHECK(a.target2.get() == nullptr);
    CHECK(heard(world, a, kMessageFree).arg == static_cast<int16_t>(a.id));

    // A large aircraft only turns away while it comes.
    AiAircraft& large = sky.add(1, 0, 0, kLarge);

    large.defendAgainst(world, &body);
    CHECK(large.modeDefence(world) == -1);
}

TEST_CASE("AI combat: the player: a launch at it or at a wingman near it warned of, the enemies within 5 km see it")
{
    Sky sky;
    World& world = sky.world();
    PlayerAircraft& player = world.player;

    player.side = 1;
    player.flags = kSeen;
    player.health = 50;
    player.pose.position = {0, kHeight, 0};
    world.objects.add(player);

    AiAircraft& wingman = sky.add(1, 12000);
    AiAircraft& enemy = sky.add(2, 150000);
    AiAircraft& far = sky.add(2, 170000);

    const auto warned = [&](const SimObject& at)
    {
        player.warnings.clear();
        player.receive(world, {enemy.id, at.id, kMessageLaunched, 0});

        return (player.warnings.bits & Warnings::kLaunchBit) != 0;
    };

    CHECK(warned(player));
    CHECK(warned(wingman));
    wingman.pose.position.x = 13000;
    CHECK_FALSE(warned(wingman));
    player.failures |= kFailLaunchWarning;
    CHECK_FALSE(warned(player));

    for (const uint32_t clock : {127u, 128u})
    {
        world.clock = clock;

        // (The player here is in the ground's regime in the air: each step ends its flight (2), which the frame's end
        // clears; an end code left set would end the next step's update before its sightings.)
        world.flightEnd = kFlightOn;
        player.step(world);

        std::array<int32_t, 3> told{};

        while (!world.messages.empty())
        {
            const Message m = world.messages.take();

            if (m.kind == kMessageSighted)
            {
                told[0] += m.to == enemy.id ? 1 : 0;
                told[1] += m.to == far.id ? 1 : 0;
                told[2] += m.to == wingman.id ? 1 : 0;
            }
        }

        CHECK(told == std::array<int32_t, 3>{clock == 128 ? 1 : 0, 0, 0});
    }
}

TEST_CASE("AI combat: a target its finder takes itself: its leader sent at it too, corrected not")
{
    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        Sky sky;
        World& world = sky.world();

        world.corrections = {corrected ? static_cast<uint32_t>(data::Correction::FlightOrders) : 0u};

        const auto flight = flightOfThree(sky);
        AiAircraft& at = sky.add(2, 300000);

        // The middle one looks (parted from the formation, the tail without a guided body).
        flight[2]->stations = {};

        AiAircraft& middle = *flight[1];

        middle.tailId = static_cast<int16_t>(flight[2]->id);
        middle.flightFlags = kFlightCanLead;
        flight[0]->flightFlags |= kFlightJoined;
        middle.mode = kAiAirCombat;
        CHECK(middle.modeAirCombat(world) == 0);
        CHECK(middle.target.get() == &at);
        CHECK(heard(world, *flight[0], kMessageAttack).count == (corrected ? 0 : 1));
    }
}

TEST_CASE("AI combat: a target handed on: the wingmen after it asked, corrected its leaders too")
{
    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        Sky sky;
        World& world = sky.world();

        world.corrections = {corrected ? static_cast<uint32_t>(data::Correction::FlightOrders) : 0u};

        const auto flight = flightOfThree(sky);
        AiAircraft& attacker = sky.add(2, -200000);

        flight[0]->flightFlags |= kFlightJoined;
        flight[1]->stations = {};
        flight[2]->stations = {};
        flight[1]->receive(world, {attacker.id, flight[1]->id, kMessageHandedOn, 0});
        CHECK(heard(world, *flight[0], kMessageAttack).count == (corrected ? 1 : 0));
    }
}

TEST_CASE("AI combat: the missile defence of a flight's fifth: its last manoeuvre, corrected the first place's")
{
    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        Sky sky;
        World& world = sky.world();

        world.corrections = {corrected ? static_cast<uint32_t>(data::Correction::FlightOrders) : 0u};

        std::array<AiAircraft*, 5> flight{};

        for (size_t n = 0; n < flight.size(); ++n)
        {
            flight[n] = &sky.add(1, 0, static_cast<int32_t>(6400 * n));
            flight[n]->flightFlags = n == 0 ? uint32_t{kFlightCanLead} : uint32_t{kFlightCanLead} | kFlightJoined;
            flight[n]->leader = n == 0 ? nullptr : flight[n - 1];
        }

        flight[0]->tailId = static_cast<int16_t>(flight[4]->id);
        REQUIRE(flight[4]->flightPosition() == 5);

        GuidedBody& body = sky.launchedAt(*flight[4], 200000);
        AiAircraft& fifth = *flight[4];

        fifth.manoeuvre = kManoeuvreLevelOff;
        fifth.defendAgainst(world, &body);

        const int32_t before = fifth.manoeuvre;

        CHECK(fifth.modeDefence(world) == 0);
        CHECK(fifth.manoeuvre == (corrected ? int32_t{kManoeuvreBeamLevelB} : before));
    }
}

TEST_CASE("AI combat: a tail gunner's next look: by the lock's age, corrected by the distance")
{
    GameData& game = testGame();
    data::AircraftTypeData& type = game.tables.aircraftTypes[kLarge];
    const data::AircraftTypeData kept = type;

    type.flags = 0x1 | 0x40; // (a tail gunner)

    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        Sky sky;
        World& world = sky.world();

        world.corrections = {corrected ? static_cast<uint32_t>(data::Correction::GunnerWait) : 0u};

        AiAircraft& a = sky.add(1, 0, 0, kLarge);
        AiAircraft& at = sky.add(2, -60000);

        a.lockTime = 7;
        CHECK(a.findTarget(world, &at, kMessageAttack) == nullptr);
        CHECK(a.radarIn == (corrected ? (60000 - 16000) >> 10 : 7));
        at.pose.position.x = -20000;
        CHECK(a.findTarget(world, &at, kMessageAttack) == &at);
        CHECK(a.radarIn == 0);
    }

    type = kept;
}
