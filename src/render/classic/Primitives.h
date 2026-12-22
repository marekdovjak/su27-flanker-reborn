// The 2D primitives the 3D pipeline gives the rasteriser, as the recorded frames name them (.claude/docs/frames.md
// "KIND and ITEM", .claude/docs/render-classic.md "The primitives recorded"): a Painter draws each through the
// rasteriser and, when it has a sink, first hands it over with the drawing state it is drawn in, so a picture of this
// program can be written as a frame and compared with the original's item by item.
#pragma once

#include "data/Frame.h"
#include "render/classic/Rasteriser.h"
#include "scene/Overlay.h"

#include <array>

#include <cstdint>
#include <span>

namespace reborn::render::classic
{

// The kinds as the frames' KIND block names them, in the recorder's order (the index is the kind's in the block).
enum class PrimitiveKind : uint8_t
{
    Polygon,
    Line,          // a line clipped to the clip rectangle (slot 1)
    LineUnclipped, // a line without clipping (slot 7)
    Pixel,
    Symbol,
    Text,
    Picture,
    Restore, // a kept picture copied over the frame (the map's, the clock's): its hash
    Clear,   // a picture cleared (not drawn here; the recorder's kind)
    Stamp,   // a BMP stamped at x, y (the map's and the clock's face)
    Count,
};

// One primitive and the drawing state it is drawn in.
struct Primitive
{
    PrimitiveKind kind = PrimitiveKind::Polygon;
    int16_t centreX = 0;
    int16_t centreY = 0;
    ClipRect clip{};
    uint8_t colour = 0;     // a frame index: the rasteriser's colour (a pixel's: its own)
    uint8_t colour2 = 0;    // polygon
    uint8_t fill = 0;       // polygon: the fill mode's low byte
    uint64_t pattern = 0;   // polygon: the pattern's 8 bytes, the first lowest
    uint8_t bitmapMode = 0; // symbol
    int32_t x = 0;          // pixel, symbol, picture; a line's first end
    int32_t y = 0;
    int32_t x2 = 0; // a line's second end
    int32_t y2 = 0;
    // A symbol's head (the height without bit 15) and the FNV-1a hash of its rows as drawn (prepared: each byte's
    // bits reversed); a picture's head word, size and the hash of its bytes.
    int16_t width = 0;
    int16_t height = 0;
    int16_t hotX = 0;
    int16_t hotY = 0;
    int16_t rowBytes = 0;
    uint16_t head = 0;
    uint32_t size = 0;
    uint32_t hash = 0;
    std::span<const Corner> points; // a polygon's corners (valid only during the call)
    // A text's count as given, its font (the frames' number), the font's height and hash, its characters.
    int32_t count = 0;
    uint8_t font = 0;
    int16_t fontHeight = 0;
    std::span<const uint8_t> text;
    int32_t depth = 0; // the depth of the draw list's item it draws (not recorded; for comparisons)
};

// Where a painter hands its primitives.
class PrimitiveSink
{
public:
    virtual void add(const Primitive& primitive) = 0;

protected:
    ~PrimitiveSink() = default;
};

// The 32-bit FNV-1a hash the frames name a symbol's rows and a picture's bytes by.
uint32_t primitiveHash(std::span<const uint8_t> bytes, bool reverseBits = false);

// The rasteriser's routines the draw items call, each handed to the sink (when there is one) before it is drawn.
class Painter
{
public:
    Painter(Rasteriser& rasteriser, PrimitiveSink* sink) : raster_(rasteriser), sink_(sink) {}

    Rasteriser& rasteriser()
    {
        return raster_;
    }

    void polygon(int32_t count, std::span<const Corner> corners);
    void lineClipped(int32_t x1, int32_t y1, int32_t x2, int32_t y2);
    // A polyline (slot 2): count - 1 clipped lines, and the last point back to the first when closed; each line
    // drawn and recorded as a clipped line.
    void polyline(int32_t count, std::span<const Corner> points, int32_t closed);
    void pixel(int32_t x, int32_t y, uint8_t colour);
    // A symbol (its head and rows, prepared in place by its first drawing).
    void symbol(std::span<uint8_t> bytes, int32_t x, int32_t y);
    // The symbol at each point (slot 3): drawn and recorded as a symbol a point.
    void points(int32_t count, std::span<const Corner> points, std::span<uint8_t> bytes);
    // A pixel of the colour at each point (slot 8): drawn and recorded as a pixel a point.
    void markers(int32_t count, std::span<const Corner> points, uint8_t colour);
    void picture(std::span<const uint8_t> bytes, int32_t x, int32_t y);

    // The depth of the draw list's item being drawn, handed over with its primitives.
    void setDepth(int32_t depth)
    {
        depth_ = depth;
    }

    // The pattern the rasteriser holds (8 bytes), kept here too for the record.
    void setPattern(const uint8_t* pattern)
    {
        pattern_ = pattern;
        raster_.setPattern(pattern);
    }

private:
    Primitive state(PrimitiveKind kind) const;

    Rasteriser& raster_;
    PrimitiveSink* sink_;
    const uint8_t* pattern_ = nullptr;
    int32_t depth_ = 0;
};

// A primitive of the scene's 2D overlay as the recorder sees the item's call (before it is drawn: a symbol's rows
// hashed as its drawing will lay them); a polygon's corners put into `corners`.
Primitive overlayPrimitive(const scene::OverlayItem& item, std::array<Corner, 4>& corners);

// The kinds of the frames' KIND block as the recorder of the references writes them.
std::span<const data::FrameKindSpec> framePrimitiveKinds();

// A primitive as a frame's item: its record laid out by its kind's fields and its points' records one after another
// (into `points`, at most kMaxPointBytes); false when the record cannot be laid out.
inline constexpr size_t kFramePrimitiveMaxPoints = 0x400;
bool framePrimitiveRecord(const Primitive& primitive, data::FrameValues& record, std::span<uint8_t> points,
                          size_t& pointBytes);

} // namespace reborn::render::classic
