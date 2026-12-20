// The scene's 2D overlay drawn by the rasteriser (.claude/docs/render-classic.md "The 2D overlay"): each item's
// drawing state set from its record (the view centre, the clip rectangle, the colours, the fill mode and pattern, the
// bitmap mode, the font), then its call: a clipped line, a polygon, a symbol, a text (the original's text slot), a
// picture.
#pragma once

#include "render/classic/Rasteriser.h"
#include "scene/Overlay.h"

namespace reborn::render::classic
{

void drawOverlay(Rasteriser& raster, const scene::OverlayList& list);

// One item (its pattern's bytes must live while the rasteriser keeps them: until the next pattern is set).
void drawOverlayItem(Rasteriser& raster, const scene::OverlayItem& item);

} // namespace reborn::render::classic
