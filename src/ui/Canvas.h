// What a page of the menu or the editor draws (.claude/docs/ui.md "What is drawn"): boxes, sloping ground and letters
// in the order they are laid over each other, in the window's pixels. No GL: render/ui draws them. Portable.
#pragma once

#include "core/Types.h"
#include "ui/Font.h"

#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::ui
{

struct Colour
{
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;

    constexpr Colour with(float alpha) const
    {
        return {r, g, b, alpha};
    }

    bool operator==(const Colour&) const = default;
};

// 0xRRGGBB, its share of what lies under it kept.
constexpr Colour colour(uint32_t rgb, float alpha = 1.0f)
{
    return {static_cast<float>(rgb >> 16 & 0xFF) / 255.0f, static_cast<float>(rgb >> 8 & 0xFF) / 255.0f,
            static_cast<float>(rgb & 0xFF) / 255.0f, alpha};
}

// A rectangle: its left upper corner and its size.
struct Box
{
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    constexpr float right() const
    {
        return x + w;
    }

    constexpr float bottom() const
    {
        return y + h;
    }

    constexpr bool contains(float px, float py) const
    {
        return px >= x && px < right() && py >= y && py < bottom();
    }

    constexpr Box inner(float by) const
    {
        return {x + by, y + by, w - 2.0f * by, h - 2.0f * by};
    }

    bool operator==(const Box&) const = default;
};

Box intersection(const Box& a, const Box& b);

struct Shape
{
    enum class Kind : uint8_t
    {
        Box,      // rounded corners, a border inside its edge, its fill from `top` to `bottom`
        Slope,    // filled below the line from (x, y) to (x + w, `rightY`), down to the box's bottom
        Letter,   // `letter` of `size` with its pen at (x, y) on the line
        Line,     // from (x, y) to (`x1`, `y1`), `size` wide, its ends round
        Triangle, // (x, y), (`x1`, `y1`), (`x2`, `y2`), its edges not smoothed: a line goes over them
    };
    Kind kind = Kind::Box;
    Weight weight = Weight::Regular;
    char32_t letter = 0;
    Box box;
    Box clip; // nothing is drawn outside it
    float radius = 0.0f;
    float border = 0.0f;
    float rightY = 0.0f;
    float size = 0.0f;
    float x1 = 0.0f; // a line's and a triangle's other corners
    float y1 = 0.0f;
    float x2 = 0.0f;
    float y2 = 0.0f;
    Colour top; // a letter's colour too
    Colour bottom;
    Colour line;
    bool slow = false;   // a box's fill changes: no corners, no border, and noise in place of steps of colour
    bool across = false; // a box's fill goes from `top` at the left to `bottom` at the right
};

enum class Align : uint8_t
{
    Left,
    Middle,
    Right,
};

// Takes shapes in points (the layout's units) and keeps them in pixels.
class Canvas
{
public:
    explicit Canvas(std::span<Shape> room) : room_(room) {}

    // The pixels of a point, and where the points' (0, 0) lies; everything drawn before is gone.
    void begin(float unit, float left, float top, float widthPixels, float heightPixels);

    std::span<const Shape> shapes() const
    {
        return room_.first(size_);
    }

    // Shapes that found no room.
    uint32_t leftOut() const
    {
        return leftOut_;
    }

    float unit() const
    {
        return unit_;
    }

    void box(const Box& box, const Colour& fill, float radius = 0.0f, const Colour& line = {0, 0, 0, 0},
             float border = 0.0f);
    void gradient(const Box& box, const Colour& top, const Colour& bottom);
    void gradientAcross(const Box& box, const Colour& left, const Colour& right);
    void slope(float x0, float y0, float x1, float y1, float bottom, const Colour& fill);
    void line(float x0, float y0, float x1, float y1, float wide, const Colour& colour);
    void triangle(float x0, float y0, float x1, float y1, float x2, float y2, const Colour& fill);
    // One line, its pen on `y`; cut with "…" when it is wider than `widest` (0: never). Its width.
    float text(float x, float y, std::string_view text, float size, const Colour& colour,
               Weight weight = Weight::Regular, Align align = Align::Left, float widest = 0.0f);

    // Nothing outside the box (within the clip there is) until the clip before is put back.
    Box clip(const Box& box);

    void unclip(const Box& before)
    {
        clip_ = before;
    }

private:
    Shape* add(Shape::Kind kind);
    Box pixels(const Box& box) const;

    std::span<Shape> room_;
    size_t size_ = 0;
    uint32_t leftOut_ = 0;
    float unit_ = 1.0f;
    float left_ = 0.0f;
    float top_ = 0.0f;
    Box clip_; // in pixels
};

} // namespace reborn::ui
