// data's mission and track files on files written here: every version, the extra head, every record kind, a track's
// step records, damaged files refused with their reason; every platform. The game's own files: MissionGameTests.cpp
// (the desktop, with the game).
#include "data/Mission.h"
#include "data/TrackSteps.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>

using namespace reborn::data;

namespace
{
// A file written by a test. Static: a briefing of 16,000 characters is more than a Symbian thread's stack should carry.
class Writer
{
public:
    void clear()
    {
        size_ = 0;
    }

    size_t size() const
    {
        return size_;
    }

    std::span<const uint8_t> bytes() const
    {
        return std::span<const uint8_t>(data_.data(), size_);
    }

    std::span<const uint8_t> first(size_t size) const
    {
        return std::span<const uint8_t>(data_.data(), size);
    }

    uint8_t& at(size_t index)
    {
        return data_[index];
    }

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

    void repeat(uint8_t value, size_t count)
    {
        for (size_t i = 0; i < count; ++i)
        {
            u8(value);
        }
    }

    void set16(size_t at, uint32_t value)
    {
        data_[at] = static_cast<uint8_t>(value);
        data_[at + 1] = static_cast<uint8_t>(value >> 8);
    }

    // A record: its length (the type and body) written once the body is.
    size_t beginRecord(int16_t type)
    {
        const size_t start = size_;

        u16(0);
        u16(static_cast<uint16_t>(type));

        return start;
    }

    void endRecord(size_t start)
    {
        set16(start, static_cast<uint32_t>(size_ - start - 2));
    }

private:
    std::array<uint8_t, 40000> data_{};
    size_t size_ = 0;
};

Writer file;
Writer copy;
std::array<char, 16010> longText;

constexpr uint32_t kClock = 739200;
constexpr uint32_t kStamp = 0x1660;

// The version, the head (its length 0x27), the title and the briefing.
void missionHead(std::string_view version, std::string_view title = "Airmanship",
                 std::string_view briefing = "Take off.")
{
    file.clear();
    file.text(version);
    file.u16(0x27);
    file.u16(0x0201); // unused
    file.u32(kClock);
    file.u32(kStamp);
    file.u8(1); // player's side
    file.u8(1); // the bare kind's flag
    file.u8(0); // skills
    file.u8(3);
    file.u8(kOptionLenientTouchdown | kOptionMapShowsAll);
    file.repeat(0xEE, 23);
    file.u8(2); // damage level
    file.string(title);
    file.string(briefing);
}

// A flight group of `waypoints` points and `extras` values; the starting waypoint written when `start` is not 0.
void flightGroup(uint8_t side, uint8_t type, uint8_t countMinus1, uint8_t waypoints, uint8_t extras, uint16_t start)
{
    const size_t record = file.beginRecord(1);

    file.u8(0x40);
    file.u8(7);
    file.u8(side);
    file.u8(type);
    file.u8(countMinus1);
    file.u8(6);
    file.u8(waypoints);
    file.u8(extras);

    for (uint32_t i = 0; i < 8; ++i)
    {
        file.u8(i == 0 ? 4 : i);
    }

    file.u32(static_cast<uint32_t>(-16));

    for (uint32_t i = 0; i < extras; ++i)
    {
        file.u32(0x10000 + i);
    }

    for (uint32_t i = 0; i < waypoints; ++i)
    {
        file.u32(1000 * i + 1);
        file.u32(static_cast<uint32_t>(-2 - static_cast<int32_t>(i)));
        file.u32(3 + i);
        file.u16(static_cast<uint16_t>(-150));
        file.u16(i);
        file.u16(i == 0 ? countMinus1 + 1u : 1u);
    }

    if (start != 0)
    {
        file.u16(start);
    }

    file.endRecord(record);
}

void unit(uint8_t side, uint8_t type)
{
    const size_t record = file.beginRecord(2);

    file.u8(0x80);
    file.u8(2);
    file.u8(side);
    file.u8(type);
    file.u32(100);
    file.u32(static_cast<uint32_t>(-200));
    file.u32(300);
    file.u16(static_cast<uint16_t>(-0x4000));
    file.u8(5);
    file.u16(0x1234);
    file.endRecord(record);
}

// Every other record kind once, and one the original walks past.
void otherRecords()
{
    size_t record = file.beginRecord(8);

    file.u16(0x40 | 0x100);
    file.u32(0);
    file.u32(0x2000);
    file.endRecord(record);

    record = file.beginRecord(10);
    file.u16(0x4000);
    file.u16(340);

    for (uint32_t i = 0; i < 12; ++i)
    {
        file.u16(0x100 + i); // fuel, thrust, turbulence, winds
    }

    file.repeat(0xAA, 12);
    file.u32(0x12345);
    file.repeat(0xBB, 4);
    file.u16(1);
    file.repeat(0xCC, 2);
    file.endRecord(record);

    record = file.beginRecord(0xC);
    file.u8(1);
    file.u32(10);
    file.u32(20);
    file.u32(static_cast<uint32_t>(-30));
    file.endRecord(record);

    record = file.beginRecord(0x15);
    file.u32(1);
    file.u32(2);
    file.u32(3);
    file.u16(50);
    file.u16(600);
    file.u32(7000);
    file.endRecord(record);

    record = file.beginRecord(0x16);
    file.u16(0x99);
    file.u32(4);
    file.u32(5);
    file.u32(6);
    file.u16(0x2000);
    file.u32(8000);
    file.endRecord(record);

    record = file.beginRecord(0x1E);
    file.text("Remote");
    file.repeat(0, 5);
    file.endRecord(record);

    record = file.beginRecord(0x17); // a type the original does not read from a file
    file.text("skip");
    file.endRecord(record);
}

MissionError opened(std::span<const uint8_t> bytes, MissionStart start = MissionStart::Play)
{
    Mission mission;

    return mission.open(bytes, start);
}

// A track: a mission with a flight group, then its step records.
void trackMission()
{
    missionHead("FM10");
    flightGroup(1, 0, 0, 3, 1, 0);
    file.u16(0);
    file.u16(Mission::kTrackMark);
}

TrackError openedSteps(std::span<const uint8_t> bytes, size_t offset)
{
    TrackSteps steps;

    return steps.open(bytes, offset);
}
} // namespace

TEST_CASE("mission: an FM10 file with every record kind")
{
    missionHead("FM10");
    flightGroup(1, 0, 1, 3, 2, 0);
    unit(4, 0x1C);
    otherRecords();
    file.u16(0);

    Mission mission;

    REQUIRE(mission.open(file.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(mission.version() == MissionVersion::FM10);
    CHECK(mission.readAs() == MissionVersion::FM10);
    CHECK(mission.extraHead().empty());
    CHECK(mission.head().clock == kClock);
    CHECK(mission.head().stamp == kStamp);
    CHECK(mission.head().playerSide == 1);
    CHECK(mission.head().bareKindFlag == 1);
    CHECK(mission.head().minSkill == 0);
    CHECK(mission.head().maxSkill == 3);
    CHECK(mission.head().options == (kOptionLenientTouchdown | kOptionMapShowsAll));
    CHECK(mission.head().damageLevel == 2);
    CHECK(mission.title() == "Airmanship");
    CHECK(mission.briefing() == "Take off.");
    CHECK(mission.recordCount() == 9);
    CHECK(mission.recordsEnd() == MissionRecordsEnd::Zero);
    CHECK_FALSE(mission.isTrack());

    MissionRecordCursor cursor = mission.records();
    MissionRecord record;

    REQUIRE(cursor.next(record));
    REQUIRE(record.is(MissionRecordType::FlightGroup));

    const MissionFlightGroup group = record.flightGroup();

    CHECK(group.group.flags == 0x40);
    CHECK(group.group.number == 7);
    CHECK(group.group.side == 1);
    CHECK(group.group.type == 0);
    CHECK(group.aircraft() == 2);
    CHECK(group.group.task == 6);
    CHECK(group.group.waypoints == 3);
    CHECK(group.group.extraCount == 2);
    CHECK(group.group.pilots[0] == 4);
    CHECK(group.group.pilots[7] == 7);
    CHECK(group.group.startTime == -16);
    CHECK(group.extra[0] == 0x10000);
    CHECK(group.extra[1] == 0x10001);
    CHECK(group.extra[2] == 0);
    CHECK(group.startWaypoint == 1);

    const WaypointRecord last = group.waypoint(2);

    CHECK(last.x == 2001);
    CHECK(last.y == -4);
    CHECK(last.z == 5);
    CHECK(last.speed == -150);
    CHECK(last.kind == 2);
    CHECK(last.count == 1);
    CHECK(group.waypoint(0).count == 2);

    REQUIRE(cursor.next(record));
    REQUIRE(record.is(MissionRecordType::Unit));

    const UnitRecord unitRecord = record.as<UnitRecord>();

    CHECK(unitRecord.flags == 0x80);
    CHECK(unitRecord.side == 4);
    CHECK(unitRecord.type == 0x1C);
    CHECK(unitRecord.x == 100);
    CHECK(unitRecord.y == -200);
    CHECK(unitRecord.z == 300);
    CHECK(unitRecord.heading == -0x4000);
    CHECK(unitRecord.skill == 5);
    CHECK(unitRecord.kind == 0x1234);

    REQUIRE(cursor.next(record));
    REQUIRE(record.is(MissionRecordType::Failure));

    const FailureRecord failure = record.as<FailureRecord>();

    CHECK(failure.failures == 0x140);
    CHECK(failure.time == 0);
    CHECK(failure.upTo == 0x2000);

    REQUIRE(cursor.next(record));
    REQUIRE(record.is(MissionRecordType::Weather));

    const WeatherRecord weather = record.as<WeatherRecord>();

    CHECK(weather.density == 0x4000);
    CHECK(weather.soundSpeed == 340);
    CHECK(weather.fuelScale == 0x100);
    CHECK(weather.turbulenceLow == 0x105);
    CHECK(weather.windHighX == 0x106);
    CHECK(weather.windLowZ == 0x10B);
    CHECK(weather.cloudHeight == 0x12345);
    CHECK(weather.clouds == 1);

    REQUIRE(cursor.next(record));
    REQUIRE(record.is(MissionRecordType::TargetMark));

    const TargetMarkRecord mark = record.as<TargetMarkRecord>();

    CHECK(mark.mode == 1);
    CHECK(mark.x == 10);
    CHECK(mark.z == -30);

    REQUIRE(cursor.next(record));
    REQUIRE(record.is(MissionRecordType::MapHit));

    const MapHitRecord hit = record.as<MapHitRecord>();

    CHECK(hit.y == 2);
    CHECK(hit.damage == 50);
    CHECK(hit.radius == 600);
    CHECK(hit.clock == 7000);

    REQUIRE(cursor.next(record));
    REQUIRE(record.is(MissionRecordType::Crater));

    const CraterRecord crater = record.as<CraterRecord>();

    CHECK(crater.kind == 0x99);
    CHECK(crater.z == 6);
    CHECK(crater.heading == 0x2000);
    CHECK(crater.clock == 8000);

    REQUIRE(cursor.next(record));
    REQUIRE(record.is(MissionRecordType::Callsign));
    CHECK(record.callsign() == "Remote");

    REQUIRE(cursor.next(record));
    CHECK(record.type == 0x17);
    CHECK(record.length == 6);
    CHECK(record.body.size() == 4);
    CHECK(record.body[0] == 's');
    CHECK_FALSE(cursor.next(record));
}

TEST_CASE("mission: the versions, and FM15's starting waypoint")
{
    constexpr std::string_view kVersions[] = {"FM10", "FM11", "FM12", "FM15"};

    for (size_t i = 0; i < 4; ++i)
    {
        missionHead(kVersions[i]);
        flightGroup(0, 0x27, 7, 0x20, 12, i == 3 ? 5 : 0); // every limit at its highest
        file.u16(0);

        Mission mission;

        REQUIRE(mission.open(file.bytes(), MissionStart::Play) == MissionError::None);
        CHECK(mission.version() == static_cast<MissionVersion>(i));
        CHECK(missionVersionText(mission.version()) == kVersions[i]);

        MissionRecordCursor cursor = mission.records();
        MissionRecord record;

        REQUIRE(cursor.next(record));

        const MissionFlightGroup group = record.flightGroup();

        CHECK(group.aircraft() == 8);
        CHECK(group.extra[11] == 0x1000B);
        CHECK(group.waypoint(31).x == 31001);
        CHECK(group.startWaypoint == (i == 3 ? 5 : 1));
    }

    missionHead("FM13");
    CHECK(opened(file.bytes()) == MissionError::UnknownVersion);
    missionHead("fm10");
    CHECK(opened(file.bytes()) == MissionError::UnknownVersion);
    CHECK(opened(file.first(3)) == MissionError::NoVersion);
    CHECK(opened(file.first(0)) == MissionError::NoVersion);
}

TEST_CASE("mission: an older file flown reads as FM15, the starting waypoint after its group's record")
{
    missionHead("FM10");
    flightGroup(1, 0, 0, 2, 0, 0);
    unit(1, 0xFF);
    flightGroup(1, 0, 0, 2, 0, 0);
    file.u16(0);

    Mission mission;

    REQUIRE(mission.open(file.bytes(), MissionStart::Fly) == MissionError::None);
    CHECK(mission.version() == MissionVersion::FM10);
    CHECK(mission.readAs() == MissionVersion::FM15);

    MissionRecordCursor cursor = mission.records();
    MissionRecord record;

    REQUIRE(cursor.next(record));
    CHECK(record.flightGroup().startWaypoint == 2 + 0x15); // the unit record's length
    REQUIRE(cursor.next(record));
    CHECK(record.is(MissionRecordType::Unit));
    REQUIRE(cursor.next(record));
    CHECK(record.flightGroup().startWaypoint == 0); // the records' end
    CHECK_FALSE(cursor.next(record));

    // Played, the same file starts every group at waypoint 1.
    REQUIRE(mission.open(file.bytes(), MissionStart::Play) == MissionError::None);
    cursor = mission.records();
    REQUIRE(cursor.next(record));
    CHECK(record.flightGroup().startWaypoint == 1);

    // Flown, the 2 bytes after the last group must be in the file.
    CHECK(opened(file.first(file.size() - 2), MissionStart::Fly) == MissionError::RecordCutShort);
    CHECK(opened(file.first(file.size() - 2), MissionStart::Play) == MissionError::None);

    // An FM15 file flown reads as it is.
    missionHead("FM15");
    flightGroup(1, 0, 0, 2, 0, 3);
    REQUIRE(mission.open(file.bytes(), MissionStart::Fly) == MissionError::None);
    cursor = mission.records();
    REQUIRE(cursor.next(record));
    CHECK(record.flightGroup().startWaypoint == 3);
    CHECK(mission.recordsEnd() == MissionRecordsEnd::FileEnd);
}

TEST_CASE("mission: an FM15 file's group of an older size reads its starting waypoint after its record")
{
    // As the original's recorder copies an older mission's groups into the FM15 track it writes.
    missionHead("FM15");
    flightGroup(1, 0, 0, 2, 0, 0);
    unit(1, 0xFF);
    flightGroup(1, 0, 0, 2, 1, 0);
    file.u16(0);

    for (const MissionStart start : {MissionStart::Play, MissionStart::Fly})
    {
        Mission mission;

        REQUIRE(mission.open(file.bytes(), start) == MissionError::None);

        MissionRecordCursor cursor = mission.records();
        MissionRecord record;

        REQUIRE(cursor.next(record));
        CHECK(record.flightGroup().startWaypoint == 2 + 0x15); // the unit record's length
        CHECK(record.whole.size() == record.length);
        CHECK(record.body.size() == record.length); // its 2 bytes more past the record
        REQUIRE(cursor.next(record));
        CHECK(record.is(MissionRecordType::Unit));
        REQUIRE(cursor.next(record));
        CHECK(record.flightGroup().group.extraCount == 1);
        CHECK(record.flightGroup().startWaypoint == 0); // the records' end
        CHECK_FALSE(cursor.next(record));

        // The 2 bytes after the last group must be in the file.
        CHECK(opened(file.first(file.size() - 2), start) == MissionError::RecordCutShort);
    }
}

TEST_CASE("mission: the extra head")
{
    missionHead("FM11", "Title", "Briefing");
    copy.clear();
    copy.text(".mit");
    copy.string("campaign");

    for (const uint8_t b : file.bytes())
    {
        copy.u8(b);
    }

    copy.u16(0);

    Mission mission;

    REQUIRE(mission.open(copy.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(mission.extraHead() == "campaign");
    CHECK(mission.version() == MissionVersion::FM11);
    CHECK(mission.head().stamp == kStamp);
    CHECK(mission.title() == "Title");
    CHECK(mission.briefing() == "Briefing");

    // The original skips the name up to its first 0 byte: with a name "cam\0aign" it looks for the title 5 bytes
    // early, inside the head, where it finds a length past the end.
    copy.at(9) = 0;
    CHECK(mission.open(copy.bytes(), MissionStart::Play) == MissionError::TextCutShort);
    CHECK(mission.badOffset() == 4 + 2 + 8 + 4 + 2 + 0x27 - 5);
    copy.at(9) = 'p';

    // Cut in the name or the version after it.
    CHECK(opened(copy.first(5)) == MissionError::ExtraHeadCutShort);
    CHECK(opened(copy.first(14)) == MissionError::ExtraHeadCutShort);
    CHECK(opened(copy.first(17)) == MissionError::ExtraHeadCutShort);
}

TEST_CASE("mission: a recorded network game is played, not flown")
{
    file.clear();
    file.text("F=12");
    file.u32(1);

    Mission mission;

    CHECK(mission.open(file.bytes(), MissionStart::Play) == MissionError::NoVersion);
    CHECK(mission.open(file.bytes(), MissionStart::Fly) == MissionError::NetworkGame);
    CHECK_FALSE(mission.isNetworkGame());
    CHECK(missionErrorText(MissionError::NetworkGame).find("network") != std::string_view::npos);
    file.clear();
    file.text(".mit");
    file.string("x");
    file.text("F=12");
    file.u32(1);
    CHECK(mission.open(file.bytes(), MissionStart::Fly) == MissionError::NetworkGame);
    CHECK(mission.badOffset() == 7);
    file.text("FM99");
    CHECK(mission.open(file.bytes(), MissionStart::Play) == MissionError::UnknownVersion);
    CHECK(mission.badOffset() == 15);
}

TEST_CASE("mission: the title and the briefing as the original keeps them")
{
    for (size_t i = 0; i < longText.size(); ++i)
    {
        longText[i] = static_cast<char>('a' + i % 26);
    }

    const std::string_view title(longText.data(), 200);
    const std::string_view briefing(longText.data(), 16010);

    missionHead("FM10", title, briefing);
    file.u16(0);

    Mission mission;

    REQUIRE(mission.open(file.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(mission.title().size() == Mission::kMaxTitle);
    CHECK(mission.briefing().size() == Mission::kMaxBriefing);
    CHECK(mission.title() == title.substr(0, 128));

    missionHead("FM10", std::string_view("ab\0cd", 5), "");
    REQUIRE(mission.open(file.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(mission.title() == "ab");
    CHECK(mission.briefing().empty());
    CHECK(mission.recordsEnd() == MissionRecordsEnd::FileEnd);
    CHECK(mission.recordCount() == 0);

    // A head length other than 0x27: the head is read after it all the same, the title found by it.
    missionHead("FM10", "T", "B");
    copy.clear();

    for (size_t i = 0; i < 6 + 0x27; ++i)
    {
        copy.u8(file.bytes()[i]);
    }

    copy.u16(0xFFFF); // two bytes more in the head

    for (size_t i = 6 + 0x27; i < file.size(); ++i)
    {
        copy.u8(file.bytes()[i]);
    }

    copy.set16(4, 0x29);
    REQUIRE(mission.open(copy.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(mission.title() == "T");
    CHECK(mission.briefing() == "B");
}

TEST_CASE("mission: how the records end")
{
    missionHead("FM10");
    unit(0, 1);

    Mission mission;

    REQUIRE(mission.open(file.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(mission.recordsEnd() == MissionRecordsEnd::FileEnd);
    CHECK(mission.recordCount() == 1);

    // One byte of a length: the original's read fails there too.
    file.u8(0);
    REQUIRE(mission.open(file.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(mission.recordsEnd() == MissionRecordsEnd::FileEnd);

    // A record the original walks past running past the end: the records end there.
    missionHead("FM10");
    unit(0, 1);
    file.u16(0x2000);
    file.u16(0x5420);
    file.text("garbage");
    REQUIRE(mission.open(file.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(mission.recordsEnd() == MissionRecordsEnd::PastEnd);
    CHECK(mission.recordCount() == 1);
    CHECK_FALSE(mission.isTrack());

    // Bytes after the 0 length are not read; a mark there makes a track.
    missionHead("FM10");
    file.u16(0);
    file.text("tail");
    REQUIRE(mission.open(file.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(mission.recordsEnd() == MissionRecordsEnd::Zero);
    CHECK_FALSE(mission.isTrack());
    trackMission();

    const size_t stepsAt = file.size();

    REQUIRE(mission.open(file.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(mission.isTrack());
    CHECK(mission.stepsOffset() == stepsAt);
    CHECK(opened(file.first(file.size() - 1)) == MissionError::None);
    REQUIRE(mission.open(file.first(file.size() - 1), MissionStart::Play) == MissionError::None);
    CHECK_FALSE(mission.isTrack());
}

TEST_CASE("mission: damaged files are refused with their reason")
{
    Mission mission;

    missionHead("FM10");

    const size_t headEnd = 6 + 0x27;

    CHECK(opened(file.first(5)) == MissionError::HeadCutShort);
    CHECK(opened(file.first(headEnd - 1)) == MissionError::HeadCutShort);
    CHECK(opened(file.first(headEnd)) == MissionError::TextCutShort);
    CHECK(opened(file.first(headEnd + 3)) == MissionError::TextCutShort);
    CHECK(opened(file.first(file.size() - 1)) == MissionError::TextCutShort);
    CHECK(mission.open(file.first(file.size() - 1), MissionStart::Play) == MissionError::TextCutShort);
    CHECK(mission.badOffset() == headEnd + 2 + 10);
    CHECK(mission.title().empty()); // nothing kept of a refused file

    const auto damaged = [&](uint8_t side, uint8_t type, uint8_t countMinus1, uint8_t waypoints, uint8_t extras)
    {
        missionHead("FM12");
        unit(0, 1);

        const size_t at = file.size();

        flightGroup(side, type, countMinus1, waypoints, extras, 0);
        file.u16(0);

        const MissionError error = mission.open(file.bytes(), MissionStart::Play);

        CHECK((error == MissionError::None || mission.badOffset() == at));

        return error;
    };

    CHECK(damaged(4, 0x27, 7, 0x20, 12) == MissionError::None);
    CHECK(damaged(5, 0, 0, 1, 0) == MissionError::GroupSide);
    CHECK(damaged(0xFF, 0, 0, 1, 0) == MissionError::GroupSide);
    CHECK(damaged(0, 0x28, 0, 1, 0) == MissionError::GroupType);
    CHECK(damaged(0, 0, 0, 0x21, 0) == MissionError::GroupWaypoints);
    CHECK(damaged(0, 0, 0, 1, 13) == MissionError::GroupExtras);
    CHECK(damaged(0, 0, 8, 1, 0) == MissionError::GroupAircraft);

    missionHead("FM10");
    unit(5, 1);
    CHECK(opened(file.bytes()) == MissionError::UnitSide);

    // A record's length other than its type's size, or 1.
    missionHead("FM10");
    unit(0, 1);
    file.set16(file.size() - 2 - sizeof(UnitRecord) - 2, static_cast<uint32_t>(2 + sizeof(UnitRecord) + 1));
    file.u8(0);
    file.u16(0);
    CHECK(opened(file.bytes()) == MissionError::RecordSize);
    missionHead("FM11");
    flightGroup(0, 0, 0, 2, 1, 7); // a starting waypoint in a file before FM15
    CHECK(opened(file.bytes()) == MissionError::RecordSize);
    missionHead("FM15");

    const size_t groupAt = file.size();

    flightGroup(0, 0, 0, 2, 1, 7);
    file.set16(groupAt, static_cast<uint32_t>(file.size() - groupAt - 2 + 2));
    file.u16(0); // 2 bytes longer than an FM15 group (an older size reads its waypoint past it: the case below)
    CHECK(opened(file.bytes()) == MissionError::RecordSize);
    missionHead("FM10");
    file.u16(1);
    file.u16(0x17);
    file.u16(0);
    CHECK(opened(file.bytes()) == MissionError::RecordSize);

    // Records cut short: in the length's type, in the body of each kind the original reads.
    missionHead("FM10");

    const size_t recordsAt = file.size();

    flightGroup(1, 0, 0, 3, 1, 0);
    unit(1, 2);
    otherRecords();

    const size_t end = file.size();

    for (size_t size = recordsAt + 3; size < end; ++size)
    {
        const MissionError error = opened(file.first(size));

        CHECK((error == MissionError::RecordCutShort || error == MissionError::None));
    }

    CHECK(opened(file.first(recordsAt + 3)) == MissionError::RecordCutShort);
    CHECK(opened(file.first(recordsAt + 4 + 0x13)) == MissionError::RecordCutShort);
    CHECK(opened(file.first(end - 2)) == MissionError::None);           // the unknown record past the end
    CHECK(opened(file.first(end - 5)) == MissionError::RecordCutShort); // its type cut
    CHECK(opened(file.first(end - 9)) == MissionError::RecordCutShort); // the callsign cut
    CHECK(opened(file.first(end)) == MissionError::None);

    CHECK(missionErrorText(MissionError::GroupAircraft) == "a flight group has more than 8 aircraft");
}

TEST_CASE("mission: any file cut short or with a byte changed is refused or read, never past its end")
{
    missionHead("FM11");
    flightGroup(1, 0, 1, 3, 1, 0);
    unit(1, 0xFF);
    otherRecords();
    file.u16(0);
    file.u16(Mission::kTrackMark);
    file.u8(0);
    file.u8(0x60);
    copy.clear();

    for (const uint8_t b : file.bytes())
    {
        copy.u8(b);
    }

    Mission mission;

    for (size_t size = 0; size <= copy.size(); ++size)
    {
        if (mission.open(copy.first(size), MissionStart::Fly) == MissionError::None)
        {
            MissionRecordCursor cursor = mission.records();
            MissionRecord record;
            uint32_t count = 0;

            while (cursor.next(record))
            {
                CHECK(record.offset + 4 + record.body.size() <= size);
                ++count;
            }

            CHECK(count == mission.recordCount());
        }
    }

    for (size_t i = 0; i < copy.size(); ++i)
    {
        for (const uint8_t value : {uint8_t{0}, uint8_t{0x7F}, uint8_t{0xFF}})
        {
            const uint8_t was = copy.at(i);

            copy.at(i) = value;

            for (const MissionStart start : {MissionStart::Play, MissionStart::Fly})
            {
                if (mission.open(copy.bytes(), start) == MissionError::None)
                {
                    MissionRecordCursor cursor = mission.records();
                    MissionRecord record;

                    while (cursor.next(record))
                    {
                        CHECK(record.offset + 4 + record.body.size() <= copy.size());

                        if (record.is(MissionRecordType::FlightGroup))
                        {
                            const MissionFlightGroup group = record.flightGroup();

                            CHECK(group.route.size() == sizeof(WaypointRecord) * group.group.waypoints);
                        }
                    }
                }
            }

            copy.at(i) = was;
        }
    }
}

TEST_CASE("track: the step records")
{
    trackMission();

    const size_t stepsAt = file.size();

    file.u8(0xFF); // the first record is read in step 255 + 2
    file.u8(2);

    // keys and every control and look angle
    file.u8(0x60 | 0x80 | 2);
    file.u8(0x30);
    file.u8(0x30 | kTrackKeyReleased);
    file.u8(0xFF);

    for (uint32_t i = 0; i < 8; ++i)
    {
        file.u16(static_cast<uint16_t>(-100 - static_cast<int32_t>(i)));
    }

    file.u8(0); // the next record in the same step

    // a packet
    file.u8(0x60 | 0x10);
    file.u16(3);
    file.u32(static_cast<uint32_t>(-1));
    file.u32(123456);
    file.text("abc");
    file.u8(1);

    // fifteen keys, then the controls' pitch and the look elevation alone
    file.u8(0x60 | 0x80 | 15);

    for (uint32_t i = 0; i < 15; ++i)
    {
        file.u8(2 + i);
    }

    file.u8(0x04 | kTrackLookElevation);
    file.u16(77);
    file.u16(static_cast<uint16_t>(-77));
    file.u8(0xFF); // and 0xFF bytes at the end: the track ends with that record
    file.u8(0xFF);

    Mission mission;

    REQUIRE(mission.open(file.bytes(), MissionStart::Play) == MissionError::None);
    REQUIRE(mission.isTrack());
    CHECK(mission.stepsOffset() == stepsAt);

    TrackSteps steps;

    REQUIRE(steps.open(file.bytes(), mission.stepsOffset()) == TrackError::None);
    CHECK(steps.recordCount() == 3);
    CHECK(steps.end() == TrackEnd::FileEnd);
    CHECK(steps.lastStep() == 258);

    TrackCursor cursor = steps.records();
    TrackRecord record;

    REQUIRE(cursor.next(record));
    CHECK(record.offset == stepsAt + 2);
    CHECK(record.step == 257);
    CHECK(record.keyCount == 2);
    CHECK(record.keys[0] == 0x30);
    CHECK(record.keys[1] == 0xB0);
    CHECK(record.controlsMask == 0xFF);
    CHECK(record.hasControl(TrackControl::KeyBits));
    CHECK(record.controls[static_cast<size_t>(TrackControl::KeyBits)] == -100);
    CHECK(record.controls[static_cast<size_t>(TrackControl::Throttle)] == -105);
    CHECK(record.lookAzimuth == -106);
    CHECK(record.lookElevation == -107);
    CHECK_FALSE(record.hasPacket);
    CHECK_FALSE(record.ends);

    REQUIRE(cursor.next(record));
    CHECK(record.step == 257);
    CHECK(record.keyCount == 0);
    CHECK(record.controlsMask == 0);
    REQUIRE(record.hasPacket);
    CHECK(record.packetSender == -1);
    CHECK(record.packetTime == 123456);
    CHECK(record.packet.size() == 3);
    CHECK(record.packet[2] == 'c');

    REQUIRE(cursor.next(record));
    CHECK(record.step == 258);
    CHECK(record.keyCount == 15);
    CHECK(record.keys[14] == 16);
    CHECK(record.hasControl(TrackControl::Pitch));
    CHECK_FALSE(record.hasControl(TrackControl::Roll));
    CHECK(record.controls[static_cast<size_t>(TrackControl::Pitch)] == 77);
    CHECK(record.controls[static_cast<size_t>(TrackControl::Roll)] == 0);
    CHECK(record.lookAzimuth == 0);
    CHECK(record.lookElevation == -77);
    CHECK_FALSE(cursor.next(record));
}

TEST_CASE("track: a record of controls without the written bits ends it")
{
    trackMission();

    const size_t stepsAt = file.size();

    file.u8(0);
    file.u8(0x60 | 1);
    file.u8(0x01);
    file.u8(5);
    file.u8(0x80 | 1); // a key, the mask, then the end: the rest is never read
    file.u8(0x10);
    file.u8(0x3F);
    file.text("whatever follows");

    TrackSteps steps;

    REQUIRE(steps.open(file.bytes(), stepsAt) == TrackError::None);
    CHECK(steps.end() == TrackEnd::EndRecord);
    CHECK(steps.recordCount() == 2);
    CHECK(steps.lastStep() == 5);

    TrackCursor cursor = steps.records();
    TrackRecord record;

    REQUIRE(cursor.next(record));
    CHECK(record.keys[0] == 1);
    CHECK_FALSE(record.ends);
    REQUIRE(cursor.next(record));
    CHECK(record.ends);
    CHECK(record.keyCount == 1);
    CHECK(record.keys[0] == 0x10);
    CHECK(record.controlsMask == 0x3F);
    CHECK(record.controls[0] == 0); // not read
    CHECK_FALSE(cursor.next(record));

    // Without the written bits and without controls, a record is read and the track goes on.
    trackMission();
    file.u8(0);
    file.u8(1);
    file.u8(0x44);
    file.u8(1);
    file.u8(0x60);
    REQUIRE(steps.open(file.bytes(), stepsAt) == TrackError::None);
    CHECK(steps.recordCount() == 2);
    CHECK(steps.end() == TrackEnd::FileEnd);
}

TEST_CASE("track: no records, and a last record cut short")
{
    trackMission();

    const size_t stepsAt = file.size();
    TrackSteps steps;

    CHECK(steps.open(file.bytes(), stepsAt) == TrackError::NoRecords);
    CHECK(steps.badOffset() == stepsAt);
    CHECK(trackErrorText(TrackError::NoRecords) == "a track without step records");
    file.u8(0xFF);
    CHECK(openedSteps(file.bytes(), stepsAt) == TrackError::NoRecords);
    file.u8(3);
    CHECK(openedSteps(file.bytes(), stepsAt) == TrackError::NoRecords);

    file.u8(0x60 | 0x80 | 0x10 | 2);
    file.u8(0x48);
    file.u8(0xC8);
    file.u8(0x0C | kTrackLookAzimuth);
    file.u16(1);
    file.u16(2);
    file.u16(3);
    file.u16(4); // packet size
    file.u32(5);
    file.u32(6);
    file.text("pack");
    file.u8(1);
    file.u8(0x60);

    const size_t end = file.size();

    REQUIRE(steps.open(file.bytes(), stepsAt) == TrackError::None);
    CHECK(steps.recordCount() == 2);
    CHECK(steps.end() == TrackEnd::FileEnd);
    CHECK(steps.lastStep() == 259);

    // Cut anywhere inside the first record: read as far as it goes, the last record, cut short.
    TrackRecord record;

    for (size_t size = stepsAt + 3; size < end - 2; ++size)
    {
        REQUIRE(steps.open(file.first(size), stepsAt) == TrackError::None);
        CHECK(steps.end() == TrackEnd::CutShort);
        CHECK(steps.recordCount() == 1);
        CHECK(steps.lastStep() == 258);

        TrackCursor cursor = steps.records();

        REQUIRE(cursor.next(record));
        CHECK(record.cutShort);
        CHECK(record.flags == 0xF2);
        CHECK(static_cast<size_t>(record.keyCount) == (size - stepsAt - 3 < 2 ? size - stepsAt - 3 : 2));
        CHECK_FALSE(record.hasPacket);
        CHECK_FALSE(cursor.next(record));
    }

    REQUIRE(steps.open(file.first(stepsAt + 7), stepsAt) == TrackError::None); // keys, mask, a control

    TrackCursor cursor = steps.records();

    REQUIRE(cursor.next(record));
    CHECK(record.keys[1] == 0xC8);
    CHECK(record.controlsMask == 0x4C);
    CHECK(record.controls[2] == 0);

    // The first record whole, then the file's end: it ends the track.
    REQUIRE(steps.open(file.first(end - 2), stepsAt) == TrackError::None);
    CHECK(steps.end() == TrackEnd::FileEnd);
    cursor = steps.records();
    REQUIRE(cursor.next(record));
    CHECK_FALSE(record.cutShort);
    CHECK(record.controls[2] == 1);
    CHECK(record.controls[3] == 2);
    CHECK(record.lookAzimuth == 3);
    CHECK(record.packet.size() == 4);

    // Its step byte with no record after it: a record of no bytes in that step, cut short.
    REQUIRE(steps.open(file.first(end - 1), stepsAt) == TrackError::None);
    CHECK(steps.end() == TrackEnd::CutShort);
    CHECK(steps.recordCount() == 2);
    CHECK(steps.lastStep() == 259);
    cursor = steps.records();
    REQUIRE(cursor.next(record));
    REQUIRE(cursor.next(record));
    CHECK(record.cutShort);
    CHECK(record.offset == end - 1);
    CHECK(record.flags == 0);

    // Every byte changed: refused or read, never past the end.
    copy.clear();

    for (const uint8_t b : file.bytes())
    {
        copy.u8(b);
    }

    for (size_t i = stepsAt; i < copy.size(); ++i)
    {
        for (uint32_t value = 0; value < 256; ++value)
        {
            const uint8_t was = copy.at(i);

            copy.at(i) = static_cast<uint8_t>(value);

            if (steps.open(copy.bytes(), stepsAt) == TrackError::None)
            {
                cursor = steps.records();

                uint32_t count = 0;

                while (cursor.next(record))
                {
                    CHECK(record.packet.data() + record.packet.size() <= copy.bytes().data() + copy.size());
                    CHECK(record.keyCount <= kTrackMaxKeys);
                    ++count;
                }

                CHECK(count == steps.recordCount());
            }

            copy.at(i) = was;
        }
    }
}
