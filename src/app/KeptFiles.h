// A mission or a recording that came from outside, kept among the player's own (.claude/docs/sharing.md "What is
// kept"): the one way in for every way such a file can come. Also what of the player's folder is the game's.
#pragma once

#include "app/MissionFolders.h"
#include "data/SharedFile.h"
#include "menu/MissionList.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace reborn::app
{

struct KeptFile
{
    data::ShareEnd end = data::ShareEnd::NotWritten; // Kept, NotSound or NotWritten
    std::string path;                                // within the player's folder, "/" between its parts: the entry's
};

// The bytes checked as every mission and recording is, then written into the player's missions or tracks under the
// safe form of the name sent, or with a number after it when that is taken: whole or not at all, never over another
// file. What went wrong is in the log.
KeptFile keepFile(const std::string& playerFolder, data::MissionFileKind kind, std::string_view sentName,
                  std::span<const uint8_t> bytes);

// The game's own file these bytes are the same as (its path in the game's folder), empty when there is none. `of`: the
// player's entry they were read from.
std::string sameAsGames(const MissionFolders& folders, const menu::MissionList& list, const menu::MissionEntry& of,
                        std::span<const uint8_t> bytes);

// The entry of the list these bytes are the same as, the player's own first; none: they are new here. `title`: theirs.
std::optional<size_t> sameInList(const MissionFolders& folders, const menu::MissionList& list,
                                 data::MissionFileKind kind, std::string_view title, std::span<const uint8_t> bytes);

} // namespace reborn::app
