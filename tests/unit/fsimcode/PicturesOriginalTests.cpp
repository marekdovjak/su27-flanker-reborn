// data's palette and the pictures' colours against the original's own routines, run from the player's FSIM.LBB
// (Windows x86, with the game folder given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): the
// nearest colour over every colour the routine tells apart, the cockpit's colour with its light, the size of a
// picture and the mapping of every picture of the game, and of pictures made here (.claude/docs/pictures.md "Tests").
#include "data/Library.h"
#include "data/Palette.h"
#include "data/Picture.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

using namespace reborn::data;
using reborn::test::OriginalImage;

namespace
{
// The routines' places in SCE 1.5's FSIM.LBB.
constexpr uint32_t kNearestColour = 0x4040B0; // cdecl (r, g, b), the colour in al
constexpr uint32_t kCockpitColour = 0x41C400; // cdecl (r, g, b), the colour in al
constexpr uint32_t kPictureSize = 0x45B9F0;   // thiscall (ecx: the picture), the size in eax
constexpr uint32_t kRemapColours = 0x417740;  // thiscall (ecx: the picture)
// The globals they read.
constexpr uint32_t kColourBaseAddress = 0x47E35C; // a byte: the frame index of the game's colour 0, 10 at run time
constexpr uint32_t kBrightnessAddress = 0x463294; // the cockpit's brightness, 32 bits
constexpr uint32_t kKeptCountAddress = 0x463298;  // how many kept colours count, 32 bits

std::optional<std::vector<uint8_t>> readFile(const std::string& path)
{
    std::FILE* file = nullptr;

    if (fopen_s(&file, path.c_str(), "rb") != 0 || file == nullptr)
    {
        return std::nullopt;
    }

    std::vector<uint8_t> bytes;
    uint8_t buffer[65536];
    size_t got = 0;

    while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
    {
        bytes.insert(bytes.end(), buffer, buffer + got);
    }

    std::fclose(file);

    return bytes;
}

class Random
{
public:
    uint32_t next()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;

        return state_;
    }

private:
    uint32_t state_ = 0x9E3779B9u;
};

struct GamePicture
{
    std::string name;
    std::vector<uint8_t> bytes;
};

// The game's FSIM.LBB mapped once, its palette as data reads it, and every picture of the game.
struct Original
{
    OriginalImage image;
    std::optional<GamePalette> palette;
    std::vector<GamePicture> pictures;
    std::string error;
};

Original& original()
{
    static Original* loaded = []
    {
        Original* o = new Original;
        const std::string folder = reborn::test::gameFolder();

        if (folder.empty())
        {
            o->error = "no game folder (REBORN_GAME_DIR)";
            return o;
        }

        const std::string path = folder + "/FSIM.LBB";

        if (!o->image.load(path))
        {
            o->error = o->image.error();
            return o;
        }

        const std::optional<std::vector<uint8_t>> fsim = readFile(path);

        if (fsim)
        {
            o->palette = readGamePalette(*fsim);
        }

        if (!o->palette)
        {
            o->error = path + ": the palette cannot be read";
            return o;
        }

        *o->image.bytesAt(kColourBaseAddress) = kGameColourBase;

        for (int i = 0; i < 8; ++i)
        {
            const std::string name = "SW0" + std::to_string(i) + ".IMG";
            std::optional<std::vector<uint8_t>> bytes = readFile(folder + "/" + name);

            if (!bytes)
            {
                o->error = name + ": cannot be read";
                return o;
            }

            o->pictures.push_back({name, std::move(*bytes)});
        }

        const std::optional<std::vector<uint8_t>> fs = readFile(folder + "/FS.LBB");
        Library library;

        if (!fs || library.open(*fs) != LibraryError::None)
        {
            o->error = "FS.LBB cannot be read";
            return o;
        }

        for (uint16_t i = 0; i < library.count(); ++i)
        {
            const LibraryEntry entry = library.entry(i);
            const std::string_view name = entry.nameView();

            if (name.size() > 4 && name.substr(name.size() - 4) == ".img")
            {
                std::vector<uint8_t> bytes(entry.size);

                library.read(entry, bytes);
                o->pictures.push_back({std::string(name), std::move(bytes)});
            }
        }

        return o;
    }();

    return *loaded;
}

bool available()
{
    if (!original().error.empty())
    {
        MESSAGE("skipped: " << original().error);
        return false;
    }

    return true;
}

void setLight(OriginalImage& image, const PictureLight& light)
{
    const uint32_t kept = light.kept;

    std::memcpy(image.bytesAt(kBrightnessAddress), &light.brightness, 4);
    std::memcpy(image.bytesAt(kKeptCountAddress), &kept, 4);
}

uint8_t originalColour(const OriginalImage& image, uint32_t routine, uint32_t r, uint32_t g, uint32_t b)
{
    const uint32_t args[3] = {r, g, b};

    return static_cast<uint8_t>(image.callStack(routine, args, 3).eax);
}

// A component: every value the routines tell apart (bits 2..7) with random low bits, and now and then high bits.
uint32_t component(uint32_t level, Random& random)
{
    const uint32_t value = level << 2 | (random.next() & 3);

    return (random.next() & 15) == 0 ? value | (random.next() & 0xFFFFFF00u) : value;
}

// A picture of form 1 made here: random colours (indices repeated, RGBs of the kept colours among them) and pixels.
std::vector<uint8_t> randomPicture(Random& random, const GamePalette& palette)
{
    const uint16_t width = static_cast<uint16_t>(1 + random.next() % 40);
    const uint16_t height = static_cast<uint16_t>(1 + random.next() % 40);
    const uint16_t colours = static_cast<uint16_t>(random.next() % 120);
    std::vector<uint8_t> bytes(12 + colours * 4 + width * height);
    const uint16_t head[6] = {0x149, width, height, 0, 0, colours};

    std::memcpy(bytes.data(), head, sizeof head);

    for (uint16_t i = 0; i < colours; ++i)
    {
        uint8_t* record = bytes.data() + 12 + i * 4;

        record[0] = static_cast<uint8_t>(random.next() % 64);

        const uint32_t pick = random.next();

        if (pick % 4 == 0)
        {
            const KeptColour& kept = palette.kept[pick / 4 % GamePalette::kKeptColours];

            record[1] = static_cast<uint8_t>(kept.r);
            record[2] = static_cast<uint8_t>(kept.g);
            record[3] = static_cast<uint8_t>(kept.b);
        }
        else
        {
            record[1] = static_cast<uint8_t>(pick >> 8);
            record[2] = static_cast<uint8_t>(pick >> 16);
            record[3] = static_cast<uint8_t>(pick >> 24);
        }
    }

    for (size_t i = 12 + colours * 4; i < bytes.size(); ++i)
    {
        bytes[i] = static_cast<uint8_t>(random.next() % 70);
    }

    return bytes;
}

// The lights the original maps the cockpit's pictures with: the first load, then the cockpit's brightness from night
// to day with the 7 kept colours (the five cockpit pictures) or 1 (the ADI's tape).
std::vector<PictureLight> lights()
{
    std::vector<PictureLight> all = {PictureLight{}};

    for (int32_t brightness = 0x2000; brightness <= 0x4000; brightness += 0x100)
    {
        all.push_back({brightness, 7});
        all.push_back({brightness, 1});
    }

    return all;
}

// Maps the picture with the original and with data, from the same bytes and lights in turn; true when every byte is
// the same after each.
bool sameMapping(OriginalImage& image, const GamePalette& palette, std::vector<uint8_t> bytes,
                 const std::vector<PictureLight>& lights, std::string& difference)
{
    std::vector<uint8_t> ours = bytes;
    Picture picture;

    if (picture.open(ours) != PictureError::None)
    {
        difference = "does not open";
        return false;
    }

    for (const PictureLight& light : lights)
    {
        setLight(image, light);
        image.callRegisters(kRemapColours, 0, 0, 0, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bytes.data())));
        picture.remap(palette, light);

        for (size_t i = 0; i < bytes.size(); ++i)
        {
            if (bytes[i] != ours[i])
            {
                char text[160];

                std::snprintf(text, sizeof text, "brightness %X, kept %u: byte %zu is %u, ours %u", light.brightness,
                              light.kept, i, bytes[i], ours[i]);
                difference = text;

                return false;
            }
        }
    }

    return true;
}
} // namespace

TEST_CASE("original: the nearest colour of every colour it tells apart")
{
    if (!available())
    {
        return;
    }

    OriginalImage& image = original().image;
    const GamePalette& palette = *original().palette;

    CHECK(palette.nearestCount == 160);

    Random random;
    uint64_t calls = 0;
    uint64_t differences = 0;
    std::string first;

    for (uint32_t r = 0; r < 64; ++r)
    {
        for (uint32_t g = 0; g < 64; ++g)
        {
            for (uint32_t b = 0; b < 64; ++b)
            {
                const uint32_t red = component(r, random);
                const uint32_t green = component(g, random);
                const uint32_t blue = component(b, random);
                const uint8_t theirs = originalColour(image, kNearestColour, red, green, blue);
                const uint8_t ours = nearestColour(palette, red, green, blue);

                ++calls;

                if (theirs != ours && differences++ == 0)
                {
                    first = std::to_string(red) + ", " + std::to_string(green) + ", " + std::to_string(blue) + ": " +
                            std::to_string(theirs) + ", ours " + std::to_string(ours);
                }
            }
        }
    }

    // The game's own colours give themselves (the first of equal ones).
    for (size_t i = 0; i < GamePalette::kColours; ++i)
    {
        const Rgb& c = palette.colours[i];
        const uint8_t theirs = originalColour(image, kNearestColour, c.r, c.g, c.b);

        ++calls;

        if (theirs != nearestColour(palette, c.r, c.g, c.b) && differences++ == 0)
        {
            first = "the game's colour " + std::to_string(i);
        }
    }

    MESSAGE("nearest colour: " << calls << " calls");
    CHECK_MESSAGE(differences == 0, differences << " differences, the first: " << first);
}

TEST_CASE("original: the cockpit's colour with its light")
{
    if (!available())
    {
        return;
    }

    OriginalImage& image = original().image;
    const GamePalette& palette = *original().palette;
    Random random;
    uint64_t calls = 0;
    uint64_t differences = 0;
    std::string first;
    std::vector<PictureLight> all = lights();

    for (int i = 0; i < 200; ++i)
    {
        all.push_back({static_cast<int32_t>(random.next()), static_cast<uint8_t>(random.next() % 8)});
    }

    for (const PictureLight& light : all)
    {
        setLight(image, light);

        for (int i = 0; i < 20000; ++i)
        {
            uint32_t r = random.next() & 0xFF;
            uint32_t g = random.next() & 0xFF;
            uint32_t b = random.next() & 0xFF;

            if (i < 2 * static_cast<int>(GamePalette::kKeptColours))
            {
                const KeptColour& kept = palette.kept[i / 2];

                r = kept.r;
                g = kept.g;
                b = kept.b;
            }

            const uint8_t theirs = originalColour(image, kCockpitColour, r, g, b);
            const uint8_t ours = pictureColour(palette, light, r, g, b);

            ++calls;

            if (theirs != ours && differences++ == 0)
            {
                first = "brightness " + std::to_string(light.brightness) + ", kept " + std::to_string(light.kept) +
                        ", " + std::to_string(r) + ", " + std::to_string(g) + ", " + std::to_string(b) + ": " +
                        std::to_string(theirs) + ", ours " + std::to_string(ours);
            }
        }
    }

    MESSAGE("cockpit colour: " << calls << " calls");
    CHECK_MESSAGE(differences == 0, differences << " differences, the first: " << first);
}

TEST_CASE("original: the size and the mapping of every picture of the game")
{
    if (!available())
    {
        return;
    }

    OriginalImage& image = original().image;
    const GamePalette& palette = *original().palette;
    const std::vector<PictureLight> all = lights();

    CHECK(original().pictures.size() == 10);

    for (GamePicture& game : original().pictures)
    {
        Picture picture;
        std::vector<uint8_t> copy = game.bytes;

        REQUIRE_MESSAGE(picture.open(copy) == PictureError::None, game.name);

        const uint32_t size =
            image.callRegisters(kPictureSize, 0, 0, 0, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(copy.data())))
                .eax;

        CHECK_MESSAGE(size == picture.size(), game.name << ": " << size << ", ours " << picture.size());

        std::string difference;

        CHECK_MESSAGE(sameMapping(image, palette, game.bytes, all, difference), game.name << ": " << difference);
    }
}

TEST_CASE("original: the mapping of pictures made here")
{
    if (!available())
    {
        return;
    }

    OriginalImage& image = original().image;
    const GamePalette& palette = *original().palette;
    const std::vector<PictureLight> all = lights();
    Random random;
    int different = 0;
    std::string first;

    for (int i = 0; i < 300; ++i)
    {
        std::string difference;

        if (!sameMapping(image, palette, randomPicture(random, palette), all, difference) && different++ == 0)
        {
            first = "picture " + std::to_string(i) + ": " + difference;
        }
    }

    CHECK_MESSAGE(different == 0, different << " pictures differ, the first: " << first);
}
