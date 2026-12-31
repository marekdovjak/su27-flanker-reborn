// Classic smooth's picture as GL draws it (.claude/docs/render-classic.md "Classic smooth: the picture drawn"): the
// smooth driver's calls of one picture (the world's, as the painter hands them over under PaintDriver::Smooth, then the
// 2D overlay's) made into the vertices and the draws the GL layer gives the GPU, in the original's window of 640 x 480:
// the corners through the original's projection, each colour read from the palette as it is at the call, the polygons
// as fans of triangles (flat, shaded, blended, stippled), the lines, the points and the bitmaps (glyphs, texts, the
// pictures of runs made into points) as the pixels OpenGL's rules give them. Portable: no GL here; the storage is the
// owner's. What outlives a picture (the stipples' cache, the pictures made into points) is a SmoothDriver's.
#pragma once

#include "data/Palette.h"
#include "render/classic/ConvexTiles.h"
#include "render/classic/Primitives.h"
#include "scene/Overlay.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::classic
{

// The original's window: 640 x 480, its projection's object space from -320 to 319 across and -240 to 239 down.
inline constexpr int32_t kSmoothWidth = 640;
inline constexpr int32_t kSmoothHeight = 480;

// A vertex in the window's pixels, GL's way (x from the left, y from the bottom row's bottom edge), and its colour.
struct SmoothVertex
{
    float x = 0.0f;
    float y = 0.0f;
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 0xFF;
};

static_assert(sizeof(SmoothVertex) == 12);

enum class SmoothDraw : uint8_t
{
    Triangles,
    Lines,
};

// A run of vertices drawn with one state.
struct SmoothCommand
{
    SmoothDraw draw = SmoothDraw::Triangles;
    bool blend = false;   // by the source's alpha over the picture
    bool stipple = false; // only where `pattern`'s bit is set (the window's 8 x 8 cell, anchored at its bottom left)
    uint64_t pattern = 0; // the stipple's 8 bytes, the first the window's bottom row of each 8
    uint32_t first = 0;
    uint32_t count = 0;
};

// Where the original's projection puts a point of its object space (x across from the middle, y down from it) in the
// window's pixels, GL's way: glOrtho(-320, 319, 239, -240) on a viewport of 640 x 480.
float smoothWindowX(float x);
float smoothWindowY(float y);

// The RGB the driver reads for a palette's entry: the palette's 256, then past it what the original's memory holds
// there (the clear palette's head and entries, black but the second, render-classic.md).
data::Rgb smoothEntry(const data::FramePalette& palette, uint32_t entry);

// The 8 x 8 cell of a stipple's pattern as a one-channel texture's texels, row 0 the window's bottom row of the cell
// (the pattern's first byte), each texel 255 where the polygon is drawn (the byte's bit 7 - x), else 0.
std::array<uint8_t, 64> smoothStippleTexels(uint64_t pattern);

// What outlives one picture: the stipples' cache (render-classic.md "Classic smooth") and the pictures of runs made
// into points at their first drawing (their colours the palette's then). The storage of the points is the owner's.
class SmoothDriver
{
public:
    struct PicturePoint
    {
        int16_t x = 0; // from the picture's top left
        int16_t y = 0;
        data::Rgb colour{};
    };

    static constexpr size_t kPictures = 8;

    // The points' room and a frame to draw a picture in (at least its pixels).
    void setStorage(std::span<PicturePoint> points, std::span<uint8_t> scratch)
    {
        points_ = points;
        scratch_ = scratch;
    }

    SmoothStipples& stipples()
    {
        return stipples_;
    }

    // The map's tiles as the driver has them (their polygons cut convex); without storage as the files hold them.
    ConvexTiles& convexTiles()
    {
        return convex_;
    }

    // The points of a picture of runs (its bytes, the palette now), made at its first drawing; empty when they do not
    // fit or the picture does not draw.
    std::span<const PicturePoint> picturePoints(std::span<const uint8_t> picture, const data::FramePalette& palette);
    // All of it as at the start of a run.
    void reset();

private:
    struct Made
    {
        const uint8_t* bytes = nullptr;
        size_t size = 0;
        size_t first = 0;
        size_t count = 0;
    };

    SmoothStipples stipples_;
    ConvexTiles convex_;
    std::span<PicturePoint> points_;
    std::span<uint8_t> scratch_;
    size_t pointsUsed_ = 0;
    std::array<Made, kPictures> made_{};
    size_t madeCount_ = 0;
};

class SmoothPicture final : public PrimitiveSink
{
public:
    void setStorage(std::span<SmoothVertex> vertices, std::span<SmoothCommand> commands)
    {
        vertices_ = vertices;
        commands_ = commands;
    }

    // A new picture: the palette its calls read (copied), the camera's flags (0x8000: no grey band under a long
    // text), the driver's state.
    void begin(const data::FramePalette& palette, uint16_t cameraFlags, SmoothDriver& driver);
    // A call of the world's drawing under PaintDriver::Smooth.
    void add(const Primitive& primitive) override;
    // An item of the 2D overlay, drawn by the smooth driver's routine of its kind.
    void overlayItem(const scene::OverlayItem& item);

    std::span<const SmoothVertex> vertices() const
    {
        return vertices_.first(vertexCount_);
    }

    std::span<const SmoothCommand> commands() const
    {
        return commands_.first(commandCount_);
    }

    // The calls the driver counts as drawn (Gl_present: none, the 8-bit frame is shown; fewer than 6, the picture
    // before stays).
    uint32_t drawn() const
    {
        return drawn_;
    }

    // More than the storage holds: the rest left out.
    bool full() const
    {
        return full_;
    }

private:
    bool reserve(SmoothDraw draw, bool blend, bool stipple, uint64_t pattern, size_t vertices);
    void put(float x, float y, data::Rgb colour, uint8_t alpha = 0xFF);
    void rectangle(int32_t left, int32_t bottom, int32_t width, int32_t height, data::Rgb colour, uint8_t alpha,
                   bool blend);
    void point(float x, float y, int32_t size, data::Rgb colour);
    void polygon(const Primitive& primitive, const SmoothLook& look);
    void glyph(const Primitive& primitive);
    void bitmapRows(float windowX, float windowY, int32_t width, int32_t height, std::span<const uint8_t> rows,
                    size_t rowBytes, bool lsbFirst, data::Rgb colour);
    void image(const Primitive& primitive);
    void text(const scene::OverlayItem& item);

    data::FramePalette palette_{};
    uint16_t cameraFlags_ = 0;
    SmoothDriver* driver_ = nullptr;
    std::span<SmoothVertex> vertices_;
    std::span<SmoothCommand> commands_;
    size_t vertexCount_ = 0;
    size_t commandCount_ = 0;
    uint32_t drawn_ = 0;
    bool full_ = false;
};

} // namespace reborn::render::classic
