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
} // namespace

bool writeTrackHead(TraceSink& sink, const Mission& mission, const MissionHeadRecord& head,
                    std::span<const uint8_t, sizeof(CallsignRecord)> callsign)
{
    if (!sink.write(kTrackVersion) || !write16(sink, sizeof(MissionHeadRecord)) ||
        !sink.write({reinterpret_cast<const uint8_t*>(&head), sizeof(MissionHeadRecord)}) ||
        !writeString(sink, mission.title()) || !writeString(sink, mission.briefing()))
    {
        return false;
    }
    // A mission flown: the recording player's callsign first.
    if (!write16(sink, kCallsignLength) || !write16(sink, static_cast<uint16_t>(MissionRecordType::Callsign)) ||
        !sink.write(callsign))
    {
        return false;
    }
    // Every record as it was read, of any type, its length and then its bytes.
    MissionRecordCursor cursor = mission.records();
    MissionRecord record;
    while (cursor.next(record))
    {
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
    if (record_.size() - cursor_ < 1 + 2 * (kTrackControlCount + 2))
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
