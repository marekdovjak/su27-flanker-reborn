// The debriefing (debrf.tmp), the file the original leaves after a flight for its menu's debriefing screen: the
// mission's head and title, then what happened in the flight as a list of events of 16 bytes; written and read
// (.claude/docs/debriefing.md "The file").
#pragma once

#include "core/Types.h"
#include "data/Mission.h"
#include "data/Trace.h"

#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::data
{

// What an event tells (DebriefingEvent::what): bits.
enum DebriefingWhat : uint16_t
{
    kDebriefHit = 0x1,          // the object a weapon went off on
    kDebriefHitAround = 0x2,    // a ground object within an explosion's reach
    kDebriefWithId = 0x4,       // the event holds the object's id
    kDebriefDamaged = 0x8,      // damaged and left with health; the event's value: what did it
    kDebriefHitWreck = 0x10,    // hit without any health left
    kDebriefDestroyed = 0x20,   // destroyed; the value: what did it
    kDebriefAdded = 0x40,       // it came into the world; the value: its flight's leader, or who fired it
    kDebriefRemoved = 0x80,     // a target left the world alive
    kDebriefExploded = 0x100,   // it went off
    kDebriefMarked = 0x200,     // (with 0x2) a target the mission marks
    kDebriefTargetKind = 0x400, // (with 0x2) of a kind that is a target, not marked
};

// What an object is (DebriefingEvent::objectClass): the original's class numbers.
enum DebriefingClass : uint16_t
{
    kDebriefObject = 0x3000,
    kDebriefGroundObject = 0x3001,
    kDebriefRemoteAircraft = 0x3002, // another computer's aircraft in a network game
    kDebriefRemoteUnit = 0x3003,     // and its ground unit
    kDebriefPlayer = 0x3005,
    kDebriefAiAircraft = 0x3006,
    kDebriefMissile = 0x3007,
    kDebriefBomb = 0x3008,
    kDebriefLauncher = 0x3009,
    kDebriefCombatUnit = 0x300A,
    kDebriefSamSite = 0x300B,
    kDebriefPlume = 0x300D,
    kDebriefTrail = 0x300E,
    kDebriefShell = 0x300F,
    kDebriefEffect = 0x3010,
    kDebriefTrackRadar = 0x3011,
    kDebriefLauncherRadar = 0x3012,
    kDebriefSearchRadar = 0x3013,
    kDebriefSearchTrackRadar = 0x3014,
    kDebriefEarlyWarningRadar = 0x3015,
    kDebriefDroppedStore = 0x3016,
    kDebriefEjectionSeat = 0x3017,
};

#pragma pack(push, 1)

struct REBORN_PACKED DebriefingEvent
{
    uint32_t clock; // when, in the simulation's 1/16 s steps (the player's coming: 0)
    uint16_t what;  // DebriefingWhat bits
    uint16_t side;
    uint16_t objectClass; // DebriefingClass
    uint16_t kind;        // the object's kind
    uint16_t id;          // its id with kDebriefWithId, else 0
    uint16_t value;       // an id by `what`, else 0
};

#pragma pack(pop)

static_assert(sizeof(DebriefingEvent) == 0x10);
static_assert(offsetof(DebriefingEvent, what) == 0x4);
static_assert(offsetof(DebriefingEvent, side) == 0x6);
static_assert(offsetof(DebriefingEvent, objectClass) == 0x8);
static_assert(offsetof(DebriefingEvent, kind) == 0xA);
static_assert(offsetof(DebriefingEvent, id) == 0xC);
static_assert(offsetof(DebriefingEvent, value) == 0xE);

// The whole file into the sink: false when a write failed.
bool writeDebriefing(TraceSink& sink, const MissionHeadRecord& head, std::string_view title,
                     std::span<const DebriefingEvent> events);

// A debriefing read in place (the bytes must live while it is used).
class DebriefingReader
{
public:
    // False for a file that is not one, or cut short. The bytes after the events' length are not looked at: the
    // original writes over its last debriefing and never shortens it.
    bool open(std::span<const uint8_t> file);

    const MissionHeadRecord& head() const
    {
        return head_;
    }

    std::string_view title() const
    {
        return title_;
    }

    size_t eventCount() const
    {
        return events_.size() / sizeof(DebriefingEvent);
    }

    DebriefingEvent event(size_t index) const;

    // The file's bytes up to its events' end.
    size_t size() const
    {
        return size_;
    }

private:
    MissionHeadRecord head_{};
    std::string_view title_;
    std::span<const uint8_t> events_;
    size_t size_ = 0;
};

} // namespace reborn::data
