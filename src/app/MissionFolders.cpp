#include "app/MissionFolders.h"

#include "app/Files.h"
#include "platform/Platform.h"

#include <algorithm>

namespace reborn::app
{

namespace
{
constexpr int kDeepest = 8; // folders in folders; a link to a folder above ends here

struct Found
{
    std::vector<std::string> files;
    std::vector<std::string> folders;
};

// The files of `folder`/`within` and of the folders in it, in their names' order.
void findIn(const std::string& folder, const std::string& within, menu::MissionPlace place, int depth,
            menu::MissionList& list)
{
    Found found;
    platform::listFolder(
        within.empty() ? folder.c_str() : pathIn(folder, within).c_str(),
        [](void* user, const char* name, bool isFolder)
        {
            Found& to = *static_cast<Found*>(user);
            (isFolder ? to.folders : to.files).push_back(name);
        },
        &found);
    std::sort(found.files.begin(), found.files.end());
    std::sort(found.folders.begin(), found.folders.end());
    const std::string before = within.empty() ? std::string() : within + "/";
    for (const std::string& name : found.files)
    {
        list.add(place, before + name);
    }
    if (depth < kDeepest)
    {
        for (const std::string& name : found.folders)
        {
            findIn(folder, before + name, place, depth + 1, list);
        }
    }
}
} // namespace

void findMissions(const MissionFolders& folders, menu::MissionList& list)
{
    list.clear();
    // The player's first: were there more files than the list holds, his own would still be in it.
    if (!folders.player.empty())
    {
        findIn(folders.player, "missions", menu::MissionPlace::Player, 1, list);
        findIn(folders.player, "tracks", menu::MissionPlace::Player, 1, list);
    }
    if (!folders.game.empty())
    {
        findIn(folders.game, "", menu::MissionPlace::Game, 0, list);
    }
}

std::string missionPath(const MissionFolders& folders, const menu::MissionEntry& entry)
{
    return pathIn(entry.place == menu::MissionPlace::Player ? folders.player : folders.game, entry.path());
}

bool readMissions(const MissionFolders& folders, menu::MissionList& list, uint64_t microseconds)
{
    const uint64_t start = platform::microseconds();
    std::optional<size_t> next = list.nextUnread();
    if (!next)
    {
        return false;
    }
    std::vector<uint8_t> bytes;
    do
    {
        const menu::MissionEntry& entry = list.entry(*next);
        std::string error;
        if (!readWholeFile(missionPath(folders, entry), bytes, error))
        {
            platform::log(error.c_str());
            bytes.clear();
        }
        list.setSummary(*next, data::summariseMission(bytes, entry.summary.kind));
        next = list.nextUnread();
    } while (next && platform::microseconds() - start < microseconds);
    return true;
}

} // namespace reborn::app
