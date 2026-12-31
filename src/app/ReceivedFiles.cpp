#include "app/ReceivedFiles.h"

#include "app/KeptFiles.h"
#include "platform/Platform.h"

#include <optional>
#include <utility>

namespace reborn::app
{

using data::MissionFileKind;
using platform::GivenState;

static_assert(platform::kMostGivenBytes == data::kMostSharedBytes);

namespace
{
constexpr size_t kMostNameShown = 60; // bytes
constexpr size_t kMostTold = 6;       // of files that cannot be kept, told one by one

void log(const std::string& text)
{
    platform::log(text.c_str());
}

// A name another program gave, for a line of the page: cut, no signs that break it.
std::string nameShown(std::string_view name)
{
    size_t size = name.size();

    if (size > kMostNameShown)
    {
        size = kMostNameShown;

        while (size > 0 && (static_cast<uint8_t>(name[size]) & 0xC0) == 0x80)
        {
            --size; // never within a letter
        }
    }

    std::string shown(name.substr(0, size));

    for (char& c : shown)
    {
        c = static_cast<uint8_t>(c) < 0x20 || c == 0x7F ? '_' : c;
    }

    return shown.empty() ? std::string("A file without a name") : size < name.size() ? shown + "\u2026" : shown;
}

bool endsWith(std::string_view name, std::string_view extension)
{
    if (name.size() < extension.size())
    {
        return false;
    }

    name = name.substr(name.size() - extension.size());

    for (size_t i = 0; i < name.size(); ++i)
    {
        if ((name[i] >= 'A' && name[i] <= 'Z' ? name[i] - 'A' + 'a' : name[i]) != extension[i])
        {
            return false;
        }
    }

    return true;
}

// What the bytes are: by the name's end, as the menu's list takes a file; a mail or another program may have changed
// that, then by what they hold. Not sound with `problem` said when they are neither.
data::MissionSummary look(std::string_view name, std::span<const uint8_t> bytes, std::string& problem)
{
    for (const auto& [extension, kind] :
         {std::pair{".mis", MissionFileKind::Mission}, std::pair{".trk", MissionFileKind::Track}})
    {
        if (endsWith(name, extension))
        {
            const data::MissionSummary summary = data::summariseMission(bytes, kind);

            if (!summary.sound())
            {
                problem = std::string(kind == MissionFileKind::Track ? "this recording cannot be played: "
                                                                     : "this mission cannot be flown: ") +
                          std::string(data::missionSummaryProblem(summary));
            }

            return summary;
        }
    }

    // A recording can be read as a mission too, a mission never as a recording.
    data::MissionSummary summary = data::summariseMission(bytes, MissionFileKind::Track);

    if (!summary.sound())
    {
        summary = data::summariseMission(bytes, MissionFileKind::Mission);
    }

    if (!summary.sound())
    {
        problem = "it is no mission and no recording of this game";
    }

    return summary;
}

// Why the system's part has no bytes of it; empty when it has.
std::string problemOf(const platform::GivenFile& given)
{
    switch (given.state)
    {
    case GivenState::Whole:
        return {};
    case GivenState::Folder:
        return "it is a folder; give the missions and recordings themselves";
    case GivenState::TooLarge:
        return "it is larger than " + std::to_string(platform::kMostGivenBytes / 1024 / 1024) + " MB";
    case GivenState::Unreadable:
        return "it cannot be read" + (*given.error != 0 ? " (" + std::string(given.error) + ")" : std::string());
    case GivenState::NoRoom:
        return "too many at once";
    }

    return {};
}
} // namespace

bool ReceivedFiles::look(const MissionFolders& folders, const menu::MissionList& list, menu::Menu& menu)
{
    // What came of the last ones gives way to the next: the person has just given them.
    const menu::ShareQuestion& open = menu.shareQuestion();
    platform::GivenFile given;

    if (menu.telling() || (open.isOpen() && !(asks_ && open.isOver())) || !platform::nextGivenFile(given))
    {
        return false;
    }

    menu.shareQuestion().close();
    asks_ = false;
    files_.clear();

    struct Left
    {
        std::string name;
        std::string why;
    };

    std::vector<Left> left;
    std::optional<std::pair<menu::ShareFile, size_t>> had; // the last one there already, and its entry
    size_t leftCount = 0;
    bool dropped = false;

    do
    {
        dropped = given.dropped;

        std::string problem = problemOf(given);
        const std::string name =
            given.state == GivenState::NoRoom ? std::to_string(given.count) + " more" : nameShown(given.name);

        if (problem.empty())
        {
            const data::MissionSummary summary = app::look(given.name, given.bytes, problem);

            if (problem.empty())
            {
                File file;

                file.told.kind = summary.kind;
                file.told.size = static_cast<uint32_t>(given.bytes.size());
                file.told.name.add(data::safeFileName(given.name, summary.kind).name()); // as it would be called here
                file.told.title.add(summary.title().empty() ? file.told.name.text() : summary.title());

                const std::optional<size_t> same =
                    sameInList(folders, list, summary.kind, summary.title(), given.bytes);

                if (!same)
                {
                    file.bytes.assign(given.bytes.begin(), given.bytes.end());
                    files_.push_back(std::move(file));

                    continue;
                }

                had = {file.told, *same};
                problem = "you have it already, as " + std::string(list.entry(*same).path());
            }
        }

        log("A file that came is left out: " + name + ": " + problem);
        leftCount += given.count;
        left.push_back({name, std::move(problem)});
    } while (platform::nextGivenFile(given));

    if (!files_.empty())
    {
        std::vector<menu::ShareFile> told;

        for (const File& file : files_)
        {
            told.push_back(file.told);
        }

        std::string leftOut;

        if (!left.empty())
        {
            leftOut = left.front().name + " is left out: " + left.front().why + ".";

            if (leftCount > 1)
            {
                leftOut = std::to_string(leftCount) + " more are left out. " + left.front().name + ": " +
                          left.front().why + ".";
            }
        }

        const std::string from =
            dropped ? "Dropped onto this window" : "From another app on this " + std::string(platform::deviceKind());

        menu.shareQuestion().askGiven(from, told, leftOut);
        asks_ = true;
        log("Asked whether to keep " + std::to_string(told.size()) + (dropped ? " dropped" : " opened") +
            (told.size() == 1 ? " file: " : " files, the first: ") + std::string(told.front().name.text()));

        return true;
    }

    if (left.size() == 1 && had)
    {
        const menu::MissionEntry& entry = list.entry(had->second);

        menu.shareQuestion().have(had->first, entry.place, entry.path());
        asks_ = true;

        return true;
    }

    std::string text;

    for (size_t i = 0; i < left.size() && i < kMostTold; ++i)
    {
        text += left[i].name + ": " + left[i].why + ".\n";
    }

    if (left.size() > kMostTold)
    {
        text += "And " + std::to_string(left.size() - kMostTold) + " more.\n";
    }

    menu.tell(leftCount == 1 ? "This cannot be kept" : "None of these can be kept", text + "\nNothing was written.");

    return true;
}

bool ReceivedFiles::take(menu::ShareAsk ask, const std::string& playerFolder, menu::Menu& menu)
{
    if (ask != menu::ShareAsk::Keep)
    {
        asks_ = false; // the question is away
        files_.clear();

        return false;
    }

    size_t written = 0;
    std::string first;

    for (const File& file : files_)
    {
        const KeptFile kept = keepFile(playerFolder, file.told.kind, file.told.name.text(), file.bytes);

        if (kept.end == data::ShareEnd::Kept)
        {
            first = written == 0 ? kept.path : first;
            ++written;
        }
    }

    menu.shareQuestion().endedGiven(written, first);
    files_.clear();

    return written != 0;
}

} // namespace reborn::app
