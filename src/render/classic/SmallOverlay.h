// Classic flat at three quarters of the original's size, 480 x 360 (.claude/docs/render-classic.md "The small
// picture"): the 2D overlay's items, made by the scene for the original's 640 x 480, drawn into a frame of 480 x 360
// at once. A program for a small screen (the Symbian player) asks for it (FlightPictures' PictureSize::Small);
// every other picture is the original's size and never comes here.
//
// The places go by one rule (smallPlace), the 3D world's rectangle too. What is made of pixels has a small copy made
// once: the cockpit's pictures (each small pixel the mean of what it covers, in the picture's own colours, so the
// cockpit's light maps them as it maps the originals), the glyphs (no stroke lost) and the letters (the game's own
// font of 6 x 8).
#pragma once

#include "data/Library.h"
#include "data/MapTables.h"
#include "data/MirrorFile.h"
#include "data/Palette.h"
#include "render/classic/Rasteriser.h"
#include "scene/Overlay.h"
#include "scene/OverlayData.h"
#include "scene/Scene.h"
#include "scene/Views.h"
#include "sim/HeadlessFlight.h"

#include <array>
#include <cstdint>
#include <span>

namespace reborn::render::classic
{

inline constexpr uint16_t kSmallWidth = 480;
inline constexpr uint16_t kSmallHeight = 360;

// The small picture's column (row) of the original's: 0, 1, 1, 2, then 3 more every 4. A place left of the frame goes
// on by the same rule.
constexpr int32_t smallPlace(int32_t place)
{
    return (place * 6 + 3) >> 3;
}

// A view's rectangle in the small picture: its edges at their places.
scene::ViewRect smallRect(const scene::ViewRect& rect);

// A clip rectangle in the small picture.
ClipRect smallClip(const ClipRect& clip);

// An 'I' picture (pictures.md "The *.IMG pictures", mapped or not) at three quarters into `out` as a picture of runs:
// its records as they are, a pixel where at least half of what it covers is drawn, of the record nearest to the mean
// colour of that; a pixel whose index no record names is a gap.
// The first `kept` of the palette's kept colours are not mixed but taken whole where there is enough of them, so the
// instruments' figures and the lamps still change with the light. `work`: kShrinkWork entries, written over. The bytes
// written; 0 when it is no such picture, names no colours, or `out` is too small.
inline constexpr size_t kShrinkWork = size_t{1} << 15;
size_t shrinkPicture(std::span<const uint8_t> picture, const data::GamePalette& palette, size_t kept,
                     std::span<int16_t> work, std::span<uint8_t> out);

// A one-colour symbol (its head and rows, prepared or not) at three quarters round its hot spot, prepared: a small
// pixel is set when half of what it covers is, and a point or a stroke that would vanish keeps one. The bytes written;
// 0 as above.
size_t shrinkSymbol(std::span<const uint8_t> symbol, std::span<uint8_t> out);

// The spans of a mirror's picture (MirrorFile.h) in the small picture: the mirror's place in the original's frame
// given, theirs from its small place on. Into `out`, as many as it holds.
std::span<const data::MirrorSpan> smallSpans(std::span<const data::MirrorSpan> spans, int32_t placeX, int32_t placeY,
                                             std::span<data::MirrorSpan> out);

class SmallOverlay
{
public:
    // Made after the overlay's data are read, before their first drawing: the small copies of the cockpit's pictures,
    // the fonts and the faces' stamp; the pictures and the palette must live as long as this. False without memory or
    // with a picture that cannot be made smaller.
    bool make(const scene::OverlayData& data, const scene::CockpitPictures& cockpit, const data::GamePalette& palette,
              const data::Library& fonts, const data::MapTables& map, sim::FlightHost& host);

    // Before a picture's overlay is drawn: the small pictures in the light the cockpit's have now.
    void takeLight()
    {
        pictures_.update(*palette_, cockpit_->light());
    }

    // An item of the overlay (OverlayDraw's drawOverlayItem, its places made small). The radar screen's and the
    // mirrors' items only leave their state, as there.
    void draw(Rasteriser& raster, const scene::OverlayItem& item);

    // The stamp of the map's and the clock's faces at its place in the original's frame.
    void stamp(Rasteriser& raster, int32_t x, int32_t y) const;

    // A small copy of an 'I' picture in the host's memory (after make; not larger than the cockpit's); empty without
    // memory or when it cannot be made.
    std::span<uint8_t> smallCopy(std::span<const uint8_t> picture, const data::GamePalette& palette, size_t kept,
                                 sim::FlightHost& host);

private:
    static constexpr size_t kSymbols = 1024; // a power of two
    static constexpr size_t kFonts = 3;

    struct SymbolEntry
    {
        const uint8_t* source = nullptr;
        std::span<uint8_t> small;
    };

    std::span<uint8_t> smallSymbol(std::span<uint8_t> symbol);
    bool makeFonts(const scene::OverlayData& data, const data::Library& library, sim::FlightHost& host);
    bool makeStamp(const data::GamePalette& palette, const data::MapTables& map, sim::FlightHost& host);

    const data::GamePalette* palette_ = nullptr;
    const scene::CockpitPictures* cockpit_ = nullptr;
    scene::CockpitPictures pictures_;
    std::span<uint8_t> stamp_;
    std::array<std::span<uint8_t>, kFonts> fonts_{}; // by OverlayFont - 1
    std::array<SymbolEntry, kSymbols> symbols_{};
    std::span<int16_t> work_;
    std::span<uint8_t> scratch_; // a small picture before its size is known
    std::span<uint8_t> symbolBytes_;
    size_t symbolBytesUsed_ = 0;
    size_t symbolCount_ = 0;
};

} // namespace reborn::render::classic
