// data's comparison of two recorded frames: the pixels with a mask and the noise of the reference's pair, the
// palette, the inputs, the primitives item by item; every platform.
#include "data/FrameCompare.h"

#include "unit/Test.h"
#include "unit/data/FrameSample.h"

#include <array>
#include <cstdint>
#include <span>

using namespace reborn::data;
using reborn::test::SampleFrame;

namespace
{

// A frame written and opened.
struct Opened
{
    std::array<uint8_t, 4096> bytes{};
    FrameReader reader;
    bool ok = false;

    explicit Opened(const SampleFrame& frame)
    {
        TraceBufferSink sink(bytes);

        ok = reborn::test::writeSampleFrame(sink, frame) == FrameWriteError::None &&
             reader.open(sink.written()) == FrameError::None;
    }
};

// Keeps the first differences.
class Kept final : public FrameDifferenceSink
{
public:
    explicit Kept(uint32_t stopAfter = 16) : stopAfter_(stopAfter) {}

    bool difference(const FrameDifference& difference) override
    {
        if (count < list.size())
        {
            list[count] = difference;
        }

        ++count;

        return count < stopAfter_;
    }

    std::array<FrameDifference, 16> list{};
    uint32_t count = 0;

private:
    uint32_t stopAfter_;
};

FrameComparison compare(const Opened& a, const Opened& b, Kept& kept, const FrameCompareOptions& options = {})
{
    return compareFrames(a.reader, b.reader, options, kept);
}

} // namespace

TEST_CASE("frame compare: equal frames")
{
    const Opened a(SampleFrame{});
    SampleFrame other{};

    other.writer = "the recorder"; // who wrote it is not compared

    const Opened b(other);

    REQUIRE(a.ok);
    REQUIRE(b.ok);

    Kept kept;
    const FrameComparison result = compare(a, b, kept);

    CHECK(kept.count == 0);
    CHECK(result.differences == 0);
    CHECK(result.frameCompared);
    CHECK(result.frame.sameSize);
    CHECK(result.frame.compared == 16 * 12);
    CHECK(result.frame.differ == 0);
    CHECK(result.worldCompared);
    CHECK(result.world.compared == 16 * 12);
    CHECK(result.coloursCompared == 256);
    CHECK(result.inputsCompared == 14);
    CHECK(result.itemsCompared);
    CHECK(result.items == 6);
    CHECK(result.itemValues > 6 * 2);
}

TEST_CASE("frame compare: a pixel changed, its picture")
{
    const Opened a(SampleFrame{});
    SampleFrame changed{};

    changed.changeX = 5;
    changed.changeY = 2;
    changed.changeBy = 3;

    const Opened b(changed);

    REQUIRE(a.ok);
    REQUIRE(b.ok);

    std::array<uint8_t, 16 * 12> states{};
    FrameCompareOptions options;

    options.frameStates = states;

    Kept kept;
    const FrameComparison result = compare(a, b, kept, options);

    CHECK(kept.count == 0); // pixels are counted, not given to the sink
    CHECK(result.frame.differ == 1);
    CHECK(result.frame.firstX == 5);
    CHECK(result.frame.firstY == 2);
    CHECK(result.frame.firstA == reborn::test::sampleFramePixel(changed, 5, 2));
    CHECK(result.frame.firstB == reborn::test::sampleFramePixel(changed, 5, 2) + 3);
    CHECK(result.world.differ == 0); // the world's frame not changed
    CHECK(states[2 * 16 + 5] == static_cast<uint8_t>(FramePixelState::Differs));
    CHECK(states[2 * 16 + 4] == static_cast<uint8_t>(FramePixelState::Same));

    // The same pixel changed in the world's frame too; with only the world compared.
    changed.changeWorld = true;

    const Opened c(changed);

    REQUIRE(c.ok);

    FrameCompareOptions world;

    world.parts.frame = false;

    const FrameComparison worldResult = compare(a, c, kept, world);

    CHECK_FALSE(worldResult.frameCompared);
    CHECK(worldResult.world.differ == 1);
}

TEST_CASE("frame compare: the noise of the reference's pair")
{
    SampleFrame second{};

    second.changeX = 5;
    second.changeY = 2;
    second.changeInput = 7;
    second.cornerItem = 1;
    second.cornerPoint = 2;
    second.changeColour = 40;

    const Opened a(SampleFrame{});
    const Opened pair(second);
    SampleFrame changed = second;

    changed.changeBy = 2; // another value where the two runs disagree
    changed.changeInput = 9;
    changed.cornerBy = 4;
    changed.changeColour = -1;

    const Opened b(changed);

    REQUIRE(a.ok);
    REQUIRE(pair.ok);
    REQUIRE(b.ok);

    Kept withoutPair;
    const FrameComparison plain = compare(a, b, withoutPair);

    CHECK(plain.frame.differ == 1);
    CHECK(withoutPair.count == 2); // the input and the corner

    FrameCompareOptions options;

    options.pair = &pair.reader;

    Kept kept;
    const FrameComparison result = compare(a, b, kept, options);

    CHECK(kept.count == 0);
    CHECK(result.frame.differ == 0);
    CHECK(result.frame.noise == 1);
    CHECK(result.frame.compared == 16 * 12 - 1);
    CHECK(result.inputsNoise == 1);
    CHECK(result.valuesNoise == 1);
    CHECK(result.coloursNoise == 1);

    // A difference where the two runs agree is still one.
    SampleFrame elsewhere = changed;

    elsewhere.changeX = 6;

    const Opened d(elsewhere);

    REQUIRE(d.ok);

    const FrameComparison other = compare(a, d, kept, options);

    CHECK(other.frame.differ == 1);
    CHECK(other.frame.firstX == 6);

    // A pair of another size is not used.
    SampleFrame small{};

    small.width = 8;

    const Opened wrongPair(small);

    REQUIRE(wrongPair.ok);
    options.pair = &wrongPair.reader;
    CHECK(compare(a, b, kept, options).frame.differ == 1);
}

TEST_CASE("frame compare: masks and the view's rectangle")
{
    SampleFrame overlay{};

    overlay.otherOverlay = true; // the bottom rows, outside the view

    const Opened a(SampleFrame{});
    const Opened b(overlay);

    REQUIRE(a.ok);
    REQUIRE(b.ok);

    Kept kept;

    CHECK(compare(a, b, kept).frame.differ == 16 * 3);

    const std::optional<FrameRect> view = frameViewRect(a.reader);

    REQUIRE(view.has_value());
    CHECK(view->left == 0);
    CHECK(view->right == 15);
    CHECK(view->bottom == 8);

    std::array<uint8_t, 16 * 12> mask{};

    frameMaskRect(mask, 16, 12, *view, 1);

    FrameCompareOptions options;

    options.mask = mask;

    std::array<uint8_t, 16 * 12> states{};

    options.frameStates = states;

    const FrameComparison inView = compare(a, b, kept, options);

    CHECK(inView.frame.differ == 0);
    CHECK(inView.frame.leftOut == 16 * 3);
    CHECK(inView.frame.compared == 16 * 9);
    CHECK(states[11 * 16] == static_cast<uint8_t>(FramePixelState::LeftOut));

    // A rectangle taken out again, clipped to the frame; one past it.
    frameMaskRect(mask, 16, 12, FrameRect{-5, -5, 1, 1}, 0);
    CHECK(compare(a, b, kept, options).frame.leftOut == 16 * 3 + 4);
    frameMaskRect(mask, 16, 12, FrameRect{14, 10, 100, 100}, 1);
    CHECK(compare(a, b, kept, options).frame.differ == 4);

    // An empty rectangle changes nothing; a mask of another size is not used.
    frameMaskRect(mask, 16, 12, FrameRect{5, 5, 4, 4}, 0);
    CHECK(compare(a, b, kept, options).frame.leftOut == 16 * 3 + 4 - 4);
    options.mask = std::span<const uint8_t>(mask).first(10);
    CHECK(compare(a, b, kept, options).frame.differ == 16 * 3);

    // A smaller frame's view.
    SampleFrame noInputs{};

    noInputs.width = 4;
    noInputs.height = 4;
    noInputs.overlayRows = 1;

    const Opened c(noInputs);

    REQUIRE(c.ok);
    CHECK(frameViewRect(c.reader)->bottom == 2);
}

TEST_CASE("frame compare: a frame's colours against an RGB picture")
{
    const Opened a(SampleFrame{});

    REQUIRE(a.ok);

    const FramePixels& world = a.reader.world();
    FramePalette colours{};

    for (uint32_t i = 0; i < colours.size(); ++i)
    {
        colours[i] = a.reader.colour(static_cast<uint8_t>(i));
    }

    // The world through its colours as rows of B, G, R, top down (16 pixels: 48 bytes a row, a multiple of 4).
    std::array<uint8_t, 16 * 12 * 3> rows{};

    for (uint32_t y = 0; y < 12; ++y)
    {
        for (uint32_t x = 0; x < 16; ++x)
        {
            const Rgb c = colours[world.at(x, y)];
            const size_t at = (static_cast<size_t>(y) * 16 + x) * 3;

            rows[at] = c.b;
            rows[at + 1] = c.g;
            rows[at + 2] = c.r;
        }
    }

    BmpRgb b;

    b.bytes = rows;
    b.width = 16;
    b.height = 12;
    b.stride = 48;
    b.bottomUp = false;

    FrameColourComparison same = compareFrameColours(world, colours, b, {});

    CHECK(same.sameSize);
    CHECK(same.compared == 16 * 12);
    CHECK(same.agree == 16 * 12);
    CHECK(same.differ() == 0);

    // Two pixels changed, one of them left out by the mask; the states.
    rows[(2 * 16 + 5) * 3] ^= 1;
    rows[(10 * 16 + 1) * 3 + 2] ^= 0x80;

    std::array<uint8_t, 16 * 12> mask{};

    frameMaskRect(mask, 16, 12, FrameRect{0, 0, 15, 8}, 1);

    std::array<uint8_t, 16 * 12> states{};
    const FrameColourComparison masked = compareFrameColours(world, colours, b, mask, states);

    CHECK(masked.compared == 16 * 9);
    CHECK(masked.agree == 16 * 9 - 1);
    CHECK(masked.leftOut == 16 * 3);
    CHECK(masked.firstX == 5);
    CHECK(masked.firstY == 2);
    CHECK(masked.firstB.b == (colours[world.at(5, 2)].b ^ 1));
    CHECK(states[2 * 16 + 5] == static_cast<uint8_t>(FramePixelState::Differs));
    CHECK(states[10 * 16 + 1] == static_cast<uint8_t>(FramePixelState::LeftOut));
    CHECK(states[0] == static_cast<uint8_t>(FramePixelState::Same));
    CHECK(compareFrameColours(world, colours, b, {}).differ() == 2);

    // Another size: not compared.
    b.width = 15;
    CHECK_FALSE(compareFrameColours(world, colours, b, {}).sameSize);
}

TEST_CASE("frame compare: two RGB pictures, the colours within a difference")
{
    // 4 x 2 pixels: A top down in 24 bits (rows of 12 bytes), B bottom up in 32 bits.
    std::array<uint8_t, 4 * 2 * 3> rowsA{};
    std::array<uint8_t, 4 * 2 * 4> rowsB{};

    for (uint32_t y = 0; y < 2; ++y)
    {
        for (uint32_t x = 0; x < 4; ++x)
        {
            const uint8_t v = static_cast<uint8_t>(40 * (y * 4 + x));
            const size_t a = (static_cast<size_t>(y) * 4 + x) * 3;

            rowsA[a] = v;
            rowsA[a + 1] = static_cast<uint8_t>(v + 1);
            rowsA[a + 2] = static_cast<uint8_t>(v + 2);

            const size_t b = (static_cast<size_t>(1 - y) * 4 + x) * 4;

            rowsB[b] = v;
            rowsB[b + 1] = static_cast<uint8_t>(v + 1);
            rowsB[b + 2] = static_cast<uint8_t>(v + 2);
        }
    }

    BmpRgb a;

    a.bytes = rowsA;
    a.width = 4;
    a.height = 2;
    a.stride = 12;
    a.bottomUp = false;

    BmpRgb b;

    b.bytes = rowsB;
    b.width = 4;
    b.height = 2;
    b.stride = 16;
    b.pixelBytes = 4;

    const RgbPictureComparison same = compareRgbPictures(a, b, 0);

    CHECK(same.colours.sameSize);
    CHECK(same.colours.compared == 8);
    CHECK(same.colours.agree == 8);
    CHECK(same.largest == 0);

    // B's pixel (2, 0) red 2 more, (1, 1) blue 5 less: within 2 one differs, exactly both.
    rowsB[(1 * 4 + 2) * 4 + 2] = static_cast<uint8_t>(rowsB[(1 * 4 + 2) * 4 + 2] + 2);
    rowsB[(0 * 4 + 1) * 4] = static_cast<uint8_t>(rowsB[(0 * 4 + 1) * 4] - 5);

    const RgbPictureComparison exact = compareRgbPictures(a, b, 0);

    CHECK(exact.colours.agree == 6);
    CHECK(exact.colours.firstX == 2);
    CHECK(exact.colours.firstY == 0);
    CHECK(exact.largest == 5);

    const RgbPictureComparison within = compareRgbPictures(a, b, 2);

    CHECK(within.colours.agree == 7);
    CHECK(within.colours.firstX == 1);
    CHECK(within.colours.firstY == 1);
    CHECK(within.colours.firstB.b == static_cast<uint8_t>(a.at(1, 1).b - 5));

    // Another size: not compared.
    b.width = 3;
    CHECK_FALSE(compareRgbPictures(a, b, 0).colours.sameSize);
}

TEST_CASE("frame compare: the palette, the inputs, the properties, the sizes")
{
    const Opened a(SampleFrame{});
    SampleFrame colour{};

    colour.changeColour = 77;

    const Opened b(colour);

    REQUIRE(a.ok);
    REQUIRE(b.ok);

    Kept kept;

    compare(a, b, kept);
    REQUIRE(kept.count == 1);
    CHECK(kept.list[0].kind == FrameDifferenceKind::Colour);
    CHECK(kept.list[0].index == 77);
    CHECK(kept.list[0].colourA.g == 255 - 77);
    CHECK(kept.list[0].colourB.g == ((255 - 77) ^ 0x40));

    SampleFrame input{};

    input.changeInput = -1;
    input.otherInputType = true;
    input.mode = "FM10";

    const Opened c(input);

    REQUIRE(c.ok);

    Kept inputs;

    compare(a, c, inputs);
    REQUIRE(inputs.count == 3);
    CHECK(inputs.list[0].kind == FrameDifferenceKind::Property);
    CHECK(inputs.list[0].name == "mode");
    CHECK(inputs.list[0].textA == "FM15");
    CHECK(inputs.list[0].textB == "FM10");
    CHECK(inputs.list[1].kind == FrameDifferenceKind::InputType);
    CHECK(inputs.list[1].name == "view");
    CHECK(inputs.list[2].kind == FrameDifferenceKind::Input);
    CHECK(inputs.list[2].name == "camera.position.x");
    CHECK(inputs.list[2].valueA.asInt() == -123456);
    CHECK(inputs.list[2].valueB.asInt() == -123457);

    // A property only one has.
    SampleFrame newer{};

    newer.newer = true;

    const Opened d(newer);

    REQUIRE(d.ok);

    Kept properties;

    compare(a, d, properties);
    CHECK(properties.count == 0); // note.newer is a note; the newer's extra input, fields and block not compared

    SampleFrame size{};

    size.width = 15;

    const Opened e(size);

    REQUIRE(e.ok);

    Kept sizes;
    const FrameComparison result = compare(a, e, sizes);

    CHECK(sizes.count == 5); // the size, view.right and the three polygons' clip.right
    CHECK(sizes.list[0].kind == FrameDifferenceKind::Size);
    CHECK(sizes.list[0].countA == 16);
    CHECK(sizes.list[0].countB == 15);
    CHECK_FALSE(result.frameCompared);
    CHECK_FALSE(result.worldCompared);

    // The world in one file only: not compared, no difference.
    SampleFrame noWorld{};

    noWorld.world = false;

    const Opened f(noWorld);

    REQUIRE(f.ok);

    Kept worlds;
    const FrameComparison worldResult = compare(a, f, worlds);

    CHECK(worlds.count == 0);
    CHECK_FALSE(worldResult.worldCompared);
}

TEST_CASE("frame compare: the primitives item by item")
{
    const Opened a(SampleFrame{});

    REQUIRE(a.ok);

    SampleFrame corner{};

    corner.cornerItem = 4;
    corner.cornerPoint = 1;
    corner.cornerBy = -2;

    const Opened b(corner);

    REQUIRE(b.ok);

    Kept moved;

    compare(a, b, moved);
    REQUIRE(moved.count == 1);
    CHECK(moved.list[0].kind == FrameDifferenceKind::PointField);
    CHECK(moved.list[0].index == 4);
    CHECK(moved.list[0].point == 1);
    CHECK(moved.list[0].name == "x");
    CHECK(moved.list[0].kindA == "polygon");
    CHECK(moved.list[0].valueA.asInt() == 13);
    CHECK(moved.list[0].valueB.asInt() == 11);

    // An item missing: the next ones move up; the first that differs is named, then the count.
    SampleFrame missing{};

    missing.dropItem = 2;

    const Opened c(missing);

    REQUIRE(c.ok);

    Kept dropped;

    compare(a, c, dropped);
    REQUIRE(dropped.count >= 2);
    CHECK(dropped.list[0].kind == FrameDifferenceKind::ItemKind);
    CHECK(dropped.list[0].index == 2);
    CHECK(dropped.list[0].kindA == "line");
    CHECK(dropped.list[0].kindB == "pixel");
    CHECK(dropped.list[dropped.count - 1].kind == FrameDifferenceKind::ItemCount);
    CHECK(dropped.list[dropped.count - 1].countA == 6);
    CHECK(dropped.list[dropped.count - 1].countB == 5);

    // The list cut short: only the count differs.
    SampleFrame shorter{};

    shorter.itemCount = 4;

    const Opened d(shorter);

    REQUIRE(d.ok);

    Kept cut;
    const FrameComparison result = compare(a, d, cut);

    REQUIRE(cut.count == 1);
    CHECK(result.items == 4);
    CHECK(cut.list[0].kind == FrameDifferenceKind::ItemCount);
    CHECK(cut.list[0].index == 4);

    // The sink stops the comparison.
    Kept first(1);

    compare(a, c, first);
    CHECK(first.count == 1);

    // Only the items compared; the primitives in one file only.
    SampleFrame noItems = corner;

    noItems.items = false;
    noItems.changeX = 0;
    noItems.changeY = 0;

    const Opened e(noItems);

    REQUIRE(e.ok);

    Kept none;
    FrameCompareOptions items;

    items.parts.frame = false;

    const FrameComparison noList = compare(a, e, none, items);

    CHECK(none.count == 0);
    CHECK_FALSE(noList.itemsCompared);
    CHECK_FALSE(noList.frameCompared);
}
