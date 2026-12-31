// Where the modern renderer draws the 2D overlay (.claude/docs/render-modern.md "The overlay"): the original's 640 x
// 480 frame scaled to the target's height and centred across (decisions.md 2026-12-17), the world on both sides; the
// outside views' status line across the target's width; the HUD's anchor, the place on the overlay where the
// aircraft's nose is projected (the HUD's boresight), so the HUD's pitch line at 0 lies on the drawn horizon at any
// aspect and field of view. Portable, no GL.
#pragma once

#include "core/Pose.h"
#include "render/modern/ModernCamera.h"
#include "scene/Hud.h"
#include "scene/Overlay.h"
#include "scene/PoseSmoothing.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::modern
{

// The original's frame.
inline constexpr float kOverlayWidth = 640.0f;
inline constexpr float kOverlayHeight = 480.0f;

struct OverlayMapping
{
    int32_t width = 0; // the target's pixels
    int32_t height = 0;
    float scale = 1.0f; // the target's pixels per the overlay's
    float left = 0.0f;  // the target's x of the overlay's left edge

    // An overlay's place (continuous: pixel i spans i .. i + 1) on the target (continuous, y down).
    float x(float overlayX) const
    {
        return left + overlayX * scale;
    }

    float y(float overlayY) const
    {
        return overlayY * scale;
    }

    // The status line's x: from the target's left edge; the frame's last column and beyond kept at the right edge.
    float statusX(float overlayX) const
    {
        return overlayX >= kOverlayWidth - 1.0f ? static_cast<float>(width) - (kOverlayWidth - overlayX) * scale
                                                : overlayX * scale;
    }

    // A part's x (the status line's across the width, any other's centred).
    float partX(scene::OverlayPart part, float overlayX) const
    {
        return part == scene::OverlayPart::StatusLine ? statusX(overlayX) : x(overlayX);
    }
};

OverlayMapping overlayMapping(int32_t width, int32_t height);

// A box of the target's whole pixels, from its top left.
struct TargetBox
{
    int32_t left = 0;
    int32_t top = 0;
    int32_t width = 0;
    int32_t height = 0;

    bool empty() const
    {
        return width <= 0 || height <= 0;
    }
};

// The radar screen on the target where its marker (scene::OverlayKind::Scene) stands: the whole screen about the
// marker's centre, which the pan moves with the cockpit, and what of it the marker's clip and the target show.
struct ScreenPlace
{
    TargetBox box;
    TargetBox seen;
};

ScreenPlace screenPlace(const OverlayMapping& mapping, const scene::OverlayItem& marker);

// Whether an overlay polygon is the box of its corners: every side across or down and every corner on the box's
// corners (a rectangle, a lamp's box).
bool overlayBox(std::span<const scene::OverlayCorner> corners);

// Any other overlay polygon as the original fills it (render-classic.md "The polygon"): its sides that are not across,
// each row's sides in pairs by x (with an odd count the last left out), each pair a span from the first's column to the
// second's, both included; the rows from the highest corner's to the lowest's, the last not. As trapezoids in the
// overlay's continuous pixels relative to the item's centre (pixel i spans i .. i + 1, y down): each between two
// heights, its left and right sides straight. A side's line passes through its corners at their rows' middles, the
// right one of a pair a pixel further right (its column included), so a row's middle has the original's span. The
// heights are the corners' rows and where two sides cross between their rows' middles; so it holds a polygon that is
// not convex (the radar screen's patch: two triangles that meet at its lowest corner).
struct OverlayTrapezoid
{
    float top = 0.0f;
    float bottom = 0.0f;
    float leftTop = 0.0f;
    float leftBottom = 0.0f;
    float rightTop = 0.0f;
    float rightBottom = 0.0f;
};

inline constexpr size_t kMaxOverlayTrapezoids = 32;
size_t overlayTrapezoids(std::span<const scene::OverlayCorner> corners,
                         std::array<OverlayTrapezoid, kMaxOverlayTrapezoids>& out);

// Whether a part is the HUD's (moved with its anchor).
constexpr bool hudPart(scene::OverlayPart part)
{
    return part == scene::OverlayPart::Hud || scene::worldBound(part);
}

// The HUD's anchor: the overlay's place where the direction `nose` (the subject's axis 0, 1.14) is projected by the
// camera, half a pixel higher as the backdrop draws its horizon; false when it is not ahead.
bool noseOnOverlay(const ModernCamera& camera, const OverlayMapping& mapping, const Vec3& nose, float& x, float& y);

// How far the HUD's items move so its boresight (the centre of the HUD's centre pixel, from the record's state) lies
// on the nose's place; (0, 0) without a HUD.
struct HudShift
{
    float x = 0.0f;
    float y = 0.0f;
};

HudShift hudShift(const scene::HudRecord& hud, float noseX, float noseY);

// A body's heading, pitch and bank from its axes (unit vectors in the world), as the simulation takes the player's
// from its pose (0x4000 a turn): the heading `atan2(-nose.z, nose.x)`, the bank `atan2(-wing.y, up.y)`, the pitch
// `atan2(nose.y, |nose.xz|)`.
struct HudAngles
{
    double heading = 0.0;
    double pitch = 0.0;
    double bank = 0.0;
};

HudAngles hudAngles(const scene::smooth::Axes3d& axes);

// The HUD's attitude at the picture's moment: the step's (its inputs') moved by the subject's turn from its step's
// axes to the moment's (each angle's difference, the shorter way round).
scene::HudAttitude attitudeAt(const scene::HudAttitude& step, const scene::smooth::Axes3d& stepAxes,
                              const scene::smooth::Axes3d& momentAxes);

} // namespace reborn::render::modern
