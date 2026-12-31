// sim's fire control without the game, on values worked out by hand, for what no reference flight reaches: the EOS's
// search, lock and track, the helmet's lock and its failure, ФИ0's seeker, the anti-radar missile's aim, the failures,
// the ripple with the guided bomb alone, the selection after Ctrl+W and a reload, the jammer's key and the joystick's
// buttons; every platform (.claude/docs/avionics.md "The fire control"). The angles' tables are empty here: a direction
// ahead has the angles 0. The original's own routines are compared in tests/unit/fsimcode/FireControlOriginalTests.cpp.
#include "sim/FireControl.h"
#include "sim/FlightGroup.h"
#include "sim/Sensors.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <array>
#include <new>

using namespace reborn;
using namespace reborn::sim;

namespace
{
constexpr int32_t kGun = 1;
constexpr int32_t kBomb = 2;
constexpr int32_t kGuided = 3;
constexpr int32_t kHeatMissile = 4;
constexpr int32_t kRadarKiller = 5;
constexpr int16_t kZone = 0x555;

void weapon(GameData& g, int32_t index, uint32_t kind, int16_t range, std::array<int16_t, 5> tail)
{
    data::WeaponType& w = g.weapons.types[static_cast<size_t>(index)];

    w.present = true;
    w.kind = kind;
    w.fireInterval = 4;
    w.shotKind = range;
    w.tail = tail;

    data::WeaponTypeData& s = g.tables.weaponTypes[static_cast<size_t>(index)];

    s.present = true;
    s.kind = kind;
}

GameData& testGame()
{
    static GameData* game = nullptr;

    if (game != nullptr)
    {
        return *game;
    }

    game = new GameData();

    GameData& g = *game;

    weapon(g, kGun, 0x100, 0, {430, 1, 200, 1, 100});
    weapon(g, kBomb, 0x220, 0, {});
    weapon(g, kGuided, 0x222, 0, {});

    // The missiles' tails: the least range, the launch's cosine, then the mean speed in one of the last.
    weapon(g, kHeatMissile, 0x411, 400, {2, 0x3000, 400, 400, 400});
    weapon(g, kRadarKiller, 0x489, 400, {2, 0x3000, 400, 400, 400});
    g.weapons.types[static_cast<size_t>(kRadarKiller)].guidance = 0x208; // its range whatever the height
    g.weapons.stationLayouts[0].present = true;
    g.weapons.stationLayouts[0].count = 8;
    g.tables.aircraftTypes[0].stationCount = 8;

    data::PlayerRadar& radar = g.weapons.radar;

    radar.searchRange = 400000;
    radar.trackRange = 400000;
    radar.searchHalfWidth = kZone;
    radar.searchHalfHeight = kZone;
    radar.scanHalfHeight = 0x100;
    radar.searchPeriod = 16;
    radar.closeCombatRange = 200000;
    radar.closeCombatHalfWidth = 0x40;
    radar.closeCombatTop = 0x100;
    radar.closeCombatBottom = -0x200;
    radar.closeCombatPeriod = 8;
    radar.helmetLockCone = 0x60;
    radar.helmetLookLimit = 0x400;
    radar.contactLimit = 10;

    return g;
}

class Target final : public SimObject
{
};

// A world whose player flies along x with one object 20,000 units ahead, flying away from it (its heat is seen).
class Sky
{
public:
    Sky() : world_(new World(testGame()))
    {
        World& w = *world_;

        w.version = data::MissionVersion::FM15;
        w.clock = 3200;
        w.playerPlaced = true;

        PlayerAircraft& p = w.player;

        p.id = 500;
        p.side = 1;
        p.health = 640;
        p.flags = kObjectAlive | kObjectSteps | kObjectAircraft;
        p.regime = PlayerAircraft::kRegimeFlight;
        p.pose.axes = core::fixed::identityAxes();
        p.pose.position = {0, 60000, 0};
        p.accel.y = 0x80;
        p.speed = 300;
        target.flags = kObjectSteps;
        w.objects.add(target);
        target.side = 2;
        target.speed = 300;
        target.health = 50;
        target.pose.axes = core::fixed::identityAxes();
        target.pose.position = {20000, 60000, 0};
        target.flags = kObjectAlive | kObjectSteps | kObjectMoving | kObjectSeenByInfrared;
        fire().reset(w);
    }

    ~Sky()
    {
        delete world_;
    }

    Sky(const Sky&) = delete;
    Sky& operator=(const Sky&) = delete;

    World& world()
    {
        return *world_;
    }

    PlayerAircraft& player()
    {
        return world_->player;
    }

    FireControl& fire()
    {
        return world_->player.fireControl;
    }

    void enter(int16_t masterMode)
    {
        world_->keys.masterMode = masterMode;
        fire().enterMasterMode(*world_);
    }

    // A step at `clock` with the buttons pressed.
    void step(uint32_t clock, uint16_t pressed = 0)
    {
        world_->clock = clock;
        world_->input.keys = pressed;
        fire().step(*world_);
    }

    void load(size_t station, int32_t type, int16_t count)
    {
        player().stations.station[station] = {type, count};
    }

    // The messages of a kind sent since the last look.
    int sent(int16_t kind)
    {
        int n = 0;

        while (!world_->messages.empty())
        {
            n += world_->messages.take().kind == kind ? 1 : 0;
        }

        return n;
    }

    Target target;

private:
    World* world_;
};
} // namespace

TEST_CASE("fire control: the EOS finds an object by its heat, locks and tracks it, and loses it without it")
{
    Sky sky;
    FireControl& f = sky.fire();

    sky.enter(kMasterLongRange);
    CHECK(f.radarMode == FireControl::kRadarSearch);
    sky.step(3216);
    CHECK(f.contactCount == 0); // neither sensor looks

    sky.player().command(sky.world(), kKeyO);
    CHECK(f.flags == FireControl::kEosSearching);
    sky.step(3232);
    CHECK(f.contactCount == 1);
    CHECK(f.contacts[0].object.get() == &sky.target);
    CHECK(sky.sent(kMessageSearched) == 0); // the EOS radiates nothing
    CHECK(sky.world().clock + 16 == f.scanClock);

    // The lock is taken only at a whole 16th step.
    sky.step(3239, kButtonLock);
    CHECK(f.radarMode == FireControl::kRadarSearch);
    sky.step(3248, kButtonLock);
    CHECK(f.radarMode == FireControl::kRadarTrack);
    CHECK(f.target.get() == &sky.target);
    CHECK(f.flags == (FireControl::kEosSearching | FireControl::kEosOn));

    // The track: the target told it is tracked every 32nd step.
    sky.step(3249);
    CHECK(f.distance == 20000);
    CHECK(f.offNose > 0x3F00);
    CHECK(sky.sent(kMessageTracked) == 0);
    sky.step(3264);
    CHECK(sky.sent(kMessageTracked) == 1);

    sky.target.flags &= ~uint32_t{kObjectSeenByInfrared};
    sky.step(3265);
    CHECK((f.flags & FireControl::kSensorOn) == 0);
    CHECK(f.target.get() == nullptr);
    CHECK(f.radarMode == FireControl::kRadarSearch);
}

TEST_CASE("fire control: the helmet locks what the pilot looks at; its failure stops it at once")
{
    Sky sky;
    FireControl& f = sky.fire();

    sky.world().input.lookAzimuth = 0x100;
    sky.enter(kMasterHelmet);
    sky.player().command(sky.world(), kKeyO);
    sky.step(3216, kButtonLock);
    CHECK(f.target.get() == nullptr); // he looks past it
    CHECK(f.scanClock == 3216 + 8);

    sky.world().input.lookAzimuth = 0x50;
    sky.player().failures = kFailHelmet;
    sky.step(3232, kButtonLock);
    CHECK(f.target.get() == nullptr);
    CHECK(f.scanClock == 3216 + 8); // the look given up before its end: the next step looks again

    sky.player().failures = 0;
    sky.step(3248, kButtonLock);
    CHECK(f.target.get() == &sky.target);
    CHECK(f.radarMode == FireControl::kRadarTrack);
    CHECK((sky.world().input.keys & kButtonLock) == 0);
}

TEST_CASE("fire control: in ФИ0 the missile's own seeker takes what is on the nose")
{
    Sky sky;
    FireControl& f = sky.fire();

    sky.load(1, kHeatMissile, 1);
    sky.load(2, kHeatMissile, 1);
    sky.enter(kMasterBoresight);
    CHECK(f.radarMode == FireControl::kRadarOff);
    CHECK(f.aimMode == FireControl::kAimSeeker);
    CHECK(f.selectedStations == 0x6);
    CHECK(f.readyStations == 0);
    CHECK(f.rounds == 2);

    sky.step(3201);
    CHECK(f.canFire == 0);
    sky.step(3202, kButtonLock);
    CHECK(f.groundTarget.get() == &sky.target);
    CHECK(f.readyStations == 0x6);
    CHECK(f.canFire == 0); // from the next step
    sky.step(3203);
    CHECK(f.canFire == 1);

    // One of the player's side: seen, not fired at.
    sky.target.side = 1;
    sky.step(3204);
    CHECK(f.canFire == 0);
    CHECK((sky.player().hudSymbols & kHudSymbolOwnSide) != 0);

    sky.target.flags &= ~uint32_t{kObjectSeenByInfrared};
    sky.step(3205);
    CHECK(f.groundTarget.get() == nullptr);
    CHECK(f.readyStations == 0);
}

TEST_CASE("fire control: the anti-radar missile takes a radar on the ground that the radar warning hears")
{
    Sky sky;
    FireControl& f = sky.fire();
    PlayerAircraft& player = sky.player();

    sky.load(1, kRadarKiller, 1);
    sky.target.flags = kObjectAlive | kObjectSteps | kObjectOnGround;
    sky.enter(kMasterGround);
    CHECK(f.aimMode == FireControl::kAimAntiRadar);

    sky.step(3201, kButtonLock);
    CHECK(f.groundTarget.get() == nullptr); // nothing heard

    player.radarWarning.radar[0] = sky.target.id;
    player.radarWarning.radarCount = 1;
    sky.step(3202, kButtonLock);
    CHECK(f.groundTarget.get() == &sky.target);
    CHECK(f.readyStations == 0x2);
    sky.step(3203);
    CHECK(f.canFire == 1);
    CHECK(f.maxRange == 400);

    // The player's own radar on: the missile hears nothing else.
    f.flags = static_cast<uint16_t>(f.flags | FireControl::kRadarSearching);
    sky.step(3204);
    CHECK(f.groundTarget.get() == nullptr);
    CHECK(f.distance == 0x270FC);
    CHECK(f.canFire == 0);
}

TEST_CASE("fire control: the radar-homing aim after the player's radar went on and off: no target, the aim anew")
{
    Sky sky;
    FireControl& f = sky.fire();
    PlayerAircraft& player = sky.player();

    sky.load(1, kRadarKiller, 1);
    sky.target.flags = kObjectAlive | kObjectSteps | kObjectOnGround;
    sky.enter(kMasterGround);
    player.radarWarning.radar[0] = sky.target.id;
    player.radarWarning.radarCount = 1;
    sky.step(3201, kButtonLock);
    REQUIRE(f.groundTarget.get() == &sky.target);
    REQUIRE(f.readyStations == 0x2);

    // The radar on for a step: the target is let go, the stations stay ready.
    f.flags = static_cast<uint16_t>(f.flags | FireControl::kRadarSearching);
    sky.step(3202);
    REQUIRE(f.groundTarget.get() == nullptr);
    REQUIRE(f.readyStations == 0x2);

    // The radar off again: the stations ready with no target (the original reads through the empty reference here).
    f.flags = static_cast<uint16_t>(f.flags & ~FireControl::kRadarSearching);
    sky.step(3203);
    CHECK(f.groundTarget.get() == nullptr);
    CHECK(f.readyStations == 0);
    CHECK(f.aimMode == FireControl::kAimAntiRadar);
    CHECK(f.canFire == 0);

    // And the lock takes the radar again.
    sky.step(3204, kButtonLock);
    CHECK(f.groundTarget.get() == &sky.target);
    CHECK(f.readyStations == 0x2);
}

TEST_CASE("radar screen: its contacts are taken again by a picture that draws them, when their clock has run out")
{
    Sky sky;
    World& world = sky.world();
    FireControl& f = sky.fire();
    RadarScreenContacts& shown = world.radarScreenContacts;

    // Close combat with a target held and no search of the long range mode before: only a picture can bring it.
    sky.enter(kMasterCloseCombat);
    f.target.set(&sky.target);
    REQUIRE(shown.count == 0);

    // A picture that does not draw the screen takes nothing; one that draws it does, and sets the clock.
    shown.picture(world, false, false);
    CHECK(shown.count == 0);
    shown.picture(world, false, true);
    REQUIRE(shown.count == 1);
    CHECK(shown.entries[0].id == sky.target.id);
    CHECK(shown.entries[0].position.x == 20000);
    CHECK(shown.clock == world.clock + RadarScreenContacts::kPeriod);

    // Until the clock has run out the list stays; then the next drawing has the target where it is.
    sky.target.pose.position.x = 30000;
    world.clock += RadarScreenContacts::kPeriod - 1;
    shown.picture(world, false, true);
    CHECK(shown.entries[0].position.x == 20000);
    world.clock += 1;
    shown.picture(world, false, true);
    CHECK(shown.entries[0].position.x == 30000);

    // The cockpit's items chosen again with the screen among them: the next drawing takes them at once.
    sky.target.pose.position.x = 40000;
    shown.picture(world, true, true);
    CHECK(shown.entries[0].position.x == 40000);

    // The target gone: the list is empty after the next round, not kept for the rest of the flight.
    f.target.set(nullptr);
    world.clock += RadarScreenContacts::kPeriod;
    shown.picture(world, false, true);
    CHECK(shown.count == 0);

    // No map of contacts is drawn in the navigation and the ground modes, nor on a failed screen: nothing is taken.
    f.target.set(&sky.target);
    world.clock += RadarScreenContacts::kPeriod;
    world.keys.masterMode = kMasterNavigation;
    shown.picture(world, false, true);
    CHECK(shown.count == 0);
    world.keys.masterMode = kMasterGround;
    shown.picture(world, false, true);
    CHECK(shown.count == 0);
    world.keys.masterMode = kMasterHelmet;
    sky.player().failures = kFailRadarScreen;
    shown.picture(world, false, true);
    CHECK(shown.count == 0);
    sky.player().failures = 0;
    shown.picture(world, false, true);
    CHECK(shown.count == 1);
}

TEST_CASE("fire control: a failed radar, EOS and jammer go off and their keys do nothing")
{
    Sky sky;
    World& world = sky.world();
    PlayerAircraft& player = sky.player();
    FireControl& f = sky.fire();

    sky.enter(kMasterLongRange);
    player.command(world, kKeyI);
    player.command(world, kKeyO);
    CHECK((f.flags & FireControl::kSearching) == FireControl::kSearching);
    player.command(world, kKeyE);
    CHECK(player.ecm == kEcmByKey);
    player.command(world, kKeyE);
    CHECK(player.ecm == 0);

    player.failures = kFailRadar | kFailEos | kFailJammer;
    f.flags = 0;
    player.command(world, kKeyI);
    player.command(world, kKeyO);
    player.command(world, kKeyE);
    CHECK(f.flags == 0);
    CHECK(player.ecm == 0);
}

TEST_CASE("fire control: the failures' event switches the sensors and the jamming off")
{
    Sky sky;
    World& world = sky.world();
    PlayerAircraft& player = sky.player();
    FireControl& f = sky.fire();

    sky.target.flags |= kObjectSeenByRadar;
    sky.enter(kMasterLongRange);
    player.command(world, kKeyI);
    player.command(world, kKeyO);
    sky.step(3232);
    CHECK(sky.sent(kMessageSearched) == 1); // the radar is heard
    sky.step(3248, kButtonLock);
    REQUIRE(f.target.get() == &sky.target);

    FailureEvent failure;

    failure.failures = kFailEos;
    failure.run(world);
    CHECK((player.failures & kFailEos) != 0);
    CHECK((f.flags & (FireControl::kEosSearching | FireControl::kEosOn)) == 0);
    CHECK((f.flags & FireControl::kRadarSearching) != 0);

    failure.failures = kFailRadar;
    failure.run(world);
    CHECK((f.flags & (FireControl::kSearching | FireControl::kSensorOn)) == 0);
    CHECK(f.target.get() == nullptr);

    // The jamming off, both its change bits set.
    player.ecm = kEcmByKey;
    failure.failures = kFailJammer;
    failure.run(world);
    CHECK((player.ecm & kEcmByKey) == (kEcmByKey & (kEcmPodChanged | kEcmKeyChanged)));
    CHECK((player.ecm & (kEcmKey | kEcmPod)) == 0);
    CHECK((player.ecm & (kEcmPodChanged | kEcmKeyChanged)) == (kEcmPodChanged | kEcmKeyChanged));
}

TEST_CASE("fire control: the joystick's buttons do what the keys C and B do")
{
    Sky sky;
    World& world = sky.world();
    PlayerAircraft& player = sky.player();
    const uint16_t gun = sky.fire().flags;

    player.command(world, kKeyC);

    const uint16_t byKey = sky.fire().flags;

    player.command(world, kKeyC);

    const uint16_t brakes = player.switches.on;

    world.input.keys = kButtonGun | kButtonAirbrake;
    player.step(world);
    CHECK(byKey != gun);
    CHECK(sky.fire().flags == byKey);
    CHECK((player.switches.on ^ brakes) == Switches::kAirbrake);
    CHECK((world.input.keys & (kButtonGun | kButtonAirbrake)) == 0);
}

TEST_CASE("fire control: a bomb falls with its neighbour, with the ripple with all of them, the guided bomb alone")
{
    // The trigger pulled with `ripple` on four stations of `type` from station 1, station 5 another's: the rounds left.
    const auto pulled = [](int32_t type, bool ripple)
    {
        Sky sky;
        FireControl& f = sky.fire();

        for (size_t n = 1; n <= 4; ++n)
        {
            sky.load(n, type, 3);
        }

        sky.load(5, kGun, 3);
        sky.world().keys.masterMode = kMasterCloseCombat;
        f.selectStation(sky.world(), 1);
        CHECK(f.rounds == 12);
        CHECK(f.readyStations == 0x1E);
        f.aimMode = FireControl::kAimGunAir; // an aim that always may fire
        f.radarMode = FireControl::kRadarOff;

        if (ripple)
        {
            sky.player().command(sky.world(), kKeyV);
        }

        f.lastShotClock = 3200;
        sky.step(3204, kButtonFire); // the interval of 4 steps not over
        CHECK(f.rounds == 12);
        sky.step(3205, kButtonFire);
        CHECK(f.lastShotClock == 3205);

        return static_cast<int>(f.rounds);
    };

    CHECK(pulled(kBomb, false) == 10);
    CHECK(pulled(kBomb, true) == 8);
    CHECK(pulled(kGuided, false) == 11);
    CHECK(pulled(kGuided, true) == 11);
}

TEST_CASE("fire control: the last round fired chooses the master mode's first weapon again")
{
    Sky sky;
    FireControl& f = sky.fire();

    sky.load(0, kGun, 1);
    sky.load(1, kHeatMissile, 2);
    sky.world().keys.masterMode = kMasterCloseCombat;
    f.radarMode = FireControl::kRadarOff;
    f.selectStation(sky.world(), 0);
    f.aimMode = FireControl::kAimGunAir;
    f.rounds = 2; // a gun's shot is two rounds
    f.lastShotClock = 3000;
    sky.step(3205, kButtonFire);
    CHECK(sky.player().stations.selectedWeapon == kHeatMissile);
    CHECK(f.selectedStations == 0x2);
    CHECK(f.rounds == 2);

    // One round by the release, one by the trigger: past 0 (a gun loaded with an odd count; the original's).
    CHECK(sky.player().stations.station[0].count == -1);
}

TEST_CASE("fire control: Ctrl+W takes the stations that went and their rounds off the selection; a reload gives none")
{
    Sky sky;
    FireControl& f = sky.fire();

    for (size_t n = 1; n <= 4; ++n)
    {
        sky.load(n, kBomb, 2);
    }

    sky.world().keys.masterMode = kMasterGround;
    f.selectStation(sky.world(), 1);
    CHECK(f.selectedStations == 0x1E);
    CHECK(f.rounds == 8);
    f.storesJettisoned(0x6, 4);
    CHECK(f.selectedStations == 0x18);
    CHECK(f.readyStations == 0x18);
    CHECK(f.rounds == 4);

    // Stations of another weapon: the selection and its rounds stay.
    f.storesJettisoned(0x60, 7);
    CHECK(f.selectedStations == 0x18);
    CHECK(f.rounds == 4);

    // The stations loaded again: the selection as the jettison left it, until the weapon is chosen again.
    sky.load(1, kBomb, 2);
    sky.load(2, kBomb, 2);
    CHECK(f.selectedStations == 0x18);
    f.selectStation(sky.world(), 1);
    CHECK(f.selectedStations == 0x1E);
    CHECK(f.rounds == 8);
}

TEST_CASE("fire control: a counted reference keeps its object and tells it when the last lets go")
{
    class Counted final : public SimObject
    {
    public:
        void released() override
        {
            ++times;
        }

        int times = 0;
    };

    Counted a;
    Counted b;
    ObjectHold one;
    ObjectHold two;

    a.id = 7;
    one.set(&a);
    two.set(&a);
    CHECK(a.holds == 2);
    CHECK(one.id() == 7);
    one.set(&a); // the same again: nothing changes
    CHECK(a.holds == 2);
    one.set(&b);
    CHECK(a.holds == 1);
    CHECK(a.times == 0);
    two.set(nullptr);
    CHECK(a.times == 1);
    CHECK(two.id() == 0);
    one.set(nullptr);
    CHECK(b.times == 1);
}

TEST_CASE("fire control: the seeker's and close combat's lock: the last that fits, corrected the first")
{
    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        for (const int16_t mode : {kMasterBoresight, kMasterCloseCombat})
        {
            CAPTURE(mode);

            Sky sky;
            World& w = sky.world();

            w.corrections = {corrected ? static_cast<uint32_t>(data::Correction::LockSearch) : 0u};

            FireControl& f = sky.fire();
            Target other;

            other.flags = kObjectSteps;
            w.objects.add(other);
            other.side = 2;
            other.speed = 300;
            other.health = 50;
            other.pose = sky.target.pose;
            other.pose.position.x = 30000;
            other.flags = sky.target.flags;

            SimObject* const first = w.objects.first();

            REQUIRE((first == &other || first == &sky.target));

            SimObject* const last = first == &other ? static_cast<SimObject*>(&sky.target) : &other;

            sky.load(1, kHeatMissile, 1);
            sky.enter(mode);

            if (mode == kMasterBoresight)
            {
                sky.step(3202, kButtonLock);
                CHECK(f.groundTarget.get() == (corrected ? first : last));
            }
            else
            {
                f.flags = static_cast<uint16_t>(f.flags | FireControl::kEosSearching);
                sky.step(3216, kButtonLock);
                CHECK(f.target.get() == (corrected ? first : last));
            }

            f.groundTarget.set(nullptr);
            f.target.set(nullptr);
            w.objects.remove(other);
        }
    }
}

TEST_CASE("fire control: the anti-radar missile's lock keeps the last radar's distance, corrected the one found's")
{
    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        Sky sky;
        World& w = sky.world();

        w.corrections = {corrected ? static_cast<uint32_t>(data::Correction::LockSearch) : 0u};

        FireControl& f = sky.fire();
        PlayerAircraft& player = sky.player();

        sky.load(1, kRadarKiller, 1);
        sky.target.flags = kObjectAlive | kObjectSteps | kObjectOnGround;

        Target aside; // 45 degrees off the nose

        aside.flags = kObjectSteps;
        w.objects.add(aside);
        aside.side = 2;
        aside.health = 50;
        aside.pose.position = {20000, 60000, 20000};
        aside.flags = sky.target.flags;
        sky.enter(kMasterGround);
        player.radarWarning.radar[0] = sky.target.id;
        player.radarWarning.radar[1] = aside.id;
        player.radarWarning.radarCount = 2;
        sky.step(3202, kButtonLock);
        CHECK(f.groundTarget.get() == &sky.target);
        CHECK(f.offNose == (corrected ? 0x4000 : core::fixed::dot14(f.direction, player.pose.axes.axis[0])));
        CHECK((f.direction.z == 0) == corrected);
        f.groundTarget.set(nullptr);
        w.objects.remove(aside);
    }
}

TEST_CASE("fire control: the radar holds a point of the ground its beam never met, corrected it stays with the cursor")
{
    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        Sky sky;

        sky.world().corrections = {corrected ? static_cast<uint32_t>(data::Correction::GroundPoint) : 0u};

        FireControl& f = sky.fire();

        sky.enter(kMasterGround);
        f.flags = static_cast<uint16_t>(f.flags | FireControl::kRadarSearching);
        f.radarMode = FireControl::kRadarGroundCursor;
        f.cursorY = 0; // level: no ground there
        f.groundStep = 0;
        sky.step(3201);
        CHECK(f.pointSeen == 0);
        CHECK(f.radarMode == (corrected ? FireControl::kRadarGroundCursor : FireControl::kRadarGroundLocked));

        if (corrected)
        {
            CHECK(f.groundStep == 1);
        }
    }
}

TEST_CASE("fire control: an empty neighbour: a round counted off for it, corrected none and never selected again")
{
    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        Sky sky;
        World& w = sky.world();

        w.corrections = {corrected ? static_cast<uint32_t>(data::Correction::SpentStations) : 0u};

        FireControl& f = sky.fire();

        sky.load(1, kBomb, 3);
        sky.load(2, kBomb, 3);
        sky.load(3, kBomb, 3);
        w.keys.masterMode = kMasterCloseCombat;
        f.selectStation(w, 1);
        sky.load(2, kBomb, 0); // emptied, its place kept
        f.rounds = 6;
        f.readyStations = 0xA;
        f.aimMode = FireControl::kAimGunAir;
        f.radarMode = FireControl::kRadarOff;
        f.lastShotClock = 3200;
        sky.step(3205, kButtonFire);
        CHECK(f.rounds == 4);
        CHECK(sky.player().stations.station[1].count == 2);
        CHECK(sky.player().stations.station[3].count == (corrected ? 2 : 3));
        CHECK(f.readyStations == (corrected ? 0xA : 0xE)); // the empty one ready again
    }
}

TEST_CASE("fire control: the gun's mark on the ground: its height in the side's field, corrected each in its own")
{
    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        Sky sky;

        sky.world().corrections = {corrected ? static_cast<uint32_t>(data::Correction::AimMarks) : 0u};

        FireControl& f = sky.fire();

        sky.load(0, kGun, 100);
        sky.enter(kMasterGround);
        f.selectStation(sky.world(), 0);
        f.aimMode = FireControl::kAimGunGround;
        f.aimMarkX = 5;
        f.aimMarkY = 77;
        sky.step(3201);
        CHECK(f.aimMarkX == (corrected ? f.markAzimuth : f.markElevation));
        CHECK(f.aimMarkY == (corrected ? f.markElevation : 77));

        f.aimMode = FireControl::kAimCleared;
        f.aimMarkX = 5;
        f.aimMarkY = 77;
        sky.step(3202);
        CHECK(f.aimMarkX == 0);
        CHECK(f.aimMarkY == (corrected ? 0 : 77));
    }
}

TEST_CASE("fire control: the warning's lock lamp lit on by a search, corrected out with the lock")
{
    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        Sky sky;
        World& w = sky.world();

        w.corrections = {corrected ? static_cast<uint32_t>(data::Correction::WarningLamp) : 0u};

        PlayerAircraft& player = sky.player();

        player.receive(w, {sky.target.id, player.id, kMessageLocked, 1});

        const int32_t locked = player.radarWarning.lampUntil[0];

        CHECK((player.radarWarning.lamps & 1) != 0);
        CHECK(locked > 3200);
        w.clock = 3210;
        player.receive(w, {sky.target.id, player.id, kMessageSearched, 1});
        CHECK(player.radarWarning.lampUntil[0] == (corrected ? locked : locked + 10));
        player.receive(w, {sky.target.id, player.id, kMessageLocked, 1});
        CHECK(player.radarWarning.lampUntil[0] == locked + 10);
    }
}
