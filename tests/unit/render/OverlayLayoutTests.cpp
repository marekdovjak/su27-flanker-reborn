// The modern renderer's overlay laid out without a context (render-modern.md "The overlay"): the overlay's mapping
// onto any target (the original's frame scaled to the height and centred, the status line across) and the HUD's
// anchor (its pitch line at 0 on the drawn horizon at 4:3, 16:9 and 21:9, computed). Portable: every platform, Symbian
// included.
#include "render/modern/ModernCamera.h"
#include "render/modern/OverlayLayout.h"
#include "render/modern/SkyBackdrop.h"
#include "scene/Hud.h"
#include "scene/Overlay.h"
#include "scene/Views.h"
#include "unit/Test.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace modern = reborn::render::modern;
namespace scene = reborn::scene;

namespace
{

bool near1(float a, float b, float within)
{
    return a - b <= within && b - a <= within;
}

// A camera at the height given, the view's rectangle the cockpit's (640 x 480, its centre (320, 240)), looking down by
// `down` (sine and cosine in 1.14) from level along the world's z.
scene::ViewCamera pitchedCamera(int32_t y, int16_t sine, int16_t cosine)
{
    scene::ViewCamera camera;
    camera.pose.axes.axis[0] = {0x4000, 0, 0};                                     // right
    camera.pose.axes.axis[1] = {0, static_cast<int16_t>(-cosine), static_cast<int16_t>(-sine)}; // down
    camera.pose.axes.axis[2] = {0, static_cast<int16_t>(-sine), cosine};           // ahead
    camera.pose.position = {1000, y, 2000};
    camera.rect.set(0, 0, 640, 480);
    camera.corners = scene::cockpitCorners(camera.rect, 100, 100);
    return camera;
}

} // namespace

TEST_CASE("modern overlay: the original's frame scaled to the height and centred, the status line across")
{
    const modern::OverlayMapping same = modern::overlayMapping(640, 480);
    CHECK(same.scale == 1.0f);
    CHECK(same.left == 0.0f);
    CHECK(same.x(17.0f) == 17.0f);
    CHECK(same.statusX(639.0f) == 639.0f);

    const modern::OverlayMapping wide = modern::overlayMapping(1920, 1080);
    CHECK(wide.scale == 2.25f);
    CHECK(wide.left == 240.0f);
    CHECK(wide.x(0.0f) == 240.0f);
    CHECK(wide.x(640.0f) == 1680.0f);
    CHECK(wide.y(480.0f) == 1080.0f);
    // The status line: its left part from the target's left edge, the frame's last column on at its right edge.
    CHECK(wide.statusX(0.0f) == 0.0f);
    CHECK(wide.statusX(100.0f) == 225.0f);
    CHECK(wide.statusX(640.0f) == 1920.0f);
    CHECK(wide.statusX(639.0f) == 1920.0f - 2.25f);
    CHECK(wide.partX(scene::OverlayPart::StatusLine, 640.0f) == 1920.0f);
    CHECK(wide.partX(scene::OverlayPart::Cockpit, 640.0f) == 1680.0f);

    CHECK(modern::hudPart(scene::OverlayPart::Hud));
    CHECK(modern::hudPart(scene::OverlayPart::HudPitch));
    CHECK_FALSE(modern::hudPart(scene::OverlayPart::Cockpit));
    CHECK_FALSE(modern::hudPart(scene::OverlayPart::StatusLine));
}

TEST_CASE("modern overlay: the HUD's pitch line at 0 on the drawn horizon at 4:3, 16:9 and 21:9")
{
    // The cockpit's camera at its pan's rest: looking down by its look pitch (about 6.7 degrees), the aircraft level,
    // on the sea (the horizon's dip below the level 0 there: higher, the original's horizon lies lower).
    // The HUD's boresight (its centre's pixel 0x13F, 0xB0) moved to the nose's place: the pitch line at 0 is drawn
    // through it, and the horizon (the backdrop's elevation 0) passes within a pixel of it at every aspect.
    const scene::ViewCamera view = pitchedCamera(0, 1912, 16272);
    scene::HudRecord hud;
    hud.drawn = true;
    hud.centreX = 0x13F;
    hud.centreY = 0xB0;
    const modern::Vec3 nose{0.0f, 0.0f, 1.0f};
    for (const std::array<int32_t, 2> size : {std::array<int32_t, 2>{640, 480}, std::array<int32_t, 2>{1920, 1080},
                                              std::array<int32_t, 2>{2560, 1080}})
    {
        modern::ModernCamera camera;
        REQUIRE(camera.place(view, modern::CameraTarget{size[0], size[1], modern::kFieldOfViewOriginal}));
        const modern::OverlayMapping mapping = modern::overlayMapping(size[0], size[1]);
        float x = 0.0f;
        float y = 0.0f;
        REQUIRE(modern::noseOnOverlay(camera, mapping, nose, x, y));
        const modern::HudShift shift = modern::hudShift(hud, x, y);
        // The pitch line at 0: through the boresight's pixel's centre, moved.
        const float lineX = mapping.x(static_cast<float>(hud.centreX) + 0.5f + shift.x);
        const float lineY = mapping.y(static_cast<float>(hud.centreY) + 0.5f + shift.y);
        const modern::SkyElevation e = modern::skyElevation(camera, view);
        REQUIRE(e.ok);
        REQUIRE(e.perY != 0.0f);
        const float horizonY = -(e.at + e.perX * lineX) / e.perY;
        CHECK(near1(lineY, horizonY, 1.0f));
        // The shift small at the original's frame: the original's HUD is drawn about where its nose is.
        if (size[0] == 640)
        {
            CHECK(near1(shift.x, 0.0f, 2.0f));
            CHECK(near1(shift.y, 0.0f, 2.0f));
        }
    }
    // No HUD: no shift.
    CHECK(modern::hudShift(scene::HudRecord{}, 5.0f, 5.0f).x == 0.0f);
}

namespace
{

// Whether a place (the overlay's continuous pixels) lies within one of the trapezoids.
bool inTrapezoids(const std::array<modern::OverlayTrapezoid, modern::kMaxOverlayTrapezoids>& t, size_t count, float x,
                  float y)
{
    for (size_t i = 0; i < count; ++i)
    {
        if (y < t[i].top || y >= t[i].bottom)
        {
            continue;
        }
        const float f = (y - t[i].top) / (t[i].bottom - t[i].top);
        const float left = t[i].leftTop + (t[i].leftBottom - t[i].leftTop) * f;
        const float right = t[i].rightTop + (t[i].rightBottom - t[i].rightTop) * f;
        if (x >= left && x < right)
        {
            return true;
        }
    }
    return false;
}

// The original's fill at a row (render-classic.md "The polygon", its steps exact): the sides that are not across, x
// at the row from the upper corner, in pairs by x, each a span from the first's x to the second's, both included.
// Each pixel's centre against the trapezoids, wherever it lies half a pixel or more from a span's end.
void checkFill(std::span<const scene::OverlayCorner> corners)
{
    std::array<modern::OverlayTrapezoid, modern::kMaxOverlayTrapezoids> t{};
    const size_t count = modern::overlayTrapezoids(corners, t);
    int32_t top = corners[0].y;
    int32_t bottom = corners[0].y;
    for (const scene::OverlayCorner& c : corners)
    {
        top = c.y < top ? c.y : top;
        bottom = c.y > bottom ? c.y : bottom;
    }
    for (int32_t row = top - 2; row < bottom + 2; ++row)
    {
        std::array<float, scene::OverlayItem::kMaxCorners> xs{};
        size_t n = 0;
        for (size_t i = 0; i < corners.size(); ++i)
        {
            const scene::OverlayCorner& a = corners[i];
            const scene::OverlayCorner& b = corners[(i + 1) % corners.size()];
            const scene::OverlayCorner& upper = a.y < b.y ? a : b;
            const scene::OverlayCorner& lower = a.y < b.y ? b : a;
            if (a.y != b.y && row >= upper.y && row < lower.y)
            {
                xs[n++] = static_cast<float>(upper.x) + static_cast<float>(row - upper.y) *
                                                            static_cast<float>(lower.x - upper.x) /
                                                            static_cast<float>(lower.y - upper.y);
            }
        }
        for (size_t i = 1; i < n; ++i) // sorted (no std::sort in the portable headers)
        {
            for (size_t k = i; k > 0 && xs[k] < xs[k - 1]; --k)
            {
                const float low = xs[k];
                xs[k] = xs[k - 1];
                xs[k - 1] = low;
            }
        }
        for (int32_t column = -80; column < 80; ++column)
        {
            const float centre = static_cast<float>(column) + 0.5f;
            bool inside = false;
            bool edge = false;
            for (size_t i = 0; i + 1 < n; i += 2)
            {
                const float left = xs[i];
                const float right = xs[i + 1] + 1.0f;
                inside = inside || (centre >= left && centre < right);
                edge = edge || (centre - left < 0.5f && left - centre < 0.5f) ||
                       (centre - right < 0.5f && right - centre < 0.5f);
            }
            if (!edge)
            {
                INFO("row ", row, " column ", column);
                CHECK(inTrapezoids(t, count, centre, static_cast<float>(row) + 0.5f) == inside);
            }
        }
    }
}

} // namespace

TEST_CASE("modern overlay: a polygon that is not a box filled as the original's spans")
{
    // The radar screen's patch: its lowest corner in the middle, its sides up to the screen's edges at 0x20, its two
    // lower corners. Two triangles, which meet at the lowest corner.
    const std::array<scene::OverlayCorner, 5> patch = {
        {{0, 0x40}, {-0x42, 0x20}, {-0x42, 0x40}, {0x42, 0x40}, {0x42, 0x20}}};
    CHECK_FALSE(modern::overlayBox(patch));
    checkFill(patch);
    std::array<modern::OverlayTrapezoid, modern::kMaxOverlayTrapezoids> t{};
    REQUIRE(modern::overlayTrapezoids(patch, t) == 2);
    // The left one: from the screen's edge to the side going down to the middle; its first row a pixel wide.
    CHECK(t[0].top == 32.0f);
    CHECK(t[0].bottom == 64.0f);
    CHECK(t[0].leftTop == -66.0f);
    CHECK(near1(t[0].rightTop, -66.0f - 0.5f * 66.0f / 32.0f + 1.0f, 1e-4f));
    CHECK(inTrapezoids(t, 2, -65.5f, 32.5f));
    CHECK_FALSE(inTrapezoids(t, 2, -64.5f, 32.5f));
    CHECK_FALSE(inTrapezoids(t, 2, 0.5f, 40.5f));
    CHECK(inTrapezoids(t, 2, 66.5f, 32.5f));
    CHECK_FALSE(inTrapezoids(t, 2, 0.5f, 64.5f));

    // A triangle, a quadrangle not convex, a crossed one (its sides cross: the pairs change there).
    checkFill(std::array<scene::OverlayCorner, 3>{{{0, -30}, {40, 25}, {-35, 10}}});
    checkFill(std::array<scene::OverlayCorner, 4>{{{-40, -30}, {0, 0}, {40, -30}, {0, 30}}});
    checkFill(std::array<scene::OverlayCorner, 4>{{{-40, -30}, {40, 30}, {40, -30}, {-40, 30}}});
    checkFill(std::array<scene::OverlayCorner, 5>{{{-50, -20}, {30, -35}, {10, 5}, {45, 40}, {-20, 25}}});

    // Boxes: a rectangle's corners, the frame's black; not a box: a side aslant.
    CHECK(modern::overlayBox(std::array<scene::OverlayCorner, 4>{{{-3, -4}, {5, -4}, {5, 6}, {-3, 6}}}));
    CHECK(modern::overlayBox(std::array<scene::OverlayCorner, 4>{{{0, 0}, {0, 9}, {7, 9}, {7, 0}}}));
    CHECK_FALSE(modern::overlayBox(std::array<scene::OverlayCorner, 4>{{{0, 0}, {7, 9}, {7, 0}, {0, 9}}}));
    CHECK_FALSE(modern::overlayBox(std::array<scene::OverlayCorner, 3>{{{0, 0}, {7, 0}, {7, 9}}}));
}
