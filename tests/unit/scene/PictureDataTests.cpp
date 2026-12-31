// scene's picture data both renderers read (.claude/docs/scene.md "The picture's shared data"), on tables and a
// model written here; every platform: the scene's slots, the colour words and their resolution, a colour's shade,
// the drawing's random numbers, a part's visibility and its commands decoded, the sky's bands' ground levels, the
// styles. Drawn by classic flat they give the original's pictures: tests/frames/ (verification.md "The pictures'
// ratchet"); the shades and the random numbers against the original's routines: tests/unit/fsimcode/
// ShadingOriginalTests.cpp (Windows x86, with the game).
#include "data/Model.h"
#include "data/PictureTables.h"
#include "scene/ModelColours.h"
#include "scene/ModelParts.h"
#include "scene/PictureLooks.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>

using namespace reborn;
using namespace reborn::scene;

namespace
{

// The bytes of a model or of colour words.
struct Bytes
{
    void u8(uint32_t v)
    {
        if (size < data.size())
        {
            data[size++] = static_cast<uint8_t>(v);
        }
    }

    void u16(uint32_t v)
    {
        u8(v);
        u8(v >> 8);
    }

    void set16(size_t at, uint32_t v)
    {
        if (at + 1 < data.size())
        {
            data[at] = static_cast<uint8_t>(v);
            data[at + 1] = static_cast<uint8_t>(v >> 8);
        }
    }

    uint16_t here() const
    {
        return static_cast<uint16_t>(size + data::kModelOffsetBase);
    }

    std::span<const uint8_t> bytes() const
    {
        return {data.data(), size};
    }

    std::array<uint8_t, 256> data{};
    size_t size = 0;
};

// A model of one part (no nested model) with these commands; its first command table is the polyline
// (0, 0), (100, 1000), (200, 3000) of the colour word 0.
void writePartModel(Bytes& b, uint16_t visibility, std::span<const std::array<uint16_t, 2>> commands)
{
    b.size = 0;
    b.u8(0x2E);

    for (int i = 0; i < 0x1A; ++i)
    {
        b.u8(0);
    }

    const uint16_t table = b.here();

    b.u16(0); // the colour word 0
    b.u16(3);

    for (const std::array<int16_t, 2> p : {std::array<int16_t, 2>{0, 0}, {100, 1000}, {200, 3000}})
    {
        b.u16(static_cast<uint16_t>(p[0]));
        b.u16(static_cast<uint16_t>(p[1]));
    }

    const uint16_t face = b.here();

    b.u8(0x10);
    b.u16(0); // no nested model
    b.u16(visibility);
    b.u16(0);
    b.u16(0);
    b.u16(0);
    b.u16(static_cast<uint16_t>(commands.size()));

    for (const std::array<uint16_t, 2>& c : commands)
    {
        b.u16(c[0]);
        b.u16((c[0] & data::kModelCommandSource) == 0x200 ? table : c[1]);
    }

    b.set16(0x13, b.here()); // the faces
    b.u16(1);
    b.u16(face);
}

void colourBytes(Bytes& b, std::span<const int16_t> words)
{
    b.size = 0;

    for (const int16_t w : words)
    {
        b.u16(static_cast<uint16_t>(w));
    }
}

data::PictureTables sampleTables()
{
    data::PictureTables t{};

    for (size_t i = 0; i < t.sceneSlots.size(); ++i)
    {
        t.sceneSlots[i] = static_cast<int16_t>(100 + i);
    }

    for (size_t i = 0; i < t.colourRamps.size(); ++i)
    {
        t.colourRamps[i] = static_cast<uint8_t>(0x40 + i);
    }

    for (size_t i = 0; i < t.defaultBrightness.size(); ++i)
    {
        t.defaultBrightness[i] = static_cast<int16_t>(0x10 * i);
        t.defaultRamps[i] = static_cast<uint8_t>(i + 1);
    }

    t.skyBandsHead = {2, 3};

    for (size_t i = 0; i < 5; ++i)
    {
        t.skyBands[i] = {static_cast<int16_t>(0x1000 - 0x100 * static_cast<int32_t>(i)), static_cast<uint8_t>(i),
                         static_cast<uint8_t>(i), 0};
    }

    return t;
}

} // namespace

TEST_CASE("scene: the scene's slots as a picture writes them")
{
    const data::PictureTables t = sampleTables();
    SceneSlots slots;

    slots.set(t, 0x40, 0x10); // night (no sun's flag), dusk
    CHECK(slots.slots()[0] == 7);
    CHECK(slots.slots()[1] == static_cast<int16_t>(0x10 * -0xCC));
    CHECK(slots.slots()[2] == static_cast<int16_t>(0x10 * -0x155));
    CHECK(slots.slots()[3] == static_cast<int16_t>((0x10 << 12) / 0x30 - 0x800));
    CHECK(slots.slots()[4] == static_cast<int16_t>((0x10 << 11) / 0x18));
    CHECK(slots.slots()[5] == 0x1E);
    CHECK(slots.slots()[6] == 0);
    CHECK(slots.slots()[7] == 8);
    CHECK(slots.slots()[8] == 108);

    // The last two the seed as it stands; past the table nothing.
    CHECK(slots.word(62, 0x12345678u) == std::optional<int16_t>(int16_t{0x5678}));
    CHECK(slots.word(63, 0x12345678u) == std::optional<int16_t>(int16_t{0x1234}));
    CHECK(slots.word(20, 0) == std::optional<int16_t>(int16_t{120}));
    CHECK_FALSE(slots.word(64, 0).has_value());
    CHECK_FALSE(slots.word(-1, 0).has_value());

    slots.set(t, 0x82, 0x30); // the sun's window, twilight
    CHECK(slots.slots()[0] == 0);
    CHECK(slots.slots()[3] == 0x800);
    CHECK(slots.slots()[4] == 0);
    CHECK(slots.slots()[5] == 0);
    CHECK(slots.slots()[6] == 0x1F);
    CHECK(slots.slots()[7] == 8);
    slots.set(t, 2, 0x20);
    CHECK(slots.slots()[7] == 0x1F);
}

TEST_CASE("scene: a colour word resolved and shaded")
{
    const data::PictureTables t = sampleTables();
    SceneSlots slots;

    slots.set(t, 2, 0);

    Bytes b;
    const std::array<int16_t, 3> words{0x0F03, -2, 0x0013};

    colourBytes(b, words);

    const ColourWords colours{b.bytes()};
    SlotReads reads;

    CHECK(resolveColour(0x0F03, colours, slots, 0, reads) == 0x0F03);           // not indexed
    CHECK(resolveColour(0x8001, colours, slots, 0, reads) == 0xFFFE);           // the model's word 1
    CHECK(resolveColour(0xC00A, colours, slots, 0, reads) == 110);              // the scene's slot 10
    CHECK(resolveColour(0xC03E, colours, slots, 0xABCD1234u, reads) == 0x1234); // the seed's low word
    CHECK(reads.pastColours == 0);
    CHECK(reads.pastScene == 0);
    CHECK(resolveColour(0x8003, colours, slots, 0, reads) == 0);
    CHECK(resolveColour(0xC040, colours, slots, 0, reads) == 0);
    CHECK(reads.pastColours == 1);
    CHECK(reads.pastScene == 1);

    ColourWords moved = colours;

    moved.moveOn(2);
    CHECK(moved.word(0) == std::optional<int16_t>(int16_t{0x13}));
    moved.moveOn(2);
    CHECK(moved.bytes.empty());

    // Flat: the ramp drawn of the low 5 bits; its own index when self-lit or without brightness.
    ColourShade s = flatShade(t, 0x0F03);

    CHECK(s.ramp == 0x43);
    CHECK(s.brightness == 0xF0);
    CHECK_FALSE(s.own);
    CHECK(flatShade(t, 0x0F13).own);
    CHECK(flatShade(t, 0x0003).own);

    // Lit: the low 5 bits, or the defaults of the low 4 bits without brightness.
    s = litShade(t, 0x0A15);
    CHECK(s.ramp == 0x15);
    CHECK(s.brightness == 0xA0);
    s = litShade(t, 0x0015);
    CHECK(s.ramp == 6);
    CHECK(s.brightness == 0x50);
    CHECK(colourLit(0x4000, data::kModelLevelLit));
    CHECK_FALSE(colourLit(0x4000, data::kModelLevelLines));
    CHECK_FALSE(colourLit(0x0F03, data::kModelLevelLit));
}

TEST_CASE("scene: the drawing's random numbers")
{
    uint32_t seed = 1;
    const int32_t first = drawRandom(seed, 1000);

    CHECK(seed == 0x15A4E36u);
    CHECK(first == static_cast<int32_t>(((0x15A4E36u & 0x7FFF0000u) >> 16) * 1000u) >> 15);
    seed = 0xFFFFFFFFu;
    CHECK(drawRandom(seed, -100) <= 0);
}

TEST_CASE("scene: a part's visibility and its commands decoded")
{
    const data::PictureTables t = sampleTables();
    SceneSlots night;

    night.set(t, 0, 0);

    SceneSlots day;

    day.set(t, 2, 0);

    Bytes colourData;
    const std::array<int16_t, 4> words{10, 150, 7, 0x4000};

    colourBytes(colourData, words);

    const ColourWords colours{colourData.bytes()};

    const std::array<std::array<uint16_t, 2>, 9> commands{{
        {0x0009, 100},    // move along x by 100
        {0x0112, 0x0002}, // turn the heading by the model's word 2
        {0x810A, 0x8003}, // roll by the scene's slot 3, negated
        {0x031A, 1000},   // pitch by a random number below 1000
        {0x0400, 1},      // the colours moved on by a word, the value kept
        {0x0115, 0x0002}, // scale y by the (moved) word 2
        {0x021D, 0},      // scale z by the table of the (moved) word 0: 150 on the polyline
        {0x00E6, 0},      // mirrored only, all three axes flipped
        {0x0007, 0},      // an unknown operation: the part is not drawn
    }};
    Bytes b;

    writePartModel(b, 0x8081, commands);

    data::Model model;

    REQUIRE(model.open(b.bytes()) == data::ModelError::None);

    const data::ModelShape& shape = model.root();

    REQUIRE(shape.faceCount() == 1);

    const data::ModelFace face = shape.face(0);

    SlotReads reads;

    CHECK(partHidden(face.part(), colours, night, 0, reads));     // slot 0 is 7 at night: bit 0
    CHECK_FALSE(partHidden(face.part(), colours, day, 0, reads)); // 0 by day

    data::ModelPartRecord inverted = face.part();

    inverted.visibility = 0x0001; // the model's word 0 (10) inverted: bit 0 set
    CHECK(partHidden(inverted, colours, day, 0, reads));
    inverted.visibility = 0x0002; // bit 1 of ~10 clear
    CHECK_FALSE(partHidden(inverted, colours, day, 0, reads));
    CHECK(reads.pastColours == 0);

    uint32_t seed = 77;
    uint32_t expectedSeed = 77;
    PartCommands decoded(shape, face, colours, day, seed);
    PartCommand c;

    CHECK(decoded.next(c, reads) == PartStep::Command);
    CHECK(c.operation == PartOperation::MoveX);
    CHECK(c.value == 100);
    CHECK(decoded.next(c, reads) == PartStep::Command);
    CHECK(c.operation == PartOperation::Heading);
    CHECK(c.value == 7);
    CHECK(decoded.next(c, reads) == PartStep::Command);
    CHECK(c.operation == PartOperation::Roll);
    CHECK(c.value == -day.slots()[3]);
    CHECK(decoded.next(c, reads) == PartStep::Command);
    CHECK(c.operation == PartOperation::Pitch);

    const int32_t random = drawRandom(expectedSeed, 1000);

    CHECK(c.value == random);
    CHECK(seed == expectedSeed);
    CHECK(decoded.next(c, reads) == PartStep::Command);
    CHECK(c.operation == PartOperation::None);
    CHECK(c.value == random);
    CHECK(decoded.colours().word(0) == std::optional<int16_t>(int16_t{150}));
    CHECK(decoded.next(c, reads) == PartStep::Command);
    CHECK(c.operation == PartOperation::ScaleY);
    CHECK(c.value == 0x4000);
    CHECK(decoded.next(c, reads) == PartStep::Command);
    CHECK(c.operation == PartOperation::ScaleZ);
    CHECK(c.value == 2000);
    CHECK(decoded.next(c, reads) == PartStep::Command);
    CHECK(c.operation == PartOperation::MirroredOnly);
    CHECK(c.flip0);
    CHECK(c.flip1);
    CHECK(c.flip2);
    CHECK(decoded.next(c, reads) == PartStep::NotDrawn);
    CHECK(reads.pastColours == 0);
    CHECK(reads.pastScene == 0);

    // A value before the table's first point: the part is not drawn; the commands' end.
    const std::array<std::array<uint16_t, 2>, 2> before{{{0x8000, 5}, {0x821D, 0}}};

    writePartModel(b, 0, before);
    REQUIRE(model.open(b.bytes()) == data::ModelError::None);

    const std::array<int16_t, 1> negative{-5};
    Bytes negativeData;

    colourBytes(negativeData, negative);

    const data::ModelFace second = model.root().face(0);
    PartCommands tableBefore(model.root(), second, ColourWords{negativeData.bytes()}, day, seed);

    CHECK(tableBefore.next(c, reads) == PartStep::Command);
    CHECK(c.value == -5);
    CHECK(tableBefore.next(c, reads) == PartStep::NotDrawn);

    const std::array<std::array<uint16_t, 2>, 1> one{{{0x0000, 1}}};

    writePartModel(b, 0, one);
    REQUIRE(model.open(b.bytes()) == data::ModelError::None);

    const data::ModelFace third = model.root().face(0);
    PartCommands single(model.root(), third, colours, day, seed);

    CHECK(single.next(c, reads) == PartStep::Command);
    CHECK(single.next(c, reads) == PartStep::End);
}

TEST_CASE("scene: the sky's bands' ground levels and the styles")
{
    const data::PictureTables t = sampleTables();
    SkyBands bands(t);

    CHECK(bands.count() == 5);
    CHECK(bands.setGroundLevels(0x1000) == 0);
    CHECK(bands.band(4)->level == static_cast<int16_t>(0x8201));
    CHECK(bands.band(3)->level == -0x800);
    CHECK(bands.band(2)->level == -0x600);
    CHECK(bands.band(1)->level == 0xF00); // the sky's as the file holds them
    CHECK(bands.band(5) == nullptr);
    CHECK(bands.band(-1) == nullptr);

    // Far down: below everything under -0x4000.
    CHECK(bands.setGroundLevels(0x10000) == 0);
    CHECK(bands.band(3)->level == static_cast<int16_t>(0x8201));
    CHECK(bands.band(2)->level == static_cast<int16_t>(0x8201));

    CHECK(groundStyle(t, 9) == &t.groundStyles[9]);
    CHECK(groundStyle(t, 10) == nullptr);
    CHECK(groundStyle(t, -1) == nullptr);
    CHECK(meshFarStyle(0) == 1);
    CHECK(meshFarStyle(0x6D6 * 3) == 4);
    CHECK(meshFarStyle(0x36B0) == 8);
    CHECK(meshFarStyle(-0x1000) == -1);
    CHECK(meshNearStyle(10) == 11);
    CHECK(meshStyle(t, 16) == &t.meshStyles[16]);
    CHECK(meshStyle(t, -1) == nullptr);
}

TEST_CASE("scene: the sky's band above the horizon and a band's colour seen as one")
{
    data::PictureTables t = sampleTables();

    REQUIRE(horizonSkyBand(t) == &t.skyBands[1]); // the ground's from 2 on

    data::FramePalette palette{};

    palette[10 + 3] = {200, 100, 0};
    palette[10 + 7] = {0, 50, 255};

    data::SkyBandRecord band{0, 3, 7, 0};

    // Pattern 0 clear: the second colour; a pattern past the table: solid, the colour.
    CHECK(bandColour(t, band, palette) == data::Rgb{0, 50, 255});
    band.pattern = static_cast<uint8_t>(t.fillPatterns.size());
    CHECK(bandColour(t, band, palette) == data::Rgb{200, 100, 0});

    // Half the 4 x 4 bits set (only the low 4 bits of rows 0..3 count): the mean, rounded.
    t.fillPatterns[3] = {0xF5, 0x0A, 0x05, 0xFA, 0xFF, 0xFF, 0xFF, 0xFF};
    band.pattern = 3;
    CHECK(bandColour(t, band, palette) == data::Rgb{100, 75, 128});

    t.skyBandsHead = {0, 3};
    CHECK(horizonSkyBand(t) == nullptr);
}
