// sim's time of day and scene's palette against the original's own UpdateSunNow, run from the player's FSIM.LBB
// (Windows x86, with the game folder given to CMake as REBORN_GAME_DIR; without it the case says so and passes): random
// states of the keys, the clock, the countdowns, the camera's flags, the fade, the glare, the cockpit's light and the
// game's colours written into both; the time of day's results, the cockpit's light and its pictures' remaps, the
// palette's state and the colours set compared (.claude/docs/scene.md "Tests").
#include "data/FsimTables.h"
#include "data/TimeOfDay.h"
#include "scene/ScreenPalette.h"
#include "sim/TimeOfDay.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

using namespace reborn;
using reborn::test::OriginalImage;

namespace
{
// The routines and globals of SCE 1.5's FSIM.LBB.
constexpr uint32_t kUpdateSunNow = 0x4243E0;        // cdecl (an unused int)
constexpr uint32_t kSetPaletteRangeCopy = 0x445BB0; // cdecl (first, colours, count): captured
constexpr uint32_t kSetFixedPalette = 0x434E50;     // cdecl (): counted
constexpr uint32_t kCockpitPictureRemap = 0x40456C; // thiscall (): counted
constexpr uint32_t kSimTimeSteps = 0x462B90;
constexpr uint32_t kFadeLevel = 0x463D08;
constexpr uint32_t kLastGlare = 0x463D10;
constexpr uint32_t kLastFade = 0x463D14;
constexpr uint32_t kCountdown = 0x463D18;
constexpr uint32_t kFadeTarget = 0x463D1C;
constexpr uint32_t kFixedPaletteOn = 0x463D24;
constexpr uint32_t kFlagsCountdown = 0x463D28;
constexpr uint32_t kGlare = 0x47BAB4;
constexpr uint32_t kSunHeight = 0x47BAB8;
constexpr uint32_t kGameColours = 0x47E380;
constexpr uint32_t kKeyBefore = 0x4820E8; // the key's time, then its file's bytes
constexpr uint32_t kKeyAfter = 0x4821E0;
constexpr uint32_t kNightSlot = 0x462C88;
constexpr uint32_t kDuskSlot = 0x462C92;
constexpr uint32_t kTwilightSlot = 0x462C94;
constexpr uint32_t kCockpitBrightness = 0x463294;
constexpr uint32_t kCockpitHeld = 0x463310;
constexpr uint32_t kAdiTapePicture = 0x463804;
constexpr uint32_t kViewCamera = 0x51AED0;
constexpr uint32_t kCameraFlags = kViewCamera + 0x14;
constexpr uint32_t kCameraSunLight = kViewCamera + 0xEB;
constexpr uint32_t kCameraAmbient = kViewCamera + 0xED;
constexpr uint32_t kCameraSunDirection = kViewCamera + 0xF5;

// What the patched routines saw.
struct Captured
{
    uint32_t paletteCalls = 0;
    int32_t first = 0;
    int32_t count = 0;
    std::array<uint8_t, 3 * data::GamePalette::kColours> colours{};
    uint32_t fixedCalls = 0;
    uint32_t remaps = 0;
};

Captured captured;

extern "C" void __cdecl capturePalette(int32_t first, const uint8_t* colours, int32_t count)
{
    ++captured.paletteCalls;
    captured.first = first;
    captured.count = count;
    std::memcpy(captured.colours.data(), colours, captured.colours.size());
}

extern "C" void __cdecl countFixedPalette()
{
    ++captured.fixedCalls;
}

void __fastcall countRemap(void*, void*)
{
    ++captured.remaps;
}

// `mov eax, target; jmp eax` over the routine's first bytes.
void redirect(OriginalImage& image, uint32_t routine, const void* target)
{
    uint8_t* code = image.bytesAt(routine);
    const uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(target));

    code[0] = 0xB8;
    std::memcpy(code + 1, &address, 4);
    code[5] = 0xFF;
    code[6] = 0xE0;
}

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

    int32_t range(int32_t from, int32_t to) // inclusive
    {
        return from + static_cast<int32_t>(next() % static_cast<uint32_t>(to - from + 1));
    }

private:
    uint32_t state_ = 0x2F6B1C3Du;
};

template <typename T>
void put(OriginalImage& image, uint32_t address, T value)
{
    std::memcpy(image.bytesAt(address), &value, sizeof value);
}

template <typename T>
T get(OriginalImage& image, uint32_t address)
{
    T value{};

    std::memcpy(&value, image.bytesAt(address), sizeof value);

    return value;
}

data::TimeKeyRecord randomKey(Random& random)
{
    data::TimeKeyRecord key{};

    key.head = 5;
    key.sunLight = static_cast<int16_t>(random.next() % 3 == 0 ? random.next() : random.range(0, 0x4000));
    key.ambient = static_cast<int16_t>(random.next() % 3 == 0 ? random.next() : random.range(0, 0x4000));
    key.sunAzimuth = static_cast<int16_t>(random.next());
    key.sunElevation = static_cast<int16_t>(random.next() % 3 == 0 ? random.next() : random.range(-0x400, 0x4000));

    for (uint8_t& c : key.colours)
    {
        c = static_cast<uint8_t>(random.next());
    }

    return key;
}

void putKey(OriginalImage& image, uint32_t address, int32_t time, const data::TimeKeyRecord& key)
{
    put(image, address, time);
    std::memcpy(image.bytesAt(address + 4), &key, sizeof key);
}
} // namespace

TEST_CASE("sun original: the time of day, the cockpit's light and the palette of UpdateSunNow, random states")
{
    const std::string folder = reborn::test::gameFolder();

    if (folder.empty())
    {
        MESSAGE("skipped: no game folder (REBORN_GAME_DIR)");
        return;
    }

    static OriginalImage image;

    REQUIRE(image.load(folder + "/FSIM.LBB"));

    const std::optional<std::vector<uint8_t>> fsim = readFile(folder + "/FSIM.LBB");

    REQUIRE(fsim.has_value());

    const std::optional<data::TimeOfDayTables> tables = data::readTimeOfDayTables(*fsim);

    REQUIRE(tables.has_value());

    const std::optional<data::TrigTableData> trig = data::readTrigTables(*fsim);

    REQUIRE(trig.has_value());
    redirect(image, kSetPaletteRangeCopy, reinterpret_cast<const void*>(&capturePalette));
    redirect(image, kSetFixedPalette, reinterpret_cast<const void*>(&countFixedPalette));
    redirect(image, kCockpitPictureRemap, reinterpret_cast<const void*>(&countRemap));
    put<uint32_t>(image, kAdiTapePicture, 0);

    std::array<data::TimeKeyRecord, data::kTimeKeys> keys{};
    Random random;
    size_t calls = 0;
    size_t refreshes = 0;
    size_t paletteSets = 0;
    size_t differences = 0;
    std::string first;

    const auto differ = [&](const char* what, int64_t original, int64_t ours)
    {
        if (original == ours)
        {
            return;
        }

        if (differences++ < 8)
        {
            first += std::string("\n") + std::string(what) + " original " + std::to_string(original) + " ours " +
                     std::to_string(ours) + " (call " + std::to_string(calls) + ")";
        }
    };

    constexpr int kCalls = 1000000;

    for (int call = 0; call < kCalls; ++call)
    {
        ++calls;

        // The clock: a time of the day within the keys', some days on.
        // (Keys closer than 16 steps would divide by 0: the game's are hours apart.)
        const int32_t beforeTime = random.range(0, data::kTimeStepsPerDay - 64);
        const int32_t afterTime = random.next() % 4 == 0 ? random.range(beforeTime + 16, beforeTime + 64)
                                                         : random.range(beforeTime + 16, data::kTimeStepsPerDay);
        const int32_t dayTime = random.range(beforeTime, afterTime - 1);
        const uint32_t days = random.next() % 4 == 0 ? random.next() % 30 : 0;
        const uint32_t steps = static_cast<uint32_t>(dayTime) + days * static_cast<uint32_t>(data::kTimeStepsPerDay) +
                               (dayTime == 0 && days > 0 ? static_cast<uint32_t>(data::kTimeStepsPerDay) : 0u);

        if (sim::TimeOfDay::dayTime(steps) != dayTime)
        {
            continue; // the 0 of a day past the first reads as the day's end: keys around it are another case
        }

        const data::TimeKeyRecord before = randomKey(random);
        const data::TimeKeyRecord after = randomKey(random);
        const int32_t countdown = random.next() % 2 == 0 ? 0 : random.range(-2, 8);
        const int32_t flagsCountdown = random.range(-2, 4);
        const uint16_t cameraFlags =
            static_cast<uint16_t>((random.next() & 0x7FFF) | (random.next() % 16 == 0 ? sim::kCameraMapView : 0));
        const int16_t nightSlot = static_cast<int16_t>(random.range(0, 7));
        const int16_t duskSlot = static_cast<int16_t>(random.next() % 2 == 0 ? 0 : 0x1E);
        const int16_t twilightSlot = static_cast<int16_t>(random.next() % 2 == 0 ? 0 : 0x1F);
        const int32_t brightness = random.next() % 2 == 0 ? 0x4000 : static_cast<int32_t>(random.next() & 0x7F00);
        const int32_t held = random.next() % 8 == 0 ? 1 : 0;
        const int32_t fadeLevel = random.next() % 4 == 0 ? 0 : random.range(-0x300, 0x600);
        const int16_t fadeTarget = static_cast<int16_t>(random.next() % 4 == 0 ? 0 : random.range(-0x300, 0x600));
        const int16_t lastFade = static_cast<int16_t>(random.next() % 2 == 0 ? 0 : random.range(-0x2666, 0x2666));
        const int16_t lastGlare = static_cast<int16_t>(random.next() % 2 == 0 ? 0 : random.range(0, 0x4000));
        const int32_t glare = random.next() % 2 == 0 ? 0 : random.range(-0x100, 0x4000);
        const int32_t fixedOn = random.next() % 8 == 0 ? 1 : 0;
        std::array<uint8_t, 3 * data::GamePalette::kColours> colours{};

        for (uint8_t& c : colours)
        {
            c = static_cast<uint8_t>(random.next());
        }

        // The original's state.
        put(image, kSimTimeSteps, steps);
        putKey(image, kKeyBefore, beforeTime, before);
        putKey(image, kKeyAfter, afterTime, after);
        put(image, kCountdown, countdown);
        put(image, kFlagsCountdown, flagsCountdown);
        put(image, kCameraFlags, cameraFlags);
        put(image, kNightSlot, nightSlot);
        put(image, kDuskSlot, duskSlot);
        put(image, kTwilightSlot, twilightSlot);
        put(image, kCockpitBrightness, brightness);
        put(image, kCockpitHeld, held);
        put(image, kFadeLevel, fadeLevel);
        put(image, kFadeTarget, fadeTarget);
        put(image, kLastFade, lastFade);
        put(image, kLastGlare, lastGlare);
        put(image, kGlare, glare);
        put(image, kFixedPaletteOn, fixedOn);
        std::memcpy(image.bytesAt(kGameColours), colours.data(), colours.size());
        put<int16_t>(image, kCameraSunLight, 0x1111);
        put<int16_t>(image, kCameraAmbient, 0x2222);
        put<int32_t>(image, kSunHeight, 0x3333);
        captured = Captured{};

        // Ours.
        sim::TimeOfDay timeOfDay;
        sim::DayColours dayColours{};

        std::memcpy(dayColours.data(), colours.data() + 3 * data::kDayColoursFirst, dayColours.size());
        timeOfDay.setData(&*tables, keys.data(), &*trig, dayColours);
        timeOfDay.start();

        sim::TimeOfDayState& s = timeOfDay.state;

        s.countdown = countdown;
        s.flagsCountdown = flagsCountdown;
        s.before = before;
        s.after = after;
        s.beforeTime = beforeTime;
        s.afterTime = afterTime;
        s.cameraFlags = cameraFlags;
        s.nightSlot = nightSlot;
        s.duskSlot = duskSlot;
        s.twilightSlot = twilightSlot;
        s.cockpitLight = brightness;
        s.cockpitLightHeld = held != 0;
        s.sunLight = 0x1111;
        s.ambient = 0x2222;
        s.sunHeight = 0x3333;

        const core::fixed::Vector3s startDirection = s.sunDirection;

        put(image, kCameraSunDirection + 0, startDirection.x);
        put(image, kCameraSunDirection + 2, startDirection.y);
        put(image, kCameraSunDirection + 4, startDirection.z);

        data::GamePalette game{};

        std::memcpy(game.colours.data(), colours.data(), colours.size());

        scene::ScreenPalette palette;

        palette.start(game);
        palette.fadeLevel = fadeLevel;
        palette.lastFade = lastFade;
        palette.lastGlare = lastGlare;
        palette.fixedPalette = fixedOn != 0;

        const uint32_t refreshesBefore = s.refreshes;

        const uint32_t args[1] = {0};
        const reborn::test::OriginalResult result = image.callStack(kUpdateSunNow, args, 1);

        differ("exception", result.exception, 0);

        const bool changed = timeOfDay.pictureEnd(steps);
        const bool fixedBefore = palette.fixedPalette;

        palette.update(s, changed, fadeTarget, glare);
        refreshes += s.refreshes != refreshesBefore ? 1 : 0;

        differ("countdown", get<int32_t>(image, kCountdown), s.countdown);
        differ("flags countdown", get<int32_t>(image, kFlagsCountdown), s.flagsCountdown);
        differ("camera flags", get<uint16_t>(image, kCameraFlags), s.cameraFlags);
        differ("sun light", get<int16_t>(image, kCameraSunLight), s.sunLight);
        differ("ambient", get<int16_t>(image, kCameraAmbient), s.ambient);
        differ("sun x", get<int16_t>(image, kCameraSunDirection), s.sunDirection.x);
        differ("sun y", get<int16_t>(image, kCameraSunDirection + 2), s.sunDirection.y);
        differ("sun z", get<int16_t>(image, kCameraSunDirection + 4), s.sunDirection.z);
        differ("sun height", get<int32_t>(image, kSunHeight), s.sunHeight);
        differ("night slot", get<int16_t>(image, kNightSlot), s.nightSlot);
        differ("dusk slot", get<int16_t>(image, kDuskSlot), s.duskSlot);
        differ("twilight slot", get<int16_t>(image, kTwilightSlot), s.twilightSlot);
        differ("cockpit light", get<int32_t>(image, kCockpitBrightness), s.cockpitLight);
        differ("remaps", captured.remaps, s.cockpitLight != brightness ? 5 : 0);

        for (size_t i = 0; i < s.dayColours.size(); ++i)
        {
            differ("day colour", image.bytesAt(kGameColours + 3 * data::kDayColoursFirst)[i], s.dayColours[i]);
        }

        differ("fade level", get<int32_t>(image, kFadeLevel), palette.fadeLevel);
        differ("last fade", get<int16_t>(image, kLastFade), palette.lastFade);
        differ("last glare", get<int16_t>(image, kLastGlare), palette.lastGlare);
        differ("fixed palette", get<int32_t>(image, kFixedPaletteOn), palette.fixedPalette ? 1 : 0);
        differ("fixed palette set", captured.fixedCalls, !fixedBefore && palette.fixedPalette ? 1 : 0);
        differ("palette set", captured.paletteCalls, palette.updates);

        if (captured.paletteCalls != 0)
        {
            ++paletteSets;
            differ("palette first", captured.first, 0);
            differ("palette count", captured.count, data::GamePalette::kColours);

            for (size_t i = 0; i < palette.colours.size(); ++i)
            {
                const data::Rgb& c = palette.colours[i];

                differ("palette r", captured.colours[3 * i], c.r);
                differ("palette g", captured.colours[3 * i + 1], c.g);
                differ("palette b", captured.colours[3 * i + 2], c.b);
            }
        }
    }

    CHECK_MESSAGE(differences == 0, first);
    MESSAGE(calls, " calls of the original's UpdateSunNow (", refreshes, " refreshed the time of day, ", paletteSets,
            " set the palette), ", differences, " differences");
}
