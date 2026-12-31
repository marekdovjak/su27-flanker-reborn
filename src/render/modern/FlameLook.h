// The soft flames of the modern picture (.claude/docs/render-modern.md "The soft flames"): an afterburner's and a
// motor's flame as a soft body of light along its axis in place of its model's see-through faces, as long, as wide and
// as dense as they are. The model says it all: which mesh is a flame, how wide its layers are along it and how dense.
// Portable, no GL: SoftSmoke holds the pieces, SmokePainter draws them.
#pragma once

#include "data/Model.h"
#include "data/PictureTables.h"
#include "render/modern/SmokeLook.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::modern
{

// The faces of one colour of a flame: a shell or crossed blades about its axis.
struct FlameLayer
{
    static constexpr size_t kPlaces = 17;
    uint16_t colour = 0; // the faces' colour word
    float dense = 0.0f;  // the share of the pixels a face covers
    float from = 0.0f;   // where it begins and ends along the model's x (model units times its size: world units)
    float to = 0.0f;
    float widest = 0.0f;
    std::array<float, kPlaces> radius{}; // evenly from its beginning to its end
};

struct FlameShape
{
    static constexpr size_t kMaxLayers = 3;
    std::array<FlameLayer, kMaxLayers> layers{};
    size_t count = 0; // 0: the model is no flame
};

// The flame a model's first `faces` faces are: all of them see-through, in fire's own colours (white, yellow, red),
// about the model's x and far longer backwards than wide. `shares`: the share of the pixels each fill pattern covers.
// `part`: within a flame, where a face or two are enough.
FlameShape flameShape(const data::ModelShape& shape, int32_t faces, std::span<const float, data::kFillPatterns> shares,
                      bool part);

// A flame's place in the picture: its axes and origin relative to the camera, its layers' colours, how much of it
// shows (0 to 1), how long it has burnt (steps; its flicker) and its number.
struct FlamePlace
{
    std::array<Vec3, 3> axes{};
    Vec3 origin{};
    std::array<SmokeColour, FlameShape::kMaxLayers> colours{};
    float share = 1.0f;
    float moment = 0.0f;
    uint32_t seed = 0;
};

void addFlame(SoftSmoke& smoke, const ModernCamera& camera, const FlameShape& flame, const FlamePlace& place,
              Smoke look);

} // namespace reborn::render::modern
