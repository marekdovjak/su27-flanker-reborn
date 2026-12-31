// data's track writer (mission.md "Writing a track"): the head of a mission flown and the step records of every kind
// as the original's recorder writes them, read back by the track's own readers; every platform.
#include "data/Mission.h"
#include "data/TrackSteps.h"
#include "data/TrackWriter.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

using namespace reborn::data;

namespace
{
// A sink into a buffer of its own (static: a Symbian thread's stack is small); `failAt` makes the write that would
// reach that size fail.
class Bytes final : public TraceSink
{
public:
    bool write(std::span<const uint8_t> bytes) override
    {
        if (size_ + bytes.size() > failAt || size_ + bytes.size() > data_.size())
        {
            return false;
        }

        for (const uint8_t b : bytes)
        {
            data_[size_++] = b;
        }

        return true;
    }

    std::span<const uint8_t> bytes() const
    {
        return std::span<const uint8_t>(data_.data(), size_);
    }

    size_t size() const
    {
        return size_;
    }

    uint8_t at(size_t index) const
    {
        return data_[index];
    }

    void clear()
    {
        size_ = 0;
        failAt = SIZE_MAX;
    }

    // A mission file's parts, for the head's source.
    void u8(uint32_t value)
    {
        data_[size_++] = static_cast<uint8_t>(value);
    }

    void u16(uint32_t value)
    {
        u8(value);
        u8(value >> 8);
    }

    void u32(uint32_t value)
    {
        u16(value);
        u16(value >> 16);
    }

    void text(std::string_view chars)
    {
        for (const char c : chars)
        {
            u8(static_cast<uint8_t>(c));
        }
    }

    void string(std::string_view chars)
    {
        u16(static_cast<uint32_t>(chars.size()));
        text(chars);
    }

    size_t failAt = SIZE_MAX;

private:
    std::array<uint8_t, 8192> data_{};
    size_t size_ = 0;
};

Bytes source;
Bytes out;

using Six = std::array<int16_t, kTrackControlCount>;

// An FM10 mission: its head, a title with a 0 inside, a briefing, a flight group of an older file's size, a unit, a
// record of a type the original walks past, the records' end.
void olderMission()
{
    source.clear();
    source.text("FM10");
    source.u16(0x27);

    for (uint32_t i = 0; i < 0x27; ++i)
    {
        source.u8(i + 1);
    }

    source.string(std::string_view("Take-off\0junk", 13));
    source.string("Fly the circuit.");

    // A flight group: 20 bytes, one waypoint, no extras, no starting waypoint (older than FM15).
    source.u16(2 + 20 + 18);
    source.u16(1);
    source.u8(0);
    source.u8(1);
    source.u8(1); // side
    source.u8(0); // type
    source.u8(0); // one aircraft
    source.u8(1); // task
    source.u8(1); // waypoints
    source.u8(0); // extras

    for (uint32_t i = 0; i < 8; ++i)
    {
        source.u8(i == 0 ? 4 : 2);
    }

    source.u32(0);
    source.u32(100);
    source.u32(200);
    source.u32(300);
    source.u16(250);
    source.u16(1);
    source.u16(1);

    // A unit.
    source.u16(2 + 21);
    source.u16(2);

    for (uint32_t i = 0; i < 21; ++i)
    {
        source.u8(i == 2 ? 1 : i + 0x40);
    }

    // A type walked past.
    source.u16(2 + 3);
    source.u16(0x33);
    source.u8(7);
    source.u8(8);
    source.u8(9);
    source.u16(0);
}
} // namespace

TEST_CASE("track writer: the head of a mission flown, read back as a track")
{
    olderMission();

    Mission mission;

    REQUIRE(mission.open(source.bytes(), MissionStart::Fly) == MissionError::None);

    MissionHeadRecord head = mission.head();

    head.stamp = 1234; // the flight's seed

    const std::array<uint8_t, 11> callsign{'A', 'L', 'P', 'H', 'A'};

    out.clear();
    REQUIRE(writeTrackHead(out, mission, head, callsign));

    // The steps: one record of one key read in step 0.
    out.u8(0);
    out.u8(kTrackWritten | 1);
    out.u8(0x23);

    Mission track;

    REQUIRE(track.open(out.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(track.version() == MissionVersion::FM15);
    CHECK(track.head().stamp == 1234);
    CHECK(track.head().clock == mission.head().clock);
    CHECK(track.head().damageLevel == mission.head().damageLevel);
    CHECK(track.title() == "Take-off"); // as the original keeps it: to its first 0 byte
    CHECK(track.briefing() == "Fly the circuit.");
    CHECK(track.isTrack());
    CHECK(track.recordCount() == mission.recordCount() + 1);

    MissionRecordCursor read = track.records();
    MissionRecordCursor flown = mission.records();
    MissionRecord record;
    MissionRecord original;

    REQUIRE(read.next(record));
    CHECK(record.is(MissionRecordType::Callsign));
    CHECK(record.callsign() == "ALPHA");

    // Every record as it lay in the mission: the group of the older size reads its starting waypoint after it, as the
    // mission flown did.
    while (flown.next(original))
    {
        REQUIRE(read.next(record));
        CHECK(record.length == original.length);
        CHECK(record.type == original.type);
        REQUIRE(record.whole.size() == original.whole.size());

        for (size_t i = 0; i < record.whole.size(); ++i)
        {
            CHECK(record.whole[i] == original.whole[i]);
        }

        if (record.is(MissionRecordType::FlightGroup))
        {
            CHECK(record.flightGroup().startWaypoint == original.flightGroup().startWaypoint);
            CHECK(record.flightGroup().startWaypoint == 2 + 21); // the unit's length
        }
    }

    CHECK_FALSE(read.next(record));

    TrackSteps steps;

    REQUIRE(steps.open(out.bytes(), track.stepsOffset()) == TrackError::None);
    CHECK(steps.recordCount() == 1);

    // A write that fails at any place: false.
    for (size_t at = 0; at < track.stepsOffset(); ++at)
    {
        out.clear();
        out.failAt = at;
        CHECK_FALSE(writeTrackHead(out, mission, head, callsign));
    }
}

TEST_CASE("track writer: every kind of step record, read back at its step")
{
    out.clear();

    TrackStepWriter writer;

    CHECK_FALSE(writer.recording());
    writer.key(0x30); // not begun: nothing
    writer.stepEnd();
    writer.begin(out);
    CHECK(writer.recording());

    // Step 0: two keys and the throttle from 0.
    writer.key(0x30);
    writer.key(0);
    writer.key(0xB0);
    writer.controls(Six{0, 0, 0, 0, 0, 0x333}, 0, 0);
    writer.stepEnd();

    // Step 1: nothing. Step 2: the pitch and the roll, the look azimuth.
    writer.controls(Six{0, 0, 0, 0, 0, 0x333}, 0, 0);
    writer.stepEnd();
    writer.controls(Six{0, 0, -0x100, 0x200, 0, 0x333}, 0x400, 0);
    writer.stepEnd();

    // Step 3: the look elevation alone (the next free bit: the azimuth's).
    writer.controls(Six{0, 0, -0x100, 0x200, 0, 0x333}, 0x400, -0x80);
    writer.stepEnd();

    // Step 4: both angles and every control.
    writer.controls(Six{1, 2, 3, 4, 5, 6}, 0x401, -0x81);
    writer.stepEnd();
    CHECK(writer.recordsWritten() == 4);
    CHECK(writer.stepsEnded() == 5);
    CHECK_FALSE(writer.failed());

    const std::array<uint8_t, 40> expected{
        0, 0xE2, 0x30, 0xB0, 0x20, 0x33, 0x03,                   // step 0: keys, the throttle (bit 5)
        2, 0xE0, 0x4C, 0x00, 0xFF, 0x00, 0x02, 0x00, 0x04,       // step 2: pitch, roll, the azimuth
        1, 0xE0, 0x40, 0x80, 0xFF,                               // step 3: the elevation in 0x40
        1, 0xE0, 0xFF, 1,    0,    2,    0,    3,    0,    4, 0, // step 4: all of them
        5, 0,    6,    0,    0x01, 0x04, 0x7F, 0xFF,
    };

    REQUIRE(out.size() == expected.size());

    for (size_t i = 0; i < expected.size(); ++i)
    {
        CHECK(out.at(i) == expected[i]);
    }

    // Read back: each at its step; the elevation alone reads as the azimuth (the original's slip).
    TrackSteps steps;

    REQUIRE(steps.open(out.bytes(), 0) == TrackError::None);
    CHECK(steps.recordCount() == 4);
    CHECK(steps.lastStep() == 4);

    TrackCursor cursor = steps.records();
    TrackRecord record;

    REQUIRE(cursor.next(record));
    CHECK(record.step == 0);
    CHECK(record.keyCount == 2);
    CHECK(record.keys[0] == 0x30);
    CHECK(record.keys[1] == 0xB0);
    CHECK(record.hasControl(TrackControl::Throttle));
    CHECK(record.controls[5] == 0x333);
    REQUIRE(cursor.next(record));
    CHECK(record.step == 2);
    CHECK(record.controls[2] == -0x100);
    CHECK(record.controls[3] == 0x200);
    CHECK(record.lookAzimuth == 0x400);
    REQUIRE(cursor.next(record));
    CHECK(record.step == 3);
    CHECK(record.controlsMask == kTrackLookAzimuth);
    CHECK(record.lookAzimuth == -0x80);
    REQUIRE(cursor.next(record));
    CHECK(record.step == 4);
    CHECK(record.controlsMask == 0xFF);
    CHECK(record.lookAzimuth == 0x401);
    CHECK(record.lookElevation == -0x81);
    CHECK_FALSE(cursor.next(record));
}

TEST_CASE("track writer: 15 keys write the record at once, the next starts with 0 steps")
{
    out.clear();

    TrackStepWriter writer;

    writer.begin(out);
    writer.stepEnd();

    for (uint8_t key = 1; key <= 17; ++key)
    {
        writer.key(key);
    }

    CHECK(writer.recordsWritten() == 1); // the 15 keys at once
    writer.controls(Six{0, 0, 0, 0, 7, 0}, 0, 0);
    writer.stepEnd();
    CHECK(writer.recordsWritten() == 2);

    TrackSteps steps;

    REQUIRE(steps.open(out.bytes(), 0) == TrackError::None);

    TrackCursor cursor = steps.records();
    TrackRecord record;

    REQUIRE(cursor.next(record));
    CHECK(record.step == 1);
    CHECK(record.flags == (kTrackWritten | 15));
    CHECK(record.keyCount == 15);
    CHECK(record.keys[14] == 15);
    CHECK(record.controlsMask == 0);
    REQUIRE(cursor.next(record));
    CHECK(record.step == 1); // the same step: 0 steps after the first
    CHECK(record.keyCount == 2);
    CHECK(record.keys[0] == 16);
    CHECK(record.keys[1] == 17);
    CHECK(record.hasControl(TrackControl::Rudder));
    CHECK(record.controls[4] == 7);
    CHECK_FALSE(cursor.next(record));
}

TEST_CASE("track writer: steps of 255 and more, a bare 0xFF byte each")
{
    for (const uint32_t gap : {254u, 255u, 256u, 509u, 510u, 511u, 1000u})
    {
        CAPTURE(gap);
        out.clear();

        TrackStepWriter writer;

        writer.begin(out);
        writer.key(0x22);
        writer.stepEnd(); // step 0

        for (uint32_t i = 1; i < gap; ++i)
        {
            writer.controls(Six{}, 0, 0);
            writer.stepEnd();
        }

        writer.key(0xA2); // read before step `gap`
        writer.stepEnd();
        CHECK(writer.recordsWritten() == 2);

        // The bare 0xFF bytes: one each time the second record's count of steps reached 255.
        size_t bare = 0;

        for (size_t i = 3; i + 3 < out.size(); ++i)
        {
            bare += out.at(i) == 0xFF ? 1 : 0;
        }

        CHECK(bare == gap / 255);

        TrackSteps steps;

        REQUIRE(steps.open(out.bytes(), 0) == TrackError::None);

        TrackCursor cursor = steps.records();
        TrackRecord record;

        REQUIRE(cursor.next(record));
        CHECK(record.step == 0);
        REQUIRE(cursor.next(record));
        CHECK(record.step == gap);
        CHECK(record.keys[0] == 0xA2);
        CHECK(steps.lastStep() == gap);
        CHECK(steps.end() == TrackEnd::FileEnd);
    }

    // Steps after the last record: counted, never closed by one (0xFF bytes alone after it).
    out.clear();

    TrackStepWriter writer;

    writer.begin(out);
    writer.key(0x22);
    writer.stepEnd();

    for (uint32_t i = 0; i < 600; ++i)
    {
        writer.stepEnd();
    }

    CHECK(out.size() == 3 + 2);

    TrackSteps steps;

    REQUIRE(steps.open(out.bytes(), 0) == TrackError::None);
    CHECK(steps.recordCount() == 1);
    CHECK(steps.lastStep() == 0);
}

TEST_CASE("track writer: a write that fails, a record that would not fit")
{
    out.clear();
    out.failAt = 3;

    TrackStepWriter writer;

    writer.begin(out);
    writer.key(0x22);
    writer.key(0x23);
    writer.stepEnd();
    CHECK(writer.failed());
    writer.key(0x24);
    writer.stepEnd();
    CHECK(out.size() == 0);

    // The controls twice in a record (the simulation gives them once a step): the second fails.
    out.clear();
    writer.begin(out);
    writer.controls(Six{1, 2, 3, 4, 5, 6}, 7, 8);
    CHECK_FALSE(writer.failed());
    writer.controls(Six{9, 9, 9, 9, 9, 9}, 9, 9);
    CHECK(writer.failed());
}

TEST_CASE("track writer: a network game of a player who joined, read back with its packets")
{
    out.clear();

    MissionHeadRecord head{};

    head.stamp = 0x12345678;

    const std::array<uint8_t, sizeof(CallsignRecord)> callsign{'B', 'R', 'A', 'V', 'O'};
    WeatherRecord weather{};
    MissionFlightGroup group{};

    group.group.pilots[0] = 4;
    group.group.waypoints = 1;
    group.group.extraCount = 2;
    group.extra = {7, 8};

    const std::array<uint8_t, sizeof(WaypointRecord)> route{1, 2, 3};

    group.route = route;
    group.startWaypoint = 1;
    REQUIRE(writeNetworkGameMark(out, 3));
    REQUIRE(writeJoinedTrackHead(out, head, "Title", callsign, &weather, group));

    TrackStepWriter writer;

    writer.packet(0, 1, callsign); // not begun: nothing
    writer.begin(out);

    const std::array<uint8_t, 6> first{1, 2, 3, 4, 5, 6};

    writer.packet(0, 5000, first);
    writer.packet(2, 5063, {});
    writer.stepEnd();
    writer.key(0x30);
    writer.controls(Six{0, 0, 0x100, 0, 0, 0}, 0, 0);
    writer.packet(1, 0x80000001u, first);
    writer.stepEnd();
    writer.key(0xB0);
    writer.stepEnd();
    CHECK(writer.recordsWritten() == 4);
    CHECK_FALSE(writer.failed());

    Mission mission;

    REQUIRE(mission.open(out.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(mission.isNetworkGame());
    CHECK(mission.networkPlayer() == 3);
    CHECK(mission.version() == MissionVersion::FM15);
    CHECK(mission.head().stamp == 0x12345678);
    CHECK(mission.title() == "Title");
    CHECK(mission.briefing().empty());
    CHECK(mission.recordCount() == 3);

    MissionRecordCursor records = mission.records();
    MissionRecord record;

    REQUIRE(records.next(record));
    CHECK(record.callsign() == "BRAVO");
    REQUIRE(records.next(record));
    CHECK(record.is(MissionRecordType::Weather));
    REQUIRE(records.next(record));

    const MissionFlightGroup read = record.flightGroup();

    CHECK(read.group.pilots[0] == 4);
    CHECK(read.extra[1] == 8);
    REQUIRE(read.route.size() == route.size());
    CHECK(read.route[2] == 3);
    CHECK(read.startWaypoint == 1);

    REQUIRE(mission.isTrack());

    TrackSteps steps;

    REQUIRE(steps.open(out.bytes(), mission.stepsOffset()) == TrackError::None);

    TrackCursor cursor = steps.records();
    TrackRecord step;

    REQUIRE(cursor.next(step));
    CHECK(step.step == 0);
    CHECK(step.hasPacket);
    CHECK(step.packetSender == 0);
    CHECK(step.packetTime == 5000);
    REQUIRE(step.packet.size() == first.size());
    CHECK(step.packet[5] == 6);
    REQUIRE(cursor.next(step));
    CHECK(step.step == 0);
    CHECK(step.packetSender == 2);
    CHECK(step.packet.empty());
    REQUIRE(cursor.next(step));
    CHECK(step.step == 1);
    CHECK(step.keyCount == 1);
    CHECK(step.hasControl(TrackControl::Pitch));
    CHECK(step.packetTime == 0x80000001u);
    CHECK(step.packet.size() == first.size());
    REQUIRE(cursor.next(step));
    CHECK(step.step == 2);
    CHECK_FALSE(step.hasPacket);
    CHECK_FALSE(cursor.next(step));
}

TEST_CASE("track writer: the corrections' record, only with one on, another flight's left out")
{
    olderMission();

    Mission mission;

    REQUIRE(mission.open(source.bytes(), MissionStart::Fly) == MissionError::None);

    const std::array<uint8_t, 11> callsign{'A', 'L', 'P', 'H', 'A'};
    static std::array<uint8_t, 4096> kept;

    const auto written = [&](const Mission& from, Corrections corrections)
    {
        out.clear();
        REQUIRE(writeTrackHead(out, from, from.head(), callsign, corrections));
        out.u8(0);
        out.u8(kTrackWritten | 1);
        out.u8(0x23);
    };

    written(mission, {});

    const size_t plain = out.size();

    written(mission, {0x81});
    CHECK(out.size() == plain + 8);

    Mission track;

    REQUIRE(track.open(out.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(track.recordCount() == mission.recordCount() + 2);

    MissionRecordCursor read = track.records();
    MissionRecord record;

    REQUIRE(read.next(record));
    CHECK(record.is(MissionRecordType::Callsign));
    REQUIRE(read.next(record));
    CHECK(record.type == kCorrectionsRecord);
    REQUIRE(record.body.size() == 4);
    CHECK(record.body[0] == 0x81);
    CHECK((record.body[1] | record.body[2] | record.body[3]) == 0);

    // That track flown as a mission and recorded: this flight's corrections alone.
    REQUIRE(out.size() <= kept.size());

    const size_t length = out.size();

    for (size_t i = 0; i < length; ++i)
    {
        kept[i] = out.at(i);
    }

    Mission again;

    REQUIRE(again.open(std::span<const uint8_t>(kept.data(), length), MissionStart::Play) == MissionError::None);

    const auto recordsOf = [&](Corrections corrections)
    {
        written(again, corrections);

        Mission one;

        CHECK(one.open(out.bytes(), MissionStart::Play) == MissionError::None);

        MissionRecordCursor cursor = one.records();
        MissionRecord r;
        uint32_t count = 0;

        while (cursor.next(r))
        {
            count += r.type == kCorrectionsRecord ? 1 : 0;
        }

        return count;
    };

    CHECK(recordsOf({}) == 0);
    CHECK(recordsOf({2}) == 1);
}

TEST_CASE("track writer: the object detail's record, only for a flight with its own, another flight's left out")
{
    olderMission();

    Mission mission;

    REQUIRE(mission.open(source.bytes(), MissionStart::Fly) == MissionError::None);
    CHECK(recordedObjectDetail(mission) == kGameObjectDetail);

    const std::array<uint8_t, 11> callsign{'A', 'L', 'P', 'H', 'A'};
    static std::array<uint8_t, 4096> kept;

    const auto written = [&](const Mission& from, int32_t detail)
    {
        out.clear();
        REQUIRE(writeTrackHead(out, from, from.head(), callsign, {}, detail));
        out.u8(0);
        out.u8(kTrackWritten | 1);
        out.u8(0x23);
    };

    // The game's own: the track is the original's to the byte.
    written(mission, kGameObjectDetail);

    const size_t plain = out.size();

    written(mission, 3);
    CHECK(out.size() == plain + 5);

    Mission track;

    REQUIRE(track.open(out.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(track.recordCount() == mission.recordCount() + 2);
    CHECK(recordedObjectDetail(track) == 3);
    written(mission, 0);
    REQUIRE(track.open(out.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(recordedObjectDetail(track) == 0);

    // That track flown as a mission again: this flight's detail alone.
    REQUIRE(out.size() <= kept.size());

    const size_t length = out.size();

    for (size_t i = 0; i < length; ++i)
    {
        kept[i] = out.at(i);
    }

    Mission again;

    REQUIRE(again.open(std::span<const uint8_t>(kept.data(), length), MissionStart::Play) == MissionError::None);
    written(again, 2);

    Mission one;

    REQUIRE(one.open(out.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(recordedObjectDetail(one) == 2);

    MissionRecordCursor cursor = one.records();
    MissionRecord r;
    uint32_t count = 0;

    while (cursor.next(r))
    {
        count += r.type == kObjectDetailRecord ? 1 : 0;
    }

    CHECK(count == 1);
    written(again, kGameObjectDetail);
    REQUIRE(one.open(out.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(recordedObjectDetail(one) == kGameObjectDetail);

    // What an option names.
    int32_t detail = 7;

    CHECK(readObjectDetail("game", detail));
    CHECK(detail == kGameObjectDetail);
    CHECK(readObjectDetail("2", detail));
    CHECK(detail == 2);

    for (const char* wrong : {"", "4", "-1", "22", "all"})
    {
        CHECK_FALSE(readObjectDetail(wrong, detail));
    }
}

TEST_CASE("corrections: their names, all and none")
{
    Corrections read{0x4};

    CHECK(readCorrections("none", read));
    CHECK_FALSE(read.any());
    CHECK(readCorrections("all", read));
    CHECK(read == kAllCorrections);
    CHECK(readCorrections("drop-scatter,nearest-mount", read));
    CHECK(read.bits == 0x81);

    for (const std::string_view wrong : {"", "drop-scatter,", ",", "All", "drop scatter"})
    {
        CHECK_FALSE(readCorrections(wrong, read));
        CHECK(read.bits == 0x81);
    }

    uint32_t together = 0;

    for (const CorrectionName& one : kCorrectionNames)
    {
        CHECK(readCorrections(one.name, read));
        CHECK(read.bits == static_cast<uint32_t>(one.correction));
        CHECK((together & read.bits) == 0);
        together |= read.bits;
    }

    CHECK(together == kAllCorrections.bits);
}
