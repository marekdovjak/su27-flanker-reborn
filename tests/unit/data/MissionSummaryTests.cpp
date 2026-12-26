// What a list shows of a mission or a track, on files written here: the title in UTF-8, the time of day, the player's
// aircraft, a track's length, damaged files named; every platform. The game's own files: MissionGameTests.cpp.
#include "data/GameText.h"
#include "data/MissionSummary.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

using namespace reborn::data;

namespace
{
struct MadeFile
{
    std::array<uint8_t, 2048> bytes{};
    size_t size = 0;

    std::span<const uint8_t> whole() const
    {
        return {bytes.data(), size};
    }
    void add(uint32_t value, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            bytes[size++] = static_cast<uint8_t>(value >> (8 * i));
        }
    }
    void text(std::string_view text)
    {
        for (const char c : text)
        {
            add(static_cast<uint8_t>(c), 1);
        }
    }
    void head(std::string_view title, std::string_view briefing, uint32_t clock)
    {
        text("FM15");
        add(0x27, 2);
        add(0, 2);
        add(clock, 4);
        add(1, 4);
        add(2, 1); // the head's side
        for (int i = 0; i < 28; ++i)
        {
            add(0, 1);
        }
        add(static_cast<uint32_t>(title.size()), 2);
        text(title);
        add(static_cast<uint32_t>(briefing.size()), 2);
        text(briefing);
    }
    // A flight group without a route, its first pilot given.
    void group(uint8_t side, uint8_t type, uint8_t aircraft, uint8_t pilot)
    {
        add(2 + 20 + 2, 2);
        add(1, 2);
        for (const uint8_t byte : {uint8_t{0}, uint8_t{0}, side, type, static_cast<uint8_t>(aircraft - 1), uint8_t{0},
                                   uint8_t{0}, uint8_t{0}, pilot})
        {
            add(byte, 1);
        }
        for (int i = 0; i < 7 + 4; ++i)
        {
            add(0, 1);
        }
        add(1, 2);
    }
    // The weather: the wind near the ground in 1/2 m/s, the clouds; the rest 0.
    void weather(int16_t windX, int16_t windZ, bool clouds)
    {
        add(2 + 52, 2);
        add(10, 2);
        for (int i = 0; i < 26; ++i)
        {
            add(i == 11   ? static_cast<uint16_t>(windX)
                : i == 13 ? static_cast<uint16_t>(windZ)
                : i == 24 ? (clouds ? 1U : 0U)
                          : 0U,
                2);
        }
    }
};

std::string_view utf8(std::string_view text, GameTextLines lines, std::span<char> out)
{
    return {out.data(), gameTextToUtf8(text, lines, out)};
}
} // namespace

TEST_CASE("game text: one byte a letter made UTF-8, a title one line, a briefing's lines")
{
    std::array<char, 64> out{};
    CHECK(utf8("Bridge", GameTextLines::One, out) == "Bridge");
    CHECK(utf8(" \r\nFirst\r\nflight\t ", GameTextLines::One, out) == "First  flight");
    CHECK(utf8("Wait\x85 caf\xE9 \x80 \x81", GameTextLines::One, out) == "Wait\xE2\x80\xA6 caf\xC3\xA9 \xE2\x82\xAC ?");
    CHECK(utf8("a\r\nb\nc\rd\te\x01\r\n", GameTextLines::Many, out) == "a\nb\nc\nd\te \n");
    CHECK(utf8("", GameTextLines::Many, out).empty());
    CHECK(utf8(" \t ", GameTextLines::One, out).empty());
    // Cut at a whole letter.
    std::array<char, 4> small{};
    CHECK(utf8("ab\x85", GameTextLines::One, small) == "ab");
    CHECK(utf8("a\x85", GameTextLines::One, small) == "a\xE2\x80\xA6");
}

TEST_CASE("mission summary: the title, the time of day and the player's aircraft")
{
    MadeFile file;
    file.head(" Dawn patrol\r\n", "Two aircraft.\r\nReturn.", 16 * 60 * (6 * 60 + 40) + 17);
    file.group(1, 3, 4, 2);    // nobody's
    file.group(1, 5, 2, 4);    // the player in a type he cannot fly: not his (sim.md)
    file.group(3, 0, 2, 4);    // his
    file.group(4, 0, 7, 4);    // a second is not looked at
    file.weather(-6, 8, true); // 5 m/s
    file.add(0, 2);
    const MissionSummary summary = summariseMission(file.whole(), MissionFileKind::Mission);
    CHECK(summary.sound());
    CHECK(missionSummaryProblem(summary).empty());
    CHECK(summary.clouds);
    CHECK(summary.wind == 5);
    CHECK(missionSideName(summary.side) == "USA");
    CHECK(missionSideName(200) == "Unknown");
    CHECK(summary.title() == "Dawn patrol");
    CHECK(summary.minuteOfDay() == 6 * 60 + 40);
    CHECK(summary.side == 3);
    CHECK(summary.playerType == 0);
    CHECK(summary.playerAircraft == 2);
    CHECK(summary.version == MissionVersion::FM15);
    CHECK(summary.trackSteps == 0);
    std::array<char, 64> briefing{};
    const size_t length = missionBriefingText(file.whole(), MissionFileKind::Mission, briefing);
    CHECK(std::string_view(briefing.data(), length) == "Two aircraft.\nReturn.");
    // As a track it has no recorded flight.
    const MissionSummary track = summariseMission(file.whole(), MissionFileKind::Track);
    CHECK(track.state == MissionSummary::State::NoTrackRecords);
    CHECK_FALSE(missionSummaryProblem(track).empty());
    CHECK(track.title() == "Dawn patrol");
}

TEST_CASE("mission summary: a day's end, nobody the player, a kind past the types' table")
{
    MadeFile file;
    file.head("", "", 0x151800 + 16 * 60 * 5); // past midnight
    file.add(0, 2);
    MissionSummary summary = summariseMission(file.whole(), MissionFileKind::Mission);
    CHECK(summary.sound());
    CHECK(summary.title().empty());
    CHECK(summary.minuteOfDay() == 5);
    CHECK(summary.playerAircraft == 0);
    CHECK(summary.side == 2); // the head's

    file.size -= 2;
    file.group(1, 0xE, 1, 4);
    file.add(0, 2);
    summary = summariseMission(file.whole(), MissionFileKind::Mission);
    CHECK(summary.playerType == 0xE);
    CHECK(summary.playerAircraft == 1);
}

TEST_CASE("mission summary: a track's length, damaged files named")
{
    MadeFile file;
    file.head("Recorded", "", 0);
    file.group(1, 0, 1, 4);
    file.add(0, 2);
    file.add(0xD, 2); // the track's mark
    file.add(32, 1);  // 32 steps, then a record of a key
    file.add(0x61, 1);
    file.add(0x1E, 1);
    file.add(16, 1); // and 16 on another
    file.add(0x61, 1);
    file.add(0x9E, 1);
    MissionSummary summary = summariseMission(file.whole(), MissionFileKind::Track);
    CHECK(summary.sound());
    CHECK(summary.trackSteps == 48);
    // Flown, it is a mission: its steps are nothing to it.
    summary = summariseMission(file.whole(), MissionFileKind::Mission);
    CHECK(summary.sound());
    CHECK(summary.trackSteps == 0);

    // Refused by the reader.
    summary = summariseMission({}, MissionFileKind::Mission);
    CHECK(summary.state == MissionSummary::State::Unreadable);
    CHECK(missionSummaryProblem(summary) == missionErrorText(MissionError::NoVersion));
    CHECK(missionBriefingText({}, MissionFileKind::Mission, {}) == 0);
    // A record past the file's end and nobody the player: the records are lost.
    MadeFile lost;
    lost.head("Lost", "", 0);
    lost.add(500, 2);
    lost.add(0x77, 2); // a type the original walks past
    summary = summariseMission(lost.whole(), MissionFileKind::Mission);
    CHECK(summary.state == MissionSummary::State::RecordsLost);
    CHECK(summary.title() == "Lost");
    CHECK_FALSE(missionSummaryProblem(summary).empty());
}
