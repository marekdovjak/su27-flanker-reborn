// A mission written (*.MIS, .claude/docs/mission.md "Writing a mission"): the version, the head, the title and the
// briefing cut as the original keeps them, then the records from their structures and the records' end. What the
// reader does not know is given as bytes. The writer refuses what the reader would: a mission written opens again.
#pragma once

#include "core/Types.h"
#include "data/Mission.h"
#include "data/Trace.h"

#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::data
{

class MissionWriter
{
public:
    explicit MissionWriter(TraceSink& sink) : sink_(&sink) {}

    // First, once: the version, the head with its length, the texts up to their first 0 byte and the original's limits.
    void begin(MissionVersion version, const MissionHeadRecord& head, std::string_view title,
               std::string_view briefing);

    // The records, in the order given. A flight group has its extra values and its route by its record's counts; its
    // starting waypoint is written in FM15 only (an older file has none).
    void flightGroup(const MissionFlightGroup& group);
    void unit(const UnitRecord& record);
    void failure(const FailureRecord& record);
    void weather(const WeatherRecord& record);
    void targetMark(const TargetMarkRecord& record);
    void mapHit(const MapHitRecord& record);
    void crater(const CraterRecord& record);
    void callsign(const CallsignRecord& record);
    // A record of a type the reader walks past, as it is.
    void other(int16_t type, std::span<const uint8_t> body);
    // A record as the reader gives it, through its structure (of a mission opened to be played: flown, an older
    // file's groups have as their starting waypoint what lies after them).
    void record(const MissionRecord& record);

    // Last: the length of 0 that ends the records.
    void end();

    // Why it stopped: the limit a record breaks (the reader's words for it). Nothing is written from there on.
    MissionError refused() const
    {
        return refused_;
    }

    bool ok() const
    {
        return refused_ == MissionError::None && !failed_;
    }

    size_t size() const
    {
        return size_;
    }

private:
    void bytes(std::span<const uint8_t> bytes);
    void number(uint16_t value);
    void text(std::string_view text, size_t most);
    void refuse(MissionError why);
    bool head(MissionRecordType type, size_t body);
    template <typename Record>
    void plain(MissionRecordType type, const Record& record);

    TraceSink* sink_;
    MissionVersion version_ = MissionVersion::FM15;
    MissionError refused_ = MissionError::None;
    bool failed_ = false; // the sink did not take the bytes
    size_t size_ = 0;
};

// A whole mission written from its structures in the version given; with its own version the file's bytes come back
// up to the records' end (Mission::afterRecords: what lies behind is the caller's). `mission` opened to be played.
void writeMission(MissionWriter& writer, const Mission& mission, MissionVersion version);

} // namespace reborn::data
