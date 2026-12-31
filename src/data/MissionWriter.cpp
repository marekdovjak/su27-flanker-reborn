#include "data/MissionWriter.h"

#include <array>
#include <bit>

namespace reborn::data
{

namespace
{
constexpr size_t kLongestBody = 0xFFFF - 2; // a record's length counts its type too

// A text as the original keeps it: up to its first 0 byte, at most so many letters.
std::string_view kept(std::string_view text, size_t most)
{
    size_t length = 0;

    while (length < text.size() && length < most && text[length] != 0)
    {
        ++length;
    }

    return text.substr(0, length);
}
} // namespace

void MissionWriter::refuse(MissionError why)
{
    if (refused_ == MissionError::None)
    {
        refused_ = why;
    }
}

void MissionWriter::bytes(std::span<const uint8_t> bytes)
{
    if (!ok())
    {
        return;
    }

    if (!sink_->write(bytes))
    {
        failed_ = true;
        return;
    }

    size_ += bytes.size();
}

void MissionWriter::number(uint16_t value)
{
    const std::array<uint8_t, 2> two{static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8)};

    bytes(two);
}

void MissionWriter::text(std::string_view text, size_t most)
{
    const std::string_view written = kept(text, most);

    number(static_cast<uint16_t>(written.size()));
    bytes({reinterpret_cast<const uint8_t*>(written.data()), written.size()});
}

void MissionWriter::begin(MissionVersion version, const MissionHeadRecord& head, std::string_view title,
                          std::string_view briefing)
{
    version_ = version;

    const std::string_view name = missionVersionText(version);

    bytes({reinterpret_cast<const uint8_t*>(name.data()), name.size()});
    number(sizeof(MissionHeadRecord));
    bytes(std::bit_cast<std::array<uint8_t, sizeof(MissionHeadRecord)>>(head));
    text(title, Mission::kMaxTitle);
    text(briefing, Mission::kMaxBriefing);
}

// A record's length and type; false when nothing more is written.
bool MissionWriter::head(MissionRecordType type, size_t body)
{
    number(static_cast<uint16_t>(body + 2));
    number(static_cast<uint16_t>(type));

    return ok();
}

template <typename Record>
void MissionWriter::plain(MissionRecordType type, const Record& record)
{
    if (head(type, sizeof(Record)))
    {
        bytes(std::bit_cast<std::array<uint8_t, sizeof(Record)>>(record));
    }
}

void MissionWriter::flightGroup(const MissionFlightGroup& group)
{
    const FlightGroupRecord& record = group.group;

    if (record.side > Mission::kMaxSide)
    {
        refuse(MissionError::GroupSide);
    }

    if (record.type > Mission::kMaxGroupType)
    {
        refuse(MissionError::GroupType);
    }

    if (record.waypoints > Mission::kMaxWaypoints)
    {
        refuse(MissionError::GroupWaypoints);
    }

    if (record.extraCount > Mission::kMaxExtras)
    {
        refuse(MissionError::GroupExtras);
    }

    if (record.countMinus1 >= Mission::kMaxAircraft)
    {
        refuse(MissionError::GroupAircraft);
    }

    if (group.route.size() != sizeof(WaypointRecord) * record.waypoints)
    {
        refuse(MissionError::RecordSize);
    }

    const bool starts = version_ == MissionVersion::FM15;

    if (!ok() ||
        !head(MissionRecordType::FlightGroup, sizeof(FlightGroupRecord) + 4 * static_cast<size_t>(record.extraCount) +
                                                  group.route.size() + (starts ? 2 : 0)))
    {
        return;
    }

    bytes(std::bit_cast<std::array<uint8_t, sizeof(FlightGroupRecord)>>(record));

    for (size_t i = 0; i < record.extraCount; ++i)
    {
        number(static_cast<uint16_t>(group.extra[i]));
        number(static_cast<uint16_t>(group.extra[i] >> 16));
    }

    bytes(group.route);

    if (starts)
    {
        number(group.startWaypoint);
    }
}

void MissionWriter::unit(const UnitRecord& record)
{
    if (record.side > Mission::kMaxSide)
    {
        refuse(MissionError::UnitSide);
        return;
    }

    plain(MissionRecordType::Unit, record);
}

void MissionWriter::failure(const FailureRecord& record)
{
    plain(MissionRecordType::Failure, record);
}

void MissionWriter::weather(const WeatherRecord& record)
{
    plain(MissionRecordType::Weather, record);
}

void MissionWriter::targetMark(const TargetMarkRecord& record)
{
    plain(MissionRecordType::TargetMark, record);
}

void MissionWriter::mapHit(const MapHitRecord& record)
{
    plain(MissionRecordType::MapHit, record);
}

void MissionWriter::crater(const CraterRecord& record)
{
    plain(MissionRecordType::Crater, record);
}

void MissionWriter::callsign(const CallsignRecord& record)
{
    plain(MissionRecordType::Callsign, record);
}

void MissionWriter::other(int16_t type, std::span<const uint8_t> body)
{
    switch (static_cast<MissionRecordType>(type))
    {
    case MissionRecordType::FlightGroup:
    case MissionRecordType::Unit:
    case MissionRecordType::Failure:
    case MissionRecordType::Weather:
    case MissionRecordType::TargetMark:
    case MissionRecordType::MapHit:
    case MissionRecordType::Crater:
    case MissionRecordType::Callsign:
        refuse(MissionError::RecordSize); // the reader reads it: by its structure only
        return;
    }

    if (body.size() > kLongestBody)
    {
        refuse(MissionError::RecordSize);
        return;
    }

    number(static_cast<uint16_t>(body.size() + 2));
    number(static_cast<uint16_t>(type));
    bytes(body);
}

void MissionWriter::record(const MissionRecord& record)
{
    switch (static_cast<MissionRecordType>(record.type))
    {
    case MissionRecordType::FlightGroup:
        flightGroup(record.flightGroup());
        return;
    case MissionRecordType::Unit:
        unit(record.as<UnitRecord>());
        return;
    case MissionRecordType::Failure:
        failure(record.as<FailureRecord>());
        return;
    case MissionRecordType::Weather:
        weather(record.as<WeatherRecord>());
        return;
    case MissionRecordType::TargetMark:
        targetMark(record.as<TargetMarkRecord>());
        return;
    case MissionRecordType::MapHit:
        mapHit(record.as<MapHitRecord>());
        return;
    case MissionRecordType::Crater:
        crater(record.as<CraterRecord>());
        return;
    case MissionRecordType::Callsign:
        callsign(record.as<CallsignRecord>());
        return;
    }

    other(record.type, record.body);
}

void MissionWriter::end()
{
    number(0);
}

void writeMission(MissionWriter& writer, const Mission& mission, MissionVersion version)
{
    writer.begin(version, mission.head(), mission.title(), mission.briefing());

    MissionRecordCursor cursor = mission.records();
    MissionRecord record;

    while (writer.ok() && cursor.next(record))
    {
        writer.record(record);
    }

    writer.end();
}

} // namespace reborn::data
