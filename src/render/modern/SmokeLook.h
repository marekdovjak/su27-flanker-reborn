// The soft smoke of the modern picture (.claude/docs/render-modern.md "The soft smoke"): the smoke, the trails and the
// explosions as billows seen softly in place of discs, ribbons and eight-cornered faces. ModernObjects says where each
// puff is, how large, of what colour and how dense, as the original's course has it; this makes the pieces of a
// picture of them (the farthest first) and the tile their billows are cut from, by numbers alone. Portable, no GL:
// SmokePainter draws the pieces.
#pragma once

#include "render/modern/ModernCamera.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::modern
{

// Off: the discs, the ribbons and the faces as they are. Soft: billows with a light side, as dense as the original's.
// Strong: deeper billows, the smoke's column closed between its puffs, the fire's glow around it.
enum class Smoke : uint8_t
{
    Off,
    Soft,
    Strong
};

// A puff's colour (0 to 1 each) and how much of it glows by itself (0: smoke, lit by the day; 1: fire).
struct SmokeColour
{
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float glow = 0.0f;
};

SmokeColour mixed(const SmokeColour& a, const SmokeColour& b, float share);

// No ground is known under a piece: it does not thin out towards it.
inline constexpr float kNoSmokeGround = -1.0e12f;

struct SmokePuff
{
    Vec3 at{}; // its middle, relative to the camera, world units
    float radius = 0.0f;
    SmokeColour colour{};
    float share = 0.0f;            // its opacity in the middle
    float nearer = 0.0f;           // drawn so many of its radii towards the eye, as large on the target as before
    float ground = kNoSmokeGround; // the ground's height under it, relative to the camera
    uint32_t seed = 0;             // which billows it has: the same all its life
    bool halo = false;             // the light in the air around a fire: no billows, it only adds
    bool flame = false;            // a piece of a flame (FlameLook.h): soft all through, lit by nothing
    float drift = 0.0f;            // how far they have moved up in it, in tiles
    uint64_t path = 0;             // which part of its model it is (the same part's a step later)
};

// A piece of a cloud (CloudLook.h): upright whichever way the eye is turned, cut softly at the cloud's flat side, from
// its dark shade there to its light one above.
struct CloudPuff
{
    Vec3 at{};
    float wide = 0.0f; // half its width (and its depth) and half its height
    float high = 0.0f;
    float share = 0.0f;
    float base = 0.0f; // the flat side's height, relative to the camera
    SmokeColour top{};
    SmokeColour under{};
    Vec3 sun{}; // its direction in the world
    uint32_t seed = 0;
    bool strong = false; // deeper billows
};

// A place of a trail: its middle, half its width, its opacity, how far along the trail it lies (in tiles).
struct SmokeRibbonPlace
{
    Vec3 at{};
    Vec3 across{}; // a unit vector across the line of sight
    float half = 0.0f;
    float share = 0.0f;
    float along = 0.0f;
};

// A corner of a piece: its place relative to the camera; its place in the round body (the length 1 at the rim), along
// the target's right and down; its place in the tile; its opacity; how high it stands over the ground (1 and more:
// high enough to be whole; kHaloAbove: a fire's light in the air; kFlameAbove: a flame's; from kCloudAbove or
// kDeepCloudAbove on: a cloud's, over its flat side); its colour, the glow last.
// A piece whose `above` is below kMarkedBelow is no smoke over the ground: the painter's shader tells the kinds apart
// by it. A puff's buried corners reach about -2, so the first mark stands far under that.
inline constexpr float kMarkedBelow = -50.0f;
inline constexpr float kHaloAbove = -100.0f;
inline constexpr float kFlameAbove = -200.0f;
inline constexpr float kCloudAbove = -300.0f;
inline constexpr float kDeepCloudAbove = -400.0f;

struct SmokeVertex
{
    Vec3 at{};
    float roundX = 0.0f;
    float roundY = 0.0f;
    float tileX = 0.0f;
    float tileY = 0.0f;
    float share = 0.0f;
    float above = 1.0f;
    std::array<uint8_t, 4> colour{};
};

static_assert(sizeof(SmokeVertex) == 40);

// The pieces of a picture. A block of about 1.7 MB: on the heap, only where the look is on.
class SoftSmoke
{
public:
    static constexpr size_t kMaxPieces = 8192;
    static constexpr size_t kMaxPuffs = 1024; // of one effect, at one of its ages

    SoftSmoke() = default;
    SoftSmoke(const SoftSmoke&) = delete;
    SoftSmoke& operator=(const SoftSmoke&) = delete;

    void begin(const ModernCamera& camera, Smoke look);
    // One puff facing the eye; as the eye comes into it, it gives way to a haze over the view.
    void puff(const SmokePuff& puff);
    // One piece of a cloud; the eye in it: a haze, as in a puff.
    void cloud(const CloudPuff& puff);
    // A flat patch of smoke or fire (what lies on the ground): its middle and its two half sides.
    void patch(const SmokePuff& puff, const Vec3& sideU, const Vec3& sideV);
    // A trail's piece between two places.
    void ribbon(const SmokeRibbonPlace& a, const SmokeRibbonPlace& b, const SmokeColour& colour, uint32_t seed);
    // The farthest first.
    void sort();

    size_t count() const
    {
        return count_;
    }

    uint32_t leftOut() const
    {
        return leftOut_;
    }

    // The k-th piece to draw: four corners in turn.
    std::span<const SmokeVertex, 4> piece(size_t k) const
    {
        return std::span<const SmokeVertex, 4>(&vertices_[4 * size_t{order_[k]}], 4);
    }

    // An effect's puffs at its age and a step later, put together: a puff of both moves, grows and thins between them,
    // one of only one of them comes or goes. Filled by ModernObjects.
    struct Ages
    {
        std::array<SmokePuff, kMaxPuffs> now;
        std::array<SmokePuff, kMaxPuffs> next;
        size_t nowCount = 0;
        size_t nextCount = 0;
    };

    Ages ages;
    // Its puffs between the two (`part` 0 to 1), each given to puff().
    void addBetween(float part);

private:
    bool room();
    // The haze over the whole view of what the eye is in; `above` as the pieces'.
    void haze(float share, const std::array<uint8_t, 4>& colour, uint32_t seed, float drift, float above);
    void add(const std::array<SmokeVertex, 4>& corners, float depth);

    const ModernCamera* camera_ = nullptr;
    Smoke look_ = Smoke::Off;
    size_t count_ = 0;
    uint32_t leftOut_ = 0;
    std::array<SmokeVertex, 4 * kMaxPieces> vertices_;
    std::array<uint32_t, kMaxPieces> keys_; // the depths' bits (above 0: in the numbers' order)
    std::array<uint16_t, kMaxPieces> order_;
    std::array<uint16_t, kMaxPieces> other_; // the sort's
};

// How the billows' shader is set for a picture: the sun's direction in the view (right, down, towards the eye), the
// light of a side away from it and what the lit side has more, the least light in black smoke.
struct SmokeLight
{
    Vec3 sun{};
    float dark = 1.0f;
    float lit = 0.0f;
    float least = 0.0f;
};

SmokeLight smokeLight(const ModernCamera& camera, const Vec3& sun, bool day, Smoke look);

// The billows: a tile repeating in both ways. Red and green: the slope across and down (a half: none); blue: a finer
// noise of its own; alpha: how thick, 0 in the creases between the billows, 1 on their tops.
inline constexpr size_t kBillowsTile = 256;
void makeBillowsTile(std::span<uint8_t> rgba, std::span<float> work); // 4 and 1 a pixel

} // namespace reborn::render::modern
