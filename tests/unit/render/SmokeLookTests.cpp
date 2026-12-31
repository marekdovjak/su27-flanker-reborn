// The soft smoke without GL (src/render/modern/SmokeLook.cpp; render-modern.md "The soft smoke"): the billows' tile
// repeats and reaches from its creases to its tops; a puff's piece faces the eye, the farthest first; the eye coming
// into a puff, the disc gives way to the haze evenly; what lies under the ground comes up over it; an effect's puffs
// between two ages move, grow, come and go evenly.
#include "render/modern/SmokeLook.h"

#include "scene/FrameSnapshot.h"
#include "unit/Test.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <vector>

namespace modern = reborn::render::modern;
namespace scene = reborn::scene;

namespace
{
constexpr int16_t kOne = 0x4000;

// At the world's origin, looking along z.
modern::ModernCamera forward()
{
    scene::ViewCamera from;

    from.pose.axes.axis[0] = {kOne, 0, 0};
    from.pose.axes.axis[1] = {0, -kOne, 0};
    from.pose.axes.axis[2] = {0, 0, kOne};
    from.rect.set(0, 0, 640, 480);
    from.corners = scene::cockpitCorners(from.rect, 100, 100);

    modern::ModernCamera camera;

    REQUIRE(camera.place(from, modern::CameraTarget{640, 480, modern::kFieldOfViewOriginal}));

    return camera;
}

modern::SmokePuff puffAt(float z, float radius, float share)
{
    modern::SmokePuff p;

    p.at = {0.0f, 0.0f, z};
    p.radius = radius;
    p.colour = {0.5f, 0.5f, 0.5f, 0.0f};
    p.share = share;
    p.seed = 7;

    return p;
}

float middleHeight(std::span<const modern::SmokeVertex, 4> piece)
{
    return (piece[0].at.y + piece[1].at.y + piece[2].at.y + piece[3].at.y) / 4.0f;
}

bool closeTo(float a, float b, float within)
{
    return a - b <= within && b - a <= within;
}
} // namespace

TEST_CASE("soft smoke: the billows' tile repeats, from the creases to the tops")
{
    constexpr size_t kSide = modern::kBillowsTile;
    std::vector<uint8_t> tile(4 * kSide * kSide);
    std::vector<float> work(kSide * kSide);

    modern::makeBillowsTile(tile, work);

    const auto thick = [&](size_t x, size_t y) { return int{tile[4 * ((y % kSide) * kSide + x % kSide) + 3]}; };
    int least = 255;
    int most = 0;
    int inside = 0; // the largest step between two neighbours, and that over the tile's border
    int border = 0;
    double sum = 0.0;

    for (size_t y = 0; y < kSide; ++y)
    {
        for (size_t x = 0; x < kSide; ++x)
        {
            const int v = thick(x, y);

            least = v < least ? v : least;
            most = v > most ? v : most;
            sum += v;

            const int across = std::abs(v - thick(x + 1, y));
            const int down = std::abs(v - thick(x, y + 1));
            int& acrossMost = x + 1 == kSide ? border : inside;
            int& downMost = y + 1 == kSide ? border : inside;

            acrossMost = across > acrossMost ? across : acrossMost;
            downMost = down > downMost ? down : downMost;
        }
    }

    CHECK(least == 0);
    CHECK(most == 255);
    CHECK(border <= inside);
    CHECK(sum / static_cast<double>(kSide * kSide) > 90.0);
    CHECK(sum / static_cast<double>(kSide * kSide) < 190.0);
}

TEST_CASE("soft smoke: a puff faces the eye, the farthest is first, none behind or beside the view")
{
    const modern::ModernCamera camera = forward();
    const auto smoke = std::make_unique<modern::SoftSmoke>();

    smoke->begin(camera, modern::Smoke::Soft);
    smoke->puff(puffAt(2000.0f, 100.0f, 1.0f));
    smoke->puff(puffAt(6000.0f, 100.0f, 1.0f));
    smoke->puff(puffAt(4000.0f, 100.0f, 1.0f));
    smoke->puff(puffAt(-2000.0f, 100.0f, 1.0f));
    smoke->puff(puffAt(2000.0f, 100.0f, 0.0f));

    modern::SmokePuff beside = puffAt(2000.0f, 100.0f, 1.0f);

    beside.at.x = 5000.0f;
    smoke->puff(beside);
    smoke->sort();
    REQUIRE(smoke->count() == 3);
    CHECK(smoke->piece(0)[0].at.z == 6000.0f);
    CHECK(smoke->piece(1)[0].at.z == 4000.0f);
    CHECK(smoke->piece(2)[0].at.z == 2000.0f);
    CHECK(smoke->leftOut() == 0);

    // Drawn nearer, a piece is as large on the target, and before what it is nearer than.
    modern::SmokePuff near = puffAt(4000.0f, 100.0f, 1.0f);

    near.nearer = 25.0f;
    smoke->begin(camera, modern::Smoke::Soft);
    smoke->puff(puffAt(2000.0f, 100.0f, 1.0f));
    smoke->puff(near);
    smoke->puff(puffAt(4000.0f, 100.0f, 1.0f));
    smoke->sort();
    REQUIRE(smoke->count() == 3);

    const auto whole = smoke->piece(0);
    const auto nearer = smoke->piece(2);

    CHECK(nearer[1].at.z == 1500.0f);
    CHECK(closeTo(nearer[1].at.x / nearer[1].at.z, whole[1].at.x / whole[1].at.z, 1e-5f));
}

TEST_CASE("soft smoke: a puff and a trail behind a cloud are before it in the order, at the view's side too")
{
    const modern::ModernCamera camera = forward();
    const auto smoke = std::make_unique<modern::SoftSmoke>();

    smoke->begin(camera, modern::Smoke::Soft);

    // To the side of the view the straight way is longer than the depth along the view: one measure for all pieces.
    modern::CloudPuff cloud;

    cloud.at = {2000.0f, 0.0f, 4000.0f};
    cloud.high = 300.0f;
    cloud.wide = 300.0f;
    cloud.base = -150.0f;
    cloud.share = 1.0f;
    smoke->cloud(cloud);

    modern::SmokePuff behind = puffAt(4320.0f, 100.0f, 1.0f);

    behind.at.x = 2160.0f;
    smoke->puff(behind);

    modern::SmokeRibbonPlace a;

    a.at = {2140.0f, 0.0f, 4300.0f};
    a.across = {0.0f, 1.0f, 0.0f};
    a.half = 20.0f;
    a.share = 1.0f;

    modern::SmokeRibbonPlace b = a;

    b.at = {2180.0f, 0.0f, 4340.0f};
    b.along = 1.0f;
    smoke->ribbon(a, b, {0.5f, 0.5f, 0.5f, 0.0f}, 3);
    smoke->sort();
    REQUIRE(smoke->count() == 3);
    CHECK(smoke->piece(0)[0].above > modern::kMarkedBelow);
    CHECK(smoke->piece(1)[0].above > modern::kMarkedBelow);
    CHECK(smoke->piece(2)[0].above < modern::kMarkedBelow); // the cloud last: over what is behind it
}

TEST_CASE("soft smoke: the eye in a puff sees a haze over the view, coming and going evenly")
{
    const modern::ModernCamera camera = forward();
    const auto smoke = std::make_unique<modern::SoftSmoke>();
    constexpr float kRadius = 1000.0f;
    float before = -1.0f;

    for (int i = 0; i <= 200; ++i)
    {
        const float away = kRadius * 2.0f * (1.0f - static_cast<float>(i) / 200.0f);

        CAPTURE(away);
        smoke->begin(camera, modern::Smoke::Soft);
        smoke->puff(puffAt(away, kRadius, 0.8f));

        float haze = 0.0f;
        float disc = 0.0f;

        for (size_t k = 0; k < smoke->count(); ++k)
        {
            const modern::SmokeVertex& v = smoke->piece(k)[0];
            const bool overView = v.roundX == 0.0f && v.roundY == 0.0f;

            (overView ? haze : disc) += v.share;
        }

        CHECK(closeTo(haze + disc, 0.8f, 0.01f));
        CHECK((before < 0.0f || closeTo(haze, before, 0.05f)));
        before = haze;
    }

    CHECK(closeTo(before, 0.8f, 0.001f));
}

TEST_CASE("soft smoke: what a burst sends into the ground comes up over it")
{
    const modern::ModernCamera camera = forward();
    const auto smoke = std::make_unique<modern::SoftSmoke>();

    smoke->begin(camera, modern::Smoke::Soft);

    modern::SmokePuff p = puffAt(4000.0f, 100.0f, 1.0f);

    p.ground = -500.0f;
    p.at.y = -800.0f;
    smoke->puff(p);
    REQUIRE(smoke->count() == 1);
    CHECK(closeTo(middleHeight(smoke->piece(0)), -200.0f, 0.1f));
    CHECK(smoke->piece(0)[0].above > 1.0f);

    // Half in the ground: its lower corners are gone, its upper ones whole.
    p.at.y = -500.0f;
    smoke->begin(camera, modern::Smoke::Soft);
    smoke->puff(p);
    REQUIRE(smoke->count() == 1);

    for (const modern::SmokeVertex& v : smoke->piece(0))
    {
        CHECK((v.at.y > -500.0f) == (v.above > 1.0f));
        CHECK((v.at.y < -500.0f) == (v.above < 0.0f));

        // Its buried part is smoke that is gone, never the mark of another kind of piece (a fire's light).
        CHECK(v.above > modern::kMarkedBelow);
    }

    // The marks themselves are all below it.
    CHECK(modern::kHaloAbove < modern::kMarkedBelow);
    CHECK(modern::kFlameAbove < modern::kMarkedBelow);
    CHECK(modern::kCloudAbove < modern::kMarkedBelow);
}

TEST_CASE("soft smoke: an effect's puffs between two ages")
{
    const modern::ModernCamera camera = forward();
    const auto smoke = std::make_unique<modern::SoftSmoke>();

    const auto puff = [](float z, float share, uint64_t path)
    {
        modern::SmokePuff p = puffAt(z, 100.0f, share);

        p.path = path;

        return p;
    };

    modern::SoftSmoke::Ages& ages = smoke->ages;

    ages.now[0] = puff(9000.0f, 1.0f, 1); // goes
    ages.now[1] = puff(4000.0f, 1.0f, 2);
    ages.nowCount = 2;
    ages.next[0] = puff(5000.0f, 0.5f, 2);
    ages.next[1] = puff(1000.0f, 1.0f, 3); // comes
    ages.nextCount = 2;

    for (const float part : {0.0f, 0.25f, 0.75f})
    {
        CAPTURE(part);
        smoke->begin(camera, modern::Smoke::Soft);
        smoke->addBetween(part);
        smoke->sort();
        REQUIRE(smoke->count() == (part > 0.0f ? 3 : 2));
        CHECK(closeTo(smoke->piece(0)[0].share, 1.0f - part, 1e-4f));
        CHECK(closeTo(smoke->piece(1)[0].at.z, 4000.0f + 1000.0f * part, 0.1f));
        CHECK(closeTo(smoke->piece(1)[0].share, 1.0f - 0.5f * part, 1e-4f));

        if (part > 0.0f)
        {
            CHECK(closeTo(smoke->piece(2)[0].share, part, 1e-4f));
        }
    }
}

TEST_CASE("soft smoke: more pieces than its room: the rest are counted")
{
    const modern::ModernCamera camera = forward();
    const auto smoke = std::make_unique<modern::SoftSmoke>();

    smoke->begin(camera, modern::Smoke::Soft);

    for (size_t i = 0; i < modern::SoftSmoke::kMaxPieces + 10; ++i)
    {
        smoke->puff(puffAt(2000.0f + static_cast<float>(i % 977), 50.0f, 1.0f));
    }

    CHECK(smoke->count() == modern::SoftSmoke::kMaxPieces);
    CHECK(smoke->leftOut() == 10);
    smoke->sort();

    bool falling = true;

    for (size_t i = 1; i < smoke->count(); ++i)
    {
        falling = falling && smoke->piece(i - 1)[0].at.z >= smoke->piece(i)[0].at.z;
    }

    CHECK(falling);
}
