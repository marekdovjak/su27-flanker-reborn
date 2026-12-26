#include "ui/Canvas.h"

namespace reborn::ui
{

Box intersection(const Box& a, const Box& b)
{
    const float x = a.x > b.x ? a.x : b.x;
    const float y = a.y > b.y ? a.y : b.y;
    const float right = a.right() < b.right() ? a.right() : b.right();
    const float bottom = a.bottom() < b.bottom() ? a.bottom() : b.bottom();
    return {x, y, right > x ? right - x : 0.0f, bottom > y ? bottom - y : 0.0f};
}

void Canvas::begin(float unit, float left, float top, float widthPixels, float heightPixels)
{
    size_ = 0;
    leftOut_ = 0;
    unit_ = unit;
    left_ = left;
    top_ = top;
    clip_ = {0.0f, 0.0f, widthPixels, heightPixels};
}

Shape* Canvas::add(Shape::Kind kind)
{
    if (clip_.w <= 0.0f || clip_.h <= 0.0f)
    {
        return nullptr;
    }
    if (size_ >= room_.size())
    {
        ++leftOut_;
        return nullptr;
    }
    Shape& shape = room_[size_++];
    shape = Shape{};
    shape.kind = kind;
    shape.clip = clip_;
    return &shape;
}

Box Canvas::pixels(const Box& box) const
{
    return {left_ + box.x * unit_, top_ + box.y * unit_, box.w * unit_, box.h * unit_};
}

void Canvas::box(const Box& box, const Colour& fill, float radius, const Colour& line, float border)
{
    const Box place = pixels(box);
    const Box seen = intersection(place, clip_);
    if (seen.w <= 0.0f || seen.h <= 0.0f)
    {
        return;
    }
    if (Shape* shape = add(Shape::Kind::Box))
    {
        shape->box = place;
        shape->radius = radius * unit_;
        // A border of less than a pixel would fade away on a plain display.
        const float wide = border * unit_;
        shape->border = border > 0.0f && wide < 1.0f ? 1.0f : wide;
        shape->top = fill;
        shape->bottom = fill;
        shape->line = line;
    }
}

void Canvas::gradient(const Box& box, const Colour& top, const Colour& bottom)
{
    if (Shape* shape = add(Shape::Kind::Box))
    {
        shape->box = pixels(box);
        shape->top = top;
        shape->bottom = bottom;
        shape->slow = true;
    }
}

void Canvas::gradientAcross(const Box& box, const Colour& left, const Colour& right)
{
    if (Shape* shape = add(Shape::Kind::Box))
    {
        shape->box = pixels(box);
        shape->top = left;
        shape->bottom = right;
        shape->across = true;
        shape->slow = true;
    }
}

void Canvas::slope(float x0, float y0, float x1, float y1, float bottom, const Colour& fill)
{
    if (Shape* shape = add(Shape::Kind::Slope))
    {
        shape->box = pixels({x0, y0, x1 - x0, bottom - y0});
        shape->rightY = top_ + y1 * unit_;
        shape->top = fill;
        shape->bottom = fill;
    }
}

float Canvas::text(float x, float y, std::string_view text, float size, const Colour& colour, Weight weight,
                   Align align, float widest)
{
    constexpr char32_t kMore = U'\u2026';
    float wide = textWidth(text, size, weight);
    bool cut = false;
    if (widest > 0.0f && wide > widest)
    {
        const float more = glyphAdvance(kMore, weight) * size;
        text = text.substr(0, textFitting(text, size, widest - more, weight));
        while (!text.empty() && text.back() == ' ')
        {
            text.remove_suffix(1);
        }
        wide = textWidth(text, size, weight) + more;
        cut = true;
    }
    float pen = align == Align::Left ? x : align == Align::Middle ? x - wide / 2.0f : x - wide;
    const auto put = [&](char32_t letter)
    {
        if (letter != U' ' && letter != U'\u00A0')
        {
            const float px = left_ + pen * unit_;
            const float py = top_ + y * unit_;
            const float high = size * unit_;
            // Letters wholly outside the clip take no room: a long text scrolled away is most of a page.
            if (py - high < clip_.bottom() && py + high * 0.4f > clip_.y && px < clip_.right() &&
                px + high * 1.2f > clip_.x)
            {
                if (Shape* shape = add(Shape::Kind::Letter))
                {
                    shape->letter = letter;
                    shape->weight = weight;
                    shape->size = high;
                    shape->box = {px, py, 0.0f, 0.0f};
                    shape->top = colour;
                }
            }
        }
        pen += glyphAdvance(letter, weight) * size;
    };
    while (!text.empty())
    {
        put(nextLetter(text));
    }
    if (cut)
    {
        put(kMore);
    }
    return wide;
}

Box Canvas::clip(const Box& box)
{
    const Box before = clip_;
    clip_ = intersection(clip_, pixels(box));
    return before;
}

} // namespace reborn::ui
