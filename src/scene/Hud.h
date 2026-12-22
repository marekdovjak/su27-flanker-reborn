// The HUD (.claude/docs/scene.md "The HUD"): the original's head-up display drawn into the overlay as its HUD draws
// it from hsu27hud.dat: the navigation mode's elements (the mode's name, the heading tape, the speed, the altitude or
// the height above the ground, the pitch line, the aircraft symbol turned by the bank, the fixed symbols, the
// waypoint's circle and distance, the route's speed and altitude, the landing's scale and cross), the other master
// modes' with the fire control (HudModes.cpp), the letters, the cross near the ground; nothing with the HUD's failure.
#pragma once

#include "core/FixedMath.h"
#include "core/Types.h"
#include "data/HudLayout.h"
#include "scene/HudInputs.h"
#include "scene/Overlay.h"

#include <span>

namespace reborn::scene
{

class OverlayData;

// The HUD's place on the cockpit's picture and its box around it (the original's code sets them).
inline constexpr int16_t kHudCentreX = 0x13F;
inline constexpr int16_t kHelmetCentreX = 0x140; // the helmet's sight looking ahead (at the HUD's height)
inline constexpr int16_t kHudBoxLeft = -0x7F;
inline constexpr int16_t kHudBoxTop = -0x7F;
inline constexpr int16_t kHudBoxRight = 0x7F;
inline constexpr int16_t kHudBoxBottom = 0x74;

// The failure that leaves the HUD dark, the cockpit's flag of the ground's nearness, the HUD's symbols (the fire
// control's and the navigation's words).
inline constexpr uint32_t kHudFailure = 0x2000;
inline constexpr uint32_t kHelmetFailure = 0x400;
inline constexpr uint16_t kHudNearGround = 0x2000;
enum HudSymbol : uint32_t
{
    kHudWaypoint = 0x2,       // the waypoint's circle (navigation)
    kHudLaunch = 0x10,        // ПР
    kHudRangeReadout = 0x80,  // the time of flight
    kHudBreakAway = 0x100,    // ОТВ
    kHudLetterS = 0x800,      // С
    kHudLaunchBlink = 0x1000, // ПР blinking while the weapon can fire
    kHudRouteData = 0x8000,   // the route's speed and altitude (navigation)
};

// The attitude the HUD's world-bound parts are drawn at, in the HUD's own units at a sub-unit precision: the heading,
// the pitch and the bank (14-bit angles, 0x4000 a turn), the director's bank and pitch (the waypoint's circle).
struct HudAttitude
{
    float heading = 0.0f;
    float pitch = 0.0f;
    float bank = 0.0f;
    float directorBank = 0.0f;
    float directorPitch = 0.0f;
};

// A step's attitude: the inputs' angles as they are.
HudAttitude hudAttitude(const HudInputs& in);

// The HUD's parts that lie on the world (the waypoint's circle, the heading tape, the aircraft symbol, the pitch line
// and its number) drawn again into `out` at the attitude, at sub-pixel places, each part as the record says it was
// drawn (its drawing state, its items tagged with its part); the numbers (the pitch line's) are the record's. The
// aircraft symbol is turned exactly (the original's copy below 0x2D of bank is not kept) and drawn as one line of its
// width per pair of points. `out` is not begun: the parts are added to it.
void drawHudWorld(OverlayList& out, const OverlayData& data, const HudRecord& hud, const HudAttitude& attitude);

// The HUD into the list at the cockpit's view centre (the list's centre is the cockpit picture's offset): the view
// moved to the HUD's centre and clipped to its box, the HUD's colour, its parts in the original's order.
void drawHud(OverlayList& list, const OverlayData& data, const HudInputs& in, const core::fixed::TrigTables& trig);

// The helmet's sight (the master mode ШЛЕМ outside the gun mode, without its failure), drawn after the cockpit's items
// at the cockpit picture's offset: the helmet's glyph where the pilot looks, blinking while the weapon can fire, and a
// cross round it with a target held (blinking with ПР).
void drawHelmetSight(OverlayList& list, const OverlayData& data, const HudInputs& in);

// A tape (the heading's) at its place: the view centre moved there, the clip narrowed to the tape's box; when any
// of it shows, its frame, its ticks slid by the value's part of a step, and its labels each side of the value's step.
void drawTape(OverlayList& list, const OverlayData& data, const data::HudPlace& place, const data::HudTapeRecord& tape,
              int32_t value);

// Whether the HUD's box meets the clip around the view centre (the original's item test; the sums in 16 bits).
bool hudInView(int16_t centreX, int16_t centreY, const OverlayClip& clip);

// The original's turn of points (x, y pairs) by an angle with the screen's aspect: below 0x2D either way a copy;
// else x' = (x cos >> 14) - (y sinA >> 14), y' = (x sinB >> 14) + (y cos >> 14), sinA and sinB the sine scaled by
// a / b and b / a, each term cut to 16 bits. A count of 0 or less turns nothing.
void rotatePoints(std::span<int16_t> out, std::span<const int16_t> in, int32_t count, int32_t angle, int16_t aspectA,
                  int16_t aspectB, const core::fixed::TrigTables& trig);

// The heading tape's label (the original's): the value's tens, brought into 0..36 (36 kept, a slip), in the format.
size_t headingLabel(std::span<char> out, std::string_view format, int32_t value);

} // namespace reborn::scene
