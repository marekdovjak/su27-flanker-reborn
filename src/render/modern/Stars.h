// The night sky's stars (.claude/docs/render-modern.md "The night's lights"): this program's own, for the original has
// none. A catalogue made once by a generator of its own from a fixed seed, so the same sky every night: directions
// spread evenly over the half of the sky above the horizon, few bright stars and many faint ones, as in a real sky,
// most white, some bluish, some yellowish. They stand still. How strongly they show follows the day's own colours of
// the sky's highest band: none by day, coming out as it darkens. Portable, no GL.
#pragma once

#include "data/PictureTables.h"
#include "render/modern/ModernCamera.h"

#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::scene
{
struct FrameSnapshot;
}

namespace reborn::render::modern
{

struct Star
{
    Vec3 direction{};        // from the eye, unit length, y up
    float brightness = 0.0f; // of the brightest, 0..1
    float warmth = 0.0f;     // -1 bluish, 0 white, 1 yellowish
};

inline constexpr size_t kStars = 2400;

// The catalogue's first stars, as many as `out` holds; always the same.
void makeStars(std::span<Star> out);

// How strongly the stars show in a picture, 0..1: by the highest sky band's colour at the picture's time of day (its
// strongest part: 0 from kStarsFrom up, 1 at kStarsWhole and below), less by the palette's fade; 0 below the clouds, as
// the sun.
inline constexpr float kStarsFrom = 88.0f;  // about 21:15, and 4:45
inline constexpr float kStarsWhole = 36.0f; // about 22:45, and 3:30
float starStrength(const scene::FrameSnapshot& snapshot, const ModernCamera& camera, const data::PictureTables& tables);

} // namespace reborn::render::modern
