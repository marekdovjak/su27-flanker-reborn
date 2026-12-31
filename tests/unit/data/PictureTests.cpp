// data's palette, the PCX picture and the *.IMG pictures, on files written here, whole and damaged; every platform.
// The game's own pictures: PictureGameTests.cpp (the desktop, with the game); the original's own routines:
// tests/unit/fsimcode/PicturesOriginalTests.cpp (Windows x86, with the game).
#include "data/Palette.h"
#include "data/Pcx.h"
#include "data/Picture.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <initializer_list>
#include <span>

using namespace reborn::data;

namespace
{
template <size_t N>
struct Bytes
{
    std::array<uint8_t, N> bytes{};
    size_t size = 0;

    // Each write checks its place against N: a test that writes past its buffer fails, and the check keeps the
    // helpers of each size apart (GCC 14 folds identical ones and then warns of bounds with the other's size).
    void put8(uint32_t value)
    {
        if (size >= N)
        {
            CHECK(size < N);
            return;
        }

        bytes[size++] = static_cast<uint8_t>(value);
    }

    void put16(uint32_t value)
    {
        put8(value & 0xFF);
        put8(value >> 8);
    }

    void put32(uint32_t value)
    {
        put16(value & 0xFFFF);
        put16(value >> 16);
    }

    void set16(size_t at, uint32_t value)
    {
        if (at + 2 > N)
        {
            CHECK(at + 2 <= N);
            return;
        }

        bytes[at] = static_cast<uint8_t>(value);
        bytes[at + 1] = static_cast<uint8_t>(value >> 8);
    }

    void set32(size_t at, uint32_t value)
    {
        set16(at, value & 0xFFFF);
        set16(at + 2, value >> 16);
    }

    std::span<uint8_t> span()
    {
        return std::span<uint8_t>(bytes.data(), size);
    }

    std::span<uint8_t> first(size_t count)
    {
        return std::span<uint8_t>(bytes.data(), count);
    }
};

// ---- The palette ----

// A small PE file: three sections of raw data, one for each place the palette is read from.
constexpr uint32_t kBase = 0x400000;
constexpr size_t kPe = 0x80;

struct PeSection
{
    uint32_t address; // of the image, base included
    uint32_t size;
    uint32_t offset; // in the file
};

constexpr std::array<PeSection, 3> kSections = {{
    {kNearestCountAddress, 4, 0x200},
    {kKeptColoursAddress, GamePalette::kKeptColours * 16, 0x210},
    {kGameColoursAddress, GamePalette::kColours * 3, 0x290},
}};
using PeFile = Bytes<0x290 + GamePalette::kColours * 3>;

size_t offsetOf(uint32_t address)
{
    for (const PeSection& section : kSections)
    {
        if (address >= section.address && address < section.address + section.size)
        {
            return section.offset + (address - section.address);
        }
    }

    return 0;
}

// The colours' components their index and a mark, the count 160, the kept colours numbered.
PeFile paletteFile(uint32_t nearestCount = 160)
{
    PeFile file;

    file.size = file.bytes.size();
    file.set16(0, 0x5A4D);
    file.set32(0x3C, kPe);
    file.set32(kPe, 0x4550);
    file.set16(kPe + 4, 0x14C);
    file.set16(kPe + 6, static_cast<uint32_t>(kSections.size()));
    file.set16(kPe + 20, 0xE0);
    file.set16(kPe + 24, 0x10B);
    file.set32(kPe + 24 + 28, kBase);

    for (size_t i = 0; i < kSections.size(); ++i)
    {
        const size_t header = kPe + 24 + 0xE0 + i * 40;

        file.set32(header + 8, kSections[i].size);
        file.set32(header + 12, kSections[i].address - kBase);
        file.set32(header + 16, kSections[i].size);
        file.set32(header + 20, kSections[i].offset);
    }

    file.set32(offsetOf(kNearestCountAddress), nearestCount);

    for (uint32_t i = 0; i < GamePalette::kKeptColours; ++i)
    {
        const size_t at = offsetOf(kKeptColoursAddress) + i * 16;

        file.set32(at, 10 + i);
        file.set32(at + 4, 20 + i);
        file.set32(at + 8, 30 + i);
        file.bytes[at + 12] = static_cast<uint8_t>(200 + i);
    }

    for (uint32_t i = 0; i < GamePalette::kColours; ++i)
    {
        const size_t at = offsetOf(kGameColoursAddress) + i * 3;

        file.bytes[at] = static_cast<uint8_t>(i);
        file.bytes[at + 1] = 0x11;
        file.bytes[at + 2] = static_cast<uint8_t>(255 - i);
    }

    return file;
}

// A palette for the mapping: every colour far from the others' (grey levels in steps of 8, the rest white), the count
// given.
GamePalette greys(int32_t count)
{
    GamePalette palette;

    for (size_t i = 0; i < GamePalette::kColours; ++i)
    {
        const uint8_t level = static_cast<uint8_t>(i < 32 ? i * 8 : 255);

        palette.colours[i] = {level, level, level};
    }

    palette.nearestCount = count;

    return palette;
}
} // namespace

TEST_CASE("palette: read from FSIM.LBB's places")
{
    PeFile file = paletteFile();
    const std::optional<GamePalette> palette = readGamePalette(file.span());

    REQUIRE(palette.has_value());
    CHECK(palette->nearestCount == 160);
    CHECK(palette->colours[0] == Rgb{0, 0x11, 255});
    CHECK(palette->colours[235] == Rgb{235, 0x11, 20});
    CHECK(palette->kept[0].r == 10);
    CHECK(palette->kept[6].g == 26);
    CHECK(palette->kept[6].b == 36);
    CHECK(palette->kept[6].index == 206);

    // The frame's indices: the game's colours at 10..245, Windows' static colours at the others.
    CHECK(palette->frameColour(10) == palette->colours[0]);
    CHECK(palette->frameColour(245) == palette->colours[235]);
    CHECK(palette->frameColour(0) == Rgb{0, 0, 0});
    CHECK(palette->frameColour(7) == Rgb{192, 192, 192});
    CHECK(palette->frameColour(9) == Rgb{166, 202, 240});
    CHECK(palette->frameColour(246) == Rgb{255, 251, 240});
    CHECK(palette->frameColour(255) == Rgb{255, 255, 255});

    const FramePalette frame = palette->framePalette();

    for (size_t index = 0; index < frame.size(); ++index)
    {
        CHECK(frame[index] == palette->frameColour(static_cast<uint8_t>(index)));
    }
}

TEST_CASE("palette: the system's colours")
{
    CHECK(systemColour(0) == Rgb{0, 0, 0});
    CHECK(systemColour(1) == Rgb{128, 0, 0});
    CHECK(systemColour(8) == Rgb{192, 220, 192});
    CHECK(systemColour(10) == Rgb{});
    CHECK(systemColour(245) == Rgb{});
    CHECK(systemColour(247) == Rgb{160, 160, 164});
    CHECK(systemColour(249) == Rgb{255, 0, 0});
    CHECK(systemColour(254) == Rgb{0, 255, 255});
}

TEST_CASE("palette: a count of colours out of range, a file without the places")
{
    PeFile file = paletteFile(0);

    CHECK_FALSE(readGamePalette(file.span()).has_value());
    file = paletteFile(237);
    CHECK_FALSE(readGamePalette(file.span()).has_value());
    file = paletteFile(0xFFFFFFFFu);
    CHECK_FALSE(readGamePalette(file.span()).has_value());
    file = paletteFile(236);
    CHECK(readGamePalette(file.span()).has_value());
    file = paletteFile();
    CHECK_FALSE(readGamePalette(file.first(file.size - 1)).has_value()); // the colours' section cut
    file.set16(0, 0);
    CHECK_FALSE(readGamePalette(file.span()).has_value()); // not a PE file
}

TEST_CASE("palette: the nearest colour")
{
    GamePalette palette = greys(32);

    CHECK(nearestColour(palette, 0, 0, 0) == 0);
    CHECK(nearestColour(palette, 8, 8, 8) == 1);
    CHECK(nearestColour(palette, 248, 248, 248) == 31);

    // The low 2 bits are ignored on both sides, and the bits above 7.
    CHECK(nearestColour(palette, 11, 11, 11) == 1);
    CHECK(nearestColour(palette, 0x108, 0x208, 0x8008) == 1);

    // The sum of the differences: (12, 12, 12) is as near to 8 as to 16: the first wins.
    CHECK(nearestColour(palette, 12, 12, 12) == 1);
    CHECK(nearestColour(palette, 12, 8, 12) == 1);
    CHECK(nearestColour(palette, 12, 16, 16) == 2);

    // Only the first nearestCount colours: white is past them.
    CHECK(nearestColour(palette, 255, 255, 255) == 31);
    palette.nearestCount = 33;
    CHECK(nearestColour(palette, 255, 255, 255) == 32);

    // An exact colour later than a near one: the exact one.
    palette.colours[20] = {9, 9, 200};
    CHECK(nearestColour(palette, 8, 8, 200) == 20);

    // Two equal colours: the first.
    palette.colours[25] = {9, 9, 200};
    CHECK(nearestColour(palette, 8, 8, 200) == 20);
}

TEST_CASE("palette: a picture's colour with the cockpit's light")
{
    GamePalette palette = greys(32);

    palette.kept[0] = {100, 100, 100, 217};
    palette.kept[1] = {252, 84, 252, 218};
    palette.kept[6] = {168, 0, 0, 4};

    PictureLight light;

    // The first mapping: no kept colours, no darkening.
    CHECK(pictureColour(palette, light, 100, 100, 100) == nearestColour(palette, 100, 100, 100));
    light.brightness = 0x2000;
    CHECK(pictureColour(palette, light, 128, 128, 128) == 16);

    // Kept colours: the first `kept` of them keep their index.
    light.kept = 1;
    CHECK(pictureColour(palette, light, 100, 100, 100) == 217);
    CHECK(pictureColour(palette, light, 252, 84, 252) != 218);
    light.kept = 7;
    CHECK(pictureColour(palette, light, 252, 84, 252) == 218);
    CHECK(pictureColour(palette, light, 168, 0, 0) == 4);

    // Any other colour darkened by the brightness before the nearest colour: 128 * 0x2000 >> 14 = 64.
    CHECK(pictureColour(palette, light, 128, 128, 128) == 8);
    light.brightness = 0x4000;
    CHECK(pictureColour(palette, light, 128, 128, 128) == 16);
    light.brightness = 0x3000;
    CHECK(pictureColour(palette, light, 128, 128, 128) == 12);
}

// ---- The PCX picture ----

namespace
{
using PcxFile = Bytes<128 + 64 + PcxPicture::kPaletteSize>;

// A PCX head of 8 bits per pixel, `width` bytes per line, lines from `top` to `bottom`.
PcxFile pcxHead(uint32_t width, uint32_t top, uint32_t bottom)
{
    PcxFile file;

    file.put8(0x0A);
    file.put8(5);
    file.put8(1);
    file.put8(8);
    file.put16(0);
    file.put16(top);
    file.put16(width - 1);
    file.put16(bottom);

    while (file.size < 65)
    {
        file.put8(0);
    }

    file.put8(1);
    file.put16(width);

    while (file.size < 128)
    {
        file.put8(0);
    }

    return file;
}

void putPcxPalette(PcxFile& file)
{
    file.put8(0x0C);

    for (uint32_t i = 0; i < 256; ++i)
    {
        file.put8(i);
        file.put8(255 - i);
        file.put8(i ^ 0x55);
    }
}

// 4 x 3: plain bytes, a run of 3 across the end of the first line, a byte of 0xC0 or above as a run of 1, a count
// of 0 (written once), a run of 3.
constexpr std::array<uint8_t, 12> kPcxPixels = {7, 8, 9, 9, 9, 0xC5, 1, 0, 0xFF, 0xFF, 0xFF, 3};

PcxFile pcxFile()
{
    PcxFile file = pcxHead(4, 5, 7);

    for (const uint8_t byte : std::initializer_list<uint8_t>{7, 8, 0xC3, 9, 0xC1, 0xC5, 1, 0xC0, 0, 0xC3, 0xFF, 3})
    {
        file.put8(byte);
    }

    putPcxPalette(file);

    return file;
}
} // namespace

TEST_CASE("pcx: the head, the runs across lines and the palette")
{
    PcxFile file = pcxFile();
    PcxPicture picture;

    REQUIRE(picture.open(file.span()) == PcxError::None);
    CHECK(picture.width() == 4);
    CHECK(picture.height() == 3);

    std::array<uint8_t, 13> pixels{};

    pixels[12] = 0xAA;

    std::array<Rgb, 256> palette{};

    REQUIRE(picture.decode(pixels, palette) == PcxError::None);

    for (size_t i = 0; i < kPcxPixels.size(); ++i)
    {
        CHECK(pixels[i] == kPcxPixels[i]);
    }

    CHECK(pixels[12] == 0xAA); // nothing past the picture
    CHECK(palette[0] == Rgb{0, 255, 0x55});
    CHECK(palette[255] == Rgb{255, 0, 0xAA});

    // Shown: the pixel + 10 in a byte.
    CHECK(pcxFrameIndex(0) == 10);
    CHECK(pcxFrameIndex(235) == 245);
    CHECK(pcxFrameIndex(246) == 0);
    CHECK(pcxFrameIndex(255) == 9);

    // The frame's palette while it is shown: its colours 0..235 at 10..245, the system's at the others.
    const FramePalette frame = pcxFramePalette(palette);

    CHECK(frame[10] == palette[0]);
    CHECK(frame[245] == palette[235]);
    CHECK(frame[0] == systemColour(0));
    CHECK(frame[9] == systemColour(9));
    CHECK(frame[246] == systemColour(246));
    CHECK(frame[255] == Rgb{255, 255, 255});
}

TEST_CASE("pcx: damaged pictures")
{
    PcxPicture picture;
    std::array<uint8_t, 12> pixels{};
    std::array<Rgb, 256> palette{};

    CHECK(picture.decode(pixels, palette) == PcxError::NotOpen);

    PcxFile file = pcxFile();

    CHECK(picture.open(file.first(127)) == PcxError::NoHead);
    file.bytes[3] = 4;
    CHECK(picture.open(file.span()) == PcxError::NotEightBit);
    file = pcxFile();
    file.set16(10, 4); // the bottom above the top
    CHECK(picture.open(file.span()) == PcxError::NoPixels);
    file = pcxFile();
    file.set16(66, 0);
    CHECK(picture.open(file.span()) == PcxError::NoPixels);
    file = pcxFile();
    file.set16(10, 5); // one line: the top is the bottom
    REQUIRE(picture.open(file.span()) == PcxError::None);
    CHECK(picture.height() == 1);

    // Cut in the runs: after a plain byte, after a run's count.
    file = pcxFile();
    REQUIRE(picture.open(file.first(128 + 1)) == PcxError::None);
    CHECK(picture.decode(pixels, palette) == PcxError::PixelsCutShort);
    REQUIRE(picture.open(file.first(128 + 3)) == PcxError::None);
    CHECK(picture.decode(pixels, palette) == PcxError::PixelsCutShort);

    // The palette one byte short.
    REQUIRE(picture.open(file.first(file.size - 1)) == PcxError::None);
    CHECK(picture.decode(pixels, palette) == PcxError::NoPalette);

    // The buffer one pixel short.
    REQUIRE(picture.open(file.span()) == PcxError::None);
    CHECK(picture.decode(std::span<uint8_t>(pixels.data(), 11), palette) == PcxError::BufferTooSmall);
    CHECK(picture.decode(pixels, palette) == PcxError::None);
}

// ---- The *.IMG pictures ----

namespace
{
using ImgFile = Bytes<512>;

// A picture of form 0: 3 x 2 frame indices.
ImgFile plainPicture()
{
    ImgFile file;

    file.put16(0x0049);
    file.put16(3);
    file.put16(2);

    for (const uint8_t pixel : std::initializer_list<uint8_t>{1, 2, 3, 4, 5, 6})
    {
        file.put8(pixel);
    }

    return file;
}

void putColours(ImgFile& file, std::initializer_list<PictureColourRecord> colours)
{
    file.put16(static_cast<uint32_t>(colours.size()));

    for (const PictureColourRecord& colour : colours)
    {
        file.put8(colour.index);
        file.put8(colour.r);
        file.put8(colour.g);
        file.put8(colour.b);
    }
}

// The colours of the test's pictures with greys(32): index 5 grey 8 (colour 1), index 6 grey 16 (colour 2), index 7
// grey 24 (colour 3), index 5 named again as grey 32 (colour 4): the last record wins.
constexpr std::initializer_list<PictureColourRecord> kColours = {
    {5, 8, 8, 8}, {6, 16, 16, 16}, {7, 24, 24, 24}, {5, 32, 32, 32}};

// A picture of form 1: 3 x 2, the hot spot (-4, 7); pixel 9 is named by no colour.
ImgFile coloursPicture()
{
    ImgFile file;

    file.put16(0x0149);
    file.put16(3);
    file.put16(2);
    file.put16(static_cast<uint16_t>(-4));
    file.put16(7);
    putColours(file, kColours);

    for (const uint8_t pixel : std::initializer_list<uint8_t>{5, 6, 7, 7, 9, 5})
    {
        file.put8(pixel);
    }

    return file;
}

// A picture of form 2: 4 x 3. Row 0: a gap of 1, 2 pixels; row 1: no runs; row 2: 1 pixel, a gap of 1, 3 pixels (the
// last past the width).
ImgFile runsPicture()
{
    ImgFile file;

    file.put16(0x0249);
    file.put16(4);
    file.put16(3);
    file.put16(1);
    file.put16(2);
    putColours(file, kColours);

    const size_t table = file.size;

    for (int i = 0; i < 4; ++i)
    {
        file.put32(0);
    }

    file.set32(table, static_cast<uint32_t>(file.size));
    file.put16(1);
    file.put16(1);
    file.put16(2);
    file.put8(5);
    file.put8(6);
    file.set32(table + 4, static_cast<uint32_t>(file.size));
    file.put16(0);
    file.set32(table + 8, static_cast<uint32_t>(file.size));
    file.put16(2);
    file.put16(0);
    file.put16(1);
    file.put8(7);
    file.put16(1);
    file.put16(3);
    file.put8(9);
    file.put8(5);
    file.put8(6);
    file.set32(table + 12, static_cast<uint32_t>(file.size));

    return file;
}

template <size_t N>
bool sameBytes(std::span<const uint8_t> bytes, const std::array<uint8_t, N>& expected)
{
    for (size_t i = 0; i < N; ++i)
    {
        if (bytes[i] != expected[i])
        {
            return false;
        }
    }

    return true;
}
} // namespace

TEST_CASE("img: the three forms' heads and pixels")
{
    ImgFile plain = plainPicture();
    Picture picture;

    REQUIRE(picture.open(plain.span()) == PictureError::None);
    CHECK(picture.form() == PictureForm::Plain);
    CHECK(picture.width() == 3);
    CHECK(picture.height() == 2);
    CHECK(picture.hotX() == 0);
    CHECK(picture.colourCount() == 0);
    CHECK(picture.size() == 12);

    std::array<uint8_t, 12> pixels{};
    std::array<uint8_t, 12> drawn{};

    REQUIRE(picture.expand(pixels, drawn));
    CHECK(sameBytes(pixels, std::array<uint8_t, 6>{1, 2, 3, 4, 5, 6}));
    CHECK(sameBytes(drawn, std::array<uint8_t, 6>{1, 1, 1, 1, 1, 1}));

    ImgFile colours = coloursPicture();

    REQUIRE(picture.open(colours.span()) == PictureError::None);
    CHECK(picture.form() == PictureForm::Colours);
    CHECK(picture.hotX() == -4);
    CHECK(picture.hotY() == 7);
    CHECK(picture.colourCount() == 4);
    CHECK(picture.colour(1).index == 6);
    CHECK(picture.colour(3).r == 32);
    CHECK(picture.size() == 12 + 16 + 6);
    REQUIRE(picture.expand(pixels, {}));
    CHECK(sameBytes(pixels, std::array<uint8_t, 6>{5, 6, 7, 7, 9, 5}));

    ImgFile runs = runsPicture();

    runs.put8(0xEE); // bytes after the picture are not its
    REQUIRE(picture.open(runs.span()) == PictureError::None);
    CHECK(picture.form() == PictureForm::Runs);
    CHECK(picture.size() == runs.size - 1);
    pixels.fill(0xAA);
    REQUIRE(picture.expand(pixels, drawn));
    CHECK(sameBytes(pixels, std::array<uint8_t, 12>{0xAA, 5, 6, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 7, 0xAA, 9, 5}));
    CHECK(sameBytes(drawn, std::array<uint8_t, 12>{0, 1, 1, 0, 0, 0, 0, 0, 1, 0, 1, 1}));

    // Buffers too small, nothing open.
    CHECK_FALSE(picture.expand(std::span<uint8_t>(pixels.data(), 11), {}));
    CHECK_FALSE(picture.expand(pixels, std::span<uint8_t>(drawn.data(), 11)));

    Picture closed;

    CHECK_FALSE(closed.expand(pixels, {}));
}

TEST_CASE("img: the colours mapped to the game's palette")
{
    const GamePalette palette = greys(32);
    Picture picture;
    std::array<uint8_t, 12> pixels{};

    // Form 0: left as it is.
    ImgFile plain = plainPicture();

    REQUIRE(picture.open(plain.span()) == PictureError::None);
    picture.remap(palette, {});
    REQUIRE(picture.expand(pixels, {}));
    CHECK(sameBytes(pixels, std::array<uint8_t, 6>{1, 2, 3, 4, 5, 6}));

    // Form 1: index 5 by its last record (grey 32: colour 4, frame 14), 6 to 12, 7 to 13, the unnamed 9 to 0; each
    // record's index replaced by its frame index.
    ImgFile colours = coloursPicture();

    REQUIRE(picture.open(colours.span()) == PictureError::None);
    picture.remap(palette, {});
    REQUIRE(picture.expand(pixels, {}));
    CHECK(sameBytes(pixels, std::array<uint8_t, 6>{14, 12, 13, 13, 0, 14}));
    CHECK(picture.colour(0).index == 11);
    CHECK(picture.colour(1).index == 12);
    CHECK(picture.colour(3).index == 14);
    CHECK(picture.colour(3).r == 32); // the RGB stays

    // Mapped again with a darker light, from the mapped indices (11 and 14 were both index 5; 11 names no pixel now):
    // at half light grey 8 is 4 (as near to 0 as to 8: colour 0, frame 10), 16 is 8 (11), 24 is 12 (as near to 8 as to
    // 16: 11), 32 is 16 (12).
    PictureLight dark;

    dark.brightness = 0x2000;
    dark.kept = 1; // the kept colour (0, 0, 0) is none of these
    picture.remap(palette, dark);
    REQUIRE(picture.expand(pixels, {}));
    CHECK(sameBytes(pixels, std::array<uint8_t, 6>{12, 11, 11, 11, 0, 12}));

    // Form 2: only the runs' bytes.
    ImgFile runs = runsPicture();

    REQUIRE(picture.open(runs.span()) == PictureError::None);
    picture.remap(palette, {});
    pixels.fill(0xAA);
    REQUIRE(picture.expand(pixels, {}));
    CHECK(sameBytes(pixels, std::array<uint8_t, 12>{0xAA, 14, 12, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 13, 0xAA, 0, 14}));
}

TEST_CASE("img: damaged pictures")
{
    Picture picture;
    ImgFile file = plainPicture();

    CHECK(picture.open(file.first(5)) == PictureError::NoHead);
    CHECK(picture.open(file.first(11)) == PictureError::CutShort);
    file.bytes[0] = 0x48;
    CHECK(picture.open(file.span()) == PictureError::NotPicture);
    file = plainPicture();
    file.bytes[1] = 3;
    CHECK(picture.open(file.span()) == PictureError::UnknownForm);
    CHECK_FALSE(picture.isOpen());

    file = coloursPicture();
    CHECK(picture.open(file.first(11)) == PictureError::NoHead);
    CHECK(picture.open(file.first(file.size - 1)) == PictureError::CutShort);
    CHECK(picture.open(file.first(12 + 15)) == PictureError::CutShort); // inside the colours
    file.set16(10, 0xFFFF);
    CHECK(picture.open(file.span()) == PictureError::Colours);
    file.set16(10, 256);
    CHECK(picture.open(file.span()) == PictureError::Colours);
    file.set16(2, 0xFFFF); // a size the file cannot hold
    file.set16(4, 0xFFFF);
    file.set16(10, 0);
    CHECK(picture.open(file.span()) == PictureError::CutShort);

    // Form 2: the table of offsets, the size, a row's offsets and runs.
    const size_t table = 12 + 16;

    file = runsPicture();
    CHECK(picture.open(file.first(table + 15)) == PictureError::CutShort);
    CHECK(picture.open(file.first(file.size - 1)) == PictureError::CutShort); // the size past the end
    file.set32(table + 4, table + 4);                                         // a row inside the table
    CHECK(picture.open(file.span()) == PictureError::Rows);
    file = runsPicture();
    file.set32(table + 4, 0xFFFFFFFFu); // a row past the end
    CHECK(picture.open(file.span()) == PictureError::Rows);
    file = runsPicture();
    file.set32(table + 4, static_cast<uint32_t>(file.size - 1)); // a count of runs cut
    CHECK(picture.open(file.span()) == PictureError::Rows);
    file = runsPicture();
    file.set16(table + 16 + 10, 3); // row 2 with a third run past the picture's end
    CHECK(picture.open(file.span()) == PictureError::Rows);
    file = runsPicture();
    file.set16(table + 16 + 4, 0x8001); // a run longer than the mapping walks
    CHECK(picture.open(file.span()) == PictureError::Rows);
    file = runsPicture();
    file.set16(table + 16, 0x8000); // a count of runs the drawing takes as negative
    CHECK(picture.open(file.span()) == PictureError::Rows);
    file = runsPicture();
    REQUIRE(picture.open(file.span()) == PictureError::None);
}
