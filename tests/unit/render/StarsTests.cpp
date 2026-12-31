// The night sky's stars and a lamp's glow without GL (src/render/modern/Stars.cpp, LampGlow.h; render-modern.md "The
// night's lights"): the catalogue always the same, over the upper half of the sky, few bright and many faint; how
// strongly it shows by the day's colour of the sky's highest band, by the palette's fade and under the clouds; the
// glow's sizes and its light by the distance.
#include "render/modern/LampGlow.h"
#include "render/modern/ModernCamera.h"
#include "render/modern/SkyBackdrop.h"
#include "render/modern/Stars.h"

#include "data/TimeOfDay.h"
#include "scene/FrameSnapshot.h"
#include "unit/Test.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace modern = reborn::render::modern;
namespace data = reborn::data;
namespace scene = reborn::scene;

namespace
{
bool closeTo(float a, float b, float within)
{
    return a - b <= within && b - a <= within;
}
} // namespace

TEST_CASE("modern stars: the same catalogue every time, over the upper half of the sky, few bright and many faint")
{
    static std::array<modern::Star, modern::kStars> stars;
    static std::array<modern::Star, modern::kStars> again;

    modern::makeStars(stars);
    modern::makeStars(again);

    size_t wrong = 0;
    size_t bright = 0;
    size_t faint = 0;
    std::array<size_t, 4> quarters{};
    size_t high = 0;

    for (size_t i = 0; i < stars.size(); ++i)
    {
        const modern::Star& s = stars[i];
        const modern::Star& t = again[i];
        const bool same = s.direction.x == t.direction.x && s.direction.y == t.direction.y &&
                          s.direction.z == t.direction.z && s.brightness == t.brightness && s.warmth == t.warmth;
        const bool good = same && closeTo(modern::dot(s.direction, s.direction), 1.0f, 0.001f) &&
                          s.direction.y >= 0.0f && s.brightness >= 0.09f && s.brightness <= 1.0f && s.warmth >= -1.0f &&
                          s.warmth <= 1.0f;

        wrong += good ? 0 : 1;
        bright += s.brightness > 0.5f ? 1 : 0;
        faint += s.brightness < 0.2f ? 1 : 0;
        ++quarters[(s.direction.x < 0.0f ? 0u : 1u) + (s.direction.z < 0.0f ? 0u : 2u)];
        high += s.direction.y > 0.5f ? 1 : 0;
    }

    CHECK(wrong == 0);
    CHECK(bright > 10);
    CHECK(bright < stars.size() / 20);
    CHECK(faint > stars.size() / 2);

    for (const size_t quarter : quarters)
    {
        CHECK(quarter > stars.size() / 5);
        CHECK(quarter < stars.size() * 3 / 10);
    }

    // Even over the sphere: half of the upper half lies above 30 degrees.
    CHECK(high > stars.size() * 45 / 100);
    CHECK(high < stars.size() * 55 / 100);
}

TEST_CASE("modern stars: none by day, whole at night, weaker with the palette's fade, none under the clouds")
{
    scene::FrameSnapshot& s = *new scene::FrameSnapshot();
    data::PictureTables& tables = *new data::PictureTables();
    modern::ModernCamera camera;

    camera.position = {0, 32000, 0};
    CHECK(modern::starStrength(s, camera, tables) == 0.0f); // no sky bands

    constexpr size_t kPlace = 5;

    tables.skyBandsHead.groundCount = 1;
    tables.skyBands[0].colour = static_cast<uint8_t>(data::kDayColoursFirst + kPlace);

    const auto colour = [&s](uint8_t r, uint8_t g, uint8_t b)
    {
        s.timeOfDay.dayColours[3 * kPlace] = r;
        s.timeOfDay.dayColours[3 * kPlace + 1] = g;
        s.timeOfDay.dayColours[3 * kPlace + 2] = b;
    };

    colour(20, 60, 160);
    CHECK(modern::starStrength(s, camera, tables) == 0.0f);
    colour(0, 0, 88);
    CHECK(modern::starStrength(s, camera, tables) == 0.0f);
    colour(0, 62, 10); // half way, by the strongest part
    CHECK(closeTo(modern::starStrength(s, camera, tables), 0.5f, 0.001f));
    colour(4, 10, 17);
    CHECK(modern::starStrength(s, camera, tables) == 1.0f);

    // The palette's fade to black and to red or white alike.
    s.fade = 0x2000;
    CHECK(closeTo(modern::starStrength(s, camera, tables), 0.5f, 0.001f));
    s.fade = -0x4000;
    CHECK(modern::starStrength(s, camera, tables) == 0.0f);
    s.fade = 0;

    // Under the clouds' top, as the sun.
    s.cloudLayer = true;
    s.cloudHeight = 32000;
    CHECK(modern::starStrength(s, camera, tables) == 0.0f);
    camera.position.y = 32000 + modern::kSunAboveClouds;
    CHECK(modern::starStrength(s, camera, tables) == 1.0f);

    // A band's colour that is not the day's says nothing of the hour.
    s.cloudLayer = false;
    tables.skyBands[0].colour = 5;
    CHECK(modern::starStrength(s, camera, tables) == 0.0f);
    delete &tables;
    delete &s;
}

TEST_CASE("modern lamps: a glow's least and most size on small and large targets, its light by the distance")
{
    const modern::LampRadii small = modern::lampRadii(0.5f);

    CHECK(small.least == modern::kLampLeastPixels);
    CHECK(small.most == modern::kLampLeastPixels);

    const modern::LampRadii large = modern::lampRadii(3.0f);

    CHECK(closeTo(large.least, 3.0f * modern::kLampLeast, 0.001f));
    CHECK(closeTo(large.most, 3.0f * modern::kLampMost, 0.001f));
    CHECK(modern::lampShare(0.0f) == 1.0f);
    CHECK(closeTo(modern::lampShare(modern::kLampHalfLight), 0.5f, 0.001f));
    CHECK(closeTo(modern::lampShare(3.0f * modern::kLampHalfLight), 0.1f, 0.001f));
}
