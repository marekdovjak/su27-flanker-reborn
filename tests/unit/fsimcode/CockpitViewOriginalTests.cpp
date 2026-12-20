// scene's cockpit view command and pan against the original's own CockpitView_command, run from the player's FSIM.LBB
// (Windows x86, with the game folder given to CMake as REBORN_GAME_DIR; without it the case says so and passes): random
// pans, cockpit states, keys, the ejection and the HUD's height written into both; the pan, its angles, the cockpit
// picture's offset, the state, the view's bottom and the fire control's look compared (.claude/docs/scene.md "Tests").
#include "data/ViewTables.h"
#include "scene/Views.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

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
// The routine and globals of SCE 1.5's FSIM.LBB.
constexpr uint32_t kCockpitViewCommand = 0x425AA1; // thiscall (the key)
constexpr uint32_t kCockpitView = 0x51AE94;
constexpr uint32_t kViewCameraBottom = 0x51AED0 + 0x4 + 0xE;
constexpr uint32_t kCockpitPictureX = 0x463190;
constexpr uint32_t kCockpitPictureY = 0x463192;
constexpr uint32_t kLookX = 0x4631A0;
constexpr uint32_t kLookY = 0x4631A4;
constexpr uint32_t kLookHeading = 0x4631A8;
constexpr uint32_t kLookPitch = 0x4631AC;
constexpr uint32_t kCockpitState = 0x4631B4;
constexpr uint32_t kCockpitFlags = 0x463820;
constexpr uint32_t kHudY = 0x481498 + 6;
constexpr uint32_t kFireControlLook = 0x481B80 + 0x84;
constexpr uint32_t kPadlockTarget = 0x481420;
constexpr uint16_t kCockpitEjected = 0x8000;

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
    uint32_t state_ = 0x5D1E2B47u;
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
} // namespace

TEST_CASE("cockpit view original: the command's pan, its angles, the view's bottom and the fire control's look")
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
    const std::optional<data::ViewTables> tables = data::readViewTables(*fsim);
    REQUIRE(tables.has_value());

    // The keys the command takes (but the padlock's *, which looks for a target), ones it does not, the codes 0, 1.
    const uint8_t keys[] = {scene::kCommandEnter,
                            scene::kCommandLetGo,
                            sim::kKeyNum7,
                            sim::kKeyNum8,
                            sim::kKeyNum9,
                            sim::kKeyNum4,
                            sim::kKeyNum5,
                            sim::kKeyNum6,
                            sim::kKeyNum1,
                            sim::kKeyNum2,
                            sim::kKeyNum3,
                            sim::kKeyNum0,
                            sim::kKeyNumPeriod,
                            sim::kKeyNumSlash,
                            sim::kKeyF9,
                            sim::kKeyNumLock,
                            0x4A,
                            0x4E,
                            2,
                            3};
    // The keys that let a padlock go before the pan is set (the pan with a padlock on: with the padlock, M6c).
    const auto dropsPadlock = [](uint8_t key)
    {
        return key == scene::kCommandLetGo || key == sim::kKeyNum8 || key == sim::kKeyNum5 || key == sim::kKeyNum2 ||
               key == sim::kKeyNum0 || key == sim::kKeyNumPeriod || key == sim::kKeyNumSlash;
    };
    Random random;
    size_t calls = 0;
    size_t differences = 0;
    std::string first;
    const auto differ = [&](const char* what, int64_t original, int64_t ours)
    {
        if (original != ours && differences++ < 8)
        {
            first += std::string("\n") + what + " original " + std::to_string(original) + " ours " +
                     std::to_string(ours) + " (call " + std::to_string(calls) + ")";
        }
    };
    constexpr int kCalls = 2000000;
    for (int call = 0; call < kCalls; ++call)
    {
        ++calls;
        const uint8_t key = keys[random.next() % (sizeof keys)];
        scene::CockpitViewState cockpit;
        cockpit.lookX = static_cast<int16_t>(random.next() % 8 == 0 ? random.next() : random.range(-0x700, 0x700));
        cockpit.lookY = static_cast<int16_t>(random.next() % 8 == 0   ? random.next()
                                             : random.next() % 8 == 0 ? -0x50
                                                                      : random.range(-0x300, 0x400));
        cockpit.lookHeading = static_cast<int16_t>(random.next());
        cockpit.lookPitch = static_cast<int16_t>(random.next());
        cockpit.pictureX = static_cast<int16_t>(random.next());
        cockpit.pictureY = static_cast<int16_t>(random.next());
        cockpit.state = static_cast<uint8_t>(random.next());
        if (!dropsPadlock(key))
        {
            cockpit.state = static_cast<uint8_t>(cockpit.state & ~scene::kCockpitPadlockAny);
        }
        const bool ejected = random.next() % 8 == 0;
        const int16_t hudY = static_cast<int16_t>(random.next() % 2 == 0 ? scene::kHudCentreY : random.range(0, 0x1E0));
        scene::ViewRect rect;
        rect.bottom = static_cast<int16_t>(random.next());
        const int16_t fireAzimuth = static_cast<int16_t>(random.next());
        const int16_t fireElevation = static_cast<int16_t>(random.next());

        put(image, kLookX, cockpit.lookX);
        put(image, kLookY, cockpit.lookY);
        put(image, kLookHeading, cockpit.lookHeading);
        put(image, kLookPitch, cockpit.lookPitch);
        put(image, kCockpitPictureX, cockpit.pictureX);
        put(image, kCockpitPictureY, cockpit.pictureY);
        put(image, kCockpitState, cockpit.state);
        put<uint16_t>(image, kCockpitFlags, ejected ? kCockpitEjected : 0);
        put(image, kHudY, hudY);
        put(image, kViewCameraBottom, rect.bottom);
        put(image, kFireControlLook, fireAzimuth);
        put(image, kFireControlLook + 2, fireElevation);
        put<uint32_t>(image, kPadlockTarget, 0);

        const uint32_t args[1] = {key};
        const reborn::test::OriginalResult result = image.callThis(kCockpitViewCommand, kCockpitView, args, 1);
        differ("exception", result.exception, 0);

        int16_t azimuth = fireAzimuth;
        int16_t elevation = fireElevation;
        if (scene::cockpitLookKey(cockpit, key))
        {
            const scene::CockpitLookOut out =
                scene::applyCockpitPan(cockpit, rect, tables->cockpitBottoms, ejected, hudY);
            if (out.fireControl)
            {
                azimuth = out.lookAzimuth;
                elevation = out.lookElevation;
            }
        }
        differ("look x", get<int16_t>(image, kLookX), cockpit.lookX);
        differ("look y", get<int16_t>(image, kLookY), cockpit.lookY);
        differ("look heading", get<int16_t>(image, kLookHeading), cockpit.lookHeading);
        differ("look pitch", get<int16_t>(image, kLookPitch), cockpit.lookPitch);
        differ("picture x", get<int16_t>(image, kCockpitPictureX), cockpit.pictureX);
        differ("picture y", get<int16_t>(image, kCockpitPictureY), cockpit.pictureY);
        differ("state", get<uint8_t>(image, kCockpitState), cockpit.state);
        differ("view bottom", get<int16_t>(image, kViewCameraBottom), rect.bottom);
        differ("fire control azimuth", get<int16_t>(image, kFireControlLook), azimuth);
        differ("fire control elevation", get<int16_t>(image, kFireControlLook + 2), elevation);
    }
    CHECK_MESSAGE(differences == 0, first);
    MESSAGE(calls, " calls of the original's CockpitView_command, ", differences, " differences");
}
