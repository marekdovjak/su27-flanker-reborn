// Where a model's shadow falls on the ground's shape (.claude/docs/render-modern.md "The shadows on the ground's
// shape"): the faces of the map's meshes its rays along the sun meet, and the ground at sea level where there is none.
// Each is a piece: a plane to flatten the shadow onto and the edges it is cut at, where the next face goes on with
// another slope. Portable, no GL: ModernObjects makes a draw of each piece, ObjectPainter cuts it.
#pragma once

#include "core/Pose.h"
#include "render/modern/ModernCamera.h"
#include "scene/GroundMeshes.h"
#include "sim/Ground.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::modern
{

// The shadows in the smooth look. Off: as the original's, flat at the height of what throws them. Soft: laid on the
// ground, its slopes too. Strong: the same, darker.
enum class GroundShadows : uint8_t
{
    Off,
    Soft,
    Strong
};
// How dark a strong one is (1: black); the others the original's pattern.
inline constexpr float kStrongShadowShare = 0.7f;

// A shadow is kept where dot(inward, place) >= from (relative to the camera).
struct ShadowCut
{
    Vec3 inward{};
    float from = 0.0f;
};

struct ShadowPiece
{
    static constexpr size_t kMaxCuts = 4;
    Vec3 normal{0.0f, 1.0f, 0.0f}; // the plane's, up
    float level = 0.0f;            // dot(normal, a place of the plane), relative to the camera
    std::array<ShadowCut, kMaxCuts> cuts{};
    size_t cutCount = 0;
};

class ShadowGround
{
public:
    static constexpr size_t kMaxPieces = 24;
    // A face the sun only grazes takes no shadow: it would be drawn out over all of it.
    static constexpr float kLeastFacing = 0.15f;

    ShadowGround() = default;
    ShadowGround(const ShadowGround&) = delete;
    ShadowGround& operator=(const ShadowGround&) = delete;
    ~ShadowGround();

    // The map whose meshes it looks at (null: none; all it kept is forgotten).
    void setMap(sim::MapFiles* files);

    // The pieces of the shadow of what lies within `radius` of `at` (world units, relative to the camera at `camera`),
    // the sun in the direction `sun` (its y above 0; its length does not matter); how many. `ground` says the heights.
    // One piece at sea level where the map has no mesh there.
    size_t under(sim::Ground& ground, const core::fixed::Vector3i& camera, const Vec3& at, float radius,
                 const Vec3& sun, std::span<ShadowPiece, kMaxPieces> pieces);

private:
    // A near face of a mesh, or a triangle of one that is not flat or whose outline turns back, so every one
    // is flat and convex: its corners from `first` on, in metres from its sub-block's centre; where it lies.
    struct Face
    {
        std::array<int16_t, 3> low{}; // x, y, z
        std::array<int16_t, 3> high{};
        uint32_t first = 0;
        uint32_t count = 0;
    };

    struct Corner
    {
        int16_t x = 0;
        int16_t y = 0;
        int16_t z = 0;
    };

    // A sub-block's near faces, kept from picture to picture.
    struct Slot
    {
        bool used = false;
        uint16_t z = 0;
        uint16_t x = 0;
        uint32_t lastUse = 0;
        Face* faces = nullptr;
        Corner* corners = nullptr;
        uint32_t faceCount = 0;
    };

    struct Search;
    const Slot& slot(uint16_t z, uint16_t x);
    void read(Slot& slot);
    struct Taker;
    static void drop(Slot& slot);
    static void take(Search& search, const Slot& slot);
    static void add(Search& search, std::span<const Vec3> corners);

    static constexpr size_t kSlots = 32;
    sim::MapFiles* files_ = nullptr;
    std::array<Slot, kSlots> slots_;
    uint32_t clock_ = 0;
    scene::OutlineCutter cutter_;
};

} // namespace reborn::render::modern
