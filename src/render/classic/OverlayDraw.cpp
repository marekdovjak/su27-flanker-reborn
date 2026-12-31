#include "render/classic/OverlayDraw.h"

namespace reborn::render::classic
{

void drawOverlayItem(Rasteriser& raster, const scene::OverlayItem& item)
{
    const scene::OverlayState& s = item.state;

    raster.setViewCentre(s.centreX, s.centreY);
    raster.setClipRect(ClipRect{s.clip.x1, s.clip.y1, s.clip.x2, s.clip.y2});
    raster.setColour(s.colour);

    switch (item.kind)
    {
    case scene::OverlayKind::Line:
        raster.lineClipped(item.x1, item.y1, item.x2, item.y2);
        break;

    case scene::OverlayKind::Polygon:
    {
        raster.setColour2(s.colour2);
        raster.setFillMode(s.fill);
        raster.setPattern(s.pattern.data());

        std::array<Corner, scene::OverlayItem::kMaxCorners> corners{};

        for (size_t i = 0; i < item.cornerCount && i < corners.size(); ++i)
        {
            corners[i] = Corner{item.corners[i].x, item.corners[i].y};
        }

        raster.polygon(item.cornerCount, std::span<const Corner>(corners.data(), item.cornerCount));

        break;
    }

    case scene::OverlayKind::Symbol:
        raster.setBitmapMode(s.bitmapMode);
        raster.symbol(item.symbol, item.x1, item.y1);
        break;

    case scene::OverlayKind::Text:
    {
        raster.setBitmapMode(s.bitmapMode);
        raster.setFont(s.fontBytes);

        const std::span<const uint8_t> characters(reinterpret_cast<const uint8_t*>(item.text.data()), item.text.size());

        raster.textBox(item.x1, item.y1, characters, item.count);

        break;
    }

    case scene::OverlayKind::Picture:
        raster.picture(item.picture, item.x1, item.y1);
        break;

    case scene::OverlayKind::Scene:
        break; // the radar screen's camera picture: the flight's pictures draw it, nothing here

    case scene::OverlayKind::Mirror:
        break; // a mirror's picture: the flight's pictures draw it, nothing here
    }
}

void drawOverlay(Rasteriser& raster, const scene::OverlayList& list)
{
    for (size_t i = 0; i < list.count(); ++i)
    {
        drawOverlayItem(raster, list.item(i));
    }
}

} // namespace reborn::render::classic
