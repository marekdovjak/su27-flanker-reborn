#include "scene/Notice.h"

#include "scene/TouchShapes.h"

namespace reborn::scene
{

namespace
{
constexpr double kHigh = 10.0;     // the capitals', in units
constexpr double kHalfHigh = 14.0; // the box's
constexpr double kAside = 12.0;    // from the words to the box's edge
constexpr double kApart = 8.0;     // from the box to a control
constexpr double kEdge = 14.0;     // from the window's edge, without the controls
// Without the controls the words grow with the picture: a unit is a point at this height.
constexpr double kPointsHigh = 720.0;
// The original's picture, and the rows of it that the radio's boxes take (Overlay2D.cpp).
constexpr double kPictureWide = 640.0;
constexpr double kPictureHigh = 480.0;
constexpr double kRadioRows = 19.0;

double unitOf(const TouchArea& area, const TouchLayout* controls)
{
    if (controls != nullptr)
    {
        return controls->unit();
    }

    const double byHeight = area.height / kPointsHigh;

    return byHeight > area.scale ? byHeight : area.scale;
}
} // namespace

TouchBox noticeBox(std::string_view words, const TouchArea& area, const TouchLayout* controls)
{
    if (words.empty() || area.width <= 0.0 || area.height <= 0.0)
    {
        return {};
    }

    const double unit = unitOf(area, controls);
    TouchBox box;

    box.halfWide = (static_cast<double>(touchTextWidth(words)) * kHigh / 2.0 + kAside) * unit;
    box.halfHigh = kHalfHigh * unit;
    box.corner = 6.0 * unit;

    if (controls == nullptr)
    {
        const double across = area.width / kPictureWide;
        const double down = area.height / kPictureHigh;
        const double picture = across < down ? across : down;
        const double radio = (area.height - picture * kPictureHigh) / 2.0 + picture * kRadioRows;

        box.x = area.left + kEdge * unit + box.halfWide;
        box.y = (area.top > radio ? area.top : radio) + kApart * unit + box.halfHigh;

        return box;
    }

    const TouchBox& menu = controls->box(TouchControl::Menu);
    const TouchBox& next =
        controls->box(controls->phone() ? TouchControl::Modes : TouchControl::Navigation); // the row's next button
    const double from = menu.x + menu.halfWide + kApart * unit;
    const double to = next.x - next.halfWide - kApart * unit;
    const TouchBox& systems = controls->box(TouchControl::Autopilot);
    const double under = menu.y + menu.halfHigh;
    const double room = systems.y - systems.halfHigh - under;

    if (2.0 * box.halfWide > to - from && !controls->phone() && room >= 2.0 * (box.halfHigh + 4.0 * unit))
    {
        box.x = menu.x - menu.halfWide + box.halfWide;
        box.y = under + room / 2.0;

        return box;
    }

    if (2.0 * box.halfWide > to - from)
    {
        box.halfWide = to > from ? (to - from) / 2.0 : 0.0; // the words are made smaller
    }

    box.x = from + box.halfWide;
    box.y = menu.y;

    return box;
}

size_t noticeShapes(std::string_view words, bool strong, const TouchArea& area, const TouchLayout* controls,
                    std::span<TouchShape> out)
{
    const TouchBox box = noticeBox(words, area, controls);

    if (!box.made())
    {
        return 0;
    }

    constexpr TouchColour kNone{0.0f, 0.0f, 0.0f, 0.0f};
    constexpr TouchColour kGround{0.03f, 0.06f, 0.08f, 0.40f};
    constexpr TouchColour kStrongGround{0.03f, 0.06f, 0.08f, 0.80f};
    constexpr TouchColour kText{1.0f, 1.0f, 1.0f, 0.95f};
    const double unit = unitOf(area, controls);
    TouchShapes shapes(out, unit);

    shapes.box(box, strong ? kStrongGround : kGround, kNone, 0.0);
    shapes.text(words, box.x, box.y, kHigh, 2.0 * (box.halfWide - kAside * unit), kText);

    return shapes.count();
}

} // namespace reborn::scene
