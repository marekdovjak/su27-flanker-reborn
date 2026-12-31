// The modern renderer's camera (.claude/docs/render-modern.md "The camera"): the view camera the scene placed (its
// pose, rectangle and corners) as a projection onto a target of any size: the original's vertical field of view (or
// the setting's) over the target's height, the width following the target's aspect (a wider target shows more at the
// sides), the view's axis where the original's projection puts it; at 640 x 480 with the original's field of view
// every direction lands within a pixel of where the classic renderer puts it. The camera's position stays the
// simulation's integers; every other position is made relative to it in 64 bits before it becomes a float. The depth's
// range cut into passes where one depth buffer cannot hold the near and the far. Portable, no GL.
#pragma once

#include "core/Pose.h"
#include "core/Types.h"
#include "scene/PoseSmoothing.h"
#include "scene/Views.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::modern
{

struct Vec3
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

inline float dot(const Vec3& a, const Vec3& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// The square root of a value of 0 or more (no <cmath> in the portable code).
float squareRoot(float value);
// The tangent of an angle in degrees, within 0 and 89 (enough for a field of view's half).
float tangentOfDegrees(float degrees);

// The field of view's setting: 0 the original's vertical one (about 47 degrees), else the vertical angle in degrees.
inline constexpr uint32_t kFieldOfViewOriginal = 0;
inline constexpr uint32_t kFieldOfViewMin = 20;
inline constexpr uint32_t kFieldOfViewMax = 120;

struct CameraTarget
{
    int32_t width = 640; // the target's pixels
    int32_t height = 480;
    uint32_t fieldOfView = kFieldOfViewOriginal;
    // How far right of its own place the view's axis lies, in pixels: the picture slides, unstretched.
    float axis = 0.0f;
};

class ModernCamera
{
public:
    // The view camera onto the target; false when its rectangle or corners give no projection (a side or the
    // corners' distance 0 or less, an axis of no length): nothing is drawn then.
    bool place(const scene::ViewCamera& view, const CameraTarget& target);

    // The smooth motion's exact pose of the camera after `place` (render-modern.md "Smooth motion"): its position
    // between the integers (the part past them kept apart) and its axes as they are (right, down, ahead).
    void refine(const scene::smooth::SmoothPose& pose);

    // A position of the world relative to the camera: the difference in 64 bits, then floats (world units, y up).
    Vec3 relative(const core::fixed::Vector3i& point) const;
    // The same of a smoothed position (world units, between the integers).
    Vec3 relativeSmoothed(const scene::smooth::Vec3d& point) const;
    // A direction or a relative position in the camera's axes: x right, y down, z ahead.
    Vec3 toCamera(const Vec3& relative) const;
    // A point in the camera's axes to the target's pixels (from the top left, continuous: pixel i spans i..i+1);
    // false when it is not ahead.
    bool project(const Vec3& camera, float& x, float& y) const;

    // The tangents of a target's point (continuous pixels): across (right) and down.
    float tangentX(float x) const
    {
        return (x - centreX) / pixelsX;
    }

    float tangentY(float y) const
    {
        return (y - centreY) / pixelsY;
    }

    // The matrix (GL's order: by columns) from positions relative to the camera (world axes, world units) to clip
    // space, the depth from `nearPlane` to `farPlane` (world units, 0 < near < far).
    void matrix(float nearPlane, float farPlane, std::array<float, 16>& out) const;

    core::fixed::Vector3i position{}; // the simulation's integers
    Vec3 fraction{};                  // the smoothed position's part past them (0 unless refined)
    std::array<Vec3, 3> axes{};       // the camera's right, down and ahead in the world (unit length)
    int32_t width = 0;
    int32_t height = 0;
    float scale = 1.0f;   // the target's pixels per the original's (its height over the view's)
    float centreX = 0.0f; // where the view's axis lies on the target
    float centreY = 0.0f;
    float pixelsX = 0.0f; // the target's pixels per unit of tangent, across and down
    float pixelsY = 0.0f;

    // The original's own numbers of the view (the classic renderer's camera): its centre on the screen, its half sizes
    // (half the side + 1) and the corners' tangents (the corner over its distance), for the sky's elevations.
    int32_t originX = 0;
    int32_t originY = 0;
    int32_t halfWidth = 0;
    int32_t halfHeight = 0;
    float cornerTangentX = 0.0f; // the right corner's
    float cornerTangentY = 0.0f; // the bottom corner's
};

// A part of the depth's range drawn with the depth buffer of its own (cleared before it).
struct DepthPass
{
    float nearPlane = 0.0f;
    float farPlane = 0.0f;
};

// The most far / near one pass may span with a depth buffer of so many bits: its step at the far end about a
// thousandth of the distance (2^bits / 1024: 16 bits 64, 24 bits 16,384).
float depthRatio(int32_t depthBits);
// The range from `nearPlane` to `farPlane` in passes, each spanning at most depthRatio (the boundaries in a geometric
// series from the near end), written from the farthest to the nearest; their count (at most out.size(): the farthest
// pass then spans the rest). 0 when near or far is not above 0 or far is not above near.
size_t depthPasses(float nearPlane, float farPlane, int32_t depthBits, std::span<DepthPass> out);

} // namespace reborn::render::modern
