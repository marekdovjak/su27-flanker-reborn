// The 2D primitives the 3D pipeline gives the rasteriser, as the recorded frames name them (.claude/docs/frames.md
// "KIND and ITEM", .claude/docs/render-classic.md "The primitives recorded"): a Painter draws each through the
// rasteriser and, when it has a sink, first hands it over with the drawing state it is drawn in, so a picture of this
// program can be written as a frame and compared with the original's item by item. Under the original's OpenGL driver
// (classic smooth, render-classic.md "Classic smooth: the original's OpenGL driver") the painter hands over the
// driver's calls as they are made and draws nothing itself (its software fallback draws them as that driver's does);
// smoothLook says how that driver draws each.
#pragma once

#include "data/Frame.h"
#include "render/classic/Rasteriser.h"
#include "scene/Overlay.h"

#include <array>

#include <cstdint>
#include <span>

namespace reborn::render::classic
{

// The engine's colours are frame indices from this base (the original sets it at its start).
inline constexpr uint8_t kColourBase = 10;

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
    // The smooth driver's calls only (classic flat's frames never hold them):
    SmoothPolygon, // a polygon with a colour at each corner (slot 11)
    SmokePolygon,  // a polygon drawn while the smoke's driver flag (0x10) is set: a fan from its box's centre
    Polyline,      // a polyline (slot 2) as one call, its points and its closing argument
    Marker,        // a marker (slot 8): a pixel of its argument's colour at a point (software: recorded as a pixel)
    Point,         // a point of a points call (slot 3): the symbol at it (software: recorded as a symbol)
    Count,
};

// The kinds classic flat's frames hold (the frames' KIND block of the references, the first of PrimitiveKind).
inline constexpr size_t kClassicPrimitiveKinds = static_cast<size_t>(PrimitiveKind::SmoothPolygon);

// One primitive and the drawing state it is drawn in.
struct Primitive
{
    PrimitiveKind kind = PrimitiveKind::Polygon;
    uint8_t target = 1; // 1 drawn into the frame shown, 0 into another picture (a mirror's)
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
    std::span<const Corner> points;   // a polygon's corners, a polyline's points (valid only during the call)
    std::span<const uint8_t> colours; // a smooth polygon's: each corner's engine colour (valid only during the call)
    // Of them, those the scene wrote for this polygon; the rest the driver reads from what was left in their room (a
    // model's clipped smooth face of more corners than its own: the original's slip).
    size_t knownColours = 0;
    int32_t closed = 0; // a polyline's closing argument
    // A text's count as given, its font (the frames' number), the font's height and hash, its characters.
    int32_t count = 0;
    uint8_t font = 0;
    int16_t fontHeight = 0;
    std::span<const uint8_t> text;
    // A symbol's or a picture's bytes as given (valid only during the call; not kept by a recorder).
    std::span<const uint8_t> bytes;
    int32_t depth = 0; // the depth of the draw list's item it draws (not recorded; for comparisons)
};

// Where a painter hands its primitives.
class PrimitiveSink
{
public:
    virtual void add(const Primitive& primitive) = 0;

    // Whether what is handed is kept (the frames' files): without it a symbol's and a picture's bytes are not hashed.
    bool keeps = true;

protected:
    ~PrimitiveSink() = default;
};

// The 32-bit FNV-1a hash the frames name a symbol's rows and a picture's bytes by.
uint32_t primitiveHash(std::span<const uint8_t> bytes, bool reverseBits = false);

// The table of drawing routines the scene draws through (render-classic.md "Classic smooth: the original's OpenGL
// driver"): the software driver (classic flat), the OpenGL driver ("Smooth Shading"), or the OpenGL driver while its
// software flag is set (the cockpit view: each routine falls back to the software one).
enum class PaintDriver : uint8_t
{
    Software,
    Smooth,         // handed to the sink only: nothing drawn into the 8-bit target
    SmoothSoftware, // the smooth driver's calls drawn by the software routines it falls back to
};

// The rasteriser's routines the draw items call, each handed to the sink (when there is one) before it is drawn.
class Painter
{
public:
    Painter(Rasteriser& rasteriser, PrimitiveSink* sink, PaintDriver driver = PaintDriver::Software)
        : raster_(rasteriser), sink_(sink), driver_(driver)
    {
    }

    Rasteriser& rasteriser()
    {
        return raster_;
    }

    PaintDriver driver() const
    {
        return driver_;
    }

    // The scene makes the smooth driver's choices (the mode the original's scene reads is not the software one's).
    bool smooth() const
    {
        return driver_ != PaintDriver::Software;
    }

    void polygon(int32_t count, std::span<const Corner> corners);
    // A polygon with a colour (an engine colour: the palette's entry less the colour base) at each corner (slot 11):
    // the software routines draw it in the colour set, as a polygon. `known` of the colours are the polygon's own.
    void smoothPolygon(int32_t count, std::span<const Corner> corners, std::span<const uint8_t> colours,
                       size_t known = ~size_t{0});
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

    // The primitives drawn into another picture than the frame (a mirror's): their `target` 0.
    void setOffscreen(bool offscreen)
    {
        target_ = offscreen ? uint8_t{0} : uint8_t{1};
    }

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

    // The smoke's driver flag (SmokeItem_draw sets it before its polygon, under every driver): the smooth driver draws
    // the next polygon as a smoke fan and clears it; its software fallback and the software driver leave it set. The
    // flag outlives a picture: an owner that keeps the driver's state carries it from one painter to the next.
    void markSmoke()
    {
        smokeMarked_ = true;
    }

    bool smokeMarked() const
    {
        return smokeMarked_;
    }

    void setSmokeMarked(bool marked)
    {
        smokeMarked_ = marked;
    }

private:
    Primitive state(PrimitiveKind kind) const;

    bool drawn() const
    {
        return driver_ != PaintDriver::Smooth;
    }

    void addPolygon(PrimitiveKind kind, int32_t count, std::span<const Corner> corners,
                    std::span<const uint8_t> colours, size_t known);

    Rasteriser& raster_;
    PrimitiveSink* sink_;
    PaintDriver driver_;
    const uint8_t* pattern_ = nullptr;
    int32_t depth_ = 0;
    uint8_t target_ = 1;
    bool smokeMarked_ = false;
};

// How the original's OpenGL driver draws one of its calls (render-classic.md "Classic smooth: the original's OpenGL
// driver"), in the window's 640 x 480 frame whose origin is its middle: what step 7 hands to GL.
enum class SmoothShape : uint8_t
{
    None,    // nothing drawn: a polygon or polyline wholly beyond one side of the screen, a kind it does not draw here
    Polygon, // one colour: opaque, stippled or blended
    Shaded,  // a colour at each corner, smoothly shaded
    Fan,     // the smoke's fan: its box's centre opaque, its corners transparent, in one colour
    Lines,   // a line
    LineStrip, // a polyline: open, whatever its closing argument
    Points,    // points 2 pixels wide (a points call) or 1 (a marker, a pixel)
};

struct SmoothLook
{
    SmoothShape shape = SmoothShape::None;
    // The palette's entry the colour is read from: the colour's engine number + kColourBase (the driver's RGB table
    // starts at the palette's entry 10), so a colour below the base reads past the palette's 256 (the original reads
    // on there). A shaded polygon's corners: colours[i] + kColourBase.
    uint16_t entry = 0;
    uint8_t alpha = 0xFF;  // a blended polygon's, from its pattern
    bool blend = false;    // a patterned fill (1 to 5, 7): the colour blended over the picture
    bool stipple = false;  // fill 6: the pattern's 8 bytes as a 32 x 32 polygon stipple
    uint8_t pointSize = 0; // Points: 2 for a points call, 1 for a marker or a pixel
    // The corners or points drawn: those of the primitive from `first` (a polygon's first corner on its neighbours'
    // line left out), `count` of them.
    size_t first = 0;
    size_t count = 0;
    // Where they are moved: the view centre less the window's middle (a span's pixel: none, its x and y as given).
    int32_t offsetX = 0;
    int32_t offsetY = 0;
    // The fan's middle, before the move: its corners' box's centre (each sum halved toward 0), the first vertex; the
    // corners follow, then the first of them again.
    Corner centre{};
};

// The driver's choice for a primitive recorded under PaintDriver::Smooth.
SmoothLook smoothLook(const Primitive& primitive);

// The stipple the driver draws a fill-6 polygon with: its cache of the patterns it made into stipples (16, then the
// last place taken by each new one) and the one it set last. A pattern not cached is set at once; a cached one only
// when its place is not the one remembered as current, which only a cached pattern moves: so after a new pattern the
// remembered one can be another, and a polygon of that one is drawn with the new pattern's stipple (the original's
// slip). The state lasts the whole run (the cockpit's fallback and the software driver leave it).
class SmoothStipples
{
public:
    // The pattern (its 8 bytes, the first lowest) whose stipple a fill-6 polygon of `pattern` is drawn with.
    uint64_t use(uint64_t pattern);
    // Its 32 x 32 stipple, as the driver hands it to GL: each row 4 x the pattern's byte of the row & 7, 4 x over.
    static std::array<uint8_t, 128> mask(uint64_t pattern);

private:
    static constexpr size_t kCached = 16;
    std::array<uint64_t, kCached + 1> cache_{};
    size_t count_ = 0;
    size_t current_ = 0;
    uint64_t inEffect_ = 0;
};

// A primitive of the scene's 2D overlay as the recorder sees the item's call (before it is drawn: a symbol's rows
// hashed as its drawing will lay them); a polygon's corners put into `corners`.
Primitive overlayPrimitive(const scene::OverlayItem& item,
                           std::array<Corner, scene::OverlayItem::kMaxCorners>& corners);

// The kinds of the frames' KIND block as the recorder of the references writes them; with `smooth` the smooth
// driver's kinds after them (a frame of classic smooth).
std::span<const data::FrameKindSpec> framePrimitiveKinds(bool smooth = false);

// A primitive as a frame's item: its record laid out by its kind's fields and its points' records one after another
// (into `points`, at most kMaxPointBytes); false when the record cannot be laid out.
inline constexpr size_t kFramePrimitiveMaxPoints = 0x400;
bool framePrimitiveRecord(const Primitive& primitive, data::FrameValues& record, std::span<uint8_t> points,
                          size_t& pointBytes);

} // namespace reborn::render::classic
