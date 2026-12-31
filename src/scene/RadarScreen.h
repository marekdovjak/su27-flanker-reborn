// The cockpit's multifunction radar screen (.claude/docs/scene.md "The radar screen"): the heading-up map with the
// route, the airfields, the radar warning's emitters, the contacts and the locked target's data; the ground radar's
// scope and the TV-guided weapon's picture, each with its frame. Drawn among the instruments, between the compass and
// the angle of attack's dial.
#pragma once

#include "scene/Overlay.h"
#include "scene/OverlayData.h"
#include "scene/RadarScreenInputs.h"
#include "scene/Views.h"

namespace reborn::sim
{
class World;
} // namespace reborn::sim

namespace reborn::scene
{

// The heading-up map the screen draws on (the original's RadarMap): the world's x and z around the centre turned onto
// the box, the scale by the zoom. Open for its test against the original's own routine.
struct RadarScreenMap
{
    int16_t xFromX = 0;
    int16_t yFromX = 0;
    int16_t xFromZ = 0;
    int16_t yFromZ = 0;
    int32_t centreX = 0;
    int32_t centreZ = 0;

    // The point's place from the box's middle: the offsets >> 9 cut to 16 bits, each product a 14-bit fraction and
    // the sums 16-bit (`out` takes the column and the row).
    void toScreen(int16_t* out, const core::fixed::Vector3i& at) const;
};

// RadarMap::setup: the turn of the heading with its low 6 bits cleared and the scale 0x3E << zoom; the centre the
// player, moved scale << 7 forward when the map is centred ahead of him.
RadarScreenMap setupMap(const RadarScreenInputs& in, int32_t zoom, bool ahead, const core::fixed::TrigTables& trig);

// The zoom clamped as the screen's drawing clamps it: within 3..8, and within 4..8 in НАВ.
int32_t clampedRadarZoom(int32_t zoom, int32_t masterMode);

// The zoom the keys hold, clamped as the screen's drawing clamps it: within 3..8, and within 4..8 in НАВ. Called for
// every picture that draws the screen, before its inputs are read.
void clampRadarZoom(sim::World& world);

// What the screen reads, from the world.
RadarScreenInputs radarScreenInputs(const sim::World& world, const OverlayData& data);

// The screen's drawing, at the list's view centre (the screen's place; the caller sets it and the clip back).
void drawRadarScreen(OverlayList& list, const OverlayData& data, const RadarScreenInputs& in, RadarScreenState& state,
                     const core::fixed::TrigTables& trig);

// The camera the screen's drawing placed, as a renderer's view: its pose, its rectangle and its corners.
ViewCamera radarScreenView(const RadarScreenCamera& screen);

} // namespace reborn::scene
