// A picture copied into the target through a list of spans (the original's Mirror_draw's copy,
// .claude/docs/render-classic.md "The mirrors"): row by row from the clip's top, each span of the row met clipped
// to the clip's columns.
#pragma once

#include "data/MirrorFile.h"
#include "render/classic/Rasteriser.h"

#include <cstdint>
#include <span>

namespace reborn::render::classic
{

// Copies `from` (rows of `fromStride` bytes) through the spans into `to`: `local` the clip in the picture's own
// pixels, `toTop` the target's row of its first row and `toLeft` the target's column of its column 0. As the
// original: the spans before the clip's top passed, the copy ends at the first span below its bottom; it moves on to
// the next row by one whenever the next span's row is past the one it is at (a row without a span slips the rest a
// row up). The bytes outside either picture are left alone, where the original would read or write past them.
void copySpans(std::span<const data::MirrorSpan> spans, std::span<const uint8_t> from, int32_t fromStride,
               const Target& to, int32_t toTop, int32_t toLeft, const ClipRect& local);

} // namespace reborn::render::classic
