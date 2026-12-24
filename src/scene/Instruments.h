// The cockpit's instruments (.claude/docs/scene.md "The instruments"): the dials with their needles, the attitude ball,
// the HSI, the variometer, the compass, the counters, the bars and the lamps on the cockpit's pictures, and the
// readouts beside the front while the pilot looks far off it; each at its place from the cockpit picture's offset, in
// the original's order, the radar screen among them (scene/RadarScreen.h).
#pragma once

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "scene/InstrumentInputs.h"
#include "scene/Overlay.h"
#include "scene/OverlayData.h"

namespace reborn::sim
{
class World;
} // namespace reborn::sim

namespace reborn::scene
{

// What the instruments read, from the world (the player's aircraft, the keys' master mode).
InstrumentInputs instrumentInputs(const sim::World& world, const OverlayData& data);

// The flight path's angle off the aircraft's nose, across (the HSI's drift): of the path's step in the aircraft's axes;
// 0 while it moves along its nose by less than 0x15.
int32_t driftAngle(const core::fixed::Axes& axes, const core::fixed::Vector3s& step,
                   const core::fixed::TrigTables& trig);

// The instruments that show around the list's view centre (the cockpit picture's offset) within its clip: each whose
// box meets it (the readouts and the lamps always); with a padlock only the readouts and the compass.
void chooseInstruments(const OverlayState& state, bool padlock, InstrumentState& instruments);

// The rear-view mirrors that show around the list's view centre within its clip (scene.md "The mirrors"): with the
// flight's option, each whose file was read and whose box meets the clip, a padlock or not; each keeps the time of
// day's light, sun and flags of this choice.
void chooseMirrors(const OverlayState& state, const sim::World& world, InstrumentState& instruments);
// The mirrors shown again in another clip (a renderer's wider one), at the places the last choice kept.
void showMirrorsIn(const OverlayState& state, InstrumentState& instruments);

// Whether the slip balls move on by this drawing (the picture's) or stay (the same picture drawn again).
enum class SlipBalls : uint8_t
{
    Move,
    Stay,
};

// The instruments that show, into the list at its view centre (kept). `tape`: the attitude ball's picture in the
// cockpit's light (empty: not drawn); `lookAway`: the readouts are asked for.
void drawInstruments(OverlayList& list, const OverlayData& data, std::span<const uint8_t> tape,
                     const InstrumentInputs& in, bool lookAway, const core::fixed::TrigTables& trig, SlipBalls balls,
                     InstrumentState& instruments);

// A slip ball's place moved on by a picture towards the slip (kept within 0x222): the variometer's by a sixteenth of
// the way; the attitude ball's the same, and at once the last of it from above (as the original's).
int32_t nextClimbSlip(int32_t place, int32_t slip);
int32_t nextAttitudeSlip(int32_t place, int32_t slip);

} // namespace reborn::scene
