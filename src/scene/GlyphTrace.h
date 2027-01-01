// The overlay's one-colour glyphs (the fonts' characters, the HUD's symbols) traced into outlines that are drawn sharp
// at any size (.claude/docs/pictures.md "The glyphs traced"): a glyph is split into the parts whose pixels hang
// together; a part with a full 2 x 2 block of pixels (a letter's stroke, an arrow) is an area, its outline followed and
// its stairs replaced by slopes, filled; any other (a scale, a circle, a tick) a line, followed from pixel to pixel,
// straightened where it is meant straight, drawn a pixel wide as the original's lines. The result is triangles. The
// way is the remastered shim's (glyph.cpp, MIT, by the same author), its containers our own. Portable; the workspace
// is large: make the tracer on the heap.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::scene
{

// A glyph's pixels: one byte each (not 0: set), row after row from the top.
struct GlyphBitmap
{
    static constexpr int32_t kMaxSide = 512; // the HUD's heading ticks are 394 wide

    std::array<uint8_t, static_cast<size_t>(kMaxSide) * kMaxSide> pixels{};
    int32_t width = 0;
    int32_t height = 0;

    bool at(int32_t x, int32_t y) const
    {
        return x >= 0 && y >= 0 && x < width && y < height &&
               pixels[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)] != 0;
    }
};

// A glyph of a converted font (data's Font: its head gives the width and the height); false when the font's head is
// cut short or its glyph is larger than kMaxSide.
bool fontGlyph(std::span<const uint8_t> font, uint8_t glyph, GlyphBitmap& out);
// A symbol (data's Symbol: a head of five words and its rows, in the file's or the drawing's order); its hot spot in
// hotX, hotY. False when it does not open or is larger than kMaxSide.
bool symbolGlyph(std::span<const uint8_t> symbol, GlyphBitmap& out, int32_t& hotX, int32_t& hotY);
// A part of a picture (its pixels row after row, `drawn` 0 in its gaps): the box's pixels (its last column and row
// outside) of one index, as a glyph the box's size; those past the picture unset. False when the box is larger than
// kMaxSide or the picture's pixels are fewer than its size.
bool colourGlyph(std::span<const uint8_t> pixels, std::span<const uint8_t> drawn, int32_t width, int32_t height,
                 int32_t left, int32_t top, int32_t right, int32_t bottom, uint8_t index, GlyphBitmap& out);

class GlyphTracer
{
public:
    static constexpr size_t kMaxTriangles = 16384;

    // The glyph traced: triangles() its triangles, the corners' x and y with the pixels' centres at whole numbers
    // (pixel x, y spans x - 0.5 .. x + 0.5), y down. False when its outline needs more than the buffers hold (what was
    // made so far is kept).
    bool trace(const GlyphBitmap& glyph);

    // Six floats a triangle: x, y of each corner.
    std::span<const float> triangles() const
    {
        return std::span<const float>(out_.data(), count_ * 6);
    }

    size_t triangleCount() const
    {
        return count_;
    }

    struct Point
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    struct Edge
    {
        Point a;
        Point b;
    };

    // The glyph's parts that are straight strokes a pixel wide and nothing else (a scale, a tape's line, a cross, a
    // slanted mark) taken out of it: strokes() then has them as lines, to be drawn as the overlay's lines are (a pixel
    // wide across their run, half a pixel past both ends; an end that meets another stroke lies half a pixel back, so
    // the two are not drawn over each other's edge). What is left in the glyph is to be traced. A glyph of more than
    // kMaxStrokes keeps them all.
    void takeStrokes(GlyphBitmap& glyph);

    std::span<const Edge> strokes() const
    {
        return std::span<const Edge>(strokes_.data(), strokeCount_);
    }

    static constexpr size_t kMaxStrokes = 64;

private:
    static constexpr int32_t kSide = GlyphBitmap::kMaxSide;
    static constexpr size_t kPixels = static_cast<size_t>(kSide) * kSide;
    static constexpr size_t kCorners = static_cast<size_t>(kSide + 1) * (kSide + 1);
    static constexpr size_t kMaxEdges = 16384;
    static constexpr size_t kMaxSides = 8192;
    static constexpr size_t kMaxLine = 4096;

    struct Side
    {
        int32_t x = 0;
        int32_t y = 0;
        int32_t dir = 0;
        int32_t length = 0;
    };

    struct Crossing
    {
        float top = 0.0f;
        float bottom = 0.0f;
    };

    size_t index(int32_t x, int32_t y) const
    {
        return static_cast<size_t>(y) * static_cast<size_t>(width_) + static_cast<size_t>(x);
    }

    int32_t part(int32_t x, int32_t y) const
    {
        return x >= 0 && y >= 0 && x < width_ && y < height_ ? part_[index(x, y)] : 0;
    }

    bool set(int32_t x, int32_t y) const
    {
        return part(x, y) != 0;
    }

    bool read(const GlyphBitmap& glyph);
    bool number(int32_t x, int32_t y, int16_t numbered);
    bool area(int16_t which);
    bool slope(size_t first, size_t count);
    bool fill();
    bool joined(int32_t x, int32_t y, int32_t dir) const;
    int32_t joints(int32_t x, int32_t y) const;
    bool lines();
    bool partStrokes(int16_t which);
    bool levelStrokes(int16_t which);
    bool addStroke(Point a, Point b);
    bool walk(int32_t& x, int32_t& y, int32_t dir, size_t& count);
    bool follow(int32_t x, int32_t y, int32_t dir);
    size_t straighten(size_t count, bool closed);
    bool segment(Point a, Point b, float before, float behind);
    bool polygon(std::span<const Point> points);

    int32_t width_ = 0;
    int32_t height_ = 0;
    bool full_ = false;
    std::array<int16_t, kPixels> part_{};    // per pixel: 0 not set, -1 not numbered yet, else its part's number
    std::array<uint8_t, kPixels> used_{};    // per pixel: the directions already followed, 1 << direction
    std::array<uint8_t, kCorners> starts_{}; // per pixel corner: the outline's sides that start there
    std::array<uint32_t, kPixels> todo_{};   // the flood's stack (x | y << 16)
    std::array<Edge, kMaxEdges> edges_;
    size_t edgeCount_ = 0;
    std::array<Side, kMaxSides> sides_;
    std::array<Point, 2 * kMaxSides> points_;
    std::array<float, kMaxEdges> ys_{};
    std::array<Crossing, kMaxEdges> crossings_;
    std::array<Point, kMaxLine> line_;
    std::array<Point, kMaxLine> straight_;
    std::array<int32_t, kMaxLine> corners_{};
    std::array<float, kMaxTriangles * 6> out_{};
    size_t count_ = 0;
    std::array<Edge, kMaxStrokes> strokes_{};
    size_t strokeCount_ = 0;
};

} // namespace reborn::scene
