// The ground's corners in the smallest types that hold them (.claude/docs/render-modern.md "The corners packed"): each
// of a corner's five vectors (scene's GroundVertex) in bytes, in 16-bit whole numbers or in floats, by what a part's
// corners hold, the same numbers for the vertex shader. A region has tens of thousands of corners, and a graphics chip
// reads fewer bytes for each. Portable, no GL.
#pragma once

#include "scene/GroundMeshes.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::modern
{

struct PackedVector
{
    enum class Type : uint8_t
    {
        Byte,         // whole numbers from -128
        UnsignedByte, // to 255
        Short,        // of 16 bits
        Share,        // of 16 bits, a share of 1 (a normal's)
        Float
    };
    Type type = Type::Float;
    uint8_t count = 4; // its numbers; what is left out the shader does not read
    uint8_t offset = 0;
};

struct PackedLayout
{
    std::array<PackedVector, 5> vectors{};
    uint8_t stride = 0;
    // The places are counted from their tile's centre in its level's steps (4 m, 1 m, a quarter of a metre), as the
    // map has them, a mesh's from its own in metres: a region is too wide for 16 bits in the finest. Else in metres
    // from the region's centre.
    bool tiled = false;
};

// The corners' layout as they are.
PackedLayout plainCorners();
// The layout for these corners: every number the shader reads stays what it is, a normal to a 32,767th.
PackedLayout packedCorners(std::span<const scene::GroundVertex> corners);
// The corners in that layout, written over themselves from the front; how many bytes.
size_t packCorners(std::span<scene::GroundVertex> corners, const PackedLayout& layout);

} // namespace reborn::render::modern
