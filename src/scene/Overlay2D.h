// The 2D overlay of a picture (.claude/docs/scene.md "The 2D overlay"): what the original draws after its 3D world. The
// cockpit view (F1): the cockpit's pictures at the pan's offset, the HUD and the instruments; the views that
// follow an object (F2): the status line at the frame's foot. The radio's messages at the top come with the radio.
#pragma once

#include "scene/Hud.h"
#include "scene/Overlay.h"
#include "scene/OverlayData.h"
#include "scene/Views.h"

#include <array>

namespace reborn::sim
{
class World;
class SimObject;
} // namespace reborn::sim

namespace reborn::scene
{

class CockpitPictures;

// The status line's top row (the line above it) and its rectangle's (the cockpit view's 3D picture ends above it).
inline constexpr int16_t kStatusLineRule = 0x1CE;

// The cockpit's items the cockpit view draws, as last chosen (the original chooses them again when the pan changes).
struct CockpitShown
{
    std::array<bool, kCockpitPictureCount> pictures{};
    bool hud = false;
    InstrumentState instruments{};
    // The slip balls moved on at every picture, for a window that shows the panel where the frame does not.
    int32_t sideClimbSlip = 0;
    int32_t sideAttitudeSlip = 0;
};

// The overlay of the picture whose view was just placed (Views::frame drew): `start` the drawing state the 3D world
// left. In the cockpit view the shown items are chosen again first when the cockpit's state asks (each picture shown
// then is drawn once more as it is chosen, as the original's).
void buildOverlay(OverlayList& list, const OverlayState& start, const OverlayData& data,
                  const CockpitPictures& pictures, Views& views, CockpitShown& shown, const sim::World& world);

// What the HUD reads, from the world (the player's aircraft, the keys' master mode, the navigation).
HudInputs hudInputs(const sim::World& world);

// The status line: a black line, a grey bar and the text: the view's name, the object looked at (its name, me,
// friend or enemy, its speed, heading, altitude and climb; a dead or no object none) and the time of day.
void drawStatusLine(OverlayList& list, const OverlayData& data, ViewKind view, const sim::World& world,
                    const sim::SimObject* looked, const core::fixed::TrigTables& trig);

} // namespace reborn::scene
