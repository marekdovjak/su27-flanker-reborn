// The views that follow a weapon without the game (every platform; .claude/docs/scene.md "The views that follow a
// weapon", "The chase view", "After an ejection and a crash"): what F5 and F7 look at when the aircraft watched
// releases a body, how long they stay at its end and where they go back to; the chase camera's lag; the views taken
// over by the ejection seat and by the flight's end; the cockpit's shake counted down; a track's keys in a view still
// to build. The recorded flights show the same views (verification.md "The pictures' ratchet").
#include "data/TrackSteps.h"
#include "scene/FrameSnapshot.h"
#include "scene/Views.h"
#include "sim/GuidedBody.h"
#include "sim/Keys.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <cstdint>

using namespace reborn;
using namespace reborn::scene;
using core::fixed::Vector3i;

namespace
{
constexpr int32_t kHeight = 60000;
constexpr uint16_t kAircraftKind = 1;
constexpr uint16_t kBodyKind = 2;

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
    game->kinds[kAircraftKind].radius = 40;
    game->kinds[kBodyKind].radius = 10;

    return *game;
}

class Body final : public sim::SimObject
{
};

constexpr uint32_t kAircraftFlags = sim::kObjectAlive | sim::kObjectSteps | sim::kObjectAircraft | sim::kObjectMoving;

// The player flying level along x, another aircraft and a body to release.
class Flight
{
public:
    Flight() : world_(new sim::World(testGame()))
    {
        sim::World& w = *world_;

        w.player.kind = kAircraftKind;
        place(w.player, kAircraftFlags, {0, kHeight, 0});
        other.kind = kAircraftKind;
        place(other, kAircraftFlags & ~uint32_t{sim::kObjectAircraft}, {90000, kHeight, 0});
        body.kind = kBodyKind;
        place(body, sim::kObjectAlive | sim::kObjectSteps | sim::kObjectMoving, {0, kHeight - 100, 0});
        views.subject.set(&w.player);
        views.followedPlayer = true;
        views.current = ViewKind::Cockpit;
        views.wanted = ViewKind::Cockpit;
        views.camera.rect.set(0, 0, 640, 480);
        views.frame(w);
    }

    ~Flight()
    {
        delete world_;
    }

    Flight(const Flight&) = delete;
    Flight& operator=(const Flight&) = delete;

    void place(sim::SimObject& object, uint32_t flags, const Vector3i& at)
    {
        object.flags = sim::kObjectSteps;
        world_->objects.add(object);
        object.flags = flags;
        move(object, at);
    }

    static void move(sim::SimObject& object, const Vector3i& at)
    {
        object.pose.axes = core::fixed::identityAxes();
        object.pose.position = at;
        object.drawn = object.pose;
    }

    sim::World& world()
    {
        return *world_;
    }

    void picture(uint32_t steps = 1)
    {
        world_->clock += steps;
        world_->frameClock.steps += steps;
        views.frame(*world_);
    }

    void key(uint8_t code)
    {
        views.viewKey(*world_, code);
        picture();
    }

    Body other;
    Body body;
    Views views;

private:
    sim::World* world_;
};
} // namespace

TEST_CASE("weapon views: F5 and F7 take the body the watched aircraft releases and go back to it at the body's end")
{
    for (const uint8_t key : {uint8_t{sim::kKeyF5}, uint8_t{sim::kKeyF7}})
    {
        CAPTURE(key);

        Flight f;

        f.key(key);

        const ViewKind view = key == sim::kKeyF5 ? ViewKind::OutsidePlus : ViewKind::ChasePlus;

        REQUIRE(f.views.current == view);

        OutsideViewState& state = view == ViewKind::OutsidePlus ? f.views.outsidePlus : f.views.chasePlus;

        CHECK(state.object.get() == &f.world().player);

        const int16_t before = state.distance;
        const int32_t away = f.views.outsideDistance;

        // Another's release is not followed.
        f.views.weaponReleased(f.world(), f.other, f.body);
        f.picture();
        CHECK(state.object.get() == &f.world().player);

        // Its own is, from as far away in the body's own radius (a quarter of the aircraft's).
        f.views.weaponReleased(f.world(), f.world().player, f.body);
        f.picture();
        CHECK(state.object.get() == &f.body);
        CHECK(state.distance == static_cast<int16_t>(away / 10));
        CHECK(f.views.camera.subject.id == f.body.id);

        // Its end: looked at a while more, then the aircraft again, as far as before.
        f.body.flags &= ~uint32_t{sim::kObjectAlive};
        f.picture();
        CHECK(state.object.get() == &f.body);

        const uint32_t stays = view == ViewKind::OutsidePlus ? 0x120 : 0x30;

        f.picture(stays - 1);
        CHECK(state.object.get() == &f.body);
        f.picture(2);
        CHECK(state.object.get() == &f.world().player);
        CHECK(state.distance == before);
    }
}

TEST_CASE("weapon views: F5 looking at a body's end is not taken by the next release, and goes back as far as before")
{
    Flight f;
    Body second;

    second.kind = kBodyKind;
    f.place(second, sim::kObjectAlive | sim::kObjectSteps | sim::kObjectMoving, {0, kHeight - 100, 0});
    f.key(sim::kKeyF5);

    OutsideViewState& state = f.views.outsidePlus;
    const int16_t before = state.distance;

    f.views.weaponReleased(f.world(), f.world().player, f.body);
    f.picture();
    REQUIRE(state.object.get() == &f.body);
    f.body.flags &= ~uint32_t{sim::kObjectAlive};
    f.picture();

    // The second release while the first one's end is watched: the end is watched on.
    f.views.weaponReleased(f.world(), f.world().player, second);
    f.picture();
    CHECK(state.object.get() == &f.body);
    f.picture(0x120 - 2);
    CHECK(state.object.get() == &f.body);

    // Then the aircraft again at the distance before; the release it made meanwhile is forgotten (the original's).
    f.picture(2);
    CHECK(state.object.get() == &f.world().player);
    CHECK(state.distance == before);
    f.picture();
    CHECK(state.object.get() == &f.world().player);
}

TEST_CASE("weapon views: a missile that went off tells the picture how long its explosion stays")
{
    Flight f;
    sim::GuidedBody body;

    body.kind = kBodyKind;
    f.place(body, sim::kObjectAlive | sim::kObjectSteps | sim::kObjectMoving, {60000, kHeight, 0});
    body.age = 5;

    DrawnObject flying;

    REQUIRE(bodyStateWords(f.world(), body, flying));
    CHECK(flying.stateCount == 2);
    CHECK(flying.states[1] == 5);
    CHECK(flying.stepsLeft == -1);
    body.state = sim::GuidedBody::kWentOff;

    DrawnObject burst;

    REQUIRE(bodyStateWords(f.world(), body, burst));
    CHECK(burst.states[1] == 5);
    CHECK(burst.stepsLeft == 11);
    body.age = 16; // the last step it is there
    REQUIRE(bodyStateWords(f.world(), body, burst));
    CHECK(burst.stepsLeft == 0);
}

TEST_CASE("weapon views: a missile at the player is followed for a video alone")
{
    for (const bool asked : {false, true})
    {
        CAPTURE(asked);

        Flight f;

        f.world().watchIncoming = asked;
        f.world().playerSide = 1;

        sim::GuidedBody incoming;

        incoming.kind = kBodyKind;
        incoming.side = 2;
        f.place(incoming, sim::kObjectAlive | sim::kObjectSteps | sim::kObjectMoving, {60000, kHeight, 0});
        f.key(sim::kKeyF5);
        f.picture();
        CHECK(f.views.outsidePlus.object.get() == &f.world().player); // it flies at nobody

        incoming.target.set(&f.world().player);
        incoming.side = 1;
        f.picture();
        CHECK(f.views.outsidePlus.object.get() == &f.world().player); // of the player's own side
        incoming.side = 2;
        f.picture();

        const sim::SimObject* const watched = f.views.outsidePlus.object.get();

        CHECK(watched == (asked ? static_cast<const sim::SimObject*>(&incoming) : &f.world().player));
        incoming.target.set(nullptr);
        f.views.outsidePlus.object.set(nullptr);
        f.views.weaponsOf.set(nullptr);
        f.world().objects.remove(incoming);
    }
}

TEST_CASE("weapon views: the outside view F2 follows no weapon")
{
    Flight f;

    f.key(sim::kKeyF2);
    REQUIRE(f.views.current == ViewKind::Outside);
    f.views.weaponReleased(f.world(), f.world().player, f.body);
    f.picture();
    CHECK(f.views.outside.object.get() == &f.world().player);
}

TEST_CASE("weapon views: the chase camera behind its object, lagging after a jump and catching up")
{
    Flight f;

    f.key(sim::kKeyF7);
    f.views.weaponReleased(f.world(), f.world().player, f.body);
    f.picture();
    REQUIRE(f.views.chasePlus.object.get() == &f.body);

    // At rest behind it, on its level or above it.
    for (int i = 0; i < 400; ++i)
    {
        f.picture();
    }

    const Vector3i rest = f.views.camera.pose.position;

    CHECK(rest.x < 0);
    CHECK(rest.z > -200);
    CHECK(rest.z < 200);
    CHECK(f.views.camera.subject.lags);
    f.picture();
    CHECK(f.views.camera.pose.position.x == rest.x);

    // The object jumps on: the camera a part of the way after one picture, all of it after many.
    Flight::move(f.body, {4000, kHeight - 100, 0});
    f.picture();

    const int32_t first = f.views.camera.pose.position.x - rest.x;

    CHECK(first > 0);
    CHECK(first < 1000);

    for (int i = 0; i < 2000; ++i)
    {
        f.picture();
    }

    const int32_t whole = f.views.camera.pose.position.x - rest.x;

    CHECK(whole > 3950); // (the shifts leave the last few units)
    CHECK(whole < 4010);
}

TEST_CASE("weapon views: the pilot's seat takes the views over, the flight's end the outside view")
{
    Flight f;

    f.key(sim::kKeyF2);
    CHECK(f.views.outside.object.get() == &f.world().player);

    // Another's seat changes nothing.
    f.views.seatMade(f.world(), f.other, f.body);
    CHECK(f.views.subject.get() == &f.world().player);
    f.views.seatMade(f.world(), f.world().player, f.body);
    CHECK(f.views.subject.get() == &f.body);

    Flight g;

    REQUIRE(g.views.current == ViewKind::Cockpit);
    g.views.flightOver(g.world());
    CHECK(g.views.current == ViewKind::Outside);
    CHECK(g.views.wanted == ViewKind::Outside);
    CHECK(g.views.gLoad == 0);
}

TEST_CASE("weapon views: a track's keys in the map are the map's")
{
    // The map F10 in a track played: the numpad after it is that view's, not the cockpit's; the cockpit's look is told
    // to the fire control when the seat is made, so it has to be the original's.
    const uint8_t bytes[] = {200, 0x60};
    data::TrackSteps steps;

    REQUIRE(steps.open(bytes, 0) == data::TrackError::None);

    Flight f;

    f.world().version = data::MissionVersion::FM10;
    f.world().track.begin(steps, f.world().clock);
    f.key(sim::kKeyNum4);
    CHECK(f.views.cockpit.lookX == -0x140);

    // (An FM10 track's key is the next picture's: until then the view before takes the keys.)
    f.views.viewKey(f.world(), sim::kKeyF10);
    f.key(sim::kKeyNum4);
    CHECK(f.views.cockpit.lookX == -0x280);
    REQUIRE(f.views.current == ViewKind::Map);

    const int32_t z = f.views.map.position.z;

    f.key(sim::kKeyNum4);
    f.views.viewCommand(f.world(), sim::kKeyNum4);
    CHECK(f.views.cockpit.lookX == -0x280);
    CHECK(f.views.map.position.z < z);

    // The peek is the cockpit's from any view (entered: its look ahead), and goes back to that one.
    f.key(sim::kKeyNum0);
    CHECK(f.views.cockpit.lookY == -0xF0);
    f.key(sim::kKeyNum0 | sim::kKeyReleased);
    CHECK(f.views.current == ViewKind::Map);

    const int32_t lookX = f.views.cockpit.lookX;

    f.key(sim::kKeyNum4);
    CHECK(f.views.cockpit.lookX == lookX);

    // Back in the cockpit the keys are its own again.
    f.key(sim::kKeyF1);

    const int32_t back = f.views.cockpit.lookX;

    f.key(sim::kKeyNum4);
    CHECK(f.views.cockpit.lookX == back - 0x140);

    // Flown live the map takes them at once.
    Flight g;

    g.key(sim::kKeyF10);
    CHECK(g.views.current == ViewKind::Map);
    g.key(sim::kKeyNum4);
    CHECK(g.views.cockpit.lookX == 0);
}

TEST_CASE("weapon views: the cockpit's shake, a pixel lower every other picture until its pictures are out")
{
    Flight f;

    f.world().player.shake.pictures = 5;

    const bool lower[] = {true, false, true, false, true, false, false};

    for (const bool wanted : lower)
    {
        f.picture();
        CHECK(f.views.cockpitLower == wanted);
    }

    CHECK(f.world().player.shake.pictures == 0);
}
