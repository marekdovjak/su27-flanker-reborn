// The Symbian player's menu on the desktop (with REBORN_GAME_DIR; without it the cases say so and pass): used by a
// script of the phone's fingers, the list read as the desktop's window of the menu reads it, flights and a recording
// one after another (.claude/docs/player.md "The menu", "The tests").
#define _CRT_SECURE_NO_WARNINGS // before any standard header (Phone.h)
#include "ModelBook.h"
#include "Phone.h"

#include "data/MissionSummary.h"
#include "data/ProgramSettings.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <string_view>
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
constexpr Place kEncyclopedia{98.0, 232.0};
constexpr Place kSettings{262.0, 232.0};
constexpr Place kQuit{98.0, 288.0};
constexpr Place kTabGame{65.0, 130.0}; // the settings' pages
constexpr Place kMirrorsOn{571.0, 86.0};
constexpr Place kColours{540.0, 163.0};
constexpr Place kRecord{590.0, 86.0};
constexpr Place kCorrections{590.0, 163.0};
constexpr Place kFirstLine{98.0, 120.0};
constexpr Place kThirdLine{120.0, 170.0}; // of the encyclopedia's list
constexpr Place kPlay{540.0, 28.0};
constexpr Place kAgain{320.0, 132.0}; // the page after a flight
constexpr Place kToList{320.0, 198.0};
constexpr Place kWatch{205.0, 254.0}; // after a flight recorded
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

TEST_CASE("player menu game: the settings are kept in the file, the flight recorded and offered")
{
    if (!gameThere())
    {
        return;
    }

    Phone phone;

    // A file of the player's own: what is not changed on the pages stays as it is.
    const std::string own = "settings-version = 2\n# mine\nsound-volume = 30\n";

    phone.written["user\\reborn.ini"].assign(own.begin(), own.end());
    press(phone, 20000, kSettings);
    press(phone, 21000, kMirrorsOn);
    press(phone, 22000, kColours);
    press(phone, 23000, kTabGame);
    press(phone, 24000, kRecord);
    press(phone, 25000, kBack);

    uint32_t at = 26000;

    for (int i = 0; i < 2; ++i)
    {
        press(phone, at, i == 0 ? kFly : kAgain);
        press(phone, at + 3000, kFlightMenu);
        press(phone, at + 3500, kEndFlight);
        at += 23000;
    }

    press(phone, at, kToList);
    press(phone, at + 1000, kBack);
    press(phone, at + 2000, kQuit);

    const player::MenuEnding ending = phone.menu("");

    INFO(phone.log());
    CHECK(ending == player::MenuEnding::Quit);

    const std::vector<uint8_t>& kept = phone.written["user\\reborn.ini"];

    CHECK(std::string(kept.begin(), kept.end()) == own + "mirrors = on\nside-marks = colours\nrecord = on\n");
    CHECK(count(phone, "Flew T_FREEF.MIS") == 2);
    CHECK(count(phone, "player.recorded=user\\tracks\\T_FREEF-1.TRK") == 1);
    CHECK(count(phone, "player.recorded=user\\tracks\\T_FREEF-2.TRK") == 1);

    // Each is a recording with the flight's steps, and in the list after its flight.
    for (const char* name : {"user\\tracks\\T_FREEF-1.TRK", "user\\tracks\\T_FREEF-2.TRK"})
    {
        CAPTURE(name);
        REQUIRE(phone.written.count(name) == 1);

        const data::MissionSummary summary = data::summariseMission(phone.written[name], data::MissionFileKind::Track);

        CHECK(summary.sound());
    }

    std::vector<std::string> expected;

    inOrder(kGameDir, expected);
    CHECK(count(phone, "player.files=" + std::to_string(expected.size() + 2)) == 1);
    CHECK(phone.blocks.empty());
}

namespace
{
// The first page's mission flown so many times and each recorded, by the settings' file `own`; `more`: pressed on the
// page GAME before them.
Phone flownAndRecorded(const std::string& own, uint32_t startedAt, int times, std::optional<Place> more = std::nullopt)
{
    Phone phone;

    phone.startedAt = startedAt;
    phone.written["user\\reborn.ini"].assign(own.begin(), own.end());

    if (more)
    {
        press(phone, 20000, kSettings);
        press(phone, 21000, kTabGame);
        press(phone, 22000, *more);
        press(phone, 23000, kBack);
    }

    uint32_t at = 26000;

    for (int i = 0; i < times; ++i)
    {
        press(phone, at, i == 0 ? kFly : kAgain);
        press(phone, at + 6000, kFlightMenu);
        press(phone, at + 6500, kEndFlight);
        at += 23000;
    }

    press(phone, at, kToList);
    press(phone, at + 1000, kBack);
    press(phone, at + 2000, kQuit);

    const player::MenuEnding ending = phone.menu("");

    INFO(phone.log());
    CHECK(ending == player::MenuEnding::Quit);
    CHECK(count(phone, "Flew T_FREEF.MIS") == static_cast<size_t>(times));

    return phone;
}

// What the log says of each flight's seed, object detail and corrections.
std::vector<std::string> rulesOf(const Phone& phone)
{
    const std::string begin = "player.rules=";
    std::vector<std::string> all;

    for (const std::string& line : phone.lines)
    {
        if (line.rfind(begin, 0) == 0)
        {
            all.push_back(line.substr(begin.size()));
        }
    }

    return all;
}

const std::string kRecords = "settings-version = 2\nrecord = on\n";
} // namespace

TEST_CASE("player menu game: a mission takes its chance from the phone's clock, its recording keeps all of it")
{
    if (!gameThere())
    {
        return;
    }

    const Phone phone = flownAndRecorded(kRecords, 1000000, 2);
    const std::vector<std::string> flown = rulesOf(phone);

    REQUIRE(flown.size() == 2);

    // The ms of the phone's clock at the presses: 1000 later than the script's.
    CHECK(flown[0].rfind("seed 10000", 0) == 0);
    CHECK(flown[0] != flown[1]);

    for (const std::string& rules : flown)
    {
        CHECK(rules.find(", object detail 3, the original's bugs fixed") != std::string::npos);
    }

    // Watched from the page after the flight: with the flight's own, which are not the game's.
    Phone watched;

    watched.written["user\\reborn.ini"].assign(kRecords.begin(), kRecords.end());
    press(watched, 20000, kFly);
    press(watched, 26000, kFlightMenu);
    press(watched, 26500, kEndFlight);
    press(watched, 49000, kWatch);
    press(watched, 51000, kFlightMenu);
    press(watched, 51500, kEndFlight);
    press(watched, 74000, kToList);
    press(watched, 75000, kBack);
    press(watched, 76000, kQuit);

    const player::MenuEnding ending = watched.menu("");

    INFO(watched.log());
    CHECK(ending == player::MenuEnding::Quit);
    CHECK(count(watched, "Played ") == 1);

    const std::vector<std::string> both = rulesOf(watched);

    REQUIRE(both.size() == 2);
    CHECK(both[0] == both[1]);
    CHECK(both[0].find(", object detail 3, the original's bugs fixed") != std::string::npos);
}

TEST_CASE("player menu game: the original's bugs left when they are switched off on the page GAME")
{
    if (!gameThere())
    {
        return;
    }

    Phone phone = flownAndRecorded("settings-version = 2\nobject-detail = 1\n", 1000000, 1, kCorrections);
    const std::vector<std::string> flown = rulesOf(phone);

    REQUIRE(flown.size() == 1);
    CHECK(flown[0].find(", object detail 1, the original's bugs left") != std::string::npos);

    const std::vector<uint8_t>& kept = phone.written["user\\reborn.ini"];

    CHECK(std::string(kept.begin(), kept.end()) == "settings-version = 2\nobject-detail = 1\ncorrections = off\n");
}

TEST_CASE("player menu game: a flight that writes its trace and a recording of the game's are the original's")
{
    if (!gameThere())
    {
        return;
    }

    std::string detail; // the game's own, by the line of a flight that names no other

    {
        Phone named;

        named.stopAt = 2000;
        named.fly("--mission T_FREEF.MIS --trace live.trace");

        REQUIRE(rulesOf(named).size() == 1);
        CHECK(rulesOf(named)[0].rfind("seed 0, object detail ", 0) == 0);
        CHECK(rulesOf(named)[0].find(", the original's bugs left") != std::string::npos);
        detail = rulesOf(named)[0];
    }

    Phone phone;

    press(phone, 20000, kFly);
    press(phone, 22000, kFlightMenu);
    press(phone, 22500, kEndFlight);
    press(phone, 44000, kToList);
    press(phone, 45000, kBack);
    press(phone, 46000, kRecordings);
    press(phone, 47000, kFirstLine);
    press(phone, 48000, kPlay);
    press(phone, 50000, kFlightMenu);
    press(phone, 50500, kEndFlight);
    press(phone, 72000, kToList);
    press(phone, 73000, kBack);
    press(phone, 74000, kQuit);

    const player::MenuEnding ending = phone.menu("-trace live.trace");

    INFO(phone.log());
    CHECK(ending == player::MenuEnding::Quit);

    const std::vector<std::string> both = rulesOf(phone);

    REQUIRE(both.size() == 2);
    CHECK(both[0] == detail);
    CHECK(both[1].substr(both[1].find(", ")) == detail.substr(detail.find(", "))); // (a track's seed is its own)
}

TEST_CASE("player menu game: the words of the player's file name the seed, the object detail and the corrections")
{
    if (!gameThere())
    {
        return;
    }

    Phone phone;

    phone.stopAt = 2000;
    phone.fly("--mission T_FREEF.MIS --seed 77 --object-detail 2 --corrections all");
    INFO(phone.log());
    REQUIRE(rulesOf(phone).size() == 1);
    CHECK(rulesOf(phone)[0] == "seed 77, object detail 2, the original's bugs fixed");
}

TEST_CASE("player menu game: the pages wait while another program is in front, and go on")
{
    if (!gameThere())
    {
        return;
    }

    Phone phone;

    phone.scenes = true;
    phone.aways = {{20000, 21000}, {30000, 50000}, {70000, 75000}};
    press(phone, 25000, kSettings);
    press(phone, 55000, kBack);
    press(phone, 60000, kFly); // the third time in the flight
    press(phone, 80000, kFlightMenu);
    press(phone, 81000, kEndFlight);
    press(phone, 104000, kToList);
    press(phone, 105000, kBack);
    press(phone, 106000, kQuit);

    const player::MenuEnding ending = phone.menu("");

    INFO(phone.log());
    CHECK(ending == player::MenuEnding::Quit);
    CHECK(phone.restedAt.size() == 3);
    CHECK(count(phone, "player.away=in the menu") == 2);
    CHECK(count(phone, "player.back=in the menu") == 2);
    CHECK(count(phone, "player.away=at step ") == 1);
    CHECK(count(phone, "Flew T_FREEF.MIS") == 1);
    CHECK(phone.sceneError.empty());
}

TEST_CASE("player menu game: the volume set by the phone's keys in a flight is kept in the file")
{
    if (!gameThere())
    {
        return;
    }

    Phone phone;

    phone.sounds = true;

    const std::string own = "settings-version = 2\n# mine\nsound-volume = 30\nrenderer = modern\n";

    phone.written["user\\reborn.ini"].assign(own.begin(), own.end());
    press(phone, 20000, kFly);
    phone.volumeKeys = {{22000, -1}, {22200, -1}};
    press(phone, 23000, kFlightMenu);
    press(phone, 23500, kEndFlight);
    press(phone, 45000, kToList);
    press(phone, 46000, kBack);
    press(phone, 47000, kQuit);

    const player::MenuEnding ending = phone.menu("");

    INFO(phone.log());
    CHECK(ending == player::MenuEnding::Quit);
    CHECK(phone.soundsOpened == 1);
    CHECK_FALSE(phone.soundOpen);
    CHECK(count(phone, "player.volume=16 %, by the phone's keys") == 1);

    const std::vector<uint8_t>& kept = phone.written["user\\reborn.ini"];

    CHECK(std::string(kept.begin(), kept.end()) ==
          "settings-version = 2\n# mine\nsound-volume = 16\nrenderer = modern\n");
}

TEST_CASE("player menu game: without a file the settings' defaults are written")
{
    if (!gameThere())
    {
        return;
    }

    Phone phone;

    press(phone, 20000, kQuit);
    CHECK(phone.menu("") == player::MenuEnding::Quit);
    INFO(phone.log());
    REQUIRE(phone.written.count("user\\reborn.ini") == 1);

    const std::vector<uint8_t>& made = phone.written["user\\reborn.ini"];
    const std::string_view text(reinterpret_cast<const char*>(made.data()), made.size());

    CHECK(data::programSettingsVersion(text) == data::kProgramSettingsVersion);

    data::ProgramSettings settings;

    settings.record = true;

    std::array<data::ProgramSettingsProblem, 1> problems{};

    CHECK(data::readProgramSettings(text, settings, problems) == 0);
}

TEST_CASE("player menu game: the encyclopedia opened, its model turned, left for a flight and opened again")
{
    if (!gameThere())
    {
        return;
    }

    Phone phone;

    press(phone, 20000, kEncyclopedia);
    press(phone, 23000, kThirdLine);

    // A finger across the model turns it, two apart bring it nearer.
    phone.finger(24000, Input::Kind::FingerDown, 0, 160.0, 170.0);
    phone.finger(24100, Input::Kind::FingerMove, 0, 200.0, 180.0);
    phone.finger(24200, Input::Kind::FingerMove, 0, 240.0, 190.0);
    phone.finger(24300, Input::Kind::FingerUp, 0, 240.0, 190.0);
    phone.finger(25000, Input::Kind::FingerDown, 0, 150.0, 170.0);
    phone.finger(25100, Input::Kind::FingerDown, 1, 200.0, 170.0);
    phone.finger(25200, Input::Kind::FingerMove, 1, 260.0, 170.0);
    phone.finger(25300, Input::Kind::FingerUp, 1, 260.0, 170.0);
    phone.finger(25400, Input::Kind::FingerMove, 0, 100.0, 100.0); // alone after it: nothing
    phone.finger(25500, Input::Kind::FingerUp, 0, 100.0, 100.0);
    press(phone, 26000, kBack); // to the list, then to the first page
    press(phone, 27000, kBack);
    press(phone, 29000, kFly);
    press(phone, 31000, kFlightMenu);
    press(phone, 31500, kEndFlight);
    press(phone, 33000, kToList);
    press(phone, 34000, kBack);
    press(phone, 35000, kEncyclopedia);
    press(phone, 38000, kBack);
    press(phone, 40000, kQuit);

    const player::MenuEnding ending = phone.menu("");

    INFO(phone.log());
    CHECK(ending == player::MenuEnding::Quit);
    CHECK(count(phone, "player.encyclopedia=") == 2);
    CHECK(count(phone, "player.encyclopedia_read=") == 2);
    CHECK(count(phone, "player.flying=yes") == 1);
    CHECK(phone.pagePictures == 4); // the first, two turned, one turned and nearer
    CHECK(phone.blocks.empty());
}

TEST_CASE("player menu game: the live scene goes with the pages, not with a flight or the encyclopedia")
{
    if (!gameThere())
    {
        return;
    }

    Phone phone;

    phone.scenes = true;
    press(phone, 4000, kFly);
    press(phone, 6000, kFlightMenu);
    press(phone, 6500, kEndFlight);
    press(phone, 8000, kToList);
    press(phone, 9000, kBack);
    press(phone, 10000, kEncyclopedia);
    press(phone, 40000, kBack);
    press(phone, 41000, kQuit);

    const player::MenuEnding ending = phone.menu("");

    INFO(phone.log());
    CHECK(ending == player::MenuEnding::Quit);
    CHECK(phone.scenesBegun == 2);
    CHECK(phone.scene == nullptr);
    CHECK(phone.sceneError.empty());
    CHECK(count(phone, "player.scene_loaded=") == 2);
    CHECK(count(phone, "player.scene=off") == 0);
    CHECK(phone.scenePages > 100);
    CHECK(phone.scenePages < phone.pages);

    // Each at the device's time of day.
    REQUIRE(phone.sceneTimes.size() == 2);
    CHECK(phone.sceneTimes[0] >= int64_t{phone.dayMs});
    CHECK(phone.sceneTimes[0] < int64_t{phone.dayMs} + 4000);
    CHECK(phone.sceneTimes[1] > int64_t{phone.dayMs} + 6500);
    CHECK(phone.sceneTimes[1] < int64_t{phone.dayMs} + 10000);
    CHECK(phone.written.count("user\\live-scene.txt") == 0); // no try left open
    CHECK(phone.blocks.empty());
}

TEST_CASE("player menu game: the live scene follows the device's clock when it is set")
{
    if (!gameThere())
    {
        return;
    }

    Phone phone;

    phone.scenes = true;
    phone.clockSetAt = 8000;
    press(phone, 20000, kQuit);
    CHECK(phone.menu("") == player::MenuEnding::Quit);
    INFO(phone.log());
    CHECK(phone.scenesBegun == 2);
    REQUIRE(phone.sceneTimes.size() == 2);
    CHECK(phone.sceneTimes[1] - phone.sceneTimes[0] > 60 * 60 * 1000);
}

TEST_CASE("player menu game: a live scene the device stopped with twice stays off")
{
    if (!gameThere())
    {
        return;
    }

    for (const char tries : {'1', '2'})
    {
        CAPTURE(tries);

        Phone phone;

        phone.scenes = true;
        phone.written["user\\live-scene.txt"] = {static_cast<uint8_t>(tries)};
        press(phone, 3000, kQuit);
        CHECK(phone.menu("") == player::MenuEnding::Quit);
        INFO(phone.log());

        const bool on = tries == '1';

        CHECK(phone.scenesBegun == (on ? 1 : 0));
        CHECK(count(phone, "player.scene=off: the device stopped") == (on ? 0 : 1));
        CHECK(phone.written.count("user\\live-scene.txt") == (on ? 0 : 1));
    }
}

TEST_CASE("player menu game: the encyclopedia's models drawn by classic flat, none cut, none empty")
{
    if (!gameThere())
    {
        return;
    }

    Phone phone;
    const std::string folder = std::string(kGameDir) + "\\";
    bridge::Io io = phone.io(folder);
    player::ModelBook* const book = player::ModelBook::read(io);

    INFO(phone.log());
    REQUIRE(book != nullptr);
    CHECK(book->problem().empty());

    const menu::Encyclopedia& all = book->encyclopedia();

    CHECK(all.entries().size() > 100);
    CHECK(all.texts().count() == 144);

    constexpr int32_t kWide = 200;
    constexpr int32_t kHigh = 160;
    constexpr float kRadius = 70.0f;
    std::vector<uint8_t> picture(static_cast<size_t>(kWide * kHigh));

    for (const menu::Encyclopedia::Entry& entry : all.entries())
    {
        for (size_t version = 0; version < entry.count; ++version)
        {
            const uint16_t kind = all.kind(entry, version);

            CAPTURE(kind);
            CAPTURE(std::string(entry.title.text()));

            for (const float heading : {30.0f, 120.0f, 210.0f, 300.0f})
            {
                CAPTURE(heading);
                book->drawKind(kind, heading, 15.0f, kRadius, picture, kWide, kHigh);

                int32_t seen = 0;
                int32_t least = kWide;
                int32_t most = -1;
                int32_t highest = kHigh;
                int32_t lowest = -1;

                for (int32_t i = 0; i < kWide * kHigh; ++i)
                {
                    if (picture[static_cast<size_t>(i)] != player::ModelBook::kNothing)
                    {
                        ++seen;
                        least = std::min(least, i % kWide);
                        most = std::max(most, i % kWide);
                        highest = std::min(highest, i / kWide);
                        lowest = std::max(lowest, i / kWide);
                    }
                }

                CHECK(seen > 20);
                CHECK(least > 0);
                CHECK(most < kWide - 1);
                CHECK(highest > 0);
                CHECK(lowest < kHigh - 1);
            }
        }
    }
}
