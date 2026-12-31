#include "data/Mission.h"

namespace reborn::data
{

namespace
{
constexpr std::array<uint8_t, 4> kExtraHeadMagic = {'.', 'm', 'i', 't'};
constexpr std::array<uint8_t, 4> kNetworkGameMagic = {'F', '=', '1', '2'};
constexpr std::array<std::array<uint8_t, 4>, 4> kVersionMagic = {{
    {'F', 'M', '1', '0'},
    {'F', 'M', '1', '1'},
    {'F', 'M', '1', '2'},
    {'F', 'M', '1', '5'},
}};

constexpr size_t kGroupSize = sizeof(FlightGroupRecord);
constexpr size_t kWaypointSize = sizeof(WaypointRecord);

bool isMagic(std::span<const uint8_t> bytes, const std::array<uint8_t, 4>& magic)
{
    return bytes[0] == magic[0] && bytes[1] == magic[1] && bytes[2] == magic[2] && bytes[3] == magic[3];
}

uint16_t read16(std::span<const uint8_t> file, size_t at)
{
    return static_cast<uint16_t>(file[at] | (file[at + 1] << 8));
}

uint32_t read32(std::span<const uint8_t> file, size_t at)
{
    return static_cast<uint32_t>(file[at]) | (static_cast<uint32_t>(file[at + 1]) << 8) |
           (static_cast<uint32_t>(file[at + 2]) << 16) | (static_cast<uint32_t>(file[at + 3]) << 24);
}

// The characters up to the first 0 byte and at most `limit` of them: a string as the original keeps it.
std::string_view cString(std::span<const uint8_t> bytes, size_t limit)
{
    size_t length = 0;

    while (length < bytes.size() && length < limit && bytes[length] != 0)
    {
        ++length;
    }

    return std::string_view(reinterpret_cast<const char*>(bytes.data()), length);
}

// A string of the file at `at`: a 16-bit length and its characters. False when it runs past the end.
bool readString(std::span<const uint8_t> file, size_t at, std::span<const uint8_t>& text, size_t& end)
{
    if (at > file.size() || file.size() - at < 2)
    {
        return false;
    }

    const size_t length = read16(file, at);

    if (file.size() - at - 2 < length)
    {
        return false;
    }

    text = file.subspan(at + 2, length);
    end = at + 2 + length;

    return true;
}

// The bytes the original reads of a record of a known type, from the record's body; 0 for a type it walks past.
// A flight group's size comes from its counts and the file's version.
size_t fixedSize(int16_t type)
{
    switch (static_cast<MissionRecordType>(type))
    {
    case MissionRecordType::Unit:
        return sizeof(UnitRecord);
    case MissionRecordType::Failure:
        return sizeof(FailureRecord);
    case MissionRecordType::Weather:
        return sizeof(WeatherRecord);
    case MissionRecordType::TargetMark:
        return sizeof(TargetMarkRecord);
    case MissionRecordType::MapHit:
        return sizeof(MapHitRecord);
    case MissionRecordType::Crater:
        return sizeof(CraterRecord);
    case MissionRecordType::Callsign:
        return sizeof(CallsignRecord);
    case MissionRecordType::FlightGroup:
        break;
    }

    return 0;
}

bool isKnown(int16_t type)
{
    return type == static_cast<int16_t>(MissionRecordType::FlightGroup) || fixedSize(type) != 0;
}

size_t groupSize(const FlightGroupRecord& group, MissionVersion version)
{
    return kGroupSize + 4 * static_cast<size_t>(group.extraCount) + kWaypointSize * group.waypoints +
           (version == MissionVersion::FM15 ? 2 : 0);
}

template <typename Record>
Record recordAt(std::span<const uint8_t> bytes)
{
    std::array<uint8_t, sizeof(Record)> plain;

    for (size_t i = 0; i < plain.size(); ++i)
    {
        plain[i] = bytes[i];
    }

    return std::bit_cast<Record>(plain);
}

// The body the original reads of the record starting at `body` (the bytes after its type) of `length` - 2 bytes: a
// known type's own size as the records are read (a flight group read as FM15 of an older file's size: 2 bytes more,
// past the record), any other its length.
std::span<const uint8_t> recordBody(std::span<const uint8_t> file, size_t body, uint16_t length, int16_t type,
                                    MissionVersion readAs)
{
    if (type == static_cast<int16_t>(MissionRecordType::FlightGroup))
    {
        const FlightGroupRecord group = recordAt<FlightGroupRecord>(file.subspan(body));

        return file.subspan(body, groupSize(group, readAs));
    }

    const size_t fixed = fixedSize(type);

    return file.subspan(body, fixed != 0 ? fixed : static_cast<size_t>(length) - 2);
}
} // namespace

std::string_view missionVersionText(MissionVersion version)
{
    switch (version)
    {
    case MissionVersion::FM10:
        return "FM10";
    case MissionVersion::FM11:
        return "FM11";
    case MissionVersion::FM12:
        return "FM12";
    case MissionVersion::FM15:
        return "FM15";
    }

    return "unknown";
}

std::string_view missionErrorText(MissionError error)
{
    switch (error)
    {
    case MissionError::None:
        return "no error";
    case MissionError::NoVersion:
        return "shorter than a mission's version";
    case MissionError::NetworkGame:
        return "a recorded network game (F=12): it is played as a track, not flown as a mission";
    case MissionError::UnknownVersion:
        return "not a mission or track of a known version (FM10, FM11, FM12, FM15)";
    case MissionError::ExtraHeadCutShort:
        return "the extra head (.mit) is cut short";
    case MissionError::HeadCutShort:
        return "the mission's head is cut short";
    case MissionError::TextCutShort:
        return "the title or the briefing is cut short";
    case MissionError::RecordCutShort:
        return "a record is cut short";
    case MissionError::RecordSize:
        return "a record's length is not its type's size";
    case MissionError::GroupSide:
        return "a flight group's side is above 4";
    case MissionError::GroupType:
        return "a flight group's aircraft type is above 0x27";
    case MissionError::GroupWaypoints:
        return "a flight group has more than 32 waypoints";
    case MissionError::GroupExtras:
        return "a flight group has more than 12 extra values";
    case MissionError::GroupAircraft:
        return "a flight group has more than 8 aircraft";
    case MissionError::UnitSide:
        return "a unit's side is above 4";
    }

    return "unknown error";
}

WaypointRecord MissionFlightGroup::waypoint(size_t index) const
{
    return recordAt<WaypointRecord>(route.subspan(index * kWaypointSize));
}

MissionFlightGroup MissionRecord::flightGroup() const
{
    MissionFlightGroup result;

    result.group = recordAt<FlightGroupRecord>(body);

    size_t at = kGroupSize;

    for (size_t i = 0; i < result.group.extraCount; ++i)
    {
        result.extra[i] = read32(body, at);
        at += 4;
    }

    result.route = body.subspan(at, kWaypointSize * result.group.waypoints);
    at += result.route.size();
    result.startWaypoint = readAs == MissionVersion::FM15 ? read16(body, at) : 1;

    return result;
}

std::string_view MissionRecord::callsign() const
{
    return cString(body.first(sizeof(CallsignRecord)), sizeof(CallsignRecord));
}

bool MissionRecordCursor::next(MissionRecord& record)
{
    if (left_ == 0)
    {
        return false;
    }

    --left_;
    record.offset = offset_;
    record.length = read16(file_, offset_);
    record.type = static_cast<int16_t>(read16(file_, offset_ + 2));
    record.readAs = readAs_;
    record.body = recordBody(file_, offset_ + 4, record.length, record.type, readAs_);
    record.whole = file_.subspan(offset_ + 2, record.length);
    offset_ += 2 + static_cast<size_t>(record.length);

    return true;
}

MissionError Mission::fail(MissionError error, size_t offset)
{
    *this = Mission();
    badOffset_ = offset;

    return error;
}

MissionError checkFlightGroup(const FlightGroupRecord& group)
{
    return group.side > Mission::kMaxSide               ? MissionError::GroupSide
           : group.type > Mission::kMaxGroupType        ? MissionError::GroupType
           : group.waypoints > Mission::kMaxWaypoints   ? MissionError::GroupWaypoints
           : group.extraCount > Mission::kMaxExtras     ? MissionError::GroupExtras
           : group.countMinus1 >= Mission::kMaxAircraft ? MissionError::GroupAircraft
                                                        : MissionError::None;
}

MissionError Mission::open(std::span<const uint8_t> file, MissionStart start)
{
    *this = Mission();

    if (file.size() < 4)
    {
        return MissionError::NoVersion;
    }

    size_t at = 0;
    size_t extraHeadSize = 0;

    if (isMagic(file, kExtraHeadMagic))
    {
        std::span<const uint8_t> name;
        size_t end = 0;

        if (!readString(file, 4, name, end) || file.size() - end < 4)
        {
            return fail(MissionError::ExtraHeadCutShort, 4);
        }

        // The original keeps the name as a C string and skips its length up to the first 0 byte, plus 6.
        extraHead_ = cString(name, name.size());
        extraHeadSize = extraHead_.size() + 6;
        at = end;
    }

    std::span<const uint8_t> magic = file.subspan(at, 4);

    if (isMagic(magic, kNetworkGameMagic))
    {
        if (start == MissionStart::Fly)
        {
            return fail(MissionError::NetworkGame, at);
        }

        // The number of the player who recorded it, then the mission as in any track.
        constexpr size_t kNetworkHead = kNetworkGameMagic.size() + sizeof(int32_t);

        if (file.size() - at < kNetworkHead + 4)
        {
            return fail(MissionError::NoVersion, at);
        }

        isNetworkGame_ = true;
        networkPlayer_ = static_cast<int32_t>(read32(file, at + 4));
        at += kNetworkHead;
        extraHeadSize += kNetworkHead;
        magic = file.subspan(at, 4);
    }

    bool known = false;

    for (size_t i = 0; i < kVersionMagic.size(); ++i)
    {
        if (isMagic(magic, kVersionMagic[i]))
        {
            version_ = static_cast<MissionVersion>(i);
            known = true;
        }
    }

    if (!known)
    {
        return fail(MissionError::UnknownVersion, at);
    }

    at += 4;

    if (file.size() - at < 2 + kHeadSize)
    {
        return fail(MissionError::HeadCutShort, at);
    }

    // The head is read right after its length; the title is found by the length, as the original seeks to it.
    const size_t headLength = read16(file, at);

    head_ = recordAt<MissionHeadRecord>(file.subspan(at + 2));

    std::span<const uint8_t> title;
    std::span<const uint8_t> briefing;
    size_t titleAt = headLength + extraHeadSize + 6;
    size_t end = 0;

    if (!readString(file, titleAt, title, end))
    {
        return fail(MissionError::TextCutShort, titleAt);
    }

    const size_t briefingAt = end;

    if (!readString(file, briefingAt, briefing, end))
    {
        return fail(MissionError::TextCutShort, briefingAt);
    }

    title_ = cString(title, kMaxTitle);
    briefing_ = cString(briefing, kMaxBriefing);
    readAs_ = start == MissionStart::Fly ? MissionVersion::FM15 : version_;

    recordsOffset_ = end;
    at = end;

    uint32_t count = 0;

    for (;;)
    {
        if (file.size() - at < 2)
        {
            recordsEnd_ = MissionRecordsEnd::FileEnd;
            break;
        }

        const uint16_t length = read16(file, at);

        if (length == 0)
        {
            recordsEnd_ = MissionRecordsEnd::Zero;
            afterRecords_ = file.subspan(at + 2);

            if (file.size() - at >= 4 && read16(file, at + 2) == kTrackMark)
            {
                isTrack_ = true;
                stepsOffset_ = at + 4;
            }

            break;
        }

        const size_t body = at + 4;

        if (file.size() - at < 4)
        {
            return fail(MissionError::RecordCutShort, at);
        }

        const int16_t type = static_cast<int16_t>(read16(file, at + 2));

        if (length < 2)
        {
            return fail(MissionError::RecordSize, at);
        }

        if (!isKnown(type))
        {
            if (file.size() - at - 2 < length)
            {
                // The original seeks past the end; its next read fails and the records end there.
                recordsEnd_ = MissionRecordsEnd::PastEnd;

                break;
            }
        }
        else
        {
            size_t size = fixedSize(type);

            if (size == 0)
            {
                if (file.size() - body < kGroupSize)
                {
                    return fail(MissionError::RecordCutShort, at);
                }

                const FlightGroupRecord group = recordAt<FlightGroupRecord>(file.subspan(body));

                if (const MissionError error = checkFlightGroup(group); error != MissionError::None)
                {
                    return fail(error, at);
                }

                size = groupSize(group, readAs_);

                // Read as FM15, a group of an older file's size (an older file flown, or its group copied into an
                // FM15 track the original recorded from it) reads its starting waypoint from the 2 bytes after it.
                if (readAs_ == MissionVersion::FM15 && static_cast<size_t>(length) - 2 == size - 2)
                {
                    if (file.size() - body < size)
                    {
                        return fail(MissionError::RecordCutShort, at);
                    }

                    size -= 2;
                }
                else if (readAs_ != version_)
                {
                    // An older file flown: its groups are of its own size.
                    return fail(MissionError::RecordSize, at);
                }
            }

            if (static_cast<size_t>(length) - 2 != size)
            {
                return fail(MissionError::RecordSize, at);
            }

            if (file.size() - body < size)
            {
                return fail(MissionError::RecordCutShort, at);
            }

            if (type == static_cast<int16_t>(MissionRecordType::Unit) &&
                recordAt<UnitRecord>(file.subspan(body)).side > kMaxSide)
            {
                return fail(MissionError::UnitSide, at);
            }
        }

        at += 2 + static_cast<size_t>(length);
        ++count;
    }

    file_ = file;
    recordCount_ = count;

    return MissionError::None;
}

MissionRecordCursor Mission::records() const
{
    MissionRecordCursor cursor;

    cursor.file_ = file_;
    cursor.offset_ = recordsOffset_;
    cursor.left_ = recordCount_;
    cursor.version_ = version_;
    cursor.readAs_ = readAs_;

    return cursor;
}

bool readObjectDetail(std::string_view text, int32_t& detail)
{
    if (text == "game")
    {
        detail = kGameObjectDetail;
        return true;
    }

    if (text.size() != 1 || text[0] < '0' || text[0] > '3')
    {
        return false;
    }

    detail = text[0] - '0';

    return true;
}

int32_t recordedObjectDetail(const Mission& mission)
{
    MissionRecordCursor cursor = mission.records();
    MissionRecord record;

    while (cursor.next(record))
    {
        if (record.type == kObjectDetailRecord && record.body.size() == 1 && record.body[0] <= 3)
        {
            return record.body[0];
        }
    }

    return kGameObjectDetail;
}

} // namespace reborn::data
