// The time of day's data (.claude/docs/models.md "The time of day"): the table of its keys' times and files and the
// time windows of the camera's flags in the player's FSIM.LBB, the cockpit's light times, the keys' files c*.bin of
// FS.LBB; which two keys the original reads for a time and which flags a time has. Nothing of the original is copied:
// the tables are read at their places.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::data
{

// The places in SCE 1.5's FSIM.LBB.
inline constexpr uint32_t kTimeKeysAddress = 0x463D30;          // the keys' times and file names
inline constexpr uint32_t kTimeWindowsAddress = 0x463E60;       // the time windows, ended by one of flags 0
inline constexpr uint32_t kCockpitLightTimesAddress = 0x463284; // the cockpit light's four times, seconds of the day

// The keys' table: 19 entries up to the windows' table that follows it.
inline constexpr size_t kTimeKeys = 19;
// The most windows this reader takes before the one of flags 0 (SCE 1.5 has 15).
inline constexpr size_t kTimeWindowsMax = 32;
// The day in the time of day's unit, the simulation's steps of 1/16 s.
inline constexpr int32_t kTimeStepsPerDay = 24 * 3600 * 16;
// A key's file: its size, and the day's colours it holds (the game's colours 160..235, RGB).
inline constexpr size_t kTimeKeyFileSize = 0xEE;
inline constexpr size_t kDayColoursFirst = 160;
inline constexpr size_t kDayColours = 76;

#pragma pack(push, 1)

// An entry of the keys' table (16 bytes).
struct REBORN_PACKED TimeKeyEntryRecord
{
    int32_t time;              // in steps from midnight
    std::array<char, 12> name; // the key's file, up to its first 0 byte
};

// A time window (10 bytes): from and to inclusive, in steps from midnight, and the camera's flags in it.
struct REBORN_PACKED TimeWindowRecord
{
    int32_t from;
    int32_t to;
    uint16_t flags;
};

// A key's file (0xEE bytes).
struct REBORN_PACKED TimeKeyRecord
{
    int16_t head;                                 // 5 in every key of SCE 1.5; not read
    int16_t sunLight;                             // the sun's light
    int16_t ambient;                              // the ambient light
    int16_t sunAzimuth;                           // the sun's direction, an angle of core's fixed-point math
    int16_t sunElevation;                         // its elevation; taken as at least 0x68
    std::array<uint8_t, 3 * kDayColours> colours; // the day's colours, R, G, B each
};

#pragma pack(pop)

static_assert(sizeof(TimeKeyEntryRecord) == 0x10);
static_assert(offsetof(TimeKeyEntryRecord, time) == 0);
static_assert(offsetof(TimeKeyEntryRecord, name) == 4);
static_assert(sizeof(TimeWindowRecord) == 0xA);
static_assert(offsetof(TimeWindowRecord, from) == 0);
static_assert(offsetof(TimeWindowRecord, to) == 4);
static_assert(offsetof(TimeWindowRecord, flags) == 8);
static_assert(sizeof(TimeKeyRecord) == kTimeKeyFileSize);
static_assert(offsetof(TimeKeyRecord, head) == 0);
static_assert(offsetof(TimeKeyRecord, sunLight) == 2);
static_assert(offsetof(TimeKeyRecord, ambient) == 4);
static_assert(offsetof(TimeKeyRecord, sunAzimuth) == 6);
static_assert(offsetof(TimeKeyRecord, sunElevation) == 8);
static_assert(offsetof(TimeKeyRecord, colours) == 0xA);

struct TimeOfDayTables
{
    std::array<TimeKeyEntryRecord, kTimeKeys> keys{};
    std::array<TimeWindowRecord, kTimeWindowsMax> windows{};
    size_t windowCount = 0; // the windows before the one of flags 0
    // The cockpit's light, seconds of the day: dark until the first, full from the second, full until the third,
    // dark from the fourth.
    std::array<int32_t, 4> cockpitLightTimes{};
};

// The tables from FSIM.LBB's bytes; nothing when a place is not in the file, a key's name has no 0 byte or the
// windows have no end within kTimeWindowsMax.
std::optional<TimeOfDayTables> readTimeOfDayTables(std::span<const uint8_t> fsim);

// A key's name (its file in FS.LBB).
std::string_view timeKeyName(const TimeKeyEntryRecord& entry);

// The two keys the original reads for a time (steps from midnight): the key after is the first entry from the second
// on whose time is not below it (the second for a time not above its time), the key before the entry before it.
// The search stops at the table's last entry.
struct TimeKeyPair
{
    size_t before = 0;
    size_t after = 1;
};

TimeKeyPair timeKeysAround(const TimeOfDayTables& tables, int32_t time);

// The camera's flags of the windows a time lies in, or-ed.
uint16_t timeFlags(const TimeOfDayTables& tables, int32_t time);

// A key's file: exactly kTimeKeyFileSize bytes (the original's fatal error 5 for any other size), else nothing.
std::optional<TimeKeyRecord> readTimeKey(std::span<const uint8_t> file);

} // namespace reborn::data
