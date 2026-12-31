// Two recorded frames compared: the pixels inside a mask and beyond the noise of the reference's two runs, the
// palette, the picture's inputs by name, the 2D primitives item by item and field by field. The heart of
// tools/frame-diff, portable so the renderer's own tests can compare too (.claude/docs/frames.md "Comparing two
// frames").
#pragma once

#include "data/Frame.h"

#include "core/Types.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::data
{

// A rectangle of the frame: its first and last column and row (both inside).
struct FrameRect
{
    int32_t left = 0;
    int32_t top = 0;
    int32_t right = -1;
    int32_t bottom = -1;
};

// A mask: a byte per pixel, the rows top down without padding; 0 leaves the pixel out, any other compares it.
// Sets every pixel of the rectangle (clipped to the frame) to `value`.
void frameMaskRect(std::span<uint8_t> mask, uint32_t width, uint32_t height, const FrameRect& rect, uint8_t value);
// The view's rectangle as the frame's inputs give it (view.left, view.top, view.right, view.bottom), or nothing.
std::optional<FrameRect> frameViewRect(const FrameReader& frame);

// What became of a pixel in a comparison (the picture of the differences).
enum class FramePixelState : uint8_t
{
    Same = 0,
    Differs = 1,
    LeftOut = 2, // by the mask
    Noise = 3,   // the reference's two runs disagree on it
};

struct FramePixelComparison
{
    bool sameSize = true; // false: not compared
    uint64_t compared = 0;
    uint64_t differ = 0;
    uint64_t leftOut = 0; // by the mask
    uint64_t noise = 0;   // left out where A and its pair differ
    // The first that differs, row by row from the top.
    uint32_t firstX = 0;
    uint32_t firstY = 0;
    uint8_t firstA = 0;
    uint8_t firstB = 0;
};

// The pixels of A and B; with `pair` (A's second run, A's size) those where A and the pair differ are noise; with a
// mask (width x height, empty: every pixel) those it leaves out are not compared. `states`, when not empty (width x
// height), gets each pixel's FramePixelState.
FramePixelComparison compareFramePixels(const FramePixels& a, const FramePixels& b, const FramePixels* pair,
                                        std::span<const uint8_t> mask, std::span<uint8_t> states = {});

// A frame's picture against a picture of RGB colours (a renderer's that draws no frame indices, the modern one's):
// the pixels compared, those whose colours agree, the first that does not (row by row from the top).
struct FrameColourComparison
{
    bool sameSize = true; // false: not compared
    uint64_t compared = 0;
    uint64_t agree = 0;
    uint64_t leftOut = 0; // by the mask
    uint32_t firstX = 0;
    uint32_t firstY = 0;
    Rgb firstA;
    Rgb firstB;

    uint64_t differ() const
    {
        return compared - agree;
    }
};

// A's pixels through A's colours against B's colours; with a mask (width x height, empty: every pixel) those it leaves
// out are not compared. `states`, when not empty (width x height), gets each pixel's FramePixelState (Same where the
// colours agree).
FrameColourComparison compareFrameColours(const FramePixels& a, const FramePalette& colours, const BmpRgb& b,
                                          std::span<const uint8_t> mask, std::span<uint8_t> states = {});

// Two RGB pictures of one size, every pixel: those whose colours agree, each channel within `within` of the other's
// (0: the same colour). The largest difference of a channel in `largest`.
struct RgbPictureComparison
{
    FrameColourComparison colours; // leftOut 0
    uint8_t largest = 0;
};

RgbPictureComparison compareRgbPictures(const BmpRgb& a, const BmpRgb& b, uint8_t within);

enum class FrameDifferenceKind : uint8_t
{
    Property,   // a property: `name`, `textA`/`textB` where `hasA`/`hasB`
    Size,       // the frames' sizes: `countA`/`countB` the widths, `pointA`/`pointB` the heights
    Colour,     // the palette's entry `index`: `colourA`/`colourB`
    InputType,  // an input `name` both have, of other types: `valueA`/`valueB` (not compared)
    Input,      // an input's value: `name`, `valueA`/`valueB`
    ItemCount,  // one list longer: `countA`/`countB`; `index` the first item only one has
    ItemKind,   // the item `index` of another kind: `kindA`/`kindB`
    ItemField,  // the item `index`'s field `name`: `valueA`/`valueB` (of other types too)
    ItemPoints, // the item `index`'s count of points: `countA`/`countB`
    PointField, // the item `index`'s point `point`, its field `name`: `valueA`/`valueB`
};

struct FrameDifference
{
    FrameDifferenceKind kind = FrameDifferenceKind::Property;
    uint32_t index = 0;
    uint32_t point = 0;
    uint32_t countA = 0;
    uint32_t countB = 0;
    uint32_t pointA = 0;
    uint32_t pointB = 0;
    std::string_view name;
    std::string_view textA;
    std::string_view textB;
    std::string_view kindA;
    std::string_view kindB;
    bool hasA = true;
    bool hasB = true;
    Rgb colourA;
    Rgb colourB;
    TraceValue valueA;
    TraceValue valueB;
};

// Takes the differences in order; false stops the comparison (not of the pixels).
class FrameDifferenceSink
{
public:
    virtual bool difference(const FrameDifference& difference) = 0;

protected:
    ~FrameDifferenceSink() = default;
};

// The parts compared, each when both files hold it.
struct FrameParts
{
    bool frame = true;
    bool world = true;
    bool palette = true;
    bool inputs = true;
    bool items = true;
};

struct FrameCompareOptions
{
    // A's second run: where it and A disagree is the noise (pixels, colours, inputs, items); A's size.
    const FrameReader* pair = nullptr;
    // A byte per pixel (frameMaskRect), empty: every pixel; for the frame and the world alike.
    std::span<const uint8_t> mask;
    FrameParts parts;
    // When not empty (width x height): each pixel's FramePixelState of the frame and of the world.
    std::span<uint8_t> frameStates;
    std::span<uint8_t> worldStates;
};

struct FrameComparison
{
    bool frameCompared = false;
    FramePixelComparison frame;
    bool worldCompared = false;
    FramePixelComparison world;
    uint32_t coloursCompared = 0;
    uint32_t coloursNoise = 0;
    uint32_t inputsCompared = 0;
    uint32_t inputsNoise = 0;
    bool itemsCompared = false;
    uint32_t items = 0;       // compared (those of both lists)
    uint64_t itemValues = 0;  // fields of items and points compared
    uint32_t itemsNoise = 0;  // items left out whole: A and its pair differ in their kind or points
    uint64_t valuesNoise = 0; // fields left out: A and its pair differ in them
    uint32_t differences = 0; // given to the sink
};

// The properties (but who wrote the frame and notes), the sizes, then the pixels of the frame and of the world (each
// counted, never given to the sink), the palette, the inputs both name (in A's order), the items in their order (the
// kind's name, the fields both kinds name in A's order, the count of points, each point's fields), the count of
// items. Every difference goes to the sink until it says stop. A pair of another size than A is not used.
FrameComparison compareFrames(const FrameReader& a, const FrameReader& b, const FrameCompareOptions& options,
                              FrameDifferenceSink& sink);

} // namespace reborn::data
