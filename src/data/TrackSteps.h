// A track's step records (*.TRK after its mission and the mark, Mission::stepsOffset()): each read at a step of the
// flight, with the keys pressed and let go, the controls and look angles that changed, a network packet; the track
// ends where the original stops playing it (.claude/docs/mission.md "The step records"). Every record is checked
// when the steps are opened. Reads the bytes given whole.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::data
{

// A record's flags byte.
enum TrackFlag : uint8_t
{
    kTrackKeyCount = 0x0F, // the key bytes that follow
    kTrackPacket = 0x10,   // a network packet follows
    kTrackWritten = 0x60,  // both set in every record the original writes
    kTrackControls = 0x80, // the controls that changed follow
};

// The controls' mask: bits 0..5 the six controls (TrackControl), then the look angles.
enum TrackControlBit : uint8_t
{
    kTrackLookAzimuth = 0x40,
    kTrackLookElevation = 0x80,
};

// The six controls a record can carry, in the mask's order (bit 1 << index).
enum class TrackControl : uint8_t
{
    KeyBits, // the controls' keyboard bits
    Buttons,
    Pitch,
    Roll,
    Rudder,
    Throttle,
};

inline constexpr uint8_t kTrackKeyReleased = 0x80; // a key byte's bit: let go (else pressed); the rest its scan code
inline constexpr size_t kTrackControlCount = 6;
inline constexpr size_t kTrackMaxKeys = 15;

// A step record.
struct TrackRecord
{
    size_t offset = 0; // of its flags byte in the file
    uint32_t step = 0; // the step of the flight it is read in: 0 the first (its clock the mission head's)
    uint8_t flags = 0;
    uint8_t keyCount = 0; // the key bytes read (fewer than flags & kTrackKeyCount only in a record cut short)
    std::array<uint8_t, kTrackMaxKeys> keys{};
    uint8_t controlsMask = 0; // the controls and look angles that follow (0 without kTrackControls)
    std::array<int16_t, kTrackControlCount> controls{}; // those of the mask's bits 0..5; 0 for the others
    int16_t lookAzimuth = 0;                            // with kTrackLookAzimuth
    int16_t lookElevation = 0;                          // with kTrackLookElevation
    bool hasPacket = false;
    int32_t packetSender = 0;
    uint32_t packetTime = 0; // the recording player's own time when it was taken in, in ms
    std::span<const uint8_t> packet;
    // The original stops here: controls without both written bits. Its keys are read and handled, its mask read, the
    // rest not; the flight ends before this step's objects.
    bool ends = false;
    // The file ends inside this record (or it is a record of no bytes after the last step bytes): the original reads
    // what is there, its reads past the end fail, and it stops at its next step bytes. The last record.
    bool cutShort = false;

    bool hasControl(TrackControl control) const
    {
        return (controlsMask & (1u << static_cast<unsigned>(control))) != 0;
    }
};

// Where the track ends.
enum class TrackEnd : uint8_t
{
    FileEnd,   // the file ends after the last record (or its 0xFF step bytes)
    EndRecord, // the last record ends the track (TrackRecord::ends)
    CutShort,  // the file ends inside the last record (TrackRecord::cutShort)
};

enum class TrackError : uint8_t
{
    None,
    NoRecords, // no step bytes, or no byte of a record after them
};

// The error in words, for a message.
std::string_view trackErrorText(TrackError error);

class TrackCursor
{
public:
    // The next record; false after the last.
    bool next(TrackRecord& record);

private:
    friend class TrackSteps;
    std::span<const uint8_t> file_;
    size_t offset_ = 0;
    uint32_t step_ = 0;
    uint32_t left_ = 0;
};

class TrackSteps
{
public:
    // The step records from `offset` (Mission::stepsOffset()) of the file, walked to the last; on an error
    // badOffset() is the byte where the steps start. The bytes must live while the steps are used.
    TrackError open(std::span<const uint8_t> file, size_t offset);

    uint32_t recordCount() const
    {
        return recordCount_;
    }

    // The step the last record is read in: the flight ends as that step's records are read (unless the track's
    // keys end it before), and the step itself does not run.
    uint32_t lastStep() const
    {
        return lastStep_;
    }

    TrackEnd end() const
    {
        return end_;
    }

    TrackCursor records() const;

    size_t badOffset() const
    {
        return badOffset_;
    }

private:
    std::span<const uint8_t> file_;
    uint32_t firstStep_ = 0;
    size_t firstOffset_ = 0;
    uint32_t recordCount_ = 0;
    uint32_t lastStep_ = 0;
    TrackEnd end_ = TrackEnd::FileEnd;
    size_t badOffset_ = 0;
};

} // namespace reborn::data
