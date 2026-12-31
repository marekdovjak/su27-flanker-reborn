// The relief of the modern picture's hills (.claude/docs/render-modern.md "The hills' relief"): the map's hills are
// pieces (meshes) with normals and a colour of their own each, so their borders show as edges; here each corner near
// another piece takes a share of that one's, and here is the tile of made slopes and shades the finer looks draw over
// them. Portable, no GL.
#pragma once

#include "scene/GroundMeshes.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::modern
{

// Off: each piece lit by itself, at its corners. Smooth: over the pieces' borders, at each pixel. Fine, Strong: gullies
// and ridges on the slopes besides.
enum class Relief : uint8_t
{
    Off,
    Smooth,
    Fine,
    Strong
};

// The normals and the shades of a region's near faces drawn together over their meshes' borders. In this order: begin,
// the neighbours' triangles, findPlaces, gather over all the region's triangles (a few at a time), apply.
class HillSeams
{
public:
    static constexpr float kReach = 96.0f; // metres: how far from another mesh a corner takes of it
    // SCE 1.5's fullest region has 5,206 places, and one 511 neighbours' triangles (GroundMeshesGameTests).
    static constexpr size_t kMaxPlaces = 8192;
    static constexpr size_t kMaxNeighbours = 2048;
    // How far a region's meshes may hang over its square with their neighbours still found.
    static constexpr float kOverhang = 2048.0f;

    void begin();
    // Of a mesh in a region beside this one (the places in this one's metres): those by its border are kept.
    void addNeighbours(std::span<const scene::GroundVertex> corners, std::span<const uint32_t> indices);
    // The region's corners, those of one mesh at one place together; `placeOf` as many as the corners.
    void findPlaces(std::span<const scene::GroundVertex> corners, std::span<uint32_t> placeOf);
    // What the triangles say to the places of other meshes near them.
    void gather(std::span<const scene::GroundVertex> corners, std::span<const uint32_t> indices);
    void apply(std::span<scene::GroundVertex> corners, std::span<const uint32_t> placeOf);

    size_t placeCount() const
    {
        return placeCount_;
    }

    size_t neighbourCount() const
    {
        return neighbourCount_;
    }

    bool full() const // something had no room: its borders stay as they are
    {
        return full_;
    }

private:
    struct Corner
    {
        float x, y, z;
        float nx, ny, nz;
        float shade;
    };

    struct Triangle
    {
        std::array<Corner, 3> corners;
        float centreX, centreZ; // its mesh's
    };

    struct Place
    {
        Corner own;
        float centreX, centreZ;
        float nx, ny, nz, shade; // the other meshes', each times its weight
        float weight;
        int32_t next; // in its square of the grid; -1: the last
    };

    static constexpr int32_t kSide = 128; // the grid's squares, 512 m each
    static constexpr uint32_t kNoPlace = 0xFFFFFFFFu;

    static int32_t squareOf(float metres);
    static Triangle triangleOf(std::span<const scene::GroundVertex> corners, std::span<const uint32_t> three);
    void say(const Triangle& triangle);

    std::array<Place, kMaxPlaces> places_;
    std::array<int32_t, static_cast<size_t>(kSide) * kSide> heads_;
    std::array<Triangle, kMaxNeighbours> neighbours_;
    size_t placeCount_ = 0;
    size_t neighbourCount_ = 0;
    bool full_ = false;
};

// The tile of the finer looks, repeating in both ways, made by numbers alone: the slope across and up (red and green,
// a half: none), a shade (blue). `rgba` holds kReliefTile x kReliefTile pixels, `work` two numbers for each.
inline constexpr size_t kReliefTile = 256;
void makeReliefTile(std::span<uint8_t> rgba, std::span<float> work);

} // namespace reborn::render::modern
