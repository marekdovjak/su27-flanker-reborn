// The frame's palette as the original keeps it once a picture (.claude/docs/scene.md "The palette"): the game's
// colours with the time of day's day colours, blended towards yellow-white by the sun's glare and towards black or red
// by the palette's fade, which follows the player's g in the cockpit; and the sun's glare as the sun's drawing sets it.
#pragma once

#include "core/Pose.h"
#include "core/Types.h"
#include "data/Palette.h"
#include "sim/TimeOfDay.h"

#include <array>

namespace reborn::scene
{

// The fade's full blend (0x2666 of 0x4000) and the levels it begins and ends at.
inline constexpr int16_t kFadeMost = 0x2666;

// The sun's glare of a picture (the original's sun drawing, its glare part): 0 unless the camera's flags show the sun,
// the camera is not below the clouds (a cloud layer and the camera lower than its height + 0x3200) and the sun lies
// within about 20 degrees of the view's axis: then it grows to the sun's height (sin^2 of its elevation) straight on.
// `cameraAxes` are the camera's pose's axes; the sun's direction in camera space is the axes' dot products with it.
int32_t sunGlare(const core::fixed::Axes& cameraAxes, int32_t cameraHeight, const sim::TimeOfDayState& timeOfDay,
                 bool cloudLayer, int32_t cloudHeight);

// Each of the game's 236 colours moved towards (r, g, b) by amount / 0x4000, as the original blends them.
void blendColours(std::array<data::Rgb, data::GamePalette::kColours>& colours, int32_t amount, int32_t r, int32_t g,
                  int32_t b);

class ScreenPalette
{
public:
    // The game's colours as FSIM.LBB holds them: the palette the flight starts with.
    void start(const data::GamePalette& game);

    // The original's UpdateSunNow after the time of day's part: with the camera's map flag the fixed palette (the map's
    // and the clock's, set once, the fade left as it is); else the fade level follows its target (the g the picture's
    // view wrote), the fade from it, and when the day's colours, the fade or the glare changed the game's colours
    // blended into the palette.
    void update(const sim::TimeOfDayState& timeOfDay, bool coloursChanged, int16_t fadeTarget, int32_t glare);

    // The fade of a fade level: none from -0x100 to 0x380, red (negative) to -0x2666 below, black to 0x2666 above.
    static int16_t fadeOf(int32_t level);
    // The game's colours blended by the glare towards yellow-white, then by the fade towards black or red.
    static void blend(std::array<data::Rgb, data::GamePalette::kColours>& colours, int16_t fade, int32_t glare);
    // The game's colours with the time of day's day colours.
    std::array<data::Rgb, data::GamePalette::kColours> withDayColours(const sim::TimeOfDayState& timeOfDay) const;

    // The frame's 256 colours: the system's twenty and the game's as the palette shows them.
    data::FramePalette framePalette() const;

    // The palette's state.
    std::array<data::Rgb, data::GamePalette::kColours> colours{}; // what the frame's entries 10..245 show
    int32_t fadeLevel = 0;
    int16_t fade = 0;
    int16_t lastFade = 0;
    int16_t lastGlare = 0;
    bool fixedPalette = false;
    uint32_t updates = 0; // the palette set again from the game's colours (not the fixed palette)
    // The map's and the clock's colours (FSIM.LBB's, data::MapTables), set by the scene.
    std::array<data::Rgb, data::GamePalette::kColours> fixedColours{};

private:
    std::array<data::Rgb, data::GamePalette::kColours> game_{};
};

} // namespace reborn::scene
