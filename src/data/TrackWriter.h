// A track written as the original's recorder writes one (*.TRK, .claude/docs/mission.md "Writing a track"): the head
// of the mission flown (FM15, the mission's head, its title and briefing, the player's callsign, the mission's records
// as they lie in its file, the records' end and the mark), then the step records as the flight's steps make them: the
// keys read before a step, the controls and the look angles that changed at its start, each record written at its
// step's end. The bytes go to a sink as the original's file stream takes them, each record when it is written.
#pragma once

#include "core/Types.h"
#include "data/Corrections.h"
#include "data/Mission.h"
#include "data/Trace.h"
#include "data/TrackSteps.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::data
{

// The head of a track recorded from a mission flown (opened with MissionStart::Fly): `head` the head as the flight
// applies it (its stamp the flight's seed); with corrections on, their record after the callsign (one that the mission
// itself carries, a track flown as a mission, is left out); with an object detail of the flight's own (0 to 3, not
// kGameObjectDetail), its record after that, the same way. False when a write failed.
bool writeTrackHead(TraceSink& sink, const Mission& mission, const MissionHeadRecord& head,
                    std::span<const uint8_t, sizeof(CallsignRecord)> callsign, Corrections corrections = {},
                    int32_t objectDetail = kGameObjectDetail);

// A network game recorded (`player`: who records it, 0 the host): written before the head.
bool writeNetworkGameMark(TraceSink& sink, int32_t player);

// The head of a network game's track of a player who joined, whose mission came from the host: its head and title, the
// weather (null: none) and the own flight group.
bool writeJoinedTrackHead(TraceSink& sink, const MissionHeadRecord& head, std::string_view title,
                          std::span<const uint8_t, sizeof(CallsignRecord)> callsign, const WeatherRecord* weather,
                          const MissionFlightGroup& group, Corrections corrections = {},
                          int32_t objectDetail = kGameObjectDetail);

// The step records: the original's record being written (a byte of steps since the record before, a byte of flags,
// the keys, the controls' mask and the controls), with the controls and look angles it last wrote.
class TrackStepWriter
{
public:
    // The steps byte, the flags byte, 15 keys, the mask and the six controls with both look angles, a packet's head
    // (its bytes go behind the record).
    static constexpr size_t kMaxRecord = 2 + kTrackMaxKeys + 1 + 2 * (kTrackControlCount + 2) + 10;

    // The steps from the flight's first into the sink: the first record's steps from 0, the controls and the look
    // angles last written 0 (the original's start).
    void begin(TraceSink& sink);

    bool recording() const
    {
        return sink_ != nullptr;
    }

    // A key into the record (0: none); at 15 the record is written at once and the next starts with 0 steps.
    void key(uint8_t key);
    // At a step's start, once: the six controls (TrackControl's order) and the look angles that changed since they
    // were last written, into the record. The look elevation takes the mask's next free bit (the original's slip:
    // kTrackLookAzimuth when the azimuth did not change).
    void controls(const std::array<int16_t, kTrackControlCount>& six, int16_t lookAzimuth, int16_t lookElevation);
    // A network packet taken in at `timeMs` of the flight: into the record, which is written at once, the next with 0
    // steps.
    void packet(int32_t sender, uint32_t timeMs, std::span<const uint8_t> bytes);
    // A step's end: a record with anything in it written (the next one's steps then 1), else one step more in it
    // (a bare 0xFF byte written when its steps reach 255).
    void stepEnd();

    // A write that failed, or a record that would not fit (controls given twice in a step): what follows is not
    // written.
    bool failed() const
    {
        return failed_;
    }

    uint32_t recordsWritten() const
    {
        return records_;
    }

    uint32_t stepsEnded() const
    {
        return steps_;
    }

private:
    void write(size_t size);

    TraceSink* sink_ = nullptr;
    std::array<uint8_t, kMaxRecord> record_{}; // [0] the steps, [1] the flags, the rest from [2]
    size_t cursor_ = 2;
    std::array<int16_t, kTrackControlCount> lastControls_{};
    int16_t lastAzimuth_ = 0;
    int16_t lastElevation_ = 0;
    bool failed_ = false;
    uint32_t records_ = 0;
    uint32_t steps_ = 0;
};

} // namespace reborn::data
