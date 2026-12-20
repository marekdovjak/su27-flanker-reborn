// The 2D overlay of a picture (.claude/docs/scene.md "The 2D overlay"): what the original draws over its 3D world, as a
// list of the rasteriser's primitives in the original's 640 x 480 frame (lines, polygons, symbols, texts, pictures in
// frame indices), each with the drawing state it is drawn with (the view centre, the clip rectangle, the colours, the
// fill mode and pattern, the bitmap mode, the font), in the original's order. render/classic draws the list with its
// rasteriser; the reference frames' primitives are the same calls (frames.md "KIND and ITEM").
#pragma once

#include "core/Types.h"

#include <array>
#include <span>
#include <string_view>

namespace reborn::scene
{

enum class OverlayKind : uint8_t
{
    Line,    // a clipped line, both ends drawn (the rasteriser's slot 1)
    Polygon, // a filled polygon (a rectangle's four corners)
    Symbol,  // a one-colour symbol with its hot spot at the place
    Text,    // `count` characters of the font, the top left of the first at the place
    Picture, // an 'I' picture with its hot spot at the place
};

// The fonts as the reference frames name them (frames.md "KIND and ITEM": 1 the 8 x 8, 2 the 8 x 16, 3 the status
// line's).
enum class OverlayFont : uint8_t
{
    None = 0,
    Font8x8 = 1,
    Font8x16 = 2,
    Status = 3,
};

// The clip rectangle in the frame's pixels, both corners inside.
struct OverlayClip
{
    int16_t x1 = 0;
    int16_t y1 = 0;
    int16_t x2 = 639;
    int16_t y2 = 479;
};

// The drawing state as the original's globals hold it.
struct OverlayState
{
    int16_t centreX = 0;
    int16_t centreY = 0;
    OverlayClip clip{};
    uint8_t colour = 0;  // frame indices (the engine's colour + the base)
    uint8_t colour2 = 0; //
    uint8_t fill = 0;    // the fill mode
    std::array<uint8_t, 8> pattern{};
    uint8_t bitmapMode = 0;
    OverlayFont font = OverlayFont::None;
    std::span<const uint8_t> fontBytes; // the converted font (data's Font)
};

struct OverlayCorner
{
    int16_t x = 0;
    int16_t y = 0;
};

struct OverlayItem
{
    static constexpr size_t kMaxText = 100; // the original's texts are made in buffers of 100

    OverlayKind kind = OverlayKind::Line;
    OverlayState state{};
    int32_t x1 = 0; // a line's first end; a symbol's, a text's, a picture's place
    int32_t y1 = 0;
    int32_t x2 = 0;
    int32_t y2 = 0;
    std::array<OverlayCorner, 4> corners{}; // a polygon's
    uint8_t cornerCount = 0;
    std::span<uint8_t> symbol;        // the symbol's bytes: its head and rows (prepared in place when drawn)
    std::span<const uint8_t> picture; // the picture's bytes, its colours mapped
    std::array<char, kMaxText> text{};
    int32_t count = 0; // the text's count as given
};

// The list and the drawing state its calls change (the original's drawing calls, in their order).
class OverlayList
{
public:
    static constexpr size_t kMaxItems = 192;

    // Empty, the state set: the state the 3D world's drawing left (its colours, fill mode and pattern stay), the
    // view centre (0, 0) and the whole frame's clip.
    void begin(const OverlayState& start);

    size_t count() const
    {
        return count_;
    }
    const OverlayItem& item(size_t i) const
    {
        return items_[i];
    }
    // Items past kMaxItems are counted here, not kept.
    size_t dropped() const
    {
        return dropped_;
    }
    OverlayState& state()
    {
        return state_;
    }

    // The state.
    void setCentre(int16_t x, int16_t y)
    {
        state_.centreX = x;
        state_.centreY = y;
    }
    void setClip(const OverlayClip& clip)
    {
        state_.clip = clip;
    }
    // An engine's colour: the frame index is the colour + the game colours' base.
    void setColour(uint8_t engineColour);
    void setFillMode(uint8_t mode)
    {
        state_.fill = mode;
    }
    void setBitmapMode(uint8_t mode)
    {
        state_.bitmapMode = mode;
    }
    void setFont(OverlayFont font, std::span<const uint8_t> bytes)
    {
        state_.font = font;
        state_.fontBytes = bytes;
    }
    // The rasteriser's slot 13: the clip narrowed to (x1, y1)..(x2, y2) + the view centre; true when not empty.
    bool narrowClip(int32_t x1, int32_t y1, int32_t x2, int32_t y2);

    // The calls.
    void line(int32_t x1, int32_t y1, int32_t x2, int32_t y2);
    // A line and beside it one more (width 2) or two (3 and up) a pixel down, or right when steeper than 45 degrees.
    void thickLine(int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t width);
    // The polygon of the rectangle's four corners (x1, y1), (x2, y1), (x2, y2), (x1, y2), each cut to 16 bits.
    void rectangle(int32_t x1, int32_t y1, int32_t x2, int32_t y2);
    void symbol(std::span<uint8_t> bytes, int32_t x, int32_t y);
    // `count` characters; the item keeps the first kMaxText of them.
    void text(int32_t x, int32_t y, std::span<const char> characters, int32_t count);
    void picture(std::span<const uint8_t> bytes, int32_t x, int32_t y);

private:
    OverlayItem* add(OverlayKind kind);

    std::array<OverlayItem, kMaxItems> items_{};
    size_t count_ = 0;
    size_t dropped_ = 0;
    OverlayState state_{};
};

} // namespace reborn::scene
