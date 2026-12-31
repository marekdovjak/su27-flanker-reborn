#include "app/KeptFiles.h"

#include "app/Files.h"
#include "platform/Platform.h"

#include <algorithm>
#include <vector>

namespace reborn::app
{

namespace
{
constexpr uint32_t kMostNames = 10000;

void log(const std::string& text)
{
    platform::log(text.c_str());
}

// Letters A to Z alike in either case, as Windows and the Mac take them.
bool sameName(std::string_view a, std::string_view b)
{
    const auto large = [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; };

    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [&](char x, char y) { return large(x) == large(y); });
}

std::string withSlashes(std::string path)
{
    std::replace(path.begin(), path.end(), '\\', '/');
    return path;
}

// Whether the entry's file is a mission or a recording of these very bytes. The same file has the same title; an entry
// without its line yet is read.
bool isSame(const MissionFolders& folders, const menu::MissionEntry& entry, data::MissionFileKind kind,
            std::string_view title, std::span<const uint8_t> bytes, std::vector<uint8_t>& room)
{
    if (entry.summary.kind != kind || (entry.read && entry.summary.title() != title))
    {
        return false;
    }

    std::string error;

    return readWholeFile(missionPath(folders, entry), room, error) && std::ranges::equal(room, bytes);
}
} // namespace

KeptFile keepFile(const std::string& playerFolder, data::MissionFileKind kind, std::string_view sentName,
                  std::span<const uint8_t> bytes)
{
    KeptFile kept;
    const data::MissionSummary summary = data::summariseMission(bytes, kind);

    if (bytes.size() > data::kMostSharedBytes || !summary.sound())
    {
        log("A file that came is not kept: " + std::string(data::missionSummaryProblem(summary)));
        kept.end = data::ShareEnd::NotSound;

        return kept;
    }

    const std::string within = kind == data::MissionFileKind::Track ? "tracks" : "missions";
    const std::string folder = pathIn(playerFolder, within);

    // Every name there, a folder's too: one that cannot be opened is taken all the same.
    std::vector<std::string> names;

    if (playerFolder.empty() || !platform::makeFolder(folder.c_str()) ||
        !platform::listFolder(
            folder.c_str(), [](void* user, const char* name, bool)
            { static_cast<std::vector<std::string>*>(user)->push_back(name); }, &names))
    {
        log(folder + ": a file that came cannot be kept there (" + platform::lastError() + ")");
        return kept;
    }

    const auto taken = [&](const std::string& name)
    {
        return std::any_of(names.begin(), names.end(), [&](const std::string& there) { return sameName(there, name); });
    };

    const data::SafeFileName safe = data::safeFileName(sentName, kind);
    std::string name(safe.name());
    std::string part = name + ".new";

    for (uint32_t number = 2; (taken(name) || taken(part)) && number <= kMostNames; ++number)
    {
        name = std::string(safe.stem()) + "-" + std::to_string(number) +
               std::string(safe.name().substr(safe.stem().size()));
        part = name + ".new";
    }

    if (taken(name) || taken(part))
    {
        log(folder + ": no free name for " + std::string(safe.name()));
        return kept;
    }

    // Under another name first, so that a full disk leaves no half of a mission in the list.
    const std::string partPath = pathIn(folder, part);
    const std::string path = pathIn(folder, name);
    std::string error;

    if (!writeWholeFile(partPath, bytes, error) || !platform::renameFile(partPath.c_str(), path.c_str()))
    {
        log("A file that came is not kept: " +
            (error.empty() ? path + ": cannot be made (" + platform::lastError() + ")" : error));
        platform::removeFile(partPath.c_str());

        return kept;
    }

    log("Kept " + path);
    kept.end = data::ShareEnd::Kept;
    kept.path = within + "/" + name;

    return kept;
}

std::string sameAsGames(const MissionFolders& folders, const menu::MissionList& list, const menu::MissionEntry& of,
                        std::span<const uint8_t> bytes)
{
    // The player's folder may lie in the game's (the Files app of an iPad shows one for both).
    const std::string player = withSlashes(pathIn(folders.player, ""));
    const data::MissionSummary own = of.read ? of.summary : data::summariseMission(bytes, of.summary.kind);
    std::vector<uint8_t> room;

    for (size_t i = 0; i < list.size(); ++i)
    {
        const menu::MissionEntry& entry = list.entry(i);

        if (entry.place == menu::MissionPlace::Game && !withSlashes(missionPath(folders, entry)).starts_with(player) &&
            isSame(folders, entry, own.kind, own.title(), bytes, room))
        {
            return std::string(entry.path());
        }
    }

    return {};
}

std::optional<size_t> sameInList(const MissionFolders& folders, const menu::MissionList& list,
                                 data::MissionFileKind kind, std::string_view title, std::span<const uint8_t> bytes)
{
    std::vector<uint8_t> room;

    for (const menu::MissionPlace place : {menu::MissionPlace::Player, menu::MissionPlace::Game})
    {
        for (size_t i = 0; i < list.size(); ++i)
        {
            if (list.entry(i).place == place && isSame(folders, list.entry(i), kind, title, bytes, room))
            {
                return i;
            }
        }
    }

    return std::nullopt;
}

} // namespace reborn::app
