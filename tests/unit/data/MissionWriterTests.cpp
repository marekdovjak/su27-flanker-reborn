// A mission written from structures and read back, on every platform; the game's own missions written the same byte for
// byte: MissionGameTests.cpp.
#include "data/GameText.h"
#include "data/Mission.h"
#include "data/MissionWriter.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

using namespace reborn::data;

namespace
{
class ArraySink final : public TraceSink
{
public:
    bool write(std::span<const uint8_t> bytes) override
    {
        if (bytes.size() > room - size)
        {
            return false;
        }

        for (const uint8_t byte : bytes)
        {
            data[size++] = byte;
        }

        return true;
    }

    std::span<const uint8_t> bytes() const
    {
        return std::span<const uint8_t>(data.data(), size);
    }

    void clear()
    {
        size = 0;
        room = data.size();
    }

    std::array<uint8_t, 40000> data{};
    size_t size = 0;
    size_t room = 40000;
};

ArraySink first; // static: more than a Symbian thread's stack should carry
ArraySink second;
std::array<char, 16100> longText;

MissionHeadRecord someHead()
{
    MissionHeadRecord head{};

    head.clock = 691200;
    head.stamp = 7;
    head.playerSide = 2;
    head.options = kOptionFlyOn;
    head.unused15[3] = 0xAB;
    head.damageLevel = 1;

    return head;
}

// A group of `points` points and `extras` values, its route's bytes in `route`.
MissionFlightGroup someGroup(std::span<uint8_t> route, uint8_t points, uint8_t extras)
{
    MissionFlightGroup group;

    group.group.side = 1;
    group.group.type = 3;
    group.group.countMinus1 = 1;
    group.group.waypoints = points;
    group.group.extraCount = extras;
    group.group.pilots = {4, 2, 0, 0, 0x10, 0x27, 0, 0};

    for (size_t i = 0; i < extras; ++i)
    {
        group.extra[i] = 0x00050002u + static_cast<uint32_t>(i);
    }

    const size_t size = sizeof(WaypointRecord) * points;

    for (size_t i = 0; i < size; ++i)
    {
        route[i] = static_cast<uint8_t>(i * 7);
    }

    group.route = route.first(size);
    group.startWaypoint = 2;

    return group;
}

std::array<uint8_t, 33 * sizeof(WaypointRecord)> routeBytes;

void everyRecord(MissionWriter& writer)
{
    WeatherRecord weather{};

    weather.density = 0x4000;
    weather.unused28[5] = 9;
    writer.weather(weather);
    writer.flightGroup(someGroup(routeBytes, 3, 2));

    UnitRecord unit{};

    unit.side = 4;
    unit.x = -5;
    unit.kind = 0x123;
    writer.unit(unit);

    FailureRecord failure{};

    failure.failures = 3;
    failure.upTo = 99;
    writer.failure(failure);

    TargetMarkRecord mark{};

    mark.mode = 1;
    mark.z = 77;
    writer.targetMark(mark);

    MapHitRecord hit{};

    hit.radius = 12;
    writer.mapHit(hit);

    CraterRecord crater{};

    crater.kind = 2;
    writer.crater(crater);

    CallsignRecord callsign{};

    callsign.name[0] = 'A';
    writer.callsign(callsign);

    const std::array<uint8_t, 3> unknown{1, 2, 3};

    writer.other(0x77, unknown);
    writer.other(-4, {});
}
} // namespace

TEST_CASE("mission writer: every record in every version read back and written the same")
{
    for (const MissionVersion version :
         {MissionVersion::FM10, MissionVersion::FM11, MissionVersion::FM12, MissionVersion::FM15})
    {
        first.clear();

        MissionWriter writer(first);

        writer.begin(version, someHead(), "Airmanship", "Take off.\r\nLand.");
        everyRecord(writer);
        writer.end();
        REQUIRE(writer.ok());
        CHECK(writer.size() == first.size);

        Mission mission;

        REQUIRE(mission.open(first.bytes(), MissionStart::Play) == MissionError::None);
        CHECK(mission.version() == version);
        CHECK(mission.title() == "Airmanship");
        CHECK(mission.briefing() == "Take off.\r\nLand.");
        CHECK(mission.head().clock == 691200);
        CHECK(mission.head().unused15[3] == 0xAB);
        CHECK(mission.recordCount() == 10);
        CHECK(mission.recordsEnd() == MissionRecordsEnd::Zero);
        CHECK_FALSE(mission.isTrack());
        CHECK(mission.afterRecords().empty());

        MissionRecordCursor cursor = mission.records();
        MissionRecord record;

        REQUIRE(cursor.next(record));
        REQUIRE(cursor.next(record));

        const MissionFlightGroup group = record.flightGroup();

        CHECK(group.group.waypoints == 3);
        CHECK(group.extra[1] == 0x00050003u);
        CHECK(group.startWaypoint == (version == MissionVersion::FM15 ? 2 : 1));

        second.clear();

        MissionWriter again(second);

        writeMission(again, mission, version);
        CHECK(again.ok());
        REQUIRE(second.size == first.size);

        bool same = true;

        for (size_t i = 0; i < first.size; ++i)
        {
            same = same && first.data[i] == second.data[i];
        }

        CHECK(same);
    }
}

TEST_CASE("mission writer: the texts cut as the original keeps them")
{
    for (char& c : longText)
    {
        c = 'x';
    }

    first.clear();

    MissionWriter writer(first);

    writer.begin(MissionVersion::FM15, someHead(), {longText.data(), 129}, {longText.data(), 16001});
    writer.end();

    Mission mission;

    REQUIRE(mission.open(first.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(mission.title().size() == 128);
    CHECK(mission.briefing().size() == 16000);
    CHECK(first.size == 4 + 2 + 0x27 + 2 + 128 + 2 + 16000 + 2);

    first.clear();

    MissionWriter zero(first);

    zero.begin(MissionVersion::FM15, someHead(), std::string_view("ab\0cd", 5), "");
    zero.end();
    REQUIRE(mission.open(first.bytes(), MissionStart::Play) == MissionError::None);
    CHECK(mission.title() == "ab");
    CHECK(first.size == 4 + 2 + 0x27 + 2 + 2 + 2 + 2);
}

TEST_CASE("mission writer: what the reader refuses is not written")
{
    const auto refused = [](auto change)
    {
        first.clear();

        MissionWriter writer(first);

        writer.begin(MissionVersion::FM15, someHead(), "", "");

        const size_t before = first.size;
        MissionFlightGroup group = someGroup(routeBytes, 3, 2);

        change(group);
        writer.flightGroup(group);
        writer.end();
        CHECK_FALSE(writer.ok());
        CHECK(first.size == before);

        return writer.refused();
    };

    CHECK(refused([](MissionFlightGroup& g) { g.group.side = 5; }) == MissionError::GroupSide);
    CHECK(refused([](MissionFlightGroup& g) { g.group.type = 0x28; }) == MissionError::GroupType);
    CHECK(refused([](MissionFlightGroup& g) { g.group.extraCount = 13; }) == MissionError::GroupExtras);
    CHECK(refused([](MissionFlightGroup& g) { g.group.countMinus1 = 8; }) == MissionError::GroupAircraft);
    CHECK(refused([](MissionFlightGroup& g) { g.group.waypoints = 4; }) == MissionError::RecordSize);
    CHECK(refused([](MissionFlightGroup& g) { g = someGroup(routeBytes, 33, 0); }) == MissionError::GroupWaypoints);

    first.clear();

    MissionWriter unit(first);
    UnitRecord record{};

    record.side = 5;
    unit.unit(record);
    CHECK(unit.refused() == MissionError::UnitSide);

    MissionWriter known(first);

    known.other(static_cast<int16_t>(MissionRecordType::Unit), {});
    CHECK(known.refused() == MissionError::RecordSize);
}

TEST_CASE("mission writer: a sink that is full")
{
    first.clear();
    first.room = 60;

    MissionWriter writer(first);

    writer.begin(MissionVersion::FM15, someHead(), "Airmanship", "Take off.");
    everyRecord(writer);
    writer.end();
    CHECK_FALSE(writer.ok());
    CHECK(writer.refused() == MissionError::None);
    CHECK(writer.size() == first.size);
}

TEST_CASE("mission writer: UTF-8 in the game's letters")
{
    std::array<char, 64> out{};
    size_t lost = 9;
    size_t size = gameTextFromUtf8("K\xC3\xB4\xC5\x88 \xE2\x80\xA6 \xF0\x9F\x98\x80!", GameTextLines::One, out, lost);

    CHECK(std::string_view(out.data(), size) == "K\xF4? \x85 ?!"); // the n with a caron is not in the code page
    CHECK(lost == 2);
    size = gameTextFromUtf8("one\ntwo\r\nthree\tx\x01", GameTextLines::Many, out, lost);
    CHECK(std::string_view(out.data(), size) == "one\r\ntwo\r\nthree\tx ");
    CHECK(lost == 0);
    size = gameTextFromUtf8("one\ntwo", GameTextLines::One, out, lost);
    CHECK(std::string_view(out.data(), size) == "one two");
    size = gameTextFromUtf8("a\xC3", GameTextLines::One, out, lost); // cut inside a letter
    CHECK(std::string_view(out.data(), size) == "a?");
    size = gameTextFromUtf8("abc\n", GameTextLines::Many, std::span<char>(out.data(), 4), lost);
    CHECK(std::string_view(out.data(), size) == "abc"); // a line's end is not cut in two

    // Every letter of the code page there and back.
    for (int c = 0x20; c < 0x100; ++c)
    {
        const char letter = static_cast<char>(c);
        std::array<char, 4> utf8{};
        const size_t length = gameTextToUtf8({&letter, 1}, GameTextLines::Many, utf8);
        std::array<char, 4> back{};
        const size_t one = gameTextFromUtf8({utf8.data(), length}, GameTextLines::Many, back, lost);

        INFO(c);
        CHECK(one == 1);

        const bool noLetter = c == 0x81 || c == 0x8D || c == 0x8F || c == 0x90 || c == 0x9D;

        CHECK(back[0] == (noLetter ? '?' : letter));
    }
}
