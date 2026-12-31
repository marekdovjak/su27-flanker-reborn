// The modern picture's backdrop (.claude/docs/render-modern.md "The backdrop: the sky's and the ground's bands", "The
// sun"): the sky's and the ground's bands of FSIM.LBB by each pixel's elevation above the dipped horizon, the elevation
// computed as the original's sky computes it (the horizon's dip from the altitude, the view axis' climb, the corners'
// offsets: an affine function of the screen), the bands' levels and the ground's from the altitude (scene's SkyBands),
// the colours from the frame's palette. Two looks: smooth (the original's OpenGL driver's: a gradient from band to
// band, the sky and the ground apart at the horizon) and flat (the bands as the classic renderer slices them, each in
// its two colours and its 4 x 4 pattern in the target's pixels). Made as triangles over the target, the colour linear
// in the elevation inside each; and the sun's place. Portable, no GL.
#pragma once

#include "data/Palette.h"
#include "data/PictureTables.h"
#include "render/modern/ModernCamera.h"
#include "scene/PictureLooks.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::scene
{
struct FrameSnapshot;
}

namespace reborn::render::modern
{

enum class Look : uint8_t
{
    Smooth, // the original's OpenGL driver's look (decided 2026-12-20): the default
    Flat,   // the original's flat colours and patterns, as classic flat
};

// The elevation over the target: e(x, y) = at + perX * x + perY * y (in the original's units, 0x4000 the zenith's
// sine), x and y the target's continuous pixels; the original's integers it is made of; the highest and the lowest
// elevation at the corners (the original's corners: half a pixel of the original beyond the target's edges).
struct SkyElevation
{
    bool ok = false; // false: the corners' distance faults (nothing drawn, as the original's sky)
    int32_t centre = 0;
    int32_t dx = 0; // at the right corner
    int32_t dy = 0; // at the bottom corner
    float at = 0.0f;
    float perX = 0.0f;
    float perY = 0.0f;
    int32_t highest = 0;
    int32_t lowest = 0;

    float operator()(float x, float y) const
    {
        return at + perX * x + perY * y;
    }
};

// `dipped` false: no dip, the horizon at the level of the eye, where the flat world's ground meets the sky (the smooth
// look: render-modern.md "The backdrop").
SkyElevation skyElevation(const ModernCamera& camera, const scene::ViewCamera& view, bool dipped = true);

// A slice of the bands as the original's sky makes them: the band, the elevation at its top and at its bottom.
struct BandSlice
{
    int32_t band = 0;
    int32_t top = 0;
    int32_t bottom = 0;
};

// The slices from the highest elevation down to the lowest (the original's loop: the bands above the highest passed
// over; below the horizon a band skipped while the cut is less than 0x200 above its level; a level view one slice);
// their count (at most out.size()).
size_t sliceBands(const scene::SkyBands& bands, int32_t highest, int32_t lowest, std::span<BandSlice> out);

// A corner of the backdrop's triangles: the target's pixels, its colours (0..1) and the pattern's rows (each 0..15,
// bit `column & 3` set: the colour, clear: colour2; the rows by `row & 3` from the target's top).
struct BackdropVertex
{
    float x = 0.0f;
    float y = 0.0f;
    std::array<float, 3> colour{};
    std::array<float, 3> colour2{};
    std::array<float, 4> rows{};
};

// The most corners the backdrop makes (a slice or a piece is at most 6 corners, 4 triangles).
inline constexpr size_t kMaxBackdropVertices = 2048;

// The backdrop's triangles for the picture: the bands' levels set from the camera's altitude; their corners' count
// (0: nothing, the elevation faults or no band).
size_t skyBackdrop(const ModernCamera& camera, const scene::ViewCamera& view, const data::PictureTables& tables,
                   const data::FramePalette& palette, Look look, std::span<BackdropVertex> out);

// The smooth look's colour of the ground at the horizon (the top of its first band the backdrop draws, as
// skyBackdrop's smooth look gives it): what the ground's haze turns to. Black without the bands.
data::Rgb groundHorizonColour(const scene::ViewCamera& view, const data::PictureTables& tables,
                              const data::FramePalette& palette);

// The smooth look's colour of a far hill (0..1 a channel) held to the ground's at the horizon: at most kFarHillLighter
// times as light, its hue kept. The day's and the dusk's colours of the original are under that by themselves; at night
// its last ones are up to seven times as light as the ground, made for hills it no longer draws so far.
inline constexpr float kFarHillLighter = 1.35f;
std::array<float, 3> farHillColour(const std::array<float, 3>& colour, const data::Rgb& ground);

// The level of the horizon (the last sky band's): the elevation where the backdrop's ground begins.
int32_t horizonLevel(const data::PictureTables& tables);

// The camera's flag that shows the sun (the time of day's windows).
inline constexpr uint16_t kCameraFlagSun = 2;
// How high above the cloud layer's height the camera must be to see the sun (the original's).
inline constexpr int32_t kSunAboveClouds = 0x3200;

// Whether the sun is seen from the height of an eye: the camera's flags show it and no cloud layer is over the eye.
bool sunSeen(int32_t eyeY, const scene::FrameSnapshot& snapshot);

struct SunPlace
{
    bool shown = false;
    float x = 0.0f; // where its picture's hot spot goes (the target's continuous pixels)
    float y = 0.0f;
};

// The sun's place: shown when it is seen from the camera's height and is ahead of it (whether its picture reaches the
// target is the drawing's).
SunPlace sunPlace(const ModernCamera& camera, const scene::FrameSnapshot& snapshot);

// The sun's picture: its frame indices and where each is drawn (the gaps of a picture of runs are not), its size and
// hot spot (the point drawn at the sun's place).
struct SunPicture
{
    std::span<const uint8_t> indices; // width x height, the top row first
    std::span<const uint8_t> drawn;   // the same, 0 a gap
    int32_t width = 0;
    int32_t height = 0;
    int32_t hotX = 0;
    int32_t hotY = 0;
};

// The most sides of the sun's picture kept.
inline constexpr int32_t kMaxSunSide = 256;

// The sun for the smooth look, a row of it: every pixel mixed with its neighbours (1 2 1 across and down), which makes
// the picture's checkerboards the mean of their two colours exactly, as the smooth look mixes every other pattern, and
// its edge soft; a gap counts as nothing. RGBA, the colours times the alpha. The mixed picture is `kSunBorder` pixels
// wider on each side, the outermost empty: rows -kSunBorder .. height + kSunBorder - 1, each of width + 2 kSunBorder.
inline constexpr int32_t kSunBorder = 2;
void mixedSunRow(const SunPicture& picture, const data::FramePalette& palette, int32_t row, std::span<uint8_t> rgba);

} // namespace reborn::render::modern
