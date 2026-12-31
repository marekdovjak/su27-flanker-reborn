#include "data/TrackWriter.h"

#include <string_view>

namespace reborn::data
{

namespace
{
constexpr std::array<uint8_t, 4> kTrackVersion = {'F', 'M', '1', '5'}; // a track recorded now is FM15
constexpr uint16_t kCallsignLength = 2 + sizeof(CallsignRecord);       // the record's type and the 11 bytes

bool write16(TraceSink& sink, uint16_t value)
{
    const std::array<uint8_t, 2> bytes{static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8)};

    return sink.write(bytes);
}

// A string as the original's stream writes it: its length up to the first 0 byte, then those characters.
bool writeString(TraceSink& sink, std::string_view text)
{
    return write16(sink, static_cast<uint16_t>(text.size())) &&
           sink.write({reinterpret_cast<const uint8_t*>(text.data()), text.size()});
}

bool write32(TraceSink& sink, uint32_t value)
{
    return write16(sink, static_cast<uint16_t>(value)) && write16(sink, static_cast<uint16_t>(value >> 16));
}

template <typename Record>
bool writeBytes(TraceSink& sink, const Record& record)
{
    return sink.write({reinterpret_cast<const uint8_t*>(&record), sizeof(Record)});
}

bool writeVersionAndHead(TraceSink& sink, const MissionHeadRecord& head, std::string_view title,
                         std::string_view briefing)
{
    return sink.write(kTrackVersion) && write16(sink, sizeof(MissionHeadRecord)) && writeBytes(sink, head) &&
           writeString(sink, title) && writeString(sink, briefing);
}

bool writeCallsign(TraceSink& sink, std::span<const uint8_t, sizeof(CallsignRecord)> callsign)
{
    return write16(sink, kCallsignLength) && write16(sink, static_cast<uint16_t>(MissionRecordType::Callsign)) &&
           sink.write(callsign);
}

// Nothing in the faithful game: such a track is the original's to the byte.
bool writeCorrections(TraceSink& sink, Corrections corrections)
{
    return !corrections.any() ||
           (write16(sink, 2 + sizeof(uint32_t)) && write16(sink, static_cast<uint16_t>(kCorrectionsRecord)) &&
            write32(sink, corrections.bits));
}

// Nothing with the game's own detail: such a track is the original's to the byte.
bool writeObjectDetail(TraceSink& sink, int32_t objectDetail)
{
    return objectDetail < 0 || (write16(sink, 2 + 1) && write16(sink, static_cast<uint16_t>(kObjectDetailRecord)) &&
                                sink.write(std::array<uint8_t, 1>{static_cast<uint8_t>(objectDetail & 3)}));
}
} // namespace

bool writeNetworkGameMark(TraceSink& sink, int32_t player)
{
    constexpr std::array<uint8_t, 4> kMark = {'F', '=', '1', '2'};

    return sink.write(kMark) && write32(sink, static_cast<uint32_t>(player));
}

bool writeJoinedTrackHead(TraceSink& sink, const MissionHeadRecord& head, std::string_view title,
                          std::span<const uint8_t, sizeof(CallsignRecord)> callsign, const WeatherRecord* weather,
                          const MissionFlightGroup& group, Corrections corrections, int32_t objectDetail)
{
    if (!writeVersionAndHead(sink, head, title, {}) || !writeCallsign(sink, callsign) ||
        !writeCorrections(sink, corrections) || !writeObjectDetail(sink, objectDetail))
    {
        return false;
    }

    if (weather != nullptr &&
        (!write16(sink, 2 + sizeof(WeatherRecord)) ||
         !write16(sink, static_cast<uint16_t>(MissionRecordType::Weather)) || !writeBytes(sink, *weather)))
    {
        return false;
    }

    const size_t extras = group.group.extraCount < group.extra.size() ? group.group.extraCount : group.extra.size();
    const size_t length = 2 + sizeof(FlightGroupRecord) + extras * sizeof(uint32_t) + group.route.size() + 2;

    if (!write16(sink, static_cast<uint16_t>(length)) ||
        !write16(sink, static_cast<uint16_t>(MissionRecordType::FlightGroup)) || !writeBytes(sink, group.group))
    {
        return false;
    }

    for (size_t i = 0; i < extras; ++i)
    {
        if (!write32(sink, group.extra[i]))
        {
            return false;
        }
    }

    return sink.write(group.route) && write16(sink, group.startWaypoint) && write16(sink, 0) &&
           write16(sink, Mission::kTrackMark);
}

bool writeTrackHead(TraceSink& sink, const Mission& mission, const MissionHeadRecord& head,
                    std::span<const uint8_t, sizeof(CallsignRecord)> callsign, Corrections corrections,
                    int32_t objectDetail)
{
    // A mission flown: the recording player's callsign first.
    if (!writeVersionAndHead(sink, head, mission.title(), mission.briefing()) || !writeCallsign(sink, callsign) ||
        !writeCorrections(sink, corrections) || !writeObjectDetail(sink, objectDetail))
    {
        return false;
    }

    // Every record as it was read, of any type, its length and then its bytes.
    MissionRecordCursor cursor = mission.records();
    MissionRecord record;

    while (cursor.next(record))
    {
        if (record.type == kCorrectionsRecord || record.type == kObjectDetailRecord)
        {
            continue; // (another flight's)
        }

        if (!write16(sink, record.length) || !sink.write(record.whole))
        {
            return false;
        }
    }

    return write16(sink, 0) && write16(sink, Mission::kTrackMark);
}

void TrackStepWriter::begin(TraceSink& sink)
{
    *this = TrackStepWriter();
    sink_ = &sink;
}

void TrackStepWriter::write(size_t size)
{
    if (!failed_ && !sink_->write(std::span<const uint8_t>(record_.data(), size)))
    {
        failed_ = true;
    }
}

void TrackStepWriter::key(uint8_t key)
{
    if (sink_ == nullptr || key == 0)
    {
        return;
    }

    if (cursor_ == record_.size())
    {
        failed_ = true;
        return;
    }

    ++record_[1];
    record_[cursor_++] = key;

    if ((record_[1] & kTrackKeyCount) == kTrackKeyCount)
    {
        record_[1] |= kTrackWritten;
        write(cursor_);
        ++records_;
        cursor_ = 2;
        record_[0] = 0;
        record_[1] = 0;
    }
}

void TrackStepWriter::controls(const std::array<int16_t, kTrackControlCount>& six, int16_t lookAzimuth,
                               int16_t lookElevation)
{
    if (sink_ == nullptr)
    {
        return;
    }

    if ((record_[1] & kTrackControls) != 0 || record_.size() - cursor_ < 1 + 2 * (kTrackControlCount + 2))
    {
        failed_ = true;
        return;
    }

    size_t out = cursor_ + 1;
    uint8_t mask = 0;
    uint8_t bit = 1;

    const auto put = [this, &out](int16_t value)
    {
        record_[out++] = static_cast<uint8_t>(value);
        record_[out++] = static_cast<uint8_t>(static_cast<uint16_t>(value) >> 8);
    };

    for (size_t i = 0; i < kTrackControlCount; ++i)
    {
        if (lastControls_[i] != six[i])
        {
            lastControls_[i] = six[i];
            put(six[i]);
            mask |= bit;
        }

        bit = static_cast<uint8_t>(bit << 1);
    }

    if (lookAzimuth != lastAzimuth_)
    {
        lastAzimuth_ = lookAzimuth;
        put(lookAzimuth);
        mask |= bit;
        bit = static_cast<uint8_t>(bit << 1);
    }

    if (lookElevation != lastElevation_)
    {
        lastElevation_ = lookElevation;
        put(lookElevation);
        mask |= bit;
    }

    if (mask != 0)
    {
        record_[1] |= kTrackControls;
        record_[cursor_] = mask;
        cursor_ = out;
    }
}

void TrackStepWriter::packet(int32_t sender, uint32_t timeMs, std::span<const uint8_t> bytes)
{
    if (sink_ == nullptr)
    {
        return;
    }

    constexpr size_t kPacketHead = 2 + 4 + 4;

    if (record_.size() - cursor_ < kPacketHead || bytes.size() > UINT16_MAX)
    {
        failed_ = true;
        return;
    }

    const auto put = [this](uint32_t value, size_t count)
    {
        for (size_t i = 0; i < count; ++i)
        {
            record_[cursor_++] = static_cast<uint8_t>(value >> (8 * i));
        }
    };

    put(static_cast<uint32_t>(bytes.size()), 2);
    put(static_cast<uint32_t>(sender), 4);
    put(timeMs, 4);
    record_[1] |= kTrackPacket | kTrackWritten;
    write(cursor_);

    if (!failed_ && !sink_->write(bytes))
    {
        failed_ = true;
    }

    ++records_;
    cursor_ = 2;
    record_[0] = 0;
    record_[1] = 0;
}

void TrackStepWriter::stepEnd()
{
    if (sink_ == nullptr)
    {
        return;
    }

    ++steps_;

    if (record_[1] != 0)
    {
        record_[1] |= kTrackWritten;
        write(cursor_);
        ++records_;
        record_[0] = 1;
        record_[1] = 0;
        cursor_ = 2;
    }
    else if (++record_[0] == 0xFF)
    {
        write(1);
        record_[0] = 0;
    }
}

} // namespace reborn::data
