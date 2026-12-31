// The menu's list of missions and recordings (.claude/docs/menu.md): the files found, each file's line (data's
// MissionSummary) filled in one by one, and what is shown of them: which kind, whose, the words searched for, the
// order. Knows no files and no window: the application gives the names and the lines. Portable.
#pragma once

#include "core/Types.h"
#include "data/MissionSummary.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::menu
{

// Whose a file is: the game's folder's (only read) or the player's own folder's.
enum class MissionPlace : uint8_t
{
    Game,
    Player,
};

struct MissionEntry
{
    static constexpr size_t kMaxPath = 260;

    MissionPlace place = MissionPlace::Game;
    bool read = false; // the summary is filled in
    uint16_t pathLength = 0;
    std::array<char, kMaxPath> pathBytes{};
    data::MissionSummary summary;

    // Within the place's folder, "/" between its parts, in UTF-8: with the place it names the file for good.
    std::string_view path() const
    {
        return {pathBytes.data(), pathLength};
    }

    // The file's name without its folders and its extension.
    std::string_view name() const;
    // The title; the file's name when it has none or is not read yet.
    std::string_view title() const;
    // One of the game's training missions: the original names them T_*.
    bool training() const;
};

enum class MissionOwner : uint8_t
{
    All,
    Training, // the game's training missions
    Game,     // the game's folder's others
    Player,
};

enum class MissionOrder : uint8_t
{
    Title,
    TimeOfDay,
    Folder, // by the path: a folder's missions together
};

// What is shown.
struct MissionFilter
{
    data::MissionFileKind kind = data::MissionFileKind::Mission;
    MissionOwner owner = MissionOwner::All;
    MissionOrder order = MissionOrder::Title;
    // Words with spaces between them, each found in the title or the path, letters A to Z in any case; none: all.
    std::string_view search;
    bool joinable = false; // only those another player can join
};

class MissionList
{
public:
    // The list's room: as many files as `entries` has; `shown` as many numbers. Both must live while the list does.
    MissionList(std::span<MissionEntry> entries, std::span<uint16_t> shown);

    void clear();
    // A file found: its place and its path in it ("\\" taken as "/"). False for a name that is neither *.MIS nor *.TRK
    // (any case); a path too long or a list that is full counts among leftOut().
    bool add(MissionPlace place, std::string_view path);

    uint32_t leftOut() const
    {
        return leftOut_;
    }

    size_t size() const
    {
        return size_;
    }

    const MissionEntry& entry(size_t index) const
    {
        return entries_[index];
    }

    // The next file without its line, none when every file has one.
    std::optional<size_t> nextUnread() const;
    void setSummary(size_t index, const data::MissionSummary& summary);

    // A file by its place and path (any case): the mission flown last, say.
    std::optional<size_t> find(MissionPlace place, std::string_view path) const;

    // Which entries are shown, in their order. Made anew by each call: after files were added or read, and when the
    // filter changes. Files not read yet are shown by their names.
    std::span<const uint16_t> show(const MissionFilter& filter);
    // Whether an entry that is not shown may still be: its file is not read yet, and by its place and kind it belongs
    // there.
    bool mayCome(size_t index, const MissionFilter& filter) const;

    std::span<const uint16_t> shown() const
    {
        return shown_.first(shownSize_);
    }

private:
    bool before(size_t a, size_t b, MissionOrder order) const;

    std::span<MissionEntry> entries_;
    std::span<uint16_t> shown_;
    size_t size_ = 0;
    size_t shownSize_ = 0;
    size_t firstUnread_ = 0;
    uint32_t leftOut_ = 0;
};

} // namespace reborn::menu
