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
    // The cockpit's state asked for the items again at this picture or at one since that drew nothing: the picture
    // that draws chooses them all (and draws each cockpit picture it chooses once more, as the original's).
    bool chosenNow = false;
    // The slip balls moved on at every picture, for a window that shows the panel where the frame does not.
    int32_t sideClimbSlip = 0;
    int32_t sideAttitudeSlip = 0;
    // The pictures the original drew beside this one in its step (a frame flight paced as its recording, the manifest's
    // `pictures`): the slip balls move on by as many first, at the step's slip (scene.md "The slip balls");
    // buildOverlay takes it back to 0 at every picture.
    uint32_t slipPicturesBeside = 0;
};

// The overlay of the picture whose view was just placed (Views::frame drew): `start` the drawing state the 3D world
// left. In the cockpit view the shown items are chosen again first when the cockpit's state asks (each picture shown
// then is drawn once more as it is chosen, as the original's).
void buildOverlay(OverlayList& list, const OverlayState& start, const OverlayData& data,
                  const CockpitPictures& pictures, Views& views, CockpitShown& shown, const sim::World& world);

// The cockpit's items chosen when the cockpit's state asks it, at every picture of a flight whether it is drawn or
// not: the instruments (the radar screen among them, and with it the ground point, .claude/docs/avionics.md "What the
// picture writes") and the HUD's box. The cockpit's pictures need their own bytes, so the picture that draws chooses
// them, and the instruments with them, from `chosenNow`. True when they were chosen at this picture.
bool chooseCockpitItems(Views& views, CockpitShown& shown, const sim::World& world);

// What the radar screen of the picture about to be made leaves the world (sim::RadarScreenContacts::picture), after
// the items' choice and before the overlay: its contacts' clock set by the choice, the contacts taken again by a
// drawing of the screen whose clock has run out. At every picture, drawn or not.
void screenContactsPicture(const Views& views, const CockpitShown& shown, bool chosen, sim::World& world);

// Whether the cockpit's radar screen is drawn at this picture: the cockpit view with the cockpit shown, and the screen
// among the items last chosen.
bool radarScreenShown(const Views& views, const CockpitShown& shown, const sim::World& world);

// What the HUD reads, from the world (the player's aircraft, the keys' master mode, the navigation).
HudInputs hudInputs(const sim::World& world);

// The status line: a black line, a grey bar and the text: the view's name, the object looked at (its name, me,
// friend or enemy, its speed, heading, altitude and climb; a dead or no object none) and the time of day.
void drawStatusLine(OverlayList& list, const OverlayData& data, ViewKind view, const sim::World& world,
                    const sim::SimObject* looked, const core::fixed::TrigTables& trig);

} // namespace reborn::scene
