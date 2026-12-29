// TRIAL (branch modern/relief), not for main: the hills' light in variants, one program for all of them.
#pragma once

#include "scene/GroundMeshes.h"

#include <span>

namespace reborn::render::modern::trial
{

// 0 today's; 1 smooth over the meshes' seams, lit at each pixel; 2 and the sky's light by the slope; 3 and a fine relief.
inline int relief = 0;

struct SeamReport
{
    size_t corners = 0;               // the meshes' places (a place of a mesh once)
    size_t distances[8] = {};         // the nearest place of another mesh: 0, to 8, 16, 32, 64, 128, 256 m, farther
};

inline SeamReport seams;

// The normals and shades of the meshes' corners near another mesh's surface: the mean of both, by the distance.
void smoothSeams(std::span<scene::GroundVertex> corners, std::span<const uint32_t> indices, float reach,
                 SeamReport& report);

// A small tile of made-up relief, the same at its opposite edges: the slope across and along (0.5 none), a tint.
inline constexpr int32_t kFineSide = 256;
inline uint32_t fineTexture = 0;
void fineRelief(std::span<uint8_t> rgba);

} // namespace reborn::render::modern::trial
