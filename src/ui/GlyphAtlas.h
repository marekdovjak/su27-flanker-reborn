// The letters' picture of one channel (.claude/docs/ui.md "The letters"): each letter drawn once from its strokes at
// the size it is shown, so that it is sharp at any scale of the display. Portable, no GL.
#pragma once

#include "core/Types.h"
#include "ui/Font.h"

#include <array>
#include <cstddef>
#include <span>

namespace reborn::ui
{

class GlyphAtlas
{
public:
    // A letter's place in the picture, and where its left upper corner lies from the pen's whole pixel.
    struct Glyph
    {
        int32_t x = 0;
        int32_t y = 0;
        int32_t width = 0; // 0: nothing to draw
        int32_t height = 0;
        int32_t left = 0;
        int32_t top = 0;
    };

    // The picture's bytes, `side` x `side`, cleared.
    GlyphAtlas(std::span<uint8_t> pixels, int32_t side);
    void clear();

    // The letter at the size in pixels, its pen `phase` quarters of a pixel right of a whole one; drawn when it is
    // not there yet. False when the picture is full: clear() and draw the page again.
    static constexpr uint32_t kPhases = 4;
    bool find(char32_t letter, float size, Weight weight, uint32_t phase, Glyph& glyph);

    // The rows drawn since the last call: the first and the one after the last; none: both the same.
    void takeChanged(int32_t& first, int32_t& last);

    int32_t side() const
    {
        return side_;
    }

    std::span<const uint8_t> pixels() const
    {
        return pixels_;
    }

private:
    static constexpr size_t kRoom = 4096;

    struct Entry
    {
        uint64_t key = 0; // 0: none
        Glyph glyph;
    };

    void draw(std::span<const GlyphLine> lines, float size, float half, float phase, const Glyph& glyph);

    std::span<uint8_t> pixels_;
    int32_t side_ = 0;
    int32_t shelfX_ = 0;
    int32_t shelfY_ = 0;
    int32_t shelfHigh_ = 0;
    int32_t changedFirst_ = 0;
    int32_t changedLast_ = 0;
    size_t used_ = 0;
    std::array<Entry, kRoom> entries_;
};

} // namespace reborn::ui
