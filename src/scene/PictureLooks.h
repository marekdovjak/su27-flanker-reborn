// The bands' and the styles' tables both renderers draw the sky and the ground with (.claude/docs/scene.md "The
// picture's shared data"; render-classic.md "The sky's and the ground's bands", "The tiles' items"): FSIM.LBB's sky
// and ground bands with the ground's levels written each picture from the altitude, the ground polygons' styles and
// the meshes' styles chosen as the original chooses them. Through core's x86 layer.
#pragma once

#include "data/PictureTables.h"

#include <array>
#include <cstdint>

namespace reborn::scene
{

// The ground polygons' styles the drawing treats apart: never drawn, its dots drawn (with the camera's flag 0x10),
// filled even with the camera's flag 4 (the unfilled ground).
inline constexpr int16_t kStyleNeverDrawn = 5;
inline constexpr int16_t kStyleWithDots = 1;
inline constexpr int16_t kStyleAlwaysFilled = 8;

// The bands from the top down, as one picture draws them.
class SkyBands
{
public:
    explicit SkyBands(const data::PictureTables& tables) : head_(tables.skyBandsHead), bands_(tables.skyBands)
    {
        count_ = static_cast<int32_t>(tables.skyBandCount());
    }

    // The ground's bands' levels from the camera's altitude (y): the last below everything (0x8201), the others from
    // -y / 2 on, each next 3/4 of it, below everything under -0x4000. The bands it named past the table are counted.
    uint32_t setGroundLevels(int32_t y);

    // The band of the number; null past the table.
    const data::SkyBandRecord* band(int32_t index) const
    {
        return index < 0 || index >= count_ ? nullptr : &bands_[static_cast<size_t>(index)];
    }
    int32_t count() const
    {
        return count_;
    }

private:
    data::SkyBandsHead head_{};
    std::array<data::SkyBandRecord, data::kSkyBandsMax> bands_{};
    int32_t count_ = 0;
};

// A ground polygon's style; null past the table (the original reads on past it).
inline const data::GroundStyleRecord* groundStyle(const data::PictureTables& tables, int32_t style)
{
    return style < 0 || static_cast<size_t>(style) >= tables.groundStyles.size()
               ? nullptr
               : &tables.groundStyles[static_cast<size_t>(style)];
}

// The meshes' styles: the low faces' 0; the far faces' by how far the mesh is beyond its near distance (1..8, 16
// bits); the near faces' by the face's number (9..16).
inline constexpr int32_t kMeshStyleLow = 0;
int32_t meshFarStyle(int16_t beyond);
inline int32_t meshNearStyle(int32_t face)
{
    return 9 + (face & 7);
}

// A mesh's style; null past the table.
inline const data::MeshStyleRecord* meshStyle(const data::PictureTables& tables, int32_t style)
{
    return style < 0 || static_cast<size_t>(style) >= tables.meshStyles.size()
               ? nullptr
               : &tables.meshStyles[static_cast<size_t>(style)];
}

} // namespace reborn::scene
