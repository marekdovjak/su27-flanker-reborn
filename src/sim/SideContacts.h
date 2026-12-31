// The sides' contacts (.claude/docs/sim.md "The sides' contacts"): a table per side of the aircraft and objects its
// sensors reported (an early-warning radar's search, later the AWACS and the network), each with where and when it
// was last seen; its event every 0xA8 steps drops the entries not seen since.
#pragma once

#include "core/Pose.h"
#include "sim/Events.h"

#include <array>
#include <cstddef>

namespace reborn::sim
{

class SimObject;
struct SideContacts;

// What a report says of an object (SideContact::marks; the radar screen takes them as its contact's mark).
enum ContactMark : uint16_t
{
    kContactOtherSide = 0x1,   // an aircraft of another side than the reporting one's
    kContactOwnSide = 0x2,     // an aircraft of the reporting side
    kContactFireControl = 0x4, // the fire control's own contacts (M6c)
    kContactGlyphMask = 0x7,   // the radar screen's glyph of a contact: (marks & 7) + 1 in tv.dat
    kContactHeading = 0x8,     // with a heading (every reporter sets it)
};

struct SideContact
{
    uint16_t id = 0;   // 0: a free entry
    uint32_t seen = 0; // the clock of its last report
    core::fixed::Vector3i position{};
    uint16_t marks = 0; // ContactMark
    uint16_t heading = 0;
};

// The table's event: every 0xA8 steps (or sooner, when its oldest entry is due) the entries not reported for 0xA8
// steps are dropped; a refreshed table (a network client's) takes its objects' places instead.
class SideContactsEvent final : public Event
{
public:
    uint32_t run(World& world) override;

    EventType type() const override
    {
        return EventType::SideContacts;
    }

    SideContacts* table = nullptr;
};

struct SideContacts
{
    static constexpr size_t kEntries = 40;
    static constexpr uint8_t kRefreshed = 0x80; // the side's flag: refreshed from the objects (a network client's)
    static constexpr uint32_t kAge = 0xA8;      // an entry not reported for so many steps is dropped
    static constexpr int32_t kNearAircraft = 4800000; // an early-warning radar marks an aircraft nearer than this

    // The object seen now (SideContacts_report): its entry gets the clock, its place, the marks added and, with
    // kContactHeading, its heading; a new object the first free entry (a full table leaves it out). The object is
    // marked as known to the side.
    void report(World& world, SimObject& object, uint16_t marks);

    bool made = false;
    uint8_t side = 0;  // with kRefreshed
    int32_t count = 0; // entries in use
    std::array<SideContact, kEntries> entries{};
    SideContactsEvent event;
};

// The tables of the eight sides' places (the original's; the sides above 4 never have one).
class SideContactsTables
{
public:
    static constexpr size_t kSides = 8;

    // The side's table (side & 7), or null while it has none.
    SideContacts* peek(uint8_t side);
    const SideContacts* peek(uint8_t side) const;
    // The side's table, made when it has none (SideContacts_forSide): empty, its event due in 0xA8 steps.
    SideContacts& forSide(World& world, uint8_t side);

private:
    std::array<SideContacts, kSides> tables_{};
};

// An object's heading for a report: the arctangent of (-velocity.z, velocity.x), 14 bits.
uint16_t contactHeading(const World& world, const SimObject& object);

} // namespace reborn::sim
