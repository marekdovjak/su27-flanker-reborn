// The scene behind the start menu's pages (.claude/docs/menu.md "The live background"): a Su-27 at the start of its
// runway, from a mission of the game: how the mission's bytes are changed in memory, from where it is looked at and how
// its nights are lightened. One for every program that draws it: the application's live background and the Symbian
// player's. Portable, no <cmath>.
#pragma once

#include "scene/OutsideLook.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::scene
{

struct FrameSnapshot;

// One Su-27, its engines running, at the start of its runway; in the game's folder MISSION.
inline constexpr std::string_view kMenuSceneMission = "T_FTOFF.MIS";

// The mission's bytes at so many ms of the day, its aircraft the common Su-27 (the display one has a flag in its
// paint); its side is to be 0 once it is loaded (no country's marking). False: too short for a mission.
bool setMenuScene(std::span<uint8_t> mission, int64_t msOfDay);

// The nearest and the farthest anything of it lies from there (world units, 1/32 m): 4 m and 64 km, which one pass of a
// depth of 24 bits holds.
inline constexpr float kMenuSceneNearest = 4.0f * 32.0f;
inline constexpr float kMenuSceneFarthest = 64000.0f * 32.0f;

// Where the picture is looked at from.
struct MenuSceneShot
{
    OutsideLook look;
    float axis = 0.0f; // how far right of the picture's middle the view's axis lies, in its pixels
};

// The aircraft in the middle of the room from `left` to `right` of a picture of width x height pixels, farther away
// where the room is narrower than it is.
MenuSceneShot menuSceneShot(float width, float height, float left, float right);

// The game's nights are darker than an aircraft can be seen in: a moon and the airfield's lamps. The day stays.
void lightenMenuNight(FrameSnapshot& snapshot);

} // namespace reborn::scene
