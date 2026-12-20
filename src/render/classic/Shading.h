// The models' colours as the original's software drawing shades them (.claude/docs/render-classic.md "The objects"):
// a ramp and a light into a frame index (SetShadedColour), a colour word flat (ShadeColourFlat) or lit by the sun
// along a face's normal (ShadeColourLit), and the drawing's random numbers (DrawRandom). Each sets the fill mode solid
// in the original; the caller does. Through core's x86 layer.
#pragma once

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "data/PictureTables.h"

#include <cstdint>

namespace reborn::render::classic
{

// A ramp's shade of a light (0..255 after clamping): ramp 0 grey, 32 shades from 0x10 (light >> 3), the others 16
// from (ramp + 2) << 4 (light >> 4; ramp 0xE is 7, else its low 3 bits with 7 as 0); plus the colour base.
uint8_t shadedColour(uint32_t ramp, int32_t light, uint8_t base);

// A colour word flat: the ramp drawn of its low 5 bits; self-lit (bit 4) or without brightness bits that ramp's own
// index, else the ambient times its brightness (bits 8..11 << 4) >> 14.
uint8_t flatColour(const data::PictureTables& tables, uint16_t colour, int16_t ambient, uint8_t base);

// A colour word lit: the ambient, plus the sun's light where the normal, turned by the current transform's axes,
// faces the sun in camera space; times the brightness (or the default brightness and ramp of its low 4 bits).
uint8_t litColour(const data::PictureTables& tables, uint16_t colour, const core::fixed::Vector3s& normal,
                  const core::fixed::Axes& current, const core::fixed::Vector3s& sunDirCamera, int16_t sunLight,
                  int16_t ambient, uint8_t base);

// The drawing's random generator: the seed's next value (seed * 0x15A4E35 + 1), its bits 16..30 times the range
// >> 15 (signed).
int32_t drawRandom(uint32_t& seed, int32_t range);

} // namespace reborn::render::classic
