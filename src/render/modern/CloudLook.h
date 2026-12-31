// The soft clouds of the modern picture (.claude/docs/render-modern.md "The soft clouds"): a cloud of the original's
// cloud layer, a flat outline with bulges standing on its rim, as one soft body of round pieces over the same outline,
// flat below and dark there, light above, in the original's two shades. This takes the pieces of a model's outline and
// bulges once and gives them to the soft smoke's pieces for a picture. Portable, no GL.
#pragma once

#include "render/modern/SmokeLook.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::modern
{

// A piece of a cloud: its middle (its model's frame, world units; y over the flat side), its radius, half its height
// and how dense it is, times the others.
struct CloudPiece
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float radius = 0.0f;
    float high = 0.0f;
    float dense = 1.0f;
};

struct CloudShape
{
    static constexpr size_t kMostPieces = 96;
    std::array<CloudPiece, kMostPieces> pieces{};
    size_t count = 0;
    float middle = 0.0f; // its bulges' mean radius
};

// A cloud's shape: its bulges as they stand (`shape.pieces` up to `shape.count`, filled by the caller), then as many
// more as fill its outline (its corners in turn, in the model's frame, y left out). None for no bulge.
void fillCloud(CloudShape& shape, std::span<const Vec3> outline);

struct CloudPlace
{
    Vec3 at{};          // its model's origin relative to the camera, world units: on its flat side
    float share = 1.0f; // how much of it shows
    uint32_t seed = 0;  // which billows it has
    SmokeColour top{};  // its two shades: above, and its flat side's
    SmokeColour under{};
    Vec3 sun{}; // the sun's direction in the world
};

void addCloud(SoftSmoke& smoke, const ModernCamera& camera, const CloudShape& shape, const CloudPlace& place,
              Smoke look);

} // namespace reborn::render::modern
