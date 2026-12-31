// The change of detail made soft, without GL (src/render/modern/PictureFade.cpp; render-modern.md "The fade"): how much
// of a thing shows by its distances now and a quarter of a second ago, and where the eye was then: at a steady flight,
// standing, after a jump, a pause and in another view, at any refresh rate.
#include "render/modern/PictureFade.h"

#include "render/modern/ModernCamera.h"
#include "unit/Test.h"

#include <cstdint>

namespace modern = reborn::render::modern;

namespace
{
bool closeTo(float a, float b, float within)
{
    return a - b <= within && b - a <= within;
}

modern::ModernCamera eyeAt(int32_t x, int32_t y, int32_t z)
{
    modern::ModernCamera camera;

    camera.position = {x, y, z};
    camera.axes = {modern::Vec3{1.0f, 0.0f, 0.0f}, modern::Vec3{0.0f, -1.0f, 0.0f}, modern::Vec3{0.0f, 0.0f, 1.0f}};

    return camera;
}
} // namespace

TEST_CASE("modern fade: how much shows: the part of the time within the reach, all or nothing without a crossing")
{
    CHECK(modern::fadeShare(true, 10.0f, 10.0f) == 1.0f);
    CHECK(modern::fadeShare(true, 10.0f, 300.0f) == 1.0f);
    CHECK(modern::fadeShare(false, -10.0f, -10.0f) == 0.0f);
    CHECK(modern::fadeShare(false, -10.0f, -300.0f) == 0.0f);

    // Coming nearer: 20 of 60 of the way within; going away: 20 of 60 still within.
    CHECK(closeTo(modern::fadeShare(true, 20.0f, -40.0f), 1.0f / 3.0f, 0.0001f));
    CHECK(closeTo(modern::fadeShare(false, -40.0f, 20.0f), 1.0f / 3.0f, 0.0001f));

    // At the edge.
    CHECK(modern::fadeShare(true, 0.0f, 0.0f) == 1.0f);
    CHECK(modern::fadeShare(true, 0.0f, -5.0f) == 0.0f);
    CHECK(modern::fadeShare(false, -5.0f, 0.0f) == 0.0f);
    CHECK(modern::fadeShare(false, 0.0f, 0.0f) == 0.0f);
}

TEST_CASE("modern fade: where the eye was a quarter of a second ago, at any refresh rate")
{
    // 256 m/s ahead, 8192 units a second, 64 steps a second.
    for (const uint32_t rate : {30u, 60u, 144u, 1000u})
    {
        CAPTURE(rate);

        modern::EyeHistory eyes;
        modern::Fade fade;

        for (uint32_t i = 0; i <= rate; ++i)
        {
            const double seconds = static_cast<double>(i) / rate;

            fade = eyes.take(1000000 + static_cast<uint64_t>(seconds * 1000000.0),
                             eyeAt(5, 100, static_cast<int32_t>(seconds * 8192.0)), 500.0 + seconds * 64.0, 1);
            CHECK(fade.on);

            if (i == 0)
            {
                CHECK(fade.moved.z == 0.0f);
                CHECK(fade.steps == 0.0f);
            }
        }

        CHECK(closeTo(fade.moved.z, 2048.0f, 4.0f));
        CHECK(closeTo(fade.steps, 16.0f, 0.05f));
        CHECK(fade.moved.x == 0.0f);
        CHECK(fade.moved.y == 0.0f);
        CHECK(fade.axes[2].z == 1.0f);

        // Standing still: a quarter of a second later no way is left.
        for (uint32_t i = 1; i <= rate / 2; ++i)
        {
            fade = eyes.take(2000000 + uint64_t{i} * 1000000 / rate, eyeAt(5, 100, 8192), 564.0, 1);
        }

        CHECK(fade.moved.z == 0.0f);
        CHECK(fade.steps == 0.0f);
    }
}

TEST_CASE("modern fade: begun anew by a jump, a pause, another view and a time that goes back")
{
    const auto flown = [](modern::EyeHistory& eyes)
    {
        modern::Fade fade;

        for (uint32_t i = 0; i <= 30; ++i)
        {
            fade = eyes.take(1000000 + uint64_t{i} * 16000, eyeAt(0, 0, static_cast<int32_t>(i * 100)), i, 1);
        }

        return fade.moved.z; // the eye at 3000 at 1,480,000
    };

    modern::EyeHistory eyes;

    REQUIRE(flown(eyes) > 1000.0f);
    CHECK(eyes.take(1496000, eyeAt(0, 0, 3100), 31.0, 1).moved.z > 1000.0f);
    CHECK(eyes.take(1512000, eyeAt(0, 0, 3100 + 1000 * 32), 32.0, 1).moved.z == 0.0f); // a jump of a kilometre
    eyes.clear();
    REQUIRE(flown(eyes) > 1000.0f);
    CHECK(eyes.take(2100000, eyeAt(0, 0, 3100), 31.0, 1).moved.z == 0.0f); // a pause
    eyes.clear();
    REQUIRE(flown(eyes) > 1000.0f);
    CHECK(eyes.take(1496000, eyeAt(0, 0, 3100), 31.0, 2).moved.z == 0.0f); // another view
    eyes.clear();
    REQUIRE(flown(eyes) > 1000.0f);
    CHECK(eyes.take(1400000, eyeAt(0, 0, 3100), 31.0, 1).moved.z == 0.0f); // the time back
}
