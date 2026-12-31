// The original's software rasteriser: its 8-bit target and every routine its software driver draws with (pixels,
// lines, polygons in six fill modes, symbols, text, pictures, the clip rectangle), each computing the same pixels as
// the original's own routine (.claude/docs/render-classic.md "The rasteriser"). The interface is the original's
// primitives: corners of 16 bits relative to the view centre, frame indices, the drawing state set beforehand.
//
// Where the original writes outside its frame, the pixels it writes inside the frame are written and the others
// dropped; where it would fault (a division) or run away (a loop of 2^32 rounds, a clip that never ends), the
// primitive is dropped and the first of each kind logged: deliberate deviations no picture of the game shows
// (render-classic.md "Where the original fails").
#pragma once

#include "core/Types.h"

#include <array>
#include <span>
#include <string_view>

namespace reborn::render::classic
{

// The original's frame: 640 x 480 frame indices, row after row from the top (.claude/docs/pictures.md "The frame").
inline constexpr uint16_t kFrameWidth = 640;
inline constexpr uint16_t kFrameHeight = 480;

// Where the drawing goes: `size` bytes from `pixels`, a row `stride` bytes after the one above. The original's
// target starts at an address divisible by 4: the patterns' columns follow the address (render-classic.md).
struct Target
{
    uint8_t* pixels = nullptr;
    uint32_t size = 0;
    uint16_t stride = 0;
};

// The clip rectangle in the target's pixels, both corners inside (the original's four shorts x1, y1, x2, y2).
struct ClipRect
{
    int16_t x1 = 0;
    int16_t y1 = 0;
    int16_t x2 = 0;
    int16_t y2 = 0;
};

// A corner of a polygon or a point of a list: the original's two shorts, relative to the view centre.
struct Corner
{
    int16_t x = 0;
    int16_t y = 0;
};

// The fill modes of a polygon (the low 3 bits of the mode's word count; 6 and 7 fill as Solid).
enum class FillMode : uint8_t
{
    Solid = 0,         // the colour
    Pattern4 = 1,      // a 4 x 4 pattern of the colour (bit set) and the second colour (clear)
    Pattern4Clear = 2, // the same, the clear bits transparent
    Recolour = 3,      // the pixels of the second colour become the colour
    Pattern8 = 4,      // an 8 x 8 pattern of the two colours
    Pattern8Clear = 5, // the same, the clear bits transparent
};

// How a symbol's and a glyph's set bits change a pixel (the bitmap mode's bits 2 and 3; the game only sets).
enum class BitmapMode : uint16_t
{
    Set = 0,
    Xor = 4,
    Or = 8,
    And = 12,
};

// What the original cannot draw (render-classic.md "Where the original fails").
enum class Anomaly : uint8_t
{
    DivisionFault,  // a division of the polygon's edges, the line's clip or the text's skip faults
    PolygonCorners, // more corners than kMaxCorners, or fewer given than counted
    PolygonEdges,   // an edge list the original runs off: fewer than two edges to fill, a step without end
    SpanReversed,   // a span of no pixels where the original's loop runs 2^32 rounds
    LineEndless,    // the line's clip goes on past kMaxClipRounds
    LineReversed,   // a row whose length wraps 16 bits
    ReadPastData,   // a symbol's, a picture's, a text's or a list's bytes beyond those given; no pattern or font
    Count,
};

class Rasteriser
{
public:
    // The most corners a polygon may have here; the original keeps its edges on its stack without a bound.
    static constexpr int32_t kMaxCorners = 1024;
    // The most rounds of the line's clip; one that ends needs at most four.
    static constexpr int32_t kMaxClipRounds = 64;

    using LogFunction = void (*)(void* context, std::string_view message);

    Rasteriser() = default;

    // The first anomaly of each kind is logged through this (none: not logged, only counted).
    void setLog(LogFunction log, void* context)
    {
        log_ = log;
        logContext_ = context;
    }

    uint32_t anomalies(Anomaly kind) const
    {
        return anomalyCounts_[static_cast<size_t>(kind)];
    }

    // The drawing state, as the original's globals hold it.
    void setTarget(Target target)
    {
        target_ = target;
    }

    const Target& target() const
    {
        return target_;
    }

    void setViewCentre(int16_t x, int16_t y)
    {
        centreX_ = x;
        centreY_ = y;
    }

    int16_t viewCentreX() const
    {
        return centreX_;
    }

    int16_t viewCentreY() const
    {
        return centreY_;
    }

    void setClipRect(ClipRect clip)
    {
        clip_ = clip;
    }

    const ClipRect& clipRect() const
    {
        return clip_;
    }

    // The colours as frame indices (the engine's colour + the base, as its colour setters add it).
    void setColour(uint8_t frameIndex)
    {
        colour_ = frameIndex;
    }

    void setColour2(uint8_t frameIndex)
    {
        colour2_ = frameIndex;
    }

    uint8_t colour() const
    {
        return colour_;
    }

    uint8_t colour2() const
    {
        return colour2_;
    }

    // The fill mode as the engine sets it (a byte; the word's high byte cleared). A polygon writes the word back as
    // (mode & 7) | 0x200 when it chooses its routines anew.
    void setFillMode(uint8_t mode)
    {
        fillMode_ = mode;
    }

    uint16_t fillModeWord() const
    {
        return fillMode_;
    }

    // The pattern: 8 bytes, a row each, bit 0 the leftmost column; read at each polygon (kept as the original keeps
    // its pointer).
    void setPattern(const uint8_t* pattern)
    {
        pattern_ = pattern;
    }

    void setBitmapMode(uint16_t mode)
    {
        bitmapMode_ = mode;
    }

    // The font of the text: a converted font's bytes (data's Font: a head of 6 bytes, then the glyphs).
    void setFont(std::span<const uint8_t> font)
    {
        font_ = font;
    }

    // Slot 13: the clip rectangle narrowed to (x1, y1)..(x2, y2) + the view centre; true when it is not empty.
    bool narrowClipRect(int32_t x1, int32_t y1, int32_t x2, int32_t y2);

    // One pixel of a colour, inside the clip rectangle (slot 16, the markers).
    void pixel(int32_t x, int32_t y, uint8_t colour);
    // The pixel's frame index inside the clip rectangle; outside it the original's register as it is: x's high
    // half and the target's x.
    uint32_t readPixel(int32_t x, int32_t y) const;
    // A line in the target's pixels, both ends drawn, neither clipped nor moved by the view centre (slot 7).
    void line(int32_t x1, int32_t y1, int32_t x2, int32_t y2);
    // A line relative to the view centre, clipped to the clip rectangle, both ends drawn (slot 1).
    void lineClipped(int32_t x1, int32_t y1, int32_t x2, int32_t y2);
    // count - 1 clipped lines through the points, and the last back to the first when closed (slot 2).
    void polyline(int32_t count, std::span<const Corner> points, int32_t closed);
    // A clipped line, and beside it one more (width 2) or two (width 3 and up) a pixel down, or right when the line
    // is steeper than 45 degrees (slot 6).
    void thickLine(int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t width);
    // A filled polygon in the fill mode, the colours and the pattern (slots 15 and 11); the count's low 16 bits.
    void polygon(int32_t count, std::span<const Corner> corners);
    // A filled rectangle: the polygon of its four corners.
    void rectangle(int32_t x1, int32_t y1, int32_t x2, int32_t y2);
    // The symbol at each point (slot 3), and a pixel of a colour at each point (slot 8).
    void points(int32_t count, std::span<const Corner> points, std::span<uint8_t> symbol);
    void markers(int32_t count, std::span<const Corner> points, uint8_t colour);
    // A one-colour symbol with its hot spot at (x, y) (slot 12). Its bits are reversed in place on its first
    // drawing (bit 15 of its height marks it), as the original prepares it.
    void symbol(std::span<uint8_t> symbol, int32_t x, int32_t y);
    // `count` characters of the font at (x, y), the top left of the first.
    void text(int32_t x, int32_t y, std::span<const uint8_t> characters, int32_t count);
    // The same; a length of 0 or less takes the text up to its first 0 (slot 18).
    void textBox(int32_t x, int32_t y, std::span<const uint8_t> characters, int32_t length);
    // An 'I' picture (data's Picture, its colours mapped) with its hot spot at (x, y) (slot 20).
    void picture(std::span<const uint8_t> picture, int32_t x, int32_t y);

private:
    // The polygon's edge: the original's record of 16 bytes.
    struct Edge
    {
        int16_t x;
        int16_t top;
        int16_t bottom;
        int16_t error;
        int16_t dx; // |dx| less the whole steps
        int16_t whole;
        int16_t direction;
        int16_t dy;
    };

    // The blit's state, as the original keeps it in its globals between the text's glyphs.
    struct Blit
    {
        std::span<const uint8_t> bits; // the symbol's or the font's bytes; `source` counts from their start
        int64_t source = 0;
        uint32_t width = 0;
        uint16_t height = 0;
        uint32_t bytesPerRow = 0; // lowered by every wide blit
        int16_t rowsLeft = 0;
    };

    void report(Anomaly kind);

    bool inside(int64_t offset) const
    {
        return offset >= 0 && offset < static_cast<int64_t>(target_.size);
    }

    void put(int64_t offset, uint8_t value)
    {
        if (inside(offset))
        {
            target_.pixels[offset] = value;
        }
    }

    uint8_t get(int64_t offset) const
    {
        return inside(offset) ? target_.pixels[offset] : uint8_t{0};
    }

    void fillBytes(int64_t offset, int32_t count, uint8_t value);

    // The part of `count` pixels from an offset that lies in the target (first == end: none), in 32 bits: a loop over
    // it needs no check of its own.
    struct Within
    {
        uint32_t first;
        uint32_t end;
    };

    Within pixelsWithin(int64_t offset, int32_t count) const
    {
        const int64_t size = target_.size;
        const int64_t first = offset < 0 ? 0 : offset;
        const int64_t end = offset + count > size ? size : offset + count;

        return first < end ? Within{static_cast<uint32_t>(first), static_cast<uint32_t>(end)} : Within{0, 0};
    }

    uint8_t outcode(int16_t x, int16_t y) const;

    // The fill.
    void chooseFillRoutines();
    void beginRows(int16_t y);
    void nextRow();
    bool span(int16_t x1, int16_t x2);
    bool fillEdges(int32_t edgeCount, int16_t minX, int16_t maxX, int16_t minY, int16_t maxY);

    // The symbols and the text.
    void blitSymbol(Blit& blit, int16_t x, int16_t y);
    void blitRows(Blit& blit, int16_t x, int16_t y);
    uint32_t readBits(const Blit& blit, int64_t offset) const;
    void plot(int64_t offset, uint8_t colour, uint16_t op);
    void plotBits(int64_t& offset, uint32_t bits, uint8_t colour, uint16_t op);

    Target target_;
    int16_t centreX_ = 0;
    int16_t centreY_ = 0;
    ClipRect clip_{0, 0, kFrameWidth - 1, kFrameHeight - 1};
    uint8_t colour_ = 0;
    uint8_t colour2_ = 0;
    uint16_t fillMode_ = 0;
    uint16_t chosenFillMode_ = 0; // the mode | 0x200 whose routines are chosen
    uint8_t fillRoutines_ = 0;    // the mode whose routines are chosen (0..5)
    const uint8_t* pattern_ = nullptr;
    uint16_t bitmapMode_ = 0;
    std::span<const uint8_t> font_;

    // The fill's row: its offset in the target, its number, the solid colour, the 4 x 4 pattern's rows, the 8 x 8
    // tables. The 8 x 8 colours and masks lie one after the other as in the original, whose 8 x 8 span reads past its
    // last row into the masks of the last transparent 8 x 8 pattern.
    int64_t rowOffset_ = 0;
    int16_t row_ = 0;
    std::array<uint32_t, 4> pattern4Colours_{};
    std::array<uint32_t, 4> pattern4Masks_{};
    std::array<uint8_t, 128> pattern8_{};

    std::array<Edge, kMaxCorners> edges_{};
    std::array<int16_t, kMaxCorners> list_{};

    LogFunction log_ = nullptr;
    void* logContext_ = nullptr;
    std::array<uint32_t, static_cast<size_t>(Anomaly::Count)> anomalyCounts_{};
};

} // namespace reborn::render::classic
