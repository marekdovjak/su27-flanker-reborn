// The missions of the game's and the user's folders found and read for the menu's list, by the application's own
// sources (menu.md): made folders, and with REBORN_GAME_DIR the game's own with the time it takes.
#include "app/Files.h"
#include "app/MissionFolders.h"
#include "platform/Platform.h"

#include <SDL3/SDL.h>
#include <doctest/doctest.h>

#include <string>
#include <vector>

namespace app = reborn::app;
namespace menu = reborn::menu;
namespace platform = reborn::platform;

namespace
{
// Two folders of this test's own, away when it ends.
struct Folders
{
    app::MissionFolders folders{"missions-tests/game", "missions-tests/user"};
    std::vector<std::string> made;

    Folders()
    {
        for (const char* folder :
             {"missions-tests", "missions-tests/game", "missions-tests/game/MISSION", "missions-tests/game/New",
              "missions-tests/game/New/Deep", "missions-tests/user", "missions-tests/user/missions"})
        {
            REQUIRE(platform::makeFolder(folder));
            made.push_back(folder);
        }

        for (const char* file :
             {"game/MISSION/T_ONE.MIS", "game/MISSION/AIR.TRK", "game/FSIM.LBB", "game/New/Deep/far.mis",
              "user/missions/mine.mis", "user/reborn.ini", "user/loose.mis"})
        {
            const std::string path = std::string("missions-tests/") + file;
            std::string error;

            REQUIRE_MESSAGE(app::writeWholeFile(path, {}, error), error);
            made.push_back(path);
        }
    }

    ~Folders()
    {
        for (size_t i = made.size(); i > 0; --i)
        {
            SDL_RemovePath(made[i - 1].c_str());
        }
    }

    Folders(const Folders&) = delete;
    Folders& operator=(const Folders&) = delete;
};
} // namespace

TEST_CASE("missions' folders: found in every folder of the game's, in the user's missions and tracks")
{
    const Folders made;
    std::vector<menu::MissionEntry> entries(16);
    std::vector<uint16_t> shown(entries.size());
    menu::MissionList list(entries, shown);

    app::findMissions(made.folders, list); // the user's tracks are not there: no recordings
    REQUIRE(list.size() == 4);
    CHECK(list.entry(0).path() == "missions/mine.mis");
    CHECK(list.entry(0).place == menu::MissionPlace::Player);
    CHECK(list.find(menu::MissionPlace::Game, "MISSION/T_ONE.MIS").has_value());
    CHECK(list.find(menu::MissionPlace::Game, "MISSION/AIR.TRK").has_value());
    CHECK(list.find(menu::MissionPlace::Game, "New/Deep/far.mis").has_value());
    CHECK(app::missionPath(made.folders, list.entry(0)) == "missions-tests/user/missions/mine.mis");

    // No time: one line at a time. Empty files are damaged ones, one that went away too.
    REQUIRE(SDL_RemovePath("missions-tests/user/missions/mine.mis"));

    int parts = 0;

    while (app::readMissions(made.folders, list, 0))
    {
        ++parts;
    }

    CHECK(parts == 4);

    for (size_t i = 0; i < list.size(); ++i)
    {
        CHECK(list.entry(i).read);
        CHECK_FALSE(list.entry(i).summary.sound());
    }
}

TEST_CASE("missions' folders: the user's folder inside the game's is the player's alone")
{
    // As on a tablet with the game's files copied straight into the program's shared folder.
    const Folders made;

    for (const std::string user : {"missions-tests/user", "missions-tests/user/"})
    {
        CAPTURE(user);

        std::vector<menu::MissionEntry> entries(16);
        std::vector<uint16_t> shown(entries.size());
        menu::MissionList list(entries, shown);

        app::findMissions({"missions-tests/", user}, list);
        CHECK(list.size() == 4);
        CHECK(list.find(menu::MissionPlace::Player, "missions/mine.mis").has_value());
        CHECK_FALSE(list.find(menu::MissionPlace::Game, "user/missions/mine.mis").has_value());
        CHECK(list.find(menu::MissionPlace::Game, "game/MISSION/T_ONE.MIS").has_value());
    }
}

#if defined(REBORN_GAME_DIR_STRING)
TEST_CASE("missions' folders: the game's own, and how long they take")
{
    const app::MissionFolders folders{REBORN_GAME_DIR_STRING, ""};
    std::vector<menu::MissionEntry> entries(4096);
    std::vector<uint16_t> shown(entries.size());
    menu::MissionList list(entries, shown);
    const uint64_t start = platform::microseconds();

    app::findMissions(folders, list);

    const uint64_t found = platform::microseconds();
    uint64_t longest = 0;
    uint64_t parts = 0;

    for (uint64_t last = found; app::readMissions(folders, list, 4000); ++parts)
    {
        const uint64_t now = platform::microseconds();

        longest = now - last > longest ? now - last : longest;
        last = now;
    }

    const uint64_t read = platform::microseconds();
    const size_t missions = list.show({}).size();
    const uint64_t sorted = platform::microseconds();

    CHECK(list.leftOut() == 0);
    CHECK(missions >= 52);
    CHECK(list.find(menu::MissionPlace::Game, "MISSION/T_FREEF.MIS").has_value());
    MESSAGE(list.size(), " files (", missions, " missions): found in ", (found - start) / 1000, " ms, read in ",
            (read - found) / 1000, " ms in ", parts, " parts, the longest ", longest, " us; shown in ", sorted - read,
            " us");
}
#endif
