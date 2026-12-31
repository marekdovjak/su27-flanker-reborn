#include "scene/ScreenPalette.h"

#include "core/X86.h"

namespace reborn::scene
{

namespace x86 = core::x86;

namespace
{
constexpr int32_t kSunInView = 0x346B;   // the sun's direction's depth in camera space beyond which it is drawn
constexpr int32_t kGlareBegins = 0x3C23; // and beyond which it glares
constexpr int32_t kGlareSpan = 0x4AA;    // the depth over which the glare grows to its most
constexpr int32_t kBelowClouds = 0x3200; // the camera below the clouds' height + this sees no sun
} // namespace

int32_t sunGlare(const core::fixed::Axes& cameraAxes, int32_t cameraHeight, const sim::TimeOfDayState& timeOfDay,
                 bool cloudLayer, int32_t cloudHeight)
{
    if ((timeOfDay.cameraFlags & sim::kCameraSun) == 0)
    {
        return 0;
    }

    if (cloudLayer && x86::add(cloudHeight, kBelowClouds) > cameraHeight)
    {
        return 0;
    }

    // The sun's direction in camera space: through the camera's own transform, the pose's axes transposed.
    const int16_t ahead = static_cast<int16_t>(core::fixed::dot14(cameraAxes.axis[2], timeOfDay.sunDirection));

    if (ahead <= kSunInView || ahead <= kGlareBegins)
    {
        return 0;
    }

    const int32_t shifted = x86::shl(int32_t{static_cast<int16_t>(ahead - kGlareBegins)}, 14);
    const int32_t part = x86::idiv(int64_t{shifted}, kGlareSpan).quotient;

    return x86::sar(x86::mul(part, timeOfDay.sunHeight), 14);
}

void blendColours(std::array<data::Rgb, data::GamePalette::kColours>& colours, int32_t amount, int32_t r, int32_t g,
                  int32_t b)
{
    const auto towards = [amount](uint8_t c, int32_t target)
    {
        const int32_t move = x86::sar(x86::mul(int32_t{c} - target, amount), 14);

        return static_cast<uint8_t>(c - static_cast<uint8_t>(move));
    };

    for (data::Rgb& colour : colours)
    {
        colour.r = towards(colour.r, r);
        colour.g = towards(colour.g, g);
        colour.b = towards(colour.b, b);
    }
}

int16_t ScreenPalette::fadeOf(int32_t level)
{
    if (level > 0x380)
    {
        return level > 0x480
                   ? kFadeMost
                   : static_cast<int16_t>(
                         x86::idiv(int64_t{x86::shl(int32_t{static_cast<int16_t>(level - 0x380)}, 14)}, int32_t{0x1AA})
                             .quotient);
    }

    if (level < -0x100)
    {
        return level < -0x1C0
                   ? static_cast<int16_t>(-kFadeMost)
                   : static_cast<int16_t>(
                         x86::idiv(int64_t{x86::shl(int32_t{static_cast<int16_t>(level + 0x100)}, 14)}, int32_t{0x140})
                             .quotient);
    }

    return 0;
}

void ScreenPalette::blend(std::array<data::Rgb, data::GamePalette::kColours>& colours, int16_t fade, int32_t glare)
{
    if (glare > 0)
    {
        blendColours(colours, glare, 0xFF, 0xFF, 0);
    }

    if (fade > 0)
    {
        blendColours(colours, fade, 0, 0, 0);
    }
    else if (fade < 0)
    {
        blendColours(colours, -int32_t{fade}, 0xFF, 0, 0);
    }
}

std::array<data::Rgb, data::GamePalette::kColours>
ScreenPalette::withDayColours(const sim::TimeOfDayState& timeOfDay) const
{
    std::array<data::Rgb, data::GamePalette::kColours> gameColours = game_;

    for (size_t i = 0; i < data::kDayColours; ++i)
    {
        data::Rgb& c = gameColours[data::kDayColoursFirst + i];

        c = {timeOfDay.dayColours[3 * i], timeOfDay.dayColours[3 * i + 1], timeOfDay.dayColours[3 * i + 2]};
    }

    return gameColours;
}

void ScreenPalette::start(const data::GamePalette& game)
{
    game_ = game.colours;
    colours = game.colours;
    fadeLevel = 0;
    fade = 0;
    lastFade = 0;
    lastGlare = 0;
    fixedPalette = false;
    updates = 0;
}

void ScreenPalette::update(const sim::TimeOfDayState& timeOfDay, bool coloursChanged, int16_t fadeTarget, int32_t glare)
{
    const std::array<data::Rgb, data::GamePalette::kColours> gameColours = withDayColours(timeOfDay);
    int16_t gap = x86::sub(fadeTarget, static_cast<int16_t>(fadeLevel));

    if ((timeOfDay.cameraFlags & sim::kCameraMapView) != 0)
    {
        // The map's and the clock's fixed palette, once.
        if (!fixedPalette)
        {
            fixedPalette = true;

            // Its own routine's, not counted with the game's colours' (`updates`).
            colours = fixedColours;
        }

        return;
    }

    bool changed = coloursChanged;

    if (fixedPalette)
    {
        fixedPalette = false;

        if (!changed)
        {
            colours = gameColours;
            ++updates;
        }
    }

    fade = 0;

    if (fadeTarget == 0)
    {
        fadeLevel = 0;
    }
    else
    {
        if (fadeLevel > 0)
        {
            gap = gap > 0 ? static_cast<int16_t>(gap >> 1) : static_cast<int16_t>(gap >> 3);
        }
        else
        {
            gap = gap < 0 ? static_cast<int16_t>(gap >> 2) : static_cast<int16_t>(gap >> 4);
        }

        fadeLevel = x86::add(fadeLevel, int32_t{gap});
    }

    fade = fadeOf(fadeLevel);

    if (changed || lastFade != fade || int32_t{lastGlare} != glare)
    {
        lastFade = fade;
        lastGlare = static_cast<int16_t>(glare);
        changed = true;
        colours = gameColours;
        blend(colours, fade, glare);
    }

    if (changed)
    {
        ++updates;
    }
}

data::FramePalette ScreenPalette::framePalette() const
{
    data::FramePalette palette{};

    for (size_t i = 0; i < palette.size(); ++i)
    {
        const uint8_t index = static_cast<uint8_t>(i);

        palette[i] = index >= data::kGameColourBase && index < data::kGameColourBase + data::GamePalette::kColours
                         ? colours[index - data::kGameColourBase]
                         : data::systemColour(index);
    }

    return palette;
}

} // namespace reborn::scene
