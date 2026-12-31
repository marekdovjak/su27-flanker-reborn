// The scene behind the menu's pages (menu.md "The live background"): the mission's bytes changed, the aircraft held in
// its room, the night lightened and the day left alone.
#include "scene/FrameSnapshot.h"
#include "scene/MenuScene.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <span>

using namespace reborn;

namespace
{
bool near(double a, double b)
{
    return a - b < 0.001 && b - a < 0.001;
}
} // namespace

TEST_CASE("menu scene: the mission's time of day and paint changed, nothing else")
{
    std::array<uint8_t, 64> mission{};

    for (size_t i = 0; i < mission.size(); ++i)
    {
        mission[i] = static_cast<uint8_t>(i + 1);
    }

    const std::array<uint8_t, 64> before = mission;

    // 12:50:30.5 in sixteenths of a second.
    const int64_t ms = ((12 * 60 + 50) * 60 + 30) * int64_t{1000} + 500;

    REQUIRE(scene::setMenuScene(mission, ms));

    const uint32_t clock =
        uint32_t{mission[8]} | uint32_t{mission[9]} << 8 | uint32_t{mission[10]} << 16 | uint32_t{mission[11]} << 24;

    CHECK(clock == ((12 * 60 + 50) * 60 + 30) * 16 + 8);
    CHECK(mission[17] == 0);

    for (size_t i = 0; i < mission.size(); ++i)
    {
        CAPTURE(i);
        CHECK((mission[i] == before[i] || (i >= 8 && i < 12) || i == 17));
    }

    CHECK_FALSE(scene::setMenuScene(std::span<uint8_t>(mission.data(), 17), ms));
}

TEST_CASE("menu scene: the aircraft in the middle of its room, farther away in a narrow one")
{
    const scene::MenuSceneShot whole = scene::menuSceneShot(640.0f, 360.0f, 0.0f, 640.0f);
    const scene::MenuSceneShot right = scene::menuSceneShot(640.0f, 360.0f, 280.0f, 640.0f);

    CHECK(near(right.axis - whole.axis, 140.0f));
    CHECK(near(right.look.zoom, whole.look.zoom)); // 360 pixels are room enough

    const scene::MenuSceneShot narrow = scene::menuSceneShot(640.0f, 360.0f, 440.0f, 640.0f);

    CHECK(narrow.look.zoom > 1.5 * whole.look.zoom);
    CHECK(narrow.look.heading == whole.look.heading);

    // Never past the farthest, and no room at all is as the whole one.
    CHECK(scene::menuSceneShot(640.0f, 360.0f, 600.0f, 610.0f).look.zoom < 1.7);
    CHECK(near(scene::menuSceneShot(640.0f, 360.0f, 0.0f, 0.0f).look.zoom, whole.look.zoom));
    CHECK(scene::kMenuSceneNearest < scene::kMenuSceneFarthest);
}

TEST_CASE("menu scene: the night lightened as a whole, the day as it is")
{
    const reborn::test::Owned<scene::FrameSnapshot> snapshot;

    const auto fill = [&](uint8_t r, uint8_t g, uint8_t b)
    {
        for (data::Rgb& colour : snapshot->palette)
        {
            colour = {r, g, b};
        }
    };

    fill(4, 6, 8);
    snapshot->timeOfDay.ambient = 100;
    snapshot->timeOfDay.sunLight = 200;
    scene::lightenMenuNight(*snapshot);
    CHECK(snapshot->timeOfDay.ambient > 100);
    CHECK(snapshot->timeOfDay.sunLight > 200);

    const data::Rgb night = snapshot->palette[200];

    CHECK(night.r > 4);
    CHECK(night.b > night.g);
    CHECK(night.g > night.r);
    CHECK(int{snapshot->palette[10].r} == 4); // not one of those that darken with the day
    fill(90, 120, 200);
    snapshot->timeOfDay.ambient = 12000;
    snapshot->timeOfDay.sunLight = 14000;
    scene::lightenMenuNight(*snapshot);
    CHECK(snapshot->timeOfDay.ambient == 12000);
    CHECK(snapshot->timeOfDay.sunLight == 14000);
    CHECK(int{snapshot->palette[200].r} == 90);
}
