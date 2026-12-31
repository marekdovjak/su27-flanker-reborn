// The mission and track files (*.MIS, *.TRK): the version (FM10..FM15, the extra head before it), the head, the title
// and the briefing, the records up to a length of 0 or the file's end, and in a track the mark after them that starts
// its step records (TrackSteps.h). Every record is checked against the file and the original's limits when the file is
// opened, so a damaged file is refused with its reason (.claude/docs/mission.md). Reads the bytes given whole.
#pragma once

#include "core/Types.h"

#include <array>
#include <bit>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::data
{

#pragma pack(push, 1)
// The mission's head: the 0x27 bytes after the version and the head's length word.
struct REBORN_PACKED MissionHeadRecord
{
    std::array<uint8_t, 2> unused0;   // read by nothing
    uint32_t clock;                   // the clock at the start, in 1/16 s steps (the time of day)
    uint32_t stamp;                   // the random generators' seed (a new mission: the system's time)
    uint8_t playerSide;               // the player's side (a flight group with the player sets it again)
    uint8_t bareKindFlag;             // 1: an aircraft without the stores' drag gets kind 0xFF
    uint8_t minSkill;                 // the lowest pilot and unit skill
    uint8_t maxSkill;                 // the highest
    uint8_t options;                  // MissionOption bits
    std::array<uint8_t, 23> unused15; // read by nothing (copied whole into a saved mission)
    uint8_t damageLevel;              // 0..3 (more is 3): the player's strengths shifted left by it
};

// Record 1, a flight group: these 20 bytes, `extraCount` 32-bit values, `waypoints` waypoints and, from FM15 on, the
// starting waypoint (16 bits).
struct REBORN_PACKED FlightGroupRecord
{
    uint8_t flags;                 // 0x40: by chance
    uint8_t number;                // set while the group spawns
    uint8_t side;                  // 0..4
    uint8_t type;                  // below 14 an aircraft type, else a Su-27's flight model with kind type + 0x141
    uint8_t countMinus1;           // the aircraft, minus 1
    uint8_t task;                  // the task's bit number
    uint8_t waypoints;             // the route's points
    uint8_t extraCount;            // the 32-bit values after the record
    std::array<uint8_t, 8> pilots; // per aircraft: 4 the player, else a skill
    int32_t startTime;             // the steps before the group comes
};

// A point of a flight group's route.
struct REBORN_PACKED WaypointRecord
{
    int32_t x;
    int32_t y;
    int32_t z;
    int16_t speed;
    int16_t kind;   // 0 a turning point, 1 take-off, 2 landing, ...
    uint16_t count; // on the first point: the aircraft
};

// Record 2, a ground or sea unit.
struct REBORN_PACKED UnitRecord
{
    uint8_t flags; // 0x40: by chance, 0x80: destroyed before the mission
    uint8_t number;
    uint8_t side; // 0..4
    uint8_t type; // a ground unit's type below 0x1E; 0xFF an object of `kind`
    int32_t x;
    int32_t y;
    int32_t z;
    int16_t heading;
    uint8_t skill;
    uint16_t kind; // for type 0xFF and a destroyed unit's wreck
};

// Record 8, a failure of the player's aircraft.
struct REBORN_PACKED FailureRecord
{
    uint16_t failures; // the systems' bits
    uint32_t time;     // the steps until it fails; 0: a random time up to `upTo`
    uint32_t upTo;
};

// Record 10, the weather: the atmosphere the player's flight model and the clouds read.
struct REBORN_PACKED WeatherRecord
{
    int16_t density;     // the air's density at sea level (0x4000 = 1)
    int16_t soundSpeed;  // the speed of sound at sea level
    int16_t fuelScale;   // the engines' fuel flow
    int16_t thrustScale; // the engines' thrust
    int16_t turbulenceLimit;
    int16_t turbulenceMid;  // the turbulence of the middle height band
    int16_t turbulenceHigh; // of the high band
    int16_t turbulenceLow;  // of the low band
    int16_t windHighX;      // the wind high up
    int16_t windHighY;
    int16_t windHighZ;
    int16_t windLowX; // the wind near the ground
    int16_t windLowY;
    int16_t windLowZ;
    std::array<uint8_t, 12> unused28;
    int32_t cloudHeight;
    std::array<uint8_t, 4> unused44;
    int16_t clouds; // 1: clouds; anything else none
    std::array<uint8_t, 2> unused50;
};

// Record 0xC, a target mark.
struct REBORN_PACKED TargetMarkRecord
{
    uint8_t mode; // an object of no side found: 1 the player's side's, else the other side's
    int32_t x;
    int32_t y;
    int32_t z;
};

// Record 0x15, a hit on the map's objects.
struct REBORN_PACKED MapHitRecord
{
    int32_t x;
    int32_t y;
    int32_t z;
    int16_t damage;
    int16_t radius;
    uint32_t clock;
};

// Record 0x16, a crater.
struct REBORN_PACKED CraterRecord
{
    uint16_t kind;
    int32_t x;
    int32_t y;
    int32_t z;
    int16_t heading;
    uint32_t clock;
};

// Record 0x1E, the callsign of the player who recorded the track.
struct REBORN_PACKED CallsignRecord
{
    std::array<char, 11> name; // up to its first 0 byte
};
#pragma pack(pop)

static_assert(sizeof(MissionHeadRecord) == 0x27);
static_assert(offsetof(MissionHeadRecord, clock) == 0x2);
static_assert(offsetof(MissionHeadRecord, stamp) == 0x6);
static_assert(offsetof(MissionHeadRecord, playerSide) == 0xA);
static_assert(offsetof(MissionHeadRecord, bareKindFlag) == 0xB);
static_assert(offsetof(MissionHeadRecord, minSkill) == 0xC);
static_assert(offsetof(MissionHeadRecord, maxSkill) == 0xD);
static_assert(offsetof(MissionHeadRecord, options) == 0xE);
static_assert(offsetof(MissionHeadRecord, unused15) == 0xF);
static_assert(offsetof(MissionHeadRecord, damageLevel) == 0x26);
static_assert(offsetof(MissionHeadRecord, unused0) == 0x0);
static_assert(sizeof(FlightGroupRecord) == 0x14);
static_assert(offsetof(FlightGroupRecord, flags) == 0x0);
static_assert(offsetof(FlightGroupRecord, number) == 0x1);
static_assert(offsetof(FlightGroupRecord, side) == 0x2);
static_assert(offsetof(FlightGroupRecord, type) == 0x3);
static_assert(offsetof(FlightGroupRecord, countMinus1) == 0x4);
static_assert(offsetof(FlightGroupRecord, task) == 0x5);
static_assert(offsetof(FlightGroupRecord, waypoints) == 0x6);
static_assert(offsetof(FlightGroupRecord, extraCount) == 0x7);
static_assert(offsetof(FlightGroupRecord, pilots) == 0x8);
static_assert(offsetof(FlightGroupRecord, startTime) == 0x10);
static_assert(sizeof(WaypointRecord) == 0x12);
static_assert(offsetof(WaypointRecord, x) == 0x0);
static_assert(offsetof(WaypointRecord, y) == 0x4);
static_assert(offsetof(WaypointRecord, z) == 0x8);
static_assert(offsetof(WaypointRecord, speed) == 0xC);
static_assert(offsetof(WaypointRecord, kind) == 0xE);
static_assert(offsetof(WaypointRecord, count) == 0x10);
static_assert(sizeof(UnitRecord) == 0x15);
static_assert(offsetof(UnitRecord, side) == 0x2);
static_assert(offsetof(UnitRecord, type) == 0x3);
static_assert(offsetof(UnitRecord, flags) == 0x0);
static_assert(offsetof(UnitRecord, number) == 0x1);
static_assert(offsetof(UnitRecord, x) == 0x4);
static_assert(offsetof(UnitRecord, y) == 0x8);
static_assert(offsetof(UnitRecord, z) == 0xC);
static_assert(offsetof(UnitRecord, heading) == 0x10);
static_assert(offsetof(UnitRecord, skill) == 0x12);
static_assert(offsetof(UnitRecord, kind) == 0x13);
static_assert(sizeof(FailureRecord) == 10);
static_assert(offsetof(FailureRecord, failures) == 0);
static_assert(offsetof(FailureRecord, time) == 2);
static_assert(offsetof(FailureRecord, upTo) == 6);
static_assert(sizeof(WeatherRecord) == 0x34);
static_assert(offsetof(WeatherRecord, density) == 0x0);
static_assert(offsetof(WeatherRecord, soundSpeed) == 0x2);
static_assert(offsetof(WeatherRecord, fuelScale) == 0x4);
static_assert(offsetof(WeatherRecord, thrustScale) == 0x6);
static_assert(offsetof(WeatherRecord, turbulenceLimit) == 0x8);
static_assert(offsetof(WeatherRecord, turbulenceMid) == 0xA);
static_assert(offsetof(WeatherRecord, turbulenceHigh) == 0xC);
static_assert(offsetof(WeatherRecord, turbulenceLow) == 0xE);
static_assert(offsetof(WeatherRecord, windHighX) == 0x10);
static_assert(offsetof(WeatherRecord, windHighY) == 0x12);
static_assert(offsetof(WeatherRecord, windHighZ) == 0x14);
static_assert(offsetof(WeatherRecord, windLowX) == 0x16);
static_assert(offsetof(WeatherRecord, windLowY) == 0x18);
static_assert(offsetof(WeatherRecord, windLowZ) == 0x1A);
static_assert(offsetof(WeatherRecord, unused28) == 0x1C);
static_assert(offsetof(WeatherRecord, cloudHeight) == 0x28);
static_assert(offsetof(WeatherRecord, unused44) == 0x2C);
static_assert(offsetof(WeatherRecord, clouds) == 0x30);
static_assert(offsetof(WeatherRecord, unused50) == 0x32);
static_assert(sizeof(TargetMarkRecord) == 13);
static_assert(offsetof(TargetMarkRecord, mode) == 0);
static_assert(offsetof(TargetMarkRecord, x) == 1);
static_assert(offsetof(TargetMarkRecord, y) == 5);
static_assert(offsetof(TargetMarkRecord, z) == 9);
static_assert(sizeof(MapHitRecord) == 20);
static_assert(offsetof(MapHitRecord, x) == 0);
static_assert(offsetof(MapHitRecord, y) == 4);
static_assert(offsetof(MapHitRecord, z) == 8);
static_assert(offsetof(MapHitRecord, damage) == 12);
static_assert(offsetof(MapHitRecord, radius) == 14);
static_assert(offsetof(MapHitRecord, clock) == 16);
static_assert(sizeof(CraterRecord) == 20);
static_assert(offsetof(CraterRecord, kind) == 0);
static_assert(offsetof(CraterRecord, x) == 2);
static_assert(offsetof(CraterRecord, y) == 6);
static_assert(offsetof(CraterRecord, z) == 10);
static_assert(offsetof(CraterRecord, heading) == 14);
static_assert(offsetof(CraterRecord, clock) == 16);
static_assert(sizeof(CallsignRecord) == 11);
static_assert(offsetof(CallsignRecord, name) == 0);

// The versions, in the original's order (it compares them as 32-bit numbers: FM10 < FM11 < FM12 < FM15).
enum class MissionVersion : uint8_t
{
    FM10,
    FM11,
    FM12,
    FM15,
};

std::string_view missionVersionText(MissionVersion version);

// How the original was asked to read the file: a track played (its own version) or a mission flown live (read as
// FM15 whatever the file's version, so an older file's flight groups take a starting waypoint from the 2 bytes after
// their record).
enum class MissionStart : uint8_t
{
    Play,
    Fly,
};

// The head's options (MissionHeadRecord::options).
enum MissionOption : uint8_t
{
    kOptionLenientTouchdown = 0x1,
    kOptionNoViewKeys = 0x2,
    kOptionFlyOn = 0x4,
    kOptionMapShowsAll = 0x8,
};

// The record types the original reads; any other is walked past.
enum class MissionRecordType : int16_t
{
    FlightGroup = 0x1,
    Unit = 0x2,
    Failure = 0x8,
    Weather = 0xA,
    TargetMark = 0xC,
    MapHit = 0x15,
    Crater = 0x16,
    Callsign = 0x1E,
};

// This program's own record in a track recorded with the original's bugs fixed (Corrections.h): their bits, 32
// of them. The original walks past a type it does not know, and so does every reader of the records here but a track
// played. Not among MissionRecordType's, which the original reads.
inline constexpr int16_t kCorrectionsRecord = 0x4352;

// This program's own record in a track of a flight flown with an object detail of its own, not the game's su27.ini
// (data.md "The settings": the map's objects the simulation keeps): one byte, 0 to 3. Walked past as the
// corrections' record is. A track without it is played with the game's own detail, as the original plays it.
inline constexpr int16_t kObjectDetailRecord = 0x4F44;
// "The game's own" where a flight's object detail is named.
inline constexpr int32_t kGameObjectDetail = -1;

// How the records ended.
enum class MissionRecordsEnd : uint8_t
{
    Zero,    // a length of 0 (a track's mark may follow)
    FileEnd, // the file ended where the next length would be
    PastEnd, // a record of a type the original walks past ran past the file's end: what follows is not read
};

enum class MissionError : uint8_t
{
    None,
    NoVersion,         // fewer than 4 bytes
    NetworkGame,       // F=12, a recorded network game, opened to be flown as a mission: it is only played
    UnknownVersion,    // not FM10, FM11, FM12 or FM15
    ExtraHeadCutShort, // the extra head (.mit) ends before its name and the version after it
    HeadCutShort,      // the head's length or its 0x27 bytes past the end
    TextCutShort,      // the title or the briefing past the end
    RecordCutShort,    // a record's length or type past the end, or a record the original reads ends past it
    RecordSize,        // a record the original reads is not as long as it reads (a length of 1 included)
    GroupSide,         // a flight group's side above 4 (the original's fatal error 6)
    GroupType,         // its type above 0x27 (fatal error 6)
    GroupWaypoints,    // more than 32 waypoints (fatal error 6)
    GroupExtras,       // more than 12 extra values (fatal error 6)
    GroupAircraft,     // more than 8 aircraft: the original reads past its record's 8 pilots
    UnitSide,          // a unit's side above 4 (fatal error 6)
};

// The error in words, for a message.
std::string_view missionErrorText(MissionError error);

// What the game refuses of a flight group: its side, type, waypoints, extra values and aircraft past their limits.
MissionError checkFlightGroup(const FlightGroupRecord& group);

// A flight group: its record, the extra values, the route and the starting waypoint.
struct MissionFlightGroup
{
    FlightGroupRecord group{};
    std::array<uint32_t, 12> extra{}; // the first group.extraCount are the file's
    std::span<const uint8_t> route;   // group.waypoints records
    uint16_t startWaypoint = 1;       // read from FM15 on (also for an older file flown); else 1

    uint8_t aircraft() const
    {
        return static_cast<uint8_t>(group.countMinus1 + 1);
    }

    WaypointRecord waypoint(size_t index) const; // index < group.waypoints
};

// A record as it lies in the file.
struct MissionRecord
{
    size_t offset = 0;   // of its length word in the file
    uint16_t length = 0; // the type and the body (the length word not counted)
    int16_t type = 0;
    std::span<const uint8_t> body;  // the bytes after the type; a flight group of an older size read as FM15 2 more
    std::span<const uint8_t> whole; // the type and the body as they lie in the file: `length` bytes (a track copies it)
    MissionVersion readAs = MissionVersion::FM10; // as the mission was opened

    bool is(MissionRecordType recordType) const
    {
        return type == static_cast<int16_t>(recordType);
    }

    // The body as a record of fixed size (the type's own: open checked it).
    template <typename Record>
    Record as() const
    {
        std::array<uint8_t, sizeof(Record)> plain;

        for (size_t i = 0; i < plain.size(); ++i)
        {
            plain[i] = body[i];
        }

        return std::bit_cast<Record>(plain);
    }

    // A flight group's parts (is(FlightGroup)).
    MissionFlightGroup flightGroup() const;
    // The callsign up to its first 0 byte (is(Callsign)).
    std::string_view callsign() const;
};

class MissionRecordCursor
{
public:
    // The next record; false after the last.
    bool next(MissionRecord& record);

private:
    friend class Mission;
    std::span<const uint8_t> file_;
    size_t offset_ = 0;
    uint32_t left_ = 0;
    MissionVersion version_ = MissionVersion::FM10;
    MissionVersion readAs_ = MissionVersion::FM10;
};

class Mission
{
public:
    static constexpr size_t kHeadSize = sizeof(MissionHeadRecord);
    static constexpr size_t kMaxTitle = 0x80;     // the title's characters the original keeps
    static constexpr size_t kMaxBriefing = 16000; // the briefing's
    static constexpr uint8_t kMaxSide = 4;
    static constexpr uint8_t kMaxGroupType = 0x27;
    static constexpr uint8_t kMaxWaypoints = 0x20;
    static constexpr uint8_t kMaxExtras = 12;
    static constexpr uint8_t kMaxAircraft = 8;
    static constexpr uint16_t kTrackMark = 0xD; // after a track's records: its step records follow

    // The file in the bytes, every record checked; on an error badOffset() is the byte where the faulty part starts.
    // The bytes must live while the mission is used.
    MissionError open(std::span<const uint8_t> file, MissionStart start);

    MissionVersion version() const
    {
        return version_;
    }

    // The version the records are read as: the file's, or FM15 for a mission flown.
    MissionVersion readAs() const
    {
        return readAs_;
    }

    // A recorded network game (F=12), and the player who recorded it: 0 the host.
    bool isNetworkGame() const
    {
        return isNetworkGame_;
    }

    int32_t networkPlayer() const
    {
        return networkPlayer_;
    }

    // The extra head's name (.mit), empty without one.
    std::string_view extraHead() const
    {
        return extraHead_;
    }

    const MissionHeadRecord& head() const
    {
        return head_;
    }

    // As the original keeps them: up to the first 0 byte, the title at most 128 characters, the briefing 16,000.
    std::string_view title() const
    {
        return title_;
    }

    std::string_view briefing() const
    {
        return briefing_;
    }

    uint32_t recordCount() const
    {
        return recordCount_;
    }

    MissionRecordCursor records() const;

    MissionRecordsEnd recordsEnd() const
    {
        return recordsEnd_;
    }

    // What lies in the file behind the length of 0 that ends the records: nothing, a track's mark and steps, or what a
    // longer file it was saved over left there. Empty when the records end otherwise.
    std::span<const uint8_t> afterRecords() const
    {
        return afterRecords_;
    }

    // A track: the mark followed the records' 0 length; its step records start at stepsOffset().
    bool isTrack() const
    {
        return isTrack_;
    }

    size_t stepsOffset() const
    {
        return stepsOffset_;
    }

    size_t badOffset() const
    {
        return badOffset_;
    }

private:
    // Clears the mission and keeps the offset of the error.
    MissionError fail(MissionError error, size_t offset);

    std::span<const uint8_t> file_;
    MissionVersion version_ = MissionVersion::FM10;
    MissionVersion readAs_ = MissionVersion::FM10;
    bool isNetworkGame_ = false;
    int32_t networkPlayer_ = 0;
    std::string_view extraHead_;
    MissionHeadRecord head_{};
    std::string_view title_;
    std::string_view briefing_;
    size_t recordsOffset_ = 0;
    uint32_t recordCount_ = 0;
    MissionRecordsEnd recordsEnd_ = MissionRecordsEnd::Zero;
    std::span<const uint8_t> afterRecords_;
    bool isTrack_ = false;
    size_t stepsOffset_ = 0;
    size_t badOffset_ = 0;
};

// The object detail a track's flight was flown with, from its own record (kObjectDetailRecord); kGameObjectDetail
// without one.
int32_t recordedObjectDetail(const Mission& mission);
// A flight's object detail as an option names it: 0 to 3, or "game" (kGameObjectDetail). False for anything else.
bool readObjectDetail(std::string_view text, int32_t& detail);

} // namespace reborn::data
