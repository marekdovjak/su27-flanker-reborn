// The Symbian player's menu on the desktop (with REBORN_GAME_DIR; without it the cases say so and pass): used by a
// script of the phone's fingers, the list read as the desktop's window of the menu reads it, flights and a recording
// one after another (.claude/docs/player.md "The menu", "The tests").
#include "Phone.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

using namespace reborn;
using namespace reborn::test;

namespace
{
// The buttons' places on the screen of 640 x 360.
struct Place
{
    double x, y;
};
constexpr Place kFly{180.0, 105.0}; // the first page's large button
constexpr Place kRecordings{262.0, 175.0};
constexpr Place kQuit{98.0, 288.0};
constexpr Place kFirstLine{98.0, 120.0};
constexpr Place kPlay{540.0, 28.0};
constexpr Place kAgain{320.0, 132.0}; // the page after a flight
constexpr Place kToList{320.0, 198.0};
constexpr Place kBack{55.0, 28.0};
constexpr Place kFlightMenu{40.0, 27.0}; // in the flight
constexpr Place kEndFlight{142.0, 31.0};

void press(Phone& phone, uint32_t at, const Place& place)
{
    phone.tap(at, place.x, place.y);
}

size_t count(const Phone& phone, const std::string& begin)
{
    return static_cast<size_t>(std::count_if(phone.lines.begin(), phone.lines.end(),
                                             [&](const std::string& line) { return line.rfind(begin, 0) == 0; }));
}

bool isMission(const std::filesystem::path& path)
{
    std::string end = path.extension().string();
    std::transform(end.begin(), end.end(), end.begin(),
                   [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
    return end == ".mis" || end == ".trk";
}

// A folder's missions and recordings in the order of the desktop's list (src/app/MissionFolders.cpp): its files by
// their names, then its folders' by theirs.
void inOrder(const std::filesystem::path& folder, std::vector<std::string>& files)
{
    std::vector<std::filesystem::path> here;
    std::vector<std::filesystem::path> folders;
    for (const auto& entry : std::filesystem::directory_iterator(folder))
    {
        (entry.is_directory() ? folders : here).push_back(entry.path());
    }
    const auto byName = [](const std::filesystem::path& a, const std::filesystem::path& b)
    { return a.filename().string() < b.filename().string(); };
    std::sort(here.begin(), here.end(), byName);
    std::sort(folders.begin(), folders.end(), byName);
    for (const std::filesystem::path& file : here)
    {
        if (isMission(file))
        {
            files.push_back(file.generic_string());
        }
    }
    for (const std::filesystem::path& within : folders)
    {
        inOrder(within, files);
    }
}
} // namespace

TEST_CASE("player menu game: the missions and recordings of the desktop's list, in its order")
{
    if (!gameThere())
    {
        return;
    }
    Phone phone;
    press(phone, 20000, kQuit);
    const player::MenuEnding ending = phone.menu("");
    INFO(phone.log());
    CHECK(ending == player::MenuEnding::Quit);
    std::vector<std::string> expected;
    inOrder(kGameDir, expected);
    CHECK(count(phone, "player.files=" + std::to_string(expected.size())) == 1);
    CHECK(count(phone, "player.lines_read=") == 1);
    // Each file read once for its line, in the list's order.
    std::vector<std::string> read;
    for (const std::string& path : phone.read)
    {
        if (isMission(path))
        {
            read.push_back(std::filesystem::path(path).generic_string());
        }
    }
    CHECK(read == expected);
    CHECK(phone.blocks.empty());
}

TEST_CASE("player menu game: ten flights one after another keep no memory, the last is offered again")
{
    if (!gameThere())
    {
        return;
    }
    Phone phone;
    constexpr size_t kFlights = 10;
    uint32_t at = 20000; // the lines are read
    for (size_t i = 0; i < kFlights; ++i)
    {
        press(phone, at, i == 0 ? kFly : kAgain);
        press(phone, at + 2000, kFlightMenu);
        press(phone, at + 2500, kEndFlight);
        at += 22000;
    }
    press(phone, at, kToList);
    press(phone, at + 1000, kBack);
    press(phone, at + 2000, kQuit);
    const player::MenuEnding ending = phone.menu("-trace live.trace");
    INFO(phone.log());
    CHECK(ending == player::MenuEnding::Quit);
    CHECK(count(phone, "Flew T_FREEF.MIS") == kFlights);
    CHECK(count(phone, "player.debriefing=") == kFlights);
    CHECK(count(phone, "player.trace=") == 1); // the first flight's
    CHECK(phone.written.count("live.trace.head") == 1);
    REQUIRE(phone.staysAfter.size() == kFlights);
    CHECK(phone.staysAfter.front() == phone.staysAfter.back());
    CHECK(phone.blocks.empty());
    REQUIRE(phone.written.count("user\\last-mission.txt") == 1);
    const std::vector<uint8_t>& last = phone.written["user\\last-mission.txt"];
    CHECK(std::string(last.begin(), last.end()) == "game: MISSION/T_FREEF.MIS\n");
}

TEST_CASE("player menu game: a recording watched by its own buttons, left by Backspace")
{
    if (!gameThere())
    {
        return;
    }
    Phone phone;
    press(phone, 20000, kRecordings);
    press(phone, 21000, kFirstLine);
    press(phone, 22000, kPlay);
    press(phone, 24000, kFlightMenu);
    press(phone, 24500, kEndFlight);
    press(phone, 46000, kAgain);
    Input leave{};
    leave.kind = Input::Kind::Leave; // what the window's thread makes of the key
    phone.script.emplace_back(48000, leave);
    press(phone, 70000, kToList);
    press(phone, 71000, kBack);
    press(phone, 72000, kQuit);
    const player::MenuEnding ending = phone.menu("");
    INFO(phone.log());
    CHECK(ending == player::MenuEnding::Quit);
    CHECK(count(phone, "player.controls=to watch") == 2);
    CHECK(count(phone, "Played ") == 2);
    CHECK(count(phone, "player.left=yes") == 1);
    CHECK(phone.written.count("user\\last-mission.txt") == 0); // a recording is no mission flown
}
