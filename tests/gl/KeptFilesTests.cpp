// A file that came from another device kept among the player's own, by the application's own sources (sharing.md "What
// is kept"): in folders made here, of missions put together here.
#include "app/Files.h"
#include "app/KeptFiles.h"
#include "platform/Platform.h"
#include "unit/data/MissionSample.h"

#include <SDL3/SDL.h>
#include <doctest/doctest.h>

#include <algorithm>
#include <span>
#include <string>
#include <vector>

namespace app = reborn::app;
namespace menu = reborn::menu;
namespace platform = reborn::platform;
using reborn::data::MissionFileKind;
using reborn::data::ShareEnd;

namespace
{
using Bytes = std::vector<uint8_t>;

Bytes made(std::string_view title, bool track = false)
{
    reborn::test::MissionSample file;

    file.head(title, "", 0);
    file.group(1, 0, 1, 4);
    file.add(0, 2);

    if (track)
    {
        file.add(0xD, 2);
        file.add(32, 1);
        file.add(0x61, 1);
        file.add(0x1E, 1);
    }

    return {file.whole().begin(), file.whole().end()};
}

std::vector<std::string> namesIn(const std::string& folder)
{
    std::vector<std::string> names;

    platform::listFolder(
        folder.c_str(), [](void* user, const char* name, bool)
        { static_cast<std::vector<std::string>*>(user)->push_back(name); }, &names);
    std::sort(names.begin(), names.end());

    return names;
}

// A player's and a game's folder of this test's own, away when it ends.
struct Folders
{
    app::MissionFolders at{"kept-tests/game", "kept-tests/user"};

    Folders()
    {
        away();
        REQUIRE(platform::makeFolder("kept-tests/game/MISSION"));
        REQUIRE(platform::makeFolder("kept-tests/user"));
    }

    ~Folders()
    {
        away();
    }

    Folders(const Folders&) = delete;
    Folders& operator=(const Folders&) = delete;

    static void away()
    {
        for (const char* folder :
             {"kept-tests/user/missions/FOLDER.MIS", "kept-tests/user/missions", "kept-tests/user/tracks",
              "kept-tests/user", "kept-tests/game/MISSION", "kept-tests/game", "kept-tests"})
        {
            for (const std::string& name : namesIn(folder))
            {
                SDL_RemovePath((std::string(folder) + "/" + name).c_str());
            }

            SDL_RemovePath(folder);
        }
    }

    static void write(const std::string& path, const Bytes& bytes)
    {
        std::string error;

        REQUIRE_MESSAGE(app::writeWholeFile("kept-tests/" + path, bytes, error), error);
    }

    static Bytes read(const std::string& path)
    {
        Bytes bytes;
        std::string error;

        REQUIRE_MESSAGE(app::readWholeFile("kept-tests/" + path, bytes, error), error);

        return bytes;
    }
};
} // namespace

TEST_CASE("kept files: the same bytes under a safe name, never over another file")
{
    const Folders folders;
    const Bytes first = made("First");
    const Bytes second = made("Second");
    app::KeptFile kept = app::keepFile(folders.at.player, MissionFileKind::Mission, "../../DAWN.exe", first);

    CHECK(kept.end == ShareEnd::Kept);
    CHECK(kept.path == "missions/DAWN.MIS");
    CHECK(folders.read("user/missions/DAWN.MIS") == first);
    kept = app::keepFile(folders.at.player, MissionFileKind::Mission, "dawn.MIS", second); // in any case
    CHECK(kept.path == "missions/dawn-2.MIS");
    CHECK(folders.read("user/missions/DAWN.MIS") == first);
    CHECK(folders.read("user/missions/dawn-2.MIS") == second);
    CHECK(app::keepFile(folders.at.player, MissionFileKind::Mission, "DAWN.MIS", first).path == "missions/DAWN-3.MIS");

    // A folder has the name, and somebody's half written file.
    REQUIRE(platform::makeFolder("kept-tests/user/missions/FOLDER.MIS"));
    folders.write("user/missions/HALF.MIS.new", {1, 2, 3});
    CHECK(app::keepFile(folders.at.player, MissionFileKind::Mission, "FOLDER", first).path == "missions/FOLDER-2.MIS");
    CHECK(app::keepFile(folders.at.player, MissionFileKind::Mission, "HALF", first).path == "missions/HALF-2.MIS");
    CHECK(folders.read("user/missions/HALF.MIS.new") == Bytes{1, 2, 3});

    const Bytes track = made("First", true);

    kept = app::keepFile(folders.at.player, MissionFileKind::Track, "DAWN-1.TRK", track);
    CHECK(kept.path == "tracks/DAWN-1.TRK");
    CHECK(folders.read("user/tracks/DAWN-1.TRK") == track);
    CHECK(app::keepFile(folders.at.player, MissionFileKind::Track, "", track).path == "tracks/SHARED.TRK");
    CHECK(namesIn("kept-tests/user/tracks") == std::vector<std::string>{"DAWN-1.TRK", "SHARED.TRK"});
}

TEST_CASE("kept files: what is no mission or recording, or cannot be written, leaves nothing")
{
    const Folders folders;
    const Bytes good = made("First");

    CHECK(app::keepFile(folders.at.player, MissionFileKind::Mission, "A.MIS", {}).end == ShareEnd::NotSound);
    CHECK(app::keepFile(folders.at.player, MissionFileKind::Mission, "A.MIS", Bytes(5000, 0x4D)).end ==
          ShareEnd::NotSound);
    CHECK(app::keepFile(folders.at.player, MissionFileKind::Mission, "A.MIS", std::span(good).first(20)).end ==
          ShareEnd::NotSound);
    CHECK(app::keepFile(folders.at.player, MissionFileKind::Track, "A.TRK", good).end == ShareEnd::NotSound);
    CHECK(namesIn(folders.at.player).empty()); // not even the folders
    CHECK(app::keepFile("", MissionFileKind::Mission, "A.MIS", good).end == ShareEnd::NotWritten);
    folders.write("user/missions", {1}); // a file where the folder should be
    CHECK(app::keepFile(folders.at.player, MissionFileKind::Mission, "A.MIS", good).end == ShareEnd::NotWritten);
    CHECK(folders.read("user/missions") == Bytes{1});
}

TEST_CASE("kept files: a copy of the game's own file is known, whatever its name")
{
    Folders folders;
    const Bytes games = made("The game's");
    const Bytes own = made("Mine");

    folders.write("game/MISSION/G.MIS", games);
    folders.write("game/MISSION/H.MIS", made("The game's other"));
    REQUIRE(platform::makeFolder("kept-tests/user/missions"));
    folders.write("user/missions/COPY.MIS", games);
    folders.write("user/missions/OWN.MIS", own);

    std::vector<menu::MissionEntry> entries(16);
    std::vector<uint16_t> shown(entries.size());
    menu::MissionList list(entries, shown);

    const auto same = [&](std::string_view path, const Bytes& bytes)
    {
        const std::optional<size_t> entry = list.find(menu::MissionPlace::Player, path);

        REQUIRE(entry.has_value());

        return app::sameAsGames(folders.at, list, list.entry(*entry), bytes);
    };

    app::findMissions(folders.at, list);
    CHECK(same("missions/COPY.MIS", games) == "MISSION/G.MIS"); // before the lines are read
    CHECK(same("missions/OWN.MIS", own).empty());

    while (app::readMissions(folders.at, list, 1000000))
    {
    }

    CHECK(same("missions/COPY.MIS", games) == "MISSION/G.MIS");
    CHECK(same("missions/OWN.MIS", own).empty());

    // The game's folder with the player's in it: the player's own is there twice and still the player's.
    folders.at.game = "kept-tests";
    app::findMissions(folders.at, list);
    CHECK(same("missions/COPY.MIS", games) == "game/MISSION/G.MIS");
    CHECK(same("missions/OWN.MIS", own).empty());
}
