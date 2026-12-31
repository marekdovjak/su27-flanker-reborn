// The original's camera and its transforms (.claude/docs/render-classic.md "The camera", "The transforms"): the view
// on the screen, its scale and half sizes from the view's corners, its own way from the world into camera space; a
// transform of a model or a tile into 16-bit camera space (its scale, its unit, the eye in its frame), the vertex
// functions, the distance, sphere and facing tests. The same results as the original's, bit for bit, through core's
// x86 layer; a division the original faults on returns its fault.
#pragma once

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "core/X86.h"
#include "render/classic/Clipper.h"

#include <cstdint>
#include <span>

namespace reborn::render::classic
{

using core::fixed::Pose;
using core::fixed::Vector3i;
using core::fixed::Vector3s;

// A terrain vertex: two coordinates of a tile's frame (the third is 0).
struct Vertex2
{
    int16_t x;
    int16_t y;
};

// The view on the screen: where x = 0 and y = 0 lie (the view's centre once the camera is prepared), its size and its
// rectangle (right = left + width - 1).
struct ScreenView
{
    int16_t originX;
    int16_t originY;
    int16_t width;
    int16_t height;
    int16_t left;
    int16_t top;
    int16_t right;
    int16_t bottom;

    void set(int16_t newLeft, int16_t newTop, int16_t newWidth, int16_t newHeight);
};

// The view's corners at a distance, in the camera's units (the horizon's height is made from them).
struct ViewCorners
{
    int16_t left;
    int16_t top;
    int16_t right;
    int16_t bottom;
    int16_t distance;
};

class Camera;

// The way of a model, a tile or the camera itself into camera space. Made while drawing and linked into its camera,
// which keeps the transform being drawn with as its current one (a stack).
struct Transform
{
    Pose pose{};                 // the model in camera space: axes 1.14, the position in world units
    bool projected = false;      // the vertex functions project (projectToPixels)
    int16_t clip = 0;            // copied from the parent transform (a model's sphere test)
    Camera* camera = nullptr;    // its camera (none for the camera's own)
    Transform* saved = nullptr;  // the camera's current transform before this one
    Pose scaled{};               // the pose times the camera's scale, the position >> unit
    Pose applied{};              // what the vertex functions use: scaled, or projected
    uint8_t shift = 0;           // the vertices are in units of 2^shift world units
    uint8_t unit = 0;            // camera space is in units of 2^unit (shift, more when the position needs it)
    uint8_t extraShift = 0;      // the eye shortened by this many more bits
    Vector3s eye{};              // the camera's position in the model's frame

    // Transform_link, Transform_unlink.
    void link(Camera& owner);
    void unlink();
    // Transform_construct: linked into the camera, the pose copied, prepared.
    void begin(Camera& owner, const Pose& modelPose, uint8_t newShift);
    // Transform_constructFromCurrent: the camera's current transform's pose and clip, linked (not prepared).
    void beginFromCurrent(Camera& owner);

    // PrepareTransform: the eye and the scaled pose for vertices in units of 2^shift.
    void prepare(uint8_t newShift);
    // Transform_projectToPixels: the vertex functions project, the half sizes in the applied pose.
    void projectToPixels();

    // The vertex functions through the applied pose (TransformVertices2 and 3; projected, their two others). The
    // corners' result: the AND of the outcodes << 8 | their OR (0xFF00 for none).
    uint16_t corners(std::span<ClipCorner> out, std::span<const Vertex2> vertices) const;
    uint16_t corners(std::span<ClipCorner> out, std::span<const Vector3s> vertices) const;
    core::x86::DivisionFault points(std::span<ScreenPoint> out, std::span<const Vertex2> vertices) const;
    core::x86::DivisionFault points(std::span<ScreenPoint> out, std::span<const Vector3s> vertices) const;

    // DrawTerrainPolygon: a tile's polygon into points (projected: through the vertex function; else its corners
    // clipped and projected, none when all lie outside one plane).
    ClipResult terrainPolygon(std::span<ScreenPoint> out, std::span<const Vertex2> vertices, bool closed) const;
    // PolygonFromVertices: the vertices the indices name (projected: their points copied; else their corners clipped).
    ClipResult polygonFromVertices(std::span<ScreenPoint> out, std::span<const ClipCorner> corners,
                                   std::span<const ScreenPoint> projectedPoints, std::span<const uint16_t> indices,
                                   bool closed) const;

    // Transform_distanceTo: from the eye to a point of the model's frame, in the units the level of detail uses.
    int32_t distanceTo(const Vector3s& point) const;
    // Transform_facing: (eye - point) . normal >> 14, above 0 when the face looks at the camera.
    int32_t facing(const Vector3s& point, const Vector3s& normal) const;
};

// The vertex functions on an applied pose of their own (the original's take one by its address).
uint16_t cornersThrough(const Pose& applied, std::span<ClipCorner> out, std::span<const Vertex2> vertices);
uint16_t cornersThrough(const Pose& applied, std::span<ClipCorner> out, std::span<const Vector3s> vertices);
core::x86::DivisionFault pointsThrough(const Pose& applied, std::span<ScreenPoint> out,
                                       std::span<const Vertex2> vertices);
core::x86::DivisionFault pointsThrough(const Pose& applied, std::span<ScreenPoint> out,
                                       std::span<const Vector3s> vertices);

// SphereInView: a sphere (its centre in camera space, its radius) against the view pyramid widened by 3 radii: -1
// outside, 0 when the centre lies farther in front than 1.25 x the scaled radius (radius * scale >> 14, 64-bit), else
// 0x1F (near enough to need clipping).
int32_t sphereInView(int32_t x, int32_t y, int32_t z, int32_t radius, int32_t scale);

class Camera
{
public:
    // Camera_construct: the view the whole target, no transform of its own linked, distances shifted by 5, init.
    Camera(int16_t targetWidth, int16_t targetHeight, int16_t aspectX, int16_t aspectY);
    Camera(const Camera&) = delete;
    Camera& operator=(const Camera&) = delete;

    // Camera_init: the corners at 0x4000 from the view's size and the screen's aspect, the poses the identity, then
    // prepare (its fault returned).
    core::x86::DivisionFault init(int16_t aspectX, int16_t aspectY);
    // Camera_prepare: the view's centre, the half sizes, the scale from the corners; its own transform the pose's
    // inverse (core's invert, with its slip) and current.
    core::x86::DivisionFault prepare();
    // Camera_setCorners (a distance of 0 or less is -1), Camera_setViewRect: then prepare.
    core::x86::DivisionFault setCorners(int16_t left, int16_t top, int16_t right, int16_t bottom, int32_t distance);
    core::x86::DivisionFault setViewRect(int16_t left, int16_t top, int16_t width, int16_t height);
    // Camera_setPose: the position and the axes (given from the last to the first); its own pose invertRigid's.
    void setPose(const Vector3i& position, const Vector3s& axis2, const Vector3s& axis1, const Vector3s& axis0);
    // Camera_lookAlong: axis 2 forward (flag 1: normalised), axis 1 up made square to it (flag 2; else kept), axis 0
    // their cross product; its own pose invertRigid's.
    void lookAlong(const Vector3i& position, const Vector3s& forward, const Vector3s& up, uint32_t flags);

    // Camera_distanceTo: from the camera's position, >> distanceShift, at most 0x7FFF.
    int32_t distanceTo(const Vector3i& point) const;
    // Camera_sphereVisible: a sphere in camera space against the view by the scale: -1, 0 or 0x1F.
    core::fixed::Quotient sphereVisible(const Vector3s& centre, int32_t radius) const;
    // Camera_sphereInView: a sphere of the current transform's frame: its centre into camera space (out), then
    // the free sphereInView's test with the camera's scale, but the view widened by one radius, not by three.
    int32_t sphereInView(Vector3s& out, const Vector3s& centre, int32_t radius) const;

    // The start of DrawScene: the sun's direction in camera space, the shadows' pose (flag 1), the root transform
    // (its own pose at shift 0) linked.
    void beginScene(Transform& root);
    // Its end: the root unlinked.
    void endScene(Transform& root);

    ScreenView view{};
    int16_t flags = 0;
    int16_t unknown16 = 0;      // cleared by init, read by nothing known
    int16_t distanceShift = 0;  // 5
    Vector3s scale{};           // camera space's scale, 0x4000 = 1: the view is x = +-z, y = +-z there
    int16_t halfWidth = 0;      // pixels from the centre to where x = z
    int16_t halfHeight = 0;
    Transform* current = nullptr;
    Transform own{};            // world to camera
    Pose pose{};                // the camera in the world
    Pose flattened{};           // its own pose sheared along the sun onto y = 0: the shadows
    ViewCorners corners{};
    int16_t sunLight = 0;
    int16_t ambient = 0;
    Vector3s sunDirCamera{};
    Vector3s sunDir{};
};

} // namespace reborn::render::classic
