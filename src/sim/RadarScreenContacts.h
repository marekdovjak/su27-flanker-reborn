// The contacts the cockpit's radar screen shows (.claude/docs/scene.md "The radar screen"): the fire control's own
// contacts (or its target) and the side's reported ones, taken again by the radar's search step and by a picture whose
// own clock has run out. Nothing of the simulation reads them; they are kept here because the search step writes them,
// as the original's.
#pragma once

#include "core/Pose.h"
#include "core/Types.h"

#include <array>

namespace reborn::sim
{

class World;

// One contact of the screen: the object's id, where it was, its heading and the marks the glyph and the own side's
// letter come from (ContactMark, `SideContacts.h`; the fire control's entries carry 0xD or 0xE).
struct RadarScreenContact
{
    uint16_t id = 0;
    core::fixed::Vector3i position{};
    int16_t heading = 0;
    int16_t marks = 0;
};

struct RadarScreenContacts
{
    static constexpr size_t kEntries = 30;
    static constexpr uint32_t kPeriod = 0x48;        // the steps until the next drawing takes them again
    static constexpr int32_t kReported = 0x493E00;   // a reported contact farther than this is left out

    // Taken again (the original's RadarScreen::updateContacts, called by the radar's search step and by a drawing
    // whose clock has run out): the next one due in kPeriod steps; while the radar or the EOS searches the fire
    // control's contacts and its current one, otherwise its target alone if it has one; then the side's reported
    // contacts within kReported that are neither the player nor listed already, up to kEntries.
    // The original's slips, kept: a reported contact is counted off the table's own count before the player and the
    // distance are tested, and its report's marks become the entry's.
    void update(World& world);
    // What the choice of the cockpit's items does (the screen's isVisible): the next drawing takes them again.
    void seen(World& world);
    // Whether a drawing now would take them again.
    bool due(const World& world) const;
    // A picture's part of it, at every picture of a flight, drawn or not, before the screen is drawn. `chosen`: the
    // cockpit's items were chosen at this picture with the screen among them. `drawn`: the screen is drawn at it; when
    // its drawing shows the map with the contacts (the four air-to-air master modes, the screen not failed) and the
    // clock has run out, they are taken again.
    void picture(World& world, bool chosen, bool drawn);

    int32_t count = 0;
    int32_t current = 0; // the fire control's current contact, when the contacts came from it; else 0
    uint32_t clock = 0;  // the simulation's clock at which they are taken again
    std::array<RadarScreenContact, kEntries> entries{};
};

} // namespace reborn::sim
