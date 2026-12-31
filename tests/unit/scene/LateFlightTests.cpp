// The words over the black picture while the player's flight is still to come (src/scene/LateFlight.h,
// .claude/docs/app.md "A flight that comes later"), and that all of them can be drawn.
#include "scene/LateFlight.h"

#include "scene/Notice.h"
#include "scene/TouchLettering.h"
#include "scene/Views.h"

#include "unit/Test.h"

#include <array>
#include <memory>
#include <span>
#include <string>
#include <string_view>

using namespace reborn;

namespace
{
constexpr uint32_t kNoon = 12 * 3600 * 16;

// A map without any block: the sea everywhere.
class NoMap final : public sim::MapFiles
{
public:
    std::span<const uint8_t> mapFile(std::string_view) override
    {
        return {};
    }
};

struct Waiting
{
    std::unique_ptr<sim::GameData> game = std::make_unique<sim::GameData>(); // (large: on the heap)
    std::unique_ptr<sim::World> world = std::make_unique<sim::World>(*game);
    scene::LateFlight late;

    Waiting()
    {
        world->clock = kNoon;
    }

    sim::FlightGroup& add(uint8_t type, uint8_t pilot, int32_t left, uint32_t delay)
    {
        sim::FlightGroup* group = world->newFlightGroup();

        REQUIRE(group != nullptr);
        group->record.type = type;
        group->record.pilots[0] = pilot;
        group->left = left;
        world->events.schedule(*group, delay, world->clock);

        return *group;
    }

    std::string words(bool keys)
    {
        return std::string(late.look(*world, keys));
    }
};
} // namespace

TEST_CASE("late flight: told when it comes until it is there")
{
    Waiting w;

    w.add(0, 1, 2, 60 * 16);      // a computer's
    w.add(3, 4, 1, 120 * 16);     // the player in a type he does not fly
    w.add(0, 4, 2, 88 * 60 * 16); // his
    CHECK(w.late.start(*w.world));
    CHECK(w.words(false) == "Your flight comes at 13:28:00");

    const std::string words = w.words(true);

    CHECK(words == "Your flight comes at 13:28:00. Ctrl+A: faster, Ctrl+Q: end");

    for (const char c : words)
    {
        CAPTURE(c);
        CHECK((c == ' ' || scene::touchTextWidth({&c, 1}) > 0.0f));
    }

    // All its strokes fit the room the program keeps for them.
    std::array<scene::TouchShape, 400> shapes{};
    const scene::TouchArea area{1280.0, 720.0, 1.0, 0.0, 0.0, 0.0, 0.0};
    const size_t count = scene::noticeShapes(words, false, area, nullptr, shapes);

    REQUIRE(count > 1);
    CHECK(count < shapes.size());

    const scene::TouchBox box = scene::noticeBox(words, area, nullptr);

    CHECK(static_cast<double>(shapes[count - 1].x) > box.x + box.halfWide - 25.0); // to its last letter
    CHECK(box.x + box.halfWide < area.width);

    w.world->playerPlaced = true;
    CHECK(w.words(true).empty());
    CHECK_FALSE(w.late.on());
}

TEST_CASE("late flight: past midnight, kept away by chance, nobody's")
{
    Waiting midnight;

    midnight.add(0, 4, 1, 13 * 3600 * 16 + 5 * 16);
    CHECK(midnight.late.start(*midnight.world));
    CHECK(midnight.words(false) == "Your flight comes at 01:00:05");

    Waiting away;

    away.add(0, 4, 0, 60 * 16);
    CHECK(away.late.start(*away.world));
    CHECK(away.words(true) == "Your flight does not come. Ctrl+Q: end");
    away.world->events.clear(); // its time went by
    CHECK(away.words(false) == "Your flight does not come");

    Waiting nobody;

    nobody.add(0, 3, 1, 60 * 16);
    CHECK_FALSE(nobody.late.start(*nobody.world));
    CHECK(nobody.words(true).empty());

    Waiting there;

    there.add(0, 4, 1, 60 * 16);
    there.world->playerPlaced = true;
    CHECK_FALSE(there.late.start(*there.world));
}

TEST_CASE("late flight: the place it begins at stands in for a picture of nothing")
{
    Waiting w;

    w.game->views.cockpitViewRect = {0, 0, 640, 480};
    w.game->views.screenAspect = {100, 100};

    sim::FlightGroup& group = w.add(0, 4, 1, 60 * 16);

    group.record.waypoints = 2;
    group.route[0].position = {3'200'000, 0, 6'400'000};
    group.route[1].position = {3'200'000, 32'000, 6'400'000 + 20'000 * 32}; // to the east
    REQUIRE(w.late.start(*w.world));

    const auto snapshot = std::make_unique<scene::FrameSnapshot>();

    CHECK(w.late.standsIn(*snapshot));
    CHECK_FALSE(w.late.placed());

    NoMap files;
    sim::Ground ground(files);

    REQUIRE(w.late.findPlace(*w.world, ground));
    w.late.showPlace(*snapshot);
    CHECK(snapshot->viewDrawn);
    CHECK(snapshot->view == scene::ViewKind::Outside);

    // 700 m west of it and 150 m above the sea, looking east and down to it.
    const core::fixed::Pose& eye = snapshot->camera.pose;

    CHECK(eye.position.x == 3'200'000);
    CHECK(eye.position.y == 150 * 32);
    CHECK(eye.position.z < 6'400'000 - 699 * 32);
    CHECK(eye.position.z > 6'400'000 - 701 * 32);
    CHECK(eye.axes.axis[2].z > 0x3E00);
    CHECK(eye.axes.axis[2].y < -0xB00);
    CHECK(eye.axes.axis[1].y < -0x3E00);
    CHECK(snapshot->camera.corners.right == 10000);
    CHECK(snapshot->camera.corners.bottom == 7500);

    // A view that has something to follow is left as it is.
    CHECK_FALSE(w.late.standsIn(*snapshot));
}

TEST_CASE("late flight: another aircraft in the world takes the outside view, once")
{
    Waiting w;

    w.game->views.cockpitViewRect = {0, 0, 640, 480};
    w.game->views.screenAspect = {100, 100};
    w.add(0, 4, 1, 60 * 16);
    REQUIRE(w.late.start(*w.world));

    const auto snapshot = std::make_unique<scene::FrameSnapshot>();

    w.world->viewKeysAllowed = 1;
    CHECK_FALSE(w.late.takesOutsideView(*w.world, *snapshot));

    const auto store = std::make_unique<sim::AiStore>();

    store->reset();
    w.world->aiStore = store.get();

    sim::AiAircraft* const other = w.world->newAiAircraft();

    REQUIRE(other != nullptr);
    other->kind = 5;
    w.game->kinds[5].radius = 10;
    other->flags = sim::kObjectAircraft | sim::kObjectSteps | sim::kObjectMoving | 0x10; // what F2 looks for
    w.world->objects.add(*other);
    w.world->viewKeysAllowed = 0; // the mission leaves the view keys out
    CHECK_FALSE(w.late.takesOutsideView(*w.world, *snapshot));
    w.world->viewKeysAllowed = 1;
    CHECK(w.late.takesOutsideView(*w.world, *snapshot));
    CHECK_FALSE(w.late.takesOutsideView(*w.world, *snapshot));

    // F2 then shows it, with the camera's corners no cockpit has set yet.
    scene::Views views;

    CHECK_FALSE(views.frame(*w.world));
    views.viewKey(*w.world, sim::kKeyF2);
    CHECK(views.frame(*w.world));
    CHECK(views.camera.subject.id == other->id);
    CHECK(views.camera.corners.right == 10000);
    CHECK(views.camera.corners.distance == 0x43A8);
}
