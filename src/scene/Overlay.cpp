#include "scene/Overlay.h"

#include "core/X86.h"
#include "data/Palette.h"

namespace reborn::scene
{

namespace
{
// A place rounded down to an integer (within the 32 bits' range).
int32_t floorOf(float v)
{
    if (!(v > -2.0e9f))
    {
        return -2000000000;
    }

    if (!(v < 2.0e9f))
    {
        return 2000000000;
    }

    const int32_t i = static_cast<int32_t>(v);

    return static_cast<float>(i) > v ? i - 1 : i;
}
} // namespace

void OverlayList::begin(const OverlayState& start)
{
    count_ = 0;
    dropped_ = 0;
    state_ = start;
    state_.centreX = 0;
    state_.centreY = 0;
    state_.clip = OverlayClip{};
    state_.part = OverlayPart::None;
    hud_ = HudRecord{};
    cockpit_ = CockpitRecord{};
    cockpitLight = 0;
}

void OverlayList::beginHudPart(OverlayPart part)
{
    state_.part = part;

    const size_t index = static_cast<size_t>(part);

    if (index < kOverlayParts)
    {
        hud_.parts[index] = true;
        hud_.start[index] = static_cast<uint16_t>(count_);
        hud_.state[index] = state_;
    }
}

void OverlayList::setColour(uint8_t engineColour)
{
    state_.colour = static_cast<uint8_t>(engineColour + data::kGameColourBase);
}

void OverlayList::setColour2(uint8_t engineColour)
{
    state_.colour2 = static_cast<uint8_t>(engineColour + data::kGameColourBase);
    state_.inherited = static_cast<uint8_t>(state_.inherited & ~kInheritedColour2);
}

bool OverlayList::narrowClip(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    using core::x86::add;
    const int16_t left = add(static_cast<int16_t>(x1), state_.centreX);
    const int16_t right = add(static_cast<int16_t>(x2), state_.centreX);
    const int16_t top = add(static_cast<int16_t>(y1), state_.centreY);
    const int16_t bottom = add(static_cast<int16_t>(y2), state_.centreY);
    OverlayClip& clip = state_.clip;

    if (left > clip.x1)
    {
        clip.x1 = left;
    }

    if (right < clip.x2)
    {
        clip.x2 = right;
    }

    if (top > clip.y1)
    {
        clip.y1 = top;
    }

    if (bottom < clip.y2)
    {
        clip.y2 = bottom;
    }

    return clip.x1 <= clip.x2 && clip.y1 <= clip.y2;
}

OverlayItem* OverlayList::add(OverlayKind kind)
{
    if (count_ == kMaxItems)
    {
        ++dropped_;
        return nullptr;
    }

    OverlayItem& item = items_[count_++];

    item = OverlayItem{};
    item.kind = kind;
    item.state = state_;

    return &item;
}

void OverlayList::line(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    if (OverlayItem* item = add(OverlayKind::Line))
    {
        item->x1 = x1;
        item->y1 = y1;
        item->x2 = x2;
        item->y2 = y2;
        item->fx1 = static_cast<float>(x1);
        item->fy1 = static_cast<float>(y1);
        item->fx2 = static_cast<float>(x2);
        item->fy2 = static_cast<float>(y2);
    }
}

void OverlayList::lineAt(float x1, float y1, float x2, float y2, float width)
{
    if (OverlayItem* item = add(OverlayKind::Line))
    {
        item->x1 = floorOf(x1);
        item->y1 = floorOf(y1);
        item->x2 = floorOf(x2);
        item->y2 = floorOf(y2);
        item->fx1 = x1;
        item->fy1 = y1;
        item->fx2 = x2;
        item->fy2 = y2;
        item->width = width;
    }
}

void OverlayList::symbolAt(std::span<uint8_t> bytes, float x, float y)
{
    const size_t before = count_;

    symbol(bytes, floorOf(x), floorOf(y));

    if (count_ != before)
    {
        items_[count_ - 1].fx1 = x;
        items_[count_ - 1].fy1 = y;
    }
}

void OverlayList::textAt(float x, float y, std::span<const char> characters, int32_t count)
{
    const size_t before = count_;

    text(floorOf(x), floorOf(y), characters, count);

    if (count_ != before)
    {
        items_[count_ - 1].fx1 = x;
        items_[count_ - 1].fy1 = y;
    }
}

void OverlayList::thickLine(int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t width)
{
    using core::x86::add;
    using core::x86::sub;
    const size_t first = count_;

    line(x1, y1, x2, y2);

    if (width <= 1)
    {
        return;
    }

    const int32_t dy = sub(y2, y1) < 0 ? core::x86::neg(sub(y2, y1)) : sub(y2, y1);
    const int32_t dx = sub(x2, x1) < 0 ? core::x86::neg(sub(x2, x1)) : sub(x2, x1);

    if (dy < dx)
    {
        line(x1, add(y1, 1), x2, add(y2, 1));

        if (width > 2)
        {
            line(x1, sub(y1, 1), x2, sub(y2, 1));
        }
    }
    else
    {
        line(add(x1, 1), y1, add(x2, 1), y2);

        if (width > 2)
        {
            line(sub(x1, 1), y1, sub(x2, 1), y2);
        }
    }

    for (size_t i = first; i < count_; ++i)
    {
        items_[i].thick = i == first ? static_cast<uint8_t>(width > 2 ? 3 : 2) : uint8_t{0};
    }

    if (width == 2)
    {
        // The middle of the two lines.
        OverlayItem& item = items_[first];
        float& a = dy < dx ? item.fy1 : item.fx1;
        float& b = dy < dx ? item.fy2 : item.fx2;

        a += 0.5f;
        b += 0.5f;
    }
}

void OverlayList::thickLine(int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t width,
                            const std::array<float, 4>& ends)
{
    const size_t first = count_;

    thickLine(x1, y1, x2, y2, width);

    if (count_ != first)
    {
        OverlayItem& item = items_[first];

        item.fx1 = ends[0];
        item.fy1 = ends[1];
        item.fx2 = ends[2];
        item.fy2 = ends[3];
    }
}

void OverlayList::rectangle(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    if (OverlayItem* item = add(OverlayKind::Polygon))
    {
        const int16_t left = static_cast<int16_t>(x1);
        const int16_t top = static_cast<int16_t>(y1);
        const int16_t right = static_cast<int16_t>(x2);
        const int16_t bottom = static_cast<int16_t>(y2);

        item->corners = {OverlayCorner{left, top}, OverlayCorner{right, top}, OverlayCorner{right, bottom},
                         OverlayCorner{left, bottom}};
        item->cornerCount = 4;
    }
}

void OverlayList::polygon(std::span<const OverlayCorner> corners)
{
    if (OverlayItem* item = add(OverlayKind::Polygon))
    {
        const size_t n = corners.size() < OverlayItem::kMaxCorners ? corners.size() : OverlayItem::kMaxCorners;

        for (size_t i = 0; i < n; ++i)
        {
            item->corners[i] = corners[i];
        }

        item->cornerCount = static_cast<uint8_t>(n);
    }
}

void OverlayList::scene()
{
    add(OverlayKind::Scene);
}

void OverlayList::mirror(size_t index)
{
    if (OverlayItem* item = add(OverlayKind::Mirror))
    {
        item->count = static_cast<int32_t>(index);
    }

    // What its world leaves the drawing state, the items after it inherit.
    state_.inherited = kInheritedAll;
}

void OverlayList::symbol(std::span<uint8_t> bytes, int32_t x, int32_t y)
{
    if (OverlayItem* item = add(OverlayKind::Symbol))
    {
        item->symbol = bytes;
        item->x1 = x;
        item->y1 = y;
        item->fx1 = static_cast<float>(x);
        item->fy1 = static_cast<float>(y);
    }
}

void OverlayList::text(int32_t x, int32_t y, std::span<const char> characters, int32_t count)
{
    if (OverlayItem* item = add(OverlayKind::Text))
    {
        item->x1 = x;
        item->y1 = y;
        item->fx1 = static_cast<float>(x);
        item->fy1 = static_cast<float>(y);
        item->count = count;

        const size_t kept = characters.size() < OverlayItem::kMaxText ? characters.size() : OverlayItem::kMaxText;

        for (size_t i = 0; i < kept; ++i)
        {
            item->text[i] = characters[i];
        }
    }
}

void OverlayList::picture(std::span<const uint8_t> bytes, int32_t x, int32_t y)
{
    if (OverlayItem* item = add(OverlayKind::Picture))
    {
        item->picture = bytes;
        item->x1 = x;
        item->y1 = y;
        item->fx1 = static_cast<float>(x);
        item->fy1 = static_cast<float>(y);
    }
}

void OverlayList::pictureAt(std::span<const uint8_t> bytes, int32_t x, int32_t y, float fineX, float fineY)
{
    const size_t before = count_;

    picture(bytes, x, y);

    if (count_ != before)
    {
        items_[before].fx1 = fineX;
        items_[before].fy1 = fineY;
    }
}

} // namespace reborn::scene
