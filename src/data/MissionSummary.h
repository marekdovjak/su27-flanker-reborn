// What a list shows of a mission or a track (.claude/docs/mission.md "A mission's line in a list"): the title, the time
// of day, the side, the player's aircraft, how long a track is, or that the file is damaged. Made from the file's
// bytes, which need not stay: the briefing is read again when it is shown. Portable.
#pragma once

#include "core/Types.h"
#include "data/Mission.h"
#include "data/TrackSteps.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::data
{

// Which of the two a file is, by its name's extension.
enum class MissionFileKind : uint8_t
{
    Mission, // *.MIS: flown
    Track,   // *.TRK: played
};

struct MissionSummary
{
    static constexpr size_t kMaxTitle = Mission::kMaxTitle * 3;

    // What is wrong with the file; Sound: it can be flown or played.
    enum class State : uint8_t
    {
        Sound,
        Unreadable,    // refused by Mission::open: missionError
        RecordsLost,   // its records run past the file's end and none of them is the player's aircraft
        NoTrackRecords // a track without step records: trackError
    };

    MissionFileKind kind = MissionFileKind::Mission;
    State state = State::Unreadable;
    MissionError missionError = MissionError::NoVersion;
    TrackError trackError = TrackError::None;
    MissionVersion version = MissionVersion::FM10;
    uint8_t side = 0;           // the player's
    uint8_t playerType = 0;     // his aircraft's type as his group has it (FlightGroupRecord::type)
    uint8_t playerAircraft = 0; // the aircraft of his group with his own; 0: nobody is the player
    bool joinable = false;      // a group of another player's: a mission for a network game
    uint8_t otherSide = 0;      // that group's side: the one who joins flies for it (the first such Su-27 group)
    bool clouds = false;        // the weather record's; without a record none
    uint16_t wind = 0;          // near the ground, m/s, rounded; without a record 0
    uint16_t titleLength = 0;
    uint32_t clock = 0;      // the clock at the start, in 1/16 s steps
    uint32_t trackSteps = 0; // a track's steps to its last record, 1/16 s each
    std::array<char, kMaxTitle> titleBytes{};

    // In UTF-8, one line; empty when the mission has none.
    std::string_view title() const
    {
        return {titleBytes.data(), titleLength};
    }

    bool sound() const
    {
        return state == State::Sound;
    }

    // Who flies with the player in a network game of this mission (joinable): one of the other side is his enemy.
    bool against() const
    {
        return joinable && otherSide != side;
    }

    // The time of day at the start, 0..1439.
    uint32_t minuteOfDay() const;
};

// The summary of a file's bytes; every file gives one, a damaged one with what could be read of it.
MissionSummary summariseMission(std::span<const uint8_t> file, MissionFileKind kind);

// The sides named in words of no country (--side-names plain): the side `own` a friend, every other an enemy. Set once,
// at the program's start.
void namePlainSides(bool plain);
bool plainSides();
// A side's name; "Unknown" for 0 and any past the last (Mission::kMaxSide). `own`: whose friend, for the plain names.
std::string_view missionSideName(uint8_t side, uint8_t own = 1);

// Why the file cannot be flown or played, for a person; empty when it can.
std::string_view missionSummaryProblem(const MissionSummary& summary);

// A file's briefing in UTF-8, "\n" between its lines; its length, 0 for a file that is refused.
inline constexpr size_t kMaxBriefingText = Mission::kMaxBriefing * 3;
size_t missionBriefingText(std::span<const uint8_t> file, MissionFileKind kind, std::span<char> out);

} // namespace reborn::data
