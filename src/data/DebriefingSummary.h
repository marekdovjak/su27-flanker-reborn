// A flight's debriefing put together for a person (.claude/docs/debriefing.md "The summary"): how it ended for the
// player, the player's weapons, each side's losses, the course in time. Made of the events of debrf.tmp and of what the
// flight kept beside them (FlightNotes; without them as much as the events say). Reads and counts only; the words are
// the menu's. Portable.
#pragma once

#include "core/Types.h"
#include "data/Debriefing.h"
#include "data/EditorTables.h"
#include "data/FlightNotes.h"

#include <array>
#include <cstddef>
#include <span>

namespace reborn::data
{

// What an object counts as among the losses.
enum class DebriefingGroup : uint8_t
{
    Aircraft,
    GroundUnits,
    Ships,
    Objects,
    Weapon, // a missile or a bomb met by another: no loss
};
inline constexpr size_t kDebriefingLossGroups = 4;
inline constexpr size_t kDebriefingSides = 8;

struct DebriefingObject
{
    uint16_t id = 0; // 0: it has none
    uint16_t kind = 0;
    uint8_t side = 0;
    DebriefingGroup group = DebriefingGroup::Objects;
    bool player = false;
    bool known = false; // false: nobody (the rest says nothing)
};

struct DebriefingCount
{
    DebriefingObject object; // one of them
    uint32_t count = 0;
    bool alone = false; // a player's aircraft: no other is counted with it
};

// A few kinds of objects with their numbers; more kinds than the room are counted.
template <size_t kRoom>
struct DebriefingCounts
{
    std::array<DebriefingCount, kRoom> kinds{};
    size_t size = 0;
    uint32_t others = 0;

    // Objects are told apart by their kind and side, aircraft of a player by their id too.
    void add(const DebriefingObject& object, bool named)
    {
        const bool alone = named || object.player;

        for (size_t i = 0; i < size; ++i)
        {
            const DebriefingObject& one = kinds[i].object;

            if (one.kind == object.kind && one.side == object.side && one.group == object.group &&
                kinds[i].alone == alone && (!alone || one.id == object.id))
            {
                ++kinds[i].count;
                return;
            }
        }

        if (size < kRoom)
        {
            kinds[size++] = {object, 1, alone};
        }
        else
        {
            ++others;
        }
    }
};

// The player's weapons of one type.
struct DebriefingWeapon
{
    uint16_t kind = 0;
    bool shell = false; // the gun's rounds and the rockets
    uint32_t fired = 0;
    uint32_t hit = 0;              // of them: did damage to something
    DebriefingCounts<6> destroyed; // by them
};

struct DebriefingLoss
{
    uint32_t destroyed = 0;
    uint32_t damaged = 0; // and not destroyed later
};

// How the flight ended for the player.
enum class DebriefingEnd : uint8_t
{
    Unknown,     // no notes, and no event tells
    InTheAir,    // the flight was left there
    OnTheGround, // it never took off
    Landed,
    Ejected,
    Crashed, // `by`, when known: what had hit it last before
    ShotDown,
    OwnWeapon, // destroyed by a weapon of its own
    Blast,     // destroyed by another aircraft's explosion (`by`)
};

struct DebriefingLine
{
    enum class What : uint8_t
    {
        Fired,
        Crashed, // `who`, by no weapon
        TookOff,
        Landed,
        Ejected,
    };
    uint32_t clock = 0;
    What what = What::Fired;
    DebriefingObject who;
    // Fired:
    uint16_t weapon = 0; // its kind
    uint16_t weaponClass = 0;
    uint32_t count = 0;
    DebriefingObject aimed;   // what a guided one was let go at, when that is known
    DebriefingCounts<4> whom; // what they hit
    uint32_t destroyed = 0;   // of those
    uint32_t damaged = 0;
    uint32_t stopped = 0;   // weapons destroyed in the air by another weapon
    uint32_t going = 0;     // weapons neither ended nor gone yet
    uint32_t lastClock = 0; // of its last launch
};

class DebriefingSummary
{
public:
    static constexpr size_t kMaxLines = 4096;
    static constexpr size_t kMaxVictims = 8192;
    static constexpr size_t kMaxWeapons = 24;
    // Weapons but guided ones let go by one within this time after each other are one line; guided ones that did
    // nothing at the same target within the longer one.
    static constexpr uint32_t kBurst = 3 * 16;
    static constexpr uint32_t kSalvo = 60 * 16;

    // `notes`, `kinds` (the names' table of the player's file, for what a kind is): null when there are none. The
    // events and the notes are read here only.
    // Some megabytes of room: made on the heap.
    void make(std::span<const DebriefingEvent> events, const FlightNotes* notes, const EditorObjectTable* kinds);

    DebriefingEnd end() const
    {
        return end_;
    }

    uint32_t endClock() const // of that end; 0: the flight's
    {
        return endClock_;
    }

    bool ejected() const
    {
        return ejected_;
    }

    // With ShotDown, OwnWeapon, Crashed (0: nothing had hit it): the weapon's kind and who fired it.
    uint16_t byWeapon() const
    {
        return byWeapon_;
    }

    uint16_t byWeaponClass() const
    {
        return byWeaponClass_;
    }

    const DebriefingObject& by() const
    {
        return by_;
    }

    // The side the player flew for; 0: no event has the player.
    uint8_t playerSide() const
    {
        return playerSide_;
    }

    std::span<const DebriefingWeapon> weapons() const
    {
        return std::span<const DebriefingWeapon>(weapons_).first(weaponCount_);
    }

    const DebriefingLoss& loss(size_t side, DebriefingGroup group) const
    {
        return losses_[side][static_cast<size_t>(group)];
    }

    // The mission's marked targets that are this side's: how many (0 without notes) and their losses, which are among
    // the others' too.
    uint32_t marked(size_t side) const
    {
        return marked_[side];
    }

    const DebriefingLoss& markedLoss(size_t side) const
    {
        return markedLosses_[side];
    }

    std::span<const DebriefingLine> lines() const
    {
        return std::span<const DebriefingLine>(lines_).first(lineCount_);
    }

    // What found no room in the lists above.
    uint32_t leftOut() const
    {
        return leftOut_;
    }

private:
    static constexpr size_t kIds = 65536;
    static constexpr uint16_t kNo = 0xFFFF;

    struct Victim
    {
        DebriefingObject object;
        int32_t x = 0; // as precise as the map's own places
        int32_t z = 0;
        bool placed = false; // x and z are known
        bool marked = false;
        bool destroyed = false;
        // The last lines that hit it, so that each counts it once however often it hits it.
        std::array<uint16_t, 4> lines{kNo, kNo, kNo, kNo};
        std::array<bool, 4> destroyedBy{};
        uint8_t nextLine = 0;
    };

    // What is known of an id.
    struct Known
    {
        DebriefingObject object;
        uint16_t line = kNo;   // of a weapon or a crash
        uint16_t victim = kNo; // its place among the victims
        uint16_t weapon = kNo; // the player's: its place among the weapons
        uint16_t objectClass = 0;
        bool didHit = false; // a weapon that did damage already
        bool ended = false;
        uint32_t order = 0; // when it came, among all: 0 never
    };

    // What an id stands for. The ids go round in a long flight (12 bits, and the original gives one again whether
    // its object is still there or not), so a released object may come with the id of an aircraft still flying:
    // the two are kept apart, the released objects in a table of their own.
    Known& known(uint16_t id, bool released)
    {
        return released ? released_[id] : known_[id];
    }

    // The one of an id that did something to another: of the two, the one that came later.
    Known& doer(uint16_t id)
    {
        return released_[id].order > known_[id].order ? released_[id] : known_[id];
    }

    DebriefingObject objectOf(const DebriefingEvent& event) const;
    DebriefingGroup groupOf(uint16_t objectClass, uint16_t kind) const;
    void fired(const DebriefingEvent& event, const FlightNotes::Aim* aim);
    uint16_t lineOfShot(const DebriefingEvent& event, const DebriefingObject& shooter, bool guided) const;
    void wentOff(const DebriefingEvent& event);
    void crashed(const DebriefingObject& object, uint32_t clock);
    void hit(const DebriefingEvent& event, const FlightNotes::GroundHit* place);
    void hitPlayer(const DebriefingEvent& event, bool destroyed);
    void hitOnLine(uint16_t line, Victim& victim, bool destroyed);
    uint16_t addLine(uint32_t clock, DebriefingLine::What what, const DebriefingObject& who);
    uint16_t victimOf(const DebriefingObject& object, const FlightNotes::GroundHit* place);

    bool named(uint16_t id) const
    {
        return notes_ != nullptr && !notes_->nameOf(id).empty();
    }

    void readNotes(const FlightNotes& notes);
    void joinSalvos();
    void sortLines();
    void countLosses();

    const EditorObjectTable* kinds_ = nullptr;
    const FlightNotes* notes_ = nullptr; // while make runs
    DebriefingEnd end_ = DebriefingEnd::Unknown;
    uint32_t endClock_ = 0;
    bool ejected_ = false;
    uint16_t byWeapon_ = 0;
    uint16_t byWeaponClass_ = 0;
    DebriefingObject by_;
    uint32_t byClock_ = 0;
    uint8_t playerSide_ = 0;
    std::array<DebriefingWeapon, kMaxWeapons> weapons_{};
    size_t weaponCount_ = 0;
    std::array<std::array<DebriefingLoss, kDebriefingLossGroups>, kDebriefingSides> losses_{};
    std::array<uint32_t, kDebriefingSides> marked_{};
    std::array<DebriefingLoss, kDebriefingSides> markedLosses_{};
    std::array<DebriefingLine, kMaxLines> lines_;
    size_t lineCount_ = 0;
    std::array<Victim, kMaxVictims> victims_;
    size_t victimCount_ = 0;
    std::array<Known, kIds> known_;    // the aircraft, the ground objects and units
    std::array<Known, kIds> released_; // the released objects
    uint32_t came_ = 0;
    uint32_t leftOut_ = 0;
};

} // namespace reborn::data
