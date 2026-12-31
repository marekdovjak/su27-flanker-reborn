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

// Whether two paths are of one folder, whichever separators they have and with one at the end or not.
bool sameFolder(std::string_view a, std::string_view b)
{
    const auto isSeparator = [](char c) { return c == '/' || c == '\\'; };

    for (std::string_view* path : {&a, &b})
    {
        while (!path->empty() && isSeparator(path->back()))
        {
            path->remove_suffix(1);
        }
    }

    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                      [&](char x, char y) { return x == y || (isSeparator(x) && isSeparator(y)); });
}

// The files of `folder`/`within` and of the folders in it but `leftOut`, in their names' order.
void findIn(const std::string& folder, const std::string& within, menu::MissionPlace place, int depth,
            menu::MissionList& list, const std::string& leftOut = {})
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
            if (leftOut.empty() || !sameFolder(pathIn(folder, before + name), leftOut))
            {
                findIn(folder, before + name, place, depth + 1, list, leftOut);
            }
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
        // On a tablet the user's folder lies in the game's when that was copied straight into the shared one.
        findIn(folders.game, "", menu::MissionPlace::Game, 0, list, folders.player);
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
