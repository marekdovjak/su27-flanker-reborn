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
#include <cstdint>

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
