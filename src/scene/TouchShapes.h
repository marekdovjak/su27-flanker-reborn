// The boxes and the words drawn over a picture, into the shapes the painter takes (.claude/docs/touch.md "The
// picture"): the touch controls' and the notices' (network.md "Who is there", app.md "A flight that comes later").
#pragma once

#include "scene/TouchControls.h"
#include "scene/TouchLettering.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::scene
{

using TouchColour = std::array<float, 4>; // red, green, blue, alpha

class TouchShapes
{
public:
    TouchShapes(std::span<TouchShape> out, double unit) : out_(out), unit_(unit) {}

    void box(const TouchBox& b, const TouchColour& fill, const TouchColour& line, double border)
    {
        TouchShape s;

        s.x = static_cast<float>(b.x);
        s.y = static_cast<float>(b.y);
        s.halfLong = static_cast<float>(b.halfWide);
        s.halfThick = static_cast<float>(b.halfHigh);
        s.corner = static_cast<float>(b.corner);
        s.border = static_cast<float>(border * unit_);
        s.fill = fill;
        s.line = line;
        add(s);
    }

    // A text about (x, y), its capitals `high` units, made smaller to fit `most` pixels (0: any width).
    void text(std::string_view words, double x, double y, double high, double most, const TouchColour& colour)
    {
        std::array<TouchStroke, 320> strokes{}; // the longest words are a notice's (LateFlight.cpp)
        const size_t count = touchText(words, strokes);
        double size = high * unit_;
        const double wide = static_cast<double>(touchTextWidth(words)) * size;

        if (most > 0.0 && wide > most)
        {
            size *= most / wide;
        }

        const float half = static_cast<float>(size * 0.075 < 0.5 ? 0.5 : size * 0.075);

        for (size_t i = 0; i < count; ++i)
        {
            const float x0 = static_cast<float>(x + static_cast<double>(strokes[i].x0) * size);
            const float y0 = static_cast<float>(y + static_cast<double>(strokes[i].y0) * size);
            const float dx = static_cast<float>(static_cast<double>(strokes[i].x1 - strokes[i].x0) * size);
            const float dy = static_cast<float>(static_cast<double>(strokes[i].y1 - strokes[i].y0) * size);
            const float along = lengthOf(dx, dy);
            TouchShape s;

            s.x = x0 + dx / 2.0f;
            s.y = y0 + dy / 2.0f;
            s.alongX = along > 0.0f ? dx / along : 1.0f;
            s.alongY = along > 0.0f ? dy / along : 0.0f;
            s.halfLong = along / 2.0f + half;
            s.halfThick = half;
            s.corner = half;
            s.fill = colour;
            add(s);
        }
    }

    size_t count() const
    {
        return count_;
    }

private:
    static float lengthOf(float x, float y)
    {
        // Newton's root from an estimate that is never too small.
        const float square = x * x + y * y;

        if (square <= 0.0f)
        {
            return 0.0f;
        }

        float root = (x < 0.0f ? -x : x) + (y < 0.0f ? -y : y);

        for (int32_t i = 0; i < 6; ++i)
        {
            root = (root + square / root) / 2.0f;
        }

        return root;
    }

    void add(const TouchShape& s)
    {
        if (count_ < out_.size())
        {
            out_[count_++] = s;
        }
    }

    std::span<TouchShape> out_;
    double unit_;
    size_t count_ = 0;
};

} // namespace reborn::scene
