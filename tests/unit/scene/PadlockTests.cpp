// scene's padlock without the game, on values worked out by hand: what numpad * chooses in each master mode, the pan
// following it and the fire control's look, how long it lasts out of sight before and from FM12 on, what lets it go,
// the pan kept above the padlock's floor; every platform (.claude/docs/scene.md "The padlock"). The tables here are
// straight lines, so only 0, 45, 90 and 180 degrees are used. The original's own routines:
// tests/unit/fsimcode/PadlockOriginalTests.cpp.
#include "scene/Views.h"
#include "sim/Keys.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>

using namespace reborn;
using namespace reborn::scene;
using core::fixed::Vector3i;

namespace
{
constexpr int32_t kHeight = 60000;
constexpr Vector3i kAirfield{100000, 0, 0};

const sim::GameData& testGame()
{
    static sim::GameData* game = nullptr;

    if (game != nullptr)
    {
        return *game;
    }

    game = new sim::GameData();

    for (size_t i = 0; i < game->trig.sine.size(); ++i)
    {
        game->trig.sine[i] = static_cast<uint16_t>(i < 256 ? i * 64 : 0x4000);
    }

    for (size_t i = 0; i < game->trig.arctangent.size(); ++i)
    {
        game->trig.arctangent[i] = static_cast<uint16_t>(i * 8);
    }

    data::ViewTables& views = game->views;

    views.cockpitViewRect = {0, 0, 640, 480};
    views.screenAspect = {100, 100};
    views.cockpitBottoms = {368, 580, 662, 704, 724};
    views.padlockFloor = {0, 100, 200, 100, 400, -100, 800, -200, 10000, -200};

    for (data::AirfieldData& airfield : game->tables.airfields)
    {
        airfield.position = {9000000, 0, 0};
    }

    game->tables.airfields[2].position = kAirfield;

    return *game;
}

class Target final : public sim::SimObject
{
};

// The player level along x in the cockpit view, two aircraft ahead of it.
class Cockpit
{
public:
    Cockpit() : world_(new sim::World(testGame()))
    {
        sim::World& w = *world_;

        w.version = data::MissionVersion::FM15;
        w.airfields.reset(w.game.tables);
        w.player.flags = sim::kObjectSteps; // (what steps goes into the list the padlock reads)
        w.objects.add(w.player);
        w.player.flags = sim::kObjectAlive | sim::kObjectSteps | sim::kObjectAircraft;
        w.player.drawn.axes = core::fixed::identityAxes();
        w.player.drawn.position = {0, kHeight, 0};

        for (Target* target : {&one, &two})
        {
            target->flags = sim::kObjectSteps;
            w.objects.add(*target);
            target->flags = sim::kObjectAlive | sim::kObjectSteps | sim::kObjectAircraft | sim::kObjectTarget;
            target->drawn.axes = core::fixed::identityAxes();
            target->drawn.position = {40000, kHeight, 0};
        }

        views.subject.set(&w.player);
        views.followedPlayer = true;
        views.current = ViewKind::Cockpit;
        views.wanted = ViewKind::Cockpit;
        views.camera.rect.set(0, 0, 640, 480);
        views.frame(w);
    }

    ~Cockpit()
    {
        delete world_;
    }

    Cockpit(const Cockpit&) = delete;
    Cockpit& operator=(const Cockpit&) = delete;

    sim::World& world()
    {
        return *world_;
    }

    void key(uint8_t code)
    {
        views.viewCommand(*world_, code);
    }

    void picture()
    {
        views.frame(*world_);
    }

    uint8_t padlocked() const
    {
        return static_cast<uint8_t>(views.cockpit.state & kCockpitPadlockAny);
    }

    Target one;
    Target two;
    Views views;

private:
    sim::World* world_;
};
} // namespace

TEST_CASE("padlock: the next aircraft ahead at each press, the look following it")
{
    Cockpit c;

    c.key(sim::kKeyNumStar);
    CHECK(c.padlocked() == kCockpitPadlockAircraft);

    const sim::SimObject* first = c.views.padlock.target.get();

    REQUIRE(first != nullptr);
    c.key(sim::kKeyNumStar);

    const sim::SimObject* second = c.views.padlock.target.get();

    CHECK(second != first);
    CHECK((second == &c.one || second == &c.two));
    c.key(sim::kKeyNumStar);
    CHECK(c.views.padlock.target.get() == first);

    // 45 degrees to the right: 480 pixels of 1,280 for 120 degrees.
    Target& target = first == &c.one ? c.one : c.two;

    target.drawn.position = {30000, kHeight, 30000};
    c.picture();
    CHECK(c.views.cockpit.lookX == 480);
    CHECK(c.views.cockpit.lookY == 0);
    CHECK(c.world().input.lookAzimuth == 0x800);
    CHECK(c.world().input.lookElevation == 0);
    CHECK(c.views.padlock.hold == 0x50);
    CHECK(c.views.camera.rect.bottom == 0x1E0 - 1);

    // A key of the pan ends it and keeps the aircraft; / lets go of that too.
    c.key(sim::kKeyNum5);
    CHECK(c.padlocked() == 0);
    CHECK(c.views.cockpit.lookX == 0);
    CHECK(c.views.padlock.target.get() == first);
    c.picture();
    CHECK(c.views.cockpit.lookX == 0);
    c.key(sim::kKeyNumSlash);
    CHECK(c.views.padlock.target.get() == nullptr);
}

TEST_CASE("padlock: only a target aircraft alive to it, near and ahead")
{
    Cockpit c;

    c.two.flags &= ~sim::kObjectAircraft;
    c.one.drawn.position = {0, kHeight, 40000}; // 90 degrees off
    c.key(sim::kKeyNumStar);
    CHECK(c.padlocked() == 0);
    c.one.drawn.position = {0x46501, kHeight, 0}; // a unit too far
    c.key(sim::kKeyNumStar);
    CHECK(c.padlocked() == 0);
    c.one.drawn.position = {0x46500, kHeight, 0};
    c.one.flags &= ~sim::kObjectTarget;
    c.key(sim::kKeyNumStar);
    CHECK(c.padlocked() == 0);
    c.one.flags |= sim::kObjectTarget;
    c.key(sim::kKeyNumStar);
    CHECK(c.padlocked() == kCockpitPadlockAircraft);
    CHECK(c.views.padlock.target.get() == &c.one);
}

TEST_CASE("padlock: out of sight it lasts 80 pictures, then the look goes ahead")
{
    for (const data::MissionVersion version : {data::MissionVersion::FM11, data::MissionVersion::FM15})
    {
        Cockpit c;

        c.world().version = version;
        c.two.flags = sim::kObjectSteps;
        c.key(sim::kKeyNumStar);
        c.one.drawn.position = {0, kHeight, 40000};
        c.picture();
        CHECK(c.views.cockpit.lookX == 960); // 90 degrees
        c.one.drawn.position = {-40000, kHeight, 0};

        for (int32_t picture = 1; picture < 0x50; ++picture)
        {
            c.picture();
        }

        CHECK(c.padlocked() == kCockpitPadlockAircraft);
        CHECK(c.views.padlock.hold == 1);

        // From FM12 on the look goes on to its end; before it stays where the aircraft was last seen.
        const bool follows = version == data::MissionVersion::FM15;

        CHECK(c.views.cockpit.lookX == (follows ? 0x500 : 960));
        CHECK(c.world().input.lookAzimuth == (follows ? 0x1555 : 0x1000));
        c.picture();
        CHECK(c.padlocked() == 0);
        CHECK(c.views.padlock.target.get() == nullptr);
        CHECK(c.views.cockpit.lookX == 0);
        CHECK(c.world().input.lookAzimuth == 0);
    }
}

TEST_CASE("padlock: an aircraft no longer alive is let go at the next picture")
{
    Cockpit c;

    c.key(sim::kKeyNumStar);

    sim::SimObject* target = c.views.padlock.target.get();

    REQUIRE(target != nullptr);
    target->flags &= ~sim::kObjectAlive;
    c.picture();
    CHECK(c.padlocked() == 0);
    CHECK(c.views.padlock.target.get() == nullptr);
}

TEST_CASE("padlock: the nearest airfield returning and landing, the ground under the aim mark")
{
    Cockpit c;

    c.world().player.navigation.mode = sim::Navigation::kReturn;
    c.key(sim::kKeyNumStar);
    CHECK(c.padlocked() == kCockpitPadlockAirfield);
    CHECK(c.views.padlock.airfield == 2);
    CHECK(c.views.padlock.target.get() == nullptr);
    c.key(sim::kKeyNumSlash);
    CHECK(c.padlocked() == 0);

    // Farther than 15 km: nothing, no aircraft instead.
    c.world().player.drawn.position = {-600000, kHeight, 0};
    c.key(sim::kKeyNumStar);
    CHECK(c.padlocked() == 0);

    Cockpit g;

    g.world().keys.masterMode = sim::kMasterGround;
    g.world().player.fireControl.aimMode = sim::FireControl::kAimBombs;
    g.world().player.fireControl.markElevation = -0x800; // 45 degrees down
    g.key(sim::kKeyNumStar);
    CHECK(g.padlocked() == kCockpitPadlockGround);
    CHECK(g.views.padlock.airfield == CockpitPadlock::kGroundPoint);
    CHECK(g.views.padlock.ground.y == 0);
    CHECK(g.views.padlock.ground.x > kHeight - 100);
    CHECK(g.views.padlock.ground.x < kHeight + 100);
    CHECK(g.views.padlock.ground.z == 0);

    // Another aim: the next aircraft.
    g.key(sim::kKeyNumSlash);
    g.world().player.fireControl.aimMode = sim::FireControl::kAimMissile;
    g.key(sim::kKeyNumStar);
    CHECK(g.padlocked() == kCockpitPadlockAircraft);
}

TEST_CASE("padlock: the pan evened to 4 and 2 pixels and kept above the floor")
{
    const data::ViewTables& tables = testGame().views;
    ViewRect rect;

    rect.set(0, 0, 640, 480);

    CockpitViewState cockpit;

    cockpit.state = kCockpitPadlockAircraft | kCockpitChooseItems;

    const auto pan = [&](int16_t x, int16_t y)
    {
        cockpit.lookX = x;
        cockpit.lookY = y;

        return applyCockpitPan(cockpit, rect, tables, false, kHudCentreY);
    };

    CHECK(!pan(0, 0).fireControl); // the fire control's look is the padlock's
    CHECK(cockpit.lookY == 100);
    pan(303, 0); // halfway from 100 to -100
    CHECK(cockpit.lookX == 300);
    CHECK(cockpit.lookY == 0);
    pan(-300, -50); // the same to the left
    CHECK(cockpit.lookX == -300);
    CHECK(cockpit.lookY == 0);
    pan(600, -240); // halfway from -100 to -200
    CHECK(cockpit.lookY == -150);
    pan(600, 151);
    CHECK(cockpit.lookY == 150);
}
