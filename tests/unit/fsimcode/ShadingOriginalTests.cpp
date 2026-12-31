// render/classic's shading of the models' colours and the drawing's random numbers (src/render/classic/Shading.h)
// against the original's own SetShadedColour, ShadeColourFlat, ShadeColourLit and DrawRandom, run from the player's
// FSIM.LBB (Windows x86, with the game folder given to CMake as REBORN_GAME_DIR; without it the cases say so and pass):
// random ramps, lights, colour words, normals, axes, suns, ambients, colour ramps' tables, default brightnesses and
// seeds written into both, the colour, the fill mode and the seed compared. The routines write the image's globals, so
// the calls run one after another. Each comparison is also run against a deliberately wrong copy of this program's
// routine, which it must find (.claude/docs/render-classic.md "Tests").
#include "data/PictureTables.h"
#include "render/classic/Shading.h"
#include "scene/ModelColours.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>

using namespace reborn;
using namespace reborn::render::classic;
using reborn::core::fixed::Axes;
using reborn::core::fixed::Vector3s;
using reborn::test::OriginalImage;

namespace
{
// The routines and globals of SCE 1.5's FSIM.LBB.
constexpr uint32_t kShadeColourLit = 0x434740;  // cdecl (camera*, normal*, unused, colour)
constexpr uint32_t kShadeColourFlat = 0x434860; // cdecl (camera*, colour)
constexpr uint32_t kSetShadedColour = 0x434920; // cdecl (ramp, light)
constexpr uint32_t kDrawRandom = 0x419520;      // cdecl (range)
constexpr uint32_t kColour = 0x47E2AE;
constexpr uint32_t kFillMode = 0x47E2B2;
constexpr uint32_t kColourBase = 0x47E35C;
constexpr uint32_t kColourRampsPointer = 0x464830;
constexpr uint32_t kDefaultBrightness = 0x464838;
constexpr uint32_t kDefaultRamps = 0x464858;
constexpr uint32_t kDrawSeed = 0x462D04;
// The camera's fields the shading reads.
constexpr size_t kCameraCurrent = 0x24;
constexpr size_t kCameraSunLight = 0xEB;
constexpr size_t kCameraAmbient = 0xED;
constexpr size_t kCameraSunDirCamera = 0xEF;

constexpr uint64_t kCalls = 4000000;
constexpr uint64_t kFaultCalls = 100000;

class Random
{
public:
    explicit Random(uint32_t seed) : state_(seed != 0 ? seed : 1) {}
    uint32_t next()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;

        return state_;
    }

    // A short of a chosen magnitude: any, about 1 (0x4000), small, or near the edges.
    int16_t short16()
    {
        switch (next() % 4)
        {
        case 0:
            return static_cast<int16_t>(next());
        case 1:
            return static_cast<int16_t>(static_cast<int32_t>(next() % 0x8001) - 0x4000);
        case 2:
            return static_cast<int16_t>(static_cast<int32_t>(next() % 0x601) - 0x300);
        default:
            return static_cast<int16_t>(static_cast<int32_t>(next() % 0x10001) - 0x8000);
        }
    }

private:
    uint32_t state_;
};

struct Loaded
{
    OriginalImage image;
    std::string error;
};

Loaded& loaded()
{
    static Loaded* l = []
    {
        Loaded* o = new Loaded;
        const std::string folder = reborn::test::gameFolder();

        if (folder.empty())
        {
            o->error = "no game folder (REBORN_GAME_DIR)";
        }
        else if (!o->image.load(folder + "/FSIM.LBB"))
        {
            o->error = o->image.error();
        }

        return o;
    }();

    return *l;
}

bool available()
{
    if (!loaded().error.empty())
    {
        MESSAGE("skipped: " << loaded().error);
        return false;
    }

    return true;
}

uint32_t address(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

template <typename T>
void put(uint8_t* at, const T& value)
{
    std::memcpy(at, &value, sizeof(T));
}

template <typename T>
T get(const uint8_t* at)
{
    T value{};

    std::memcpy(&value, at, sizeof(T));

    return value;
}

// The tables both read: the colour ramps' table the pointer names (its bytes random, the pointer kept: the original
// scales only with other ramps), the default brightnesses and ramps; the colour base.
struct Tables
{
    data::PictureTables mine{};
    uint8_t base = 0;

    void randomise(OriginalImage& image, Random& random)
    {
        // The pointer as the image's relocations left it: an address of this process.
        const uint32_t pointer = get<uint32_t>(image.bytesAt(kColourRampsPointer));
        uint8_t* ramps = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(pointer));

        for (size_t i = 0; i < mine.colourRamps.size(); ++i)
        {
            mine.colourRamps[i] = static_cast<uint8_t>(random.next() % 40);
            ramps[i] = mine.colourRamps[i];
        }

        for (size_t i = 0; i < mine.defaultBrightness.size(); ++i)
        {
            mine.defaultBrightness[i] = random.short16();
            put(image.bytesAt(kDefaultBrightness + 2 * static_cast<uint32_t>(i)), mine.defaultBrightness[i]);
            mine.defaultRamps[i] = static_cast<uint8_t>(random.next() % 40);
            *image.bytesAt(kDefaultRamps + static_cast<uint32_t>(i)) = mine.defaultRamps[i];
        }

        base = static_cast<uint8_t>(random.next());
        *image.bytesAt(kColourBase) = base;
    }
};

// `calls` random cases, each one(random, what) true when the two agree; returns the differences, the first named.
uint64_t compare(const char* name, uint64_t calls, uint32_t seed, const std::function<bool(Random&, std::string&)>& one)
{
    Random random(seed);
    uint64_t differences = 0;
    std::string first;

    for (uint64_t i = 0; i < calls; ++i)
    {
        std::string what;

        if (!one(random, what) && differences++ == 0)
        {
            first = what;
        }
    }

    const std::string line = std::string(name) + ": " + std::to_string(calls) + " calls, " +
                             std::to_string(differences) + " differences" +
                             (first.empty() ? std::string() : ", the first: " + first);

    MESSAGE(line);

    return differences;
}

uint16_t randomColour(Random& random)
{
    uint16_t c = static_cast<uint16_t>(random.next());

    if (random.next() % 4 == 0)
    {
        c &= 0x0F1F; // the usual words: a brightness and a ramp
    }

    if (random.next() % 8 == 0)
    {
        c &= 0xF0FF; // no brightness
    }

    return c;
}

Tables g_tables;
alignas(4) uint8_t g_camera[0x110] = {};
alignas(4) uint8_t g_transform[0x80] = {};
alignas(4) int16_t g_normal[3] = {};
} // namespace

TEST_CASE("original: SetShadedColour, a ramp's shade of a light")
{
    if (!available())
    {
        return;
    }

    OriginalImage& image = loaded().image;

    const auto run = [&image](bool wrong)
    {
        return [&image, wrong](Random& random, std::string& what)
        {
            const uint32_t ramp = random.next() % 3 == 0 ? random.next() : random.next() % 0x20;
            const int32_t light = random.next() % 3 == 0 ? static_cast<int32_t>(random.next())
                                                         : static_cast<int32_t>(random.next() % 0x180) - 0x40;
            const uint8_t base = static_cast<uint8_t>(random.next());

            *image.bytesAt(kColourBase) = base;
            put(image.bytesAt(kFillMode), uint16_t{0xABCD});

            const uint32_t args[2] = {ramp, static_cast<uint32_t>(light)};
            const auto result = image.callStack(kSetShadedColour, args, 2);
            uint8_t mine = shadedColour(ramp, light, base);

            if (wrong && light >= 0xF8 && light < 0x100)
            {
                mine = static_cast<uint8_t>(mine + 1); // as if the light were held below 0xFF
            }

            const uint8_t theirs = *image.bytesAt(kColour);
            const uint16_t fill = get<uint16_t>(image.bytesAt(kFillMode));
            char text[160];

            std::snprintf(text, sizeof text, "ramp %08X light %d base %u: original %u fill %u, here %u", ramp, light,
                          base, theirs, fill, mine);
            what = text;

            return result.exception == 0 && theirs == mine && fill == 0;
        };
    };

    CHECK(compare("SetShadedColour", kCalls, 0x5EED0001, run(false)) == 0);
    CHECK(compare("SetShadedColour, a deliberate fault", kFaultCalls, 0x5EED0001, run(true)) > 0);
}

TEST_CASE("original: ShadeColourFlat, a colour word by the ambient")
{
    if (!available())
    {
        return;
    }

    OriginalImage& image = loaded().image;

    const auto run = [&image](bool wrong)
    {
        return [&image, wrong](Random& random, std::string& what)
        {
            if (random.next() % 1024 == 0)
            {
                g_tables.randomise(image, random);
            }

            const uint16_t colour = randomColour(random);
            const int16_t ambient = random.short16();

            put(g_camera + kCameraAmbient, ambient);
            put(image.bytesAt(kFillMode), uint16_t{0xABCD});

            const uint32_t args[2] = {address(g_camera), colour};
            const auto result = image.callStack(kShadeColourFlat, args, 2);
            uint8_t mine = flatColour(g_tables.mine, colour, ambient, g_tables.base);

            if (wrong && (colour & 0x10) != 0 && (colour & 0xF00) != 0)
            {
                mine = static_cast<uint8_t>(mine ^ 1); // as if self-lit came after the brightness
            }

            const uint8_t theirs = *image.bytesAt(kColour);
            const uint16_t fill = get<uint16_t>(image.bytesAt(kFillMode));
            char text[160];

            std::snprintf(text, sizeof text, "colour %04X ambient %d: original %u fill %u, here %u", colour, ambient,
                          theirs, fill, mine);
            what = text;

            return result.exception == 0 && theirs == mine && fill == 0;
        };
    };

    Random setup(0x7AB1E5);

    g_tables.randomise(image, setup);
    CHECK(compare("ShadeColourFlat", kCalls, 0x5EED0002, run(false)) == 0);
    CHECK(compare("ShadeColourFlat, a deliberate fault", kFaultCalls, 0x5EED0002, run(true)) > 0);
}

TEST_CASE("original: ShadeColourLit, a colour word by the sun along a normal and the ambient")
{
    if (!available())
    {
        return;
    }

    OriginalImage& image = loaded().image;

    const auto run = [&image](bool wrong)
    {
        return [&image, wrong](Random& random, std::string& what)
        {
            if (random.next() % 1024 == 0)
            {
                g_tables.randomise(image, random);
            }

            const uint16_t colour = randomColour(random);
            const int16_t ambient = random.short16();
            const int16_t sunLight = random.next() % 8 == 0 ? int16_t{0} : random.short16();
            const Vector3s sun = {random.short16(), random.short16(), random.short16()};
            Axes axes{};

            for (Vector3s& axis : axes.axis)
            {
                axis = {random.short16(), random.short16(), random.short16()};
            }

            const Vector3s n = {random.short16(), random.short16(), random.short16()};

            put(g_camera + kCameraAmbient, ambient);
            put(g_camera + kCameraSunLight, sunLight);
            put(g_camera + kCameraSunDirCamera, sun);
            put(g_camera + kCameraCurrent, address(g_transform));
            put(g_transform, axes);
            g_normal[0] = n.x;
            g_normal[1] = n.y;
            g_normal[2] = n.z;
            put(image.bytesAt(kFillMode), uint16_t{0xABCD});

            const uint32_t args[4] = {address(g_camera), address(g_normal), random.next(), colour};
            const auto result = image.callStack(kShadeColourLit, args, 4);
            uint8_t mine = litColour(g_tables.mine, colour, n, axes, sun, sunLight, ambient, g_tables.base);

            if (wrong && sunLight < 0)
            {
                mine = static_cast<uint8_t>(mine ^ 0x80); // as if a negative sunlight were left out
            }

            const uint8_t theirs = *image.bytesAt(kColour);
            const uint16_t fill = get<uint16_t>(image.bytesAt(kFillMode));
            char text[220];

            std::snprintf(text, sizeof text,
                          "colour %04X ambient %d sun %d (%d %d %d) normal (%d %d %d): original %u fill %u, here %u",
                          colour, ambient, sunLight, sun.x, sun.y, sun.z, n.x, n.y, n.z, theirs, fill, mine);
            what = text;

            return result.exception == 0 && theirs == mine && fill == 0;
        };
    };

    Random setup(0x7AB1E6);

    g_tables.randomise(image, setup);
    CHECK(compare("ShadeColourLit", kCalls, 0x5EED0003, run(false)) == 0);
    CHECK(compare("ShadeColourLit, a deliberate fault", kFaultCalls, 0x5EED0003, run(true)) > 0);
}

TEST_CASE("original: DrawRandom, the drawing's random numbers")
{
    if (!available())
    {
        return;
    }

    OriginalImage& image = loaded().image;

    const auto run = [&image](bool wrong)
    {
        return [&image, wrong](Random& random, std::string& what)
        {
            uint32_t seed = random.next() % 16 == 0 ? random.next() : get<uint32_t>(image.bytesAt(kDrawSeed));

            put(image.bytesAt(kDrawSeed), seed);

            const uint32_t range = random.next() % 4 == 0 ? random.next() : random.next() % 0x10000;
            const uint32_t args[1] = {range};
            const auto result = image.callStack(kDrawRandom, args, 1);
            int32_t mine = scene::drawRandom(seed, static_cast<int32_t>(range));

            if (wrong && (seed & 0x80000000u) != 0)
            {
                mine += 1; // as if the seed's top bit were kept
            }

            const uint32_t theirsSeed = get<uint32_t>(image.bytesAt(kDrawSeed));
            char text[160];

            std::snprintf(text, sizeof text, "range %08X: original %d seed %08X, here %d seed %08X", range,
                          static_cast<int32_t>(result.eax), theirsSeed, mine, seed);
            what = text;

            return result.exception == 0 && static_cast<int32_t>(result.eax) == mine && theirsSeed == seed;
        };
    };

    CHECK(compare("DrawRandom", kCalls, 0x5EED0004, run(false)) == 0);
    CHECK(compare("DrawRandom, a deliberate fault", kFaultCalls, 0x5EED0004, run(true)) > 0);
}
