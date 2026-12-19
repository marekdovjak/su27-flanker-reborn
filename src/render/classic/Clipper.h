// The original's clipper and projection (.claude/docs/render-classic.md "The clipper"): a polygon's corners in 16-bit
// camera space, with their outcodes, cut against the near plane and the four sides of the view pyramid in 16 bits and
// projected to points relative to the view's centre. Faithful to the original's flow, its 16-bit sums and divisions,
// the way it drops a corner on the side of the screen it already holds, its working memory and its slips; where the
// original would loop for ever, write outside its working memory or read past its input, the polygon is dropped and
// the result says why (the caller logs it once).
#pragma once

#include "core/X86.h"

#include <cstdint>
#include <span>

namespace reborn::render::classic
{

// The outcodes of a corner in camera space (x and y compared with z, so the view is x = +-z, y = +-z).
enum Outcode : uint16_t
{
    kOutXMinus = 0x01, // x <= -z
    kOutXPlus = 0x02,  // x >= z
    kOutYMinus = 0x04, // y <= -z
    kOutYPlus = 0x08,  // y >= z
    kOutNear = 0x10,   // z <= 1 (a vertex function's), z <= 0 (a corner the clipper made)
};

// A corner in camera space and its outcode, as the vertex functions leave it (8 bytes in the original).
struct ClipCorner
{
    int16_t x;
    int16_t y;
    int16_t z;
    uint16_t code;
};

// A projected point, relative to the view's centre (4 bytes in the original).
struct ScreenPoint
{
    int16_t x;
    int16_t y;
};

enum class ClipStatus : uint8_t
{
    Done,
    DivisionFault,    // a 16-bit division faulted (the original raises the CPU's exception there)
    LoopsForEver,     // the original would not end (a closed polygon of fewer than 3 corners, outcodes that do not
                      // match their coordinates)
    SideCodesOverrun, // the side codes would overwrite the original's own state (its step routines)
    OutputFull,       // more points than the output holds (the original writes on past its buffer)
    ReadPastEnd,      // a corner past the input read
    InputTooLong,     // more corners than the original's buffer holds (it writes on past it)
    Uninitialised,    // a value the original reads before this polygon wrote it (what its stack held)
};

// A clipped polygon: the points written to the output (0 when dropped), and why it ended.
struct ClipResult
{
    int16_t count;
    ClipStatus status;
    core::x86::DivisionFault fault; // with ClipStatus::DivisionFault
};

// ClipAndProject: the corners in their order (closed: the last joined to the first), projected with the camera's half
// sizes. The result's count is 0 when no corner lay inside the view and at most 2 points came out.
ClipResult clipAndProject(int16_t halfWidth, int16_t halfHeight, std::span<ScreenPoint> out,
                          std::span<const ClipCorner> corners, bool closed);

// PolygonFromVertices' clipping: the corners the indices name, in their order. Fewer than 2 indices give 0.
ClipResult clipIndexed(int16_t halfWidth, int16_t halfHeight, std::span<ScreenPoint> out,
                       std::span<const ClipCorner> corners, std::span<const uint16_t> indices, bool closed);

} // namespace reborn::render::classic
