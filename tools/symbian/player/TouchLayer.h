// The touch controls drawn without GL (.claude/docs/player.md "The controls' picture"): scene's shapes (boxes with
// round corners, circles, strokes) into a layer of the screen's size, and that layer over the picture shown. The same
// edges as render/touch's shader draws, in whole numbers (the phones have no fast floating point). The layer is kept in
// tiles: a picture draws again only the tiles whose shapes changed, so buttons at rest cost only their laying over.
#pragma once

#include "scene/TouchControls.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::player
{

class TouchLayer
{
public:
    static constexpr int32_t kWidth = 640;
    static constexpr int32_t kHeight = 360;
    static constexpr int32_t kTile = 40;
    static constexpr int32_t kAcross = kWidth / kTile;
    static constexpr int32_t kDown = kHeight / kTile;
    static constexpr size_t kTiles = static_cast<size_t>(kAcross) * kDown;
    static constexpr size_t kPixels = static_cast<size_t>(kWidth) * kHeight;
    // The shapes kept; more are not drawn.
    static constexpr size_t kMostShapes = 1024;

    // The layer's pixels: kPixels words, alpha and the colours multiplied by it (0xAARRGGBB). Cleared here.
    void start(std::span<uint32_t> pixels);
    // The controls' shapes as they are now, back to front: the tiles that changed drawn again; their count.
    size_t update(std::span<const scene::TouchShape> shapes);

    // For each tile, row after row, whether anything is drawn in it.
    const std::array<uint8_t, kTiles>& used() const
    {
        return used_;
    }

    // The tiles drawn again since the last call (all of them after a start): a word for each row of tiles, the lowest
    // bit its left tile.
    std::array<uint16_t, kDown> takeDrawn()
    {
        const std::array<uint16_t, kDown> drawn = drawn_;

        drawn_ = {};

        return drawn;
    }

    // A shape in whole numbers: 1/256 of a pixel, the direction's length 2^14, the colours multiplied by their alpha.
    struct Shape
    {
        int32_t x = 0;
        int32_t y = 0;
        int32_t alongX = 0;
        int32_t alongY = 0;
        int32_t halfLong = 0;
        int32_t halfThick = 0;
        int32_t corner = 0;
        int32_t border = 0;
        uint32_t fill = 0;
        uint32_t line = 0;
        // The pixels it can touch.
        int16_t left = 0;
        int16_t top = 0;
        int16_t right = 0; // one past
        int16_t bottom = 0;

        bool operator==(const Shape&) const = default;
    };

private:
    void mark(const Shape& shape);
    void draw(const Shape& shape, int32_t left, int32_t top, int32_t right, int32_t bottom);

    std::span<uint32_t> pixels_;
    std::array<Shape, kMostShapes> shapes_{};
    std::array<Shape, kMostShapes> next_{};
    size_t count_ = 0;
    std::array<uint8_t, kTiles> used_{};
    std::array<uint8_t, kTiles> changed_{};
    std::array<uint16_t, kDown> drawn_{};
};

// How the landscape picture lies on the screen's pixels, as render/classic's ScreenTurn.
enum class LayerTurn : uint8_t
{
    None,
    Clockwise,
    Anticlockwise,
};

// The layer over the screen's 0x00RRGGBB words (`stride` words a row), turned as the picture is. The screen is
// kWidth x kHeight, or kHeight x kWidth when turned: false, nothing drawn, for any other.
bool layOver(std::span<const uint32_t> layer, std::span<const uint8_t, TouchLayer::kTiles> used,
             std::span<uint32_t> screen, int32_t width, int32_t height, int32_t stride, LayerTurn turn);

} // namespace reborn::player
