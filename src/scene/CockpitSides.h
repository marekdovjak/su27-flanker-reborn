// The cockpit's sides in a window wider than 4:3 (.claude/docs/scene.md "The cockpit's sides"): the cockpit is five
// pictures side by side (the front, left and right of it, two below at the far ends), of which the original's frame
// shows the 640 columns the pilot's pan selects. For a wider window the clip is widened across and every picture of
// the cockpit's record that meets it is composed, in the original's order, into one picture of frame indices over the
// part of the frame they cover, so a renderer smooths the panel and its neighbours as one picture (no seam between
// them). Portable, no GL.
#pragma once

#include "core/Types.h"
#include "scene/Overlay.h"

#include <cstdint>
#include <span>

namespace reborn::scene
{

// The frame's columns.
inline constexpr int32_t kFrameColumns = 640;

// The clip widened across by `extra` columns on each side where it reaches the frame's edge (a clip inside the frame
// stays where it is).
OverlayClip widenedClip(const OverlayClip& clip, int32_t extra);

// The composed cockpit: its region in the frame (columns may lie outside 0..639) and how many pictures it holds.
struct CockpitCanvas
{
    int32_t left = 0;
    int32_t top = 0;
    int32_t width = 0;
    int32_t height = 0;
    size_t pictures = 0;
};

// What a composition works in (the caller's): `bytes` a picture's copy (its opening wants them writable: as large as
// the largest picture's file), `pixels` and `mask` one picture's pixels, `indices` and `drawn` the canvas's (1 where
// a picture's pixel is, 0 a gap).
struct CockpitScratch
{
    std::span<uint8_t> bytes;
    std::span<uint8_t> pixels;
    std::span<uint8_t> mask;
    std::span<uint8_t> indices;
    std::span<uint8_t> drawn;
};

// The record's pictures that meet `clip` (each with its hot spot at the record's centre) composed into the canvas,
// later ones over earlier ones, row after row from the canvas's top left. False with an empty canvas when none
// meets the clip, a picture cannot be opened or a buffer is too small.
bool composeCockpit(const CockpitRecord& record, const OverlayClip& clip, const CockpitScratch& scratch,
                    CockpitCanvas& canvas);

} // namespace reborn::scene
