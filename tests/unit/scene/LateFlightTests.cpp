// The words over the black picture while the player's flight is still to come (src/scene/LateFlight.h,
// .claude/docs/app.md "A flight that comes later"), and that all of them can be drawn.
#include "scene/LateFlight.h"

#include "scene/Notice.h"
#include "scene/TouchLettering.h"

#include "unit/Test.h"

#include <array>
#include <memory>
#include <string>

using namespace reborn;

namespace
{
constexpr uint32_t kNoon = 12 * 3600 * 16;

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
