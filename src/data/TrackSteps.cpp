#include "data/TrackSteps.h"

namespace reborn::data
{

namespace
{
enum class Parsed : uint8_t
{
    Next,      // a record, and the step of the next one
    Last,      // a record, then the file's end among the step bytes after it
    EndRecord, // a record that ends the track
    CutShort,  // a record the file ends inside of
};

uint16_t read16(std::span<const uint8_t> file, size_t at)
{
    return static_cast<uint16_t>(file[at] | (file[at + 1] << 8));
}

uint32_t read32(std::span<const uint8_t> file, size_t at)
{
    return static_cast<uint32_t>(file[at]) | (static_cast<uint32_t>(file[at + 1]) << 8) |
           (static_cast<uint32_t>(file[at + 2]) << 16) | (static_cast<uint32_t>(file[at + 3]) << 24);
}

// Step bytes from `at`: each adds to the step, 0xFF says another follows. False when the file ends among them (the
// original's read fails there and it stops playing).
bool readSteps(std::span<const uint8_t> file, size_t& at, uint32_t& step)
{
    for (;;)
    {
        if (at >= file.size())
        {
            return false;
        }

        const uint8_t steps = file[at++];

        step += steps; // the clock's 32 bits wrap as the original's

        if (steps != 0xFF)
        {
            return true;
        }
    }
}

Parsed cutShort(TrackRecord& record)
{
    record.cutShort = true;
    return Parsed::CutShort;
}

// The record at `at`, read in `step`, as the original reads it; then the steps to the next one.
Parsed parseRecord(std::span<const uint8_t> file, size_t at, uint32_t step, TrackRecord& record, size_t& next,
                   uint32_t& nextStep)
{
    record = TrackRecord();
    record.offset = at;
    record.step = step;

    if (at >= file.size())
    {
        return cutShort(record);
    }

    const uint8_t flags = file[at++];

    record.flags = flags;

    const size_t keys = flags & kTrackKeyCount;

    for (size_t i = 0; i < keys; ++i)
    {
        if (at >= file.size())
        {
            return cutShort(record);
        }

        record.keys[i] = file[at++];
        ++record.keyCount;
    }

    if ((flags & kTrackControls) != 0)
    {
        if (at >= file.size())
        {
            return cutShort(record);
        }

        record.controlsMask = file[at++];

        if ((flags & kTrackWritten) != kTrackWritten)
        {
            record.ends = true;
            return Parsed::EndRecord;
        }

        for (unsigned bit = 0; bit < 8; ++bit)
        {
            if ((record.controlsMask & (1u << bit)) == 0)
            {
                continue;
            }

            if (file.size() - at < 2)
            {
                return cutShort(record);
            }

            const int16_t value = static_cast<int16_t>(read16(file, at));

            at += 2;

            if (bit < kTrackControlCount)
            {
                record.controls[bit] = value;
            }
            else if ((1u << bit) == static_cast<unsigned>(kTrackLookAzimuth))
            {
                record.lookAzimuth = value;
            }
            else
            {
                record.lookElevation = value;
            }
        }
    }

    if ((flags & kTrackPacket) != 0)
    {
        if (file.size() - at < 10)
        {
            return cutShort(record);
        }

        const uint16_t size = read16(file, at);

        record.packetSender = static_cast<int32_t>(read32(file, at + 2));
        record.packetTime = read32(file, at + 6);
        at += 10;

        if (file.size() - at < size)
        {
            return cutShort(record);
        }

        record.hasPacket = true;
        record.packet = file.subspan(at, size);
        at += size;
    }

    nextStep = step;

    if (!readSteps(file, at, nextStep))
    {
        return Parsed::Last;
    }

    next = at;

    return Parsed::Next;
}
} // namespace

std::string_view trackErrorText(TrackError error)
{
    switch (error)
    {
    case TrackError::None:
        return "no error";
    case TrackError::NoRecords:
        return "a track without step records";
    }

    return "unknown error";
}

bool TrackCursor::next(TrackRecord& record)
{
    if (left_ == 0)
    {
        return false;
    }

    --left_;

    size_t next = 0;
    uint32_t nextStep = 0;

    parseRecord(file_, offset_, step_, record, next, nextStep);
    offset_ = next;
    step_ = nextStep;

    return true;
}

TrackError TrackSteps::open(std::span<const uint8_t> file, size_t offset)
{
    *this = TrackSteps();

    size_t at = offset;
    uint32_t step = 0;

    if (!readSteps(file, at, step) || at >= file.size())
    {
        badOffset_ = offset;
        return TrackError::NoRecords;
    }

    const size_t first = at;
    const uint32_t firstStep = step;
    uint32_t count = 0;
    TrackRecord record;

    for (;;)
    {
        size_t next = 0;
        uint32_t nextStep = 0;
        const Parsed parsed = parseRecord(file, at, step, record, next, nextStep);

        ++count;
        lastStep_ = step;

        if (parsed == Parsed::Last)
        {
            end_ = TrackEnd::FileEnd;
            break;
        }

        if (parsed == Parsed::EndRecord)
        {
            end_ = TrackEnd::EndRecord;
            break;
        }

        if (parsed == Parsed::CutShort)
        {
            end_ = TrackEnd::CutShort;
            break;
        }

        at = next;
        step = nextStep;
    }

    file_ = file;
    firstOffset_ = first;
    firstStep_ = firstStep;
    recordCount_ = count;

    return TrackError::None;
}

TrackCursor TrackSteps::records() const
{
    TrackCursor cursor;

    cursor.file_ = file_;
    cursor.offset_ = firstOffset_;
    cursor.step_ = firstStep_;
    cursor.left_ = recordCount_;

    return cursor;
}

} // namespace reborn::data
