#include "menu/MissionList.h"

namespace reborn::menu
{

namespace
{
char lower(char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

// Below 0, 0 or above 0 as a comes before, with or after b; A to Z in any case, other bytes by their value.
int compare(std::string_view a, std::string_view b)
{
    const size_t length = a.size() < b.size() ? a.size() : b.size();

    for (size_t i = 0; i < length; ++i)
    {
        const int difference =
            static_cast<int>(static_cast<unsigned char>(lower(a[i]))) - static_cast<unsigned char>(lower(b[i]));

        if (difference != 0)
        {
            return difference;
        }
    }

    return a.size() == b.size() ? 0 : a.size() < b.size() ? -1 : 1;
}

bool contains(std::string_view text, std::string_view word)
{
    for (size_t at = 0; at + word.size() <= text.size(); ++at)
    {
        if (compare(text.substr(at, word.size()), word) == 0)
        {
            return true;
        }
    }

    return false;
}

// Every word of the search in the title or the path.
bool found(const MissionEntry& entry, std::string_view search)
{
    while (!search.empty())
    {
        const size_t space = search.find(' ');
        const std::string_view word = search.substr(0, space);

        search = space == std::string_view::npos ? std::string_view() : search.substr(space + 1);

        if (!word.empty() && !contains(entry.title(), word) && !contains(entry.path(), word))
        {
            return false;
        }
    }

    return true;
}

bool belongs(const MissionEntry& entry, MissionOwner owner)
{
    switch (owner)
    {
    case MissionOwner::All:
        return true;
    case MissionOwner::Training:
        return entry.training();
    case MissionOwner::Game:
        return entry.place == MissionPlace::Game && !entry.training();
    case MissionOwner::Player:
        return entry.place == MissionPlace::Player;
    }

    return true;
}
} // namespace

std::string_view MissionEntry::name() const
{
    std::string_view name = path();
    const size_t slash = name.rfind('/');

    name = slash == std::string_view::npos ? name : name.substr(slash + 1);

    return name.substr(0, name.rfind('.'));
}

std::string_view MissionEntry::title() const
{
    return summary.title().empty() ? name() : summary.title();
}

bool MissionEntry::training() const
{
    return place == MissionPlace::Game && summary.kind == data::MissionFileKind::Mission &&
           compare(name().substr(0, 2), "T_") == 0;
}

MissionList::MissionList(std::span<MissionEntry> entries, std::span<uint16_t> shown)
    : entries_(entries.first(entries.size() < shown.size() ? entries.size() : shown.size())), shown_(shown)
{
    // An entry's number is 16 bits.
    entries_ = entries_.first(entries_.size() < 0xFFFF ? entries_.size() : 0xFFFF);
}

void MissionList::clear()
{
    size_ = 0;
    shownSize_ = 0;
    firstUnread_ = 0;
    leftOut_ = 0;
}

bool MissionList::add(MissionPlace place, std::string_view path)
{
    const size_t dot = path.rfind('.');
    const std::string_view extension = dot == std::string_view::npos ? std::string_view() : path.substr(dot);
    const bool track = compare(extension, ".trk") == 0;

    if (!track && compare(extension, ".mis") != 0)
    {
        return false;
    }

    if (path.size() > MissionEntry::kMaxPath || size_ == entries_.size())
    {
        ++leftOut_;
        return false;
    }

    MissionEntry& entry = entries_[size_++];

    entry = {};
    entry.place = place;
    entry.summary.kind = track ? data::MissionFileKind::Track : data::MissionFileKind::Mission;

    for (const char c : path)
    {
        entry.pathBytes[entry.pathLength++] = c == '\\' ? '/' : c;
    }

    return true;
}

std::optional<size_t> MissionList::nextUnread() const
{
    for (size_t i = firstUnread_; i < size_; ++i)
    {
        if (!entries_[i].read)
        {
            return i;
        }
    }

    return std::nullopt;
}

void MissionList::setSummary(size_t index, const data::MissionSummary& summary)
{
    entries_[index].summary = summary;
    entries_[index].read = true;

    while (firstUnread_ < size_ && entries_[firstUnread_].read)
    {
        ++firstUnread_;
    }
}

std::optional<size_t> MissionList::find(MissionPlace place, std::string_view path) const
{
    for (size_t i = 0; i < size_; ++i)
    {
        if (entries_[i].place == place && compare(entries_[i].path(), path) == 0)
        {
            return i;
        }
    }

    return std::nullopt;
}

bool MissionList::before(size_t a, size_t b, MissionOrder order) const
{
    const MissionEntry& one = entries_[a];
    const MissionEntry& other = entries_[b];
    int difference = 0;

    if (order == MissionOrder::TimeOfDay)
    {
        difference = static_cast<int>(one.summary.minuteOfDay()) - static_cast<int>(other.summary.minuteOfDay());
    }

    if (order != MissionOrder::Folder && difference == 0)
    {
        difference = compare(one.title(), other.title());
    }

    if (difference == 0)
    {
        difference = static_cast<int>(one.place) - static_cast<int>(other.place);
    }

    if (difference == 0)
    {
        difference = compare(one.path(), other.path());
    }

    return difference != 0 ? difference < 0 : a < b;
}

bool MissionList::mayCome(size_t index, const MissionFilter& filter) const
{
    return index < size_ && !entries_[index].read && entries_[index].summary.kind == filter.kind &&
           belongs(entries_[index], filter.owner);
}

std::span<const uint16_t> MissionList::show(const MissionFilter& filter)
{
    shownSize_ = 0;

    for (size_t i = 0; i < size_; ++i)
    {
        const MissionEntry& entry = entries_[i];

        if (entry.summary.kind == filter.kind && (!filter.joinable || entry.summary.joinable) &&
            belongs(entry, filter.owner) && found(entry, filter.search))
        {
            shown_[shownSize_++] = static_cast<uint16_t>(i);
        }
    }

    // Shell's sort: no memory of its own; no two entries are equal, so the order is the same each time.
    size_t gap = 1;

    while (gap < shownSize_ / 3)
    {
        gap = gap * 3 + 1;
    }

    for (; gap > 0; gap /= 3)
    {
        for (size_t i = gap; i < shownSize_; ++i)
        {
            const uint16_t moved = shown_[i];
            size_t at = i;

            while (at >= gap && before(moved, shown_[at - gap], filter.order))
            {
                shown_[at] = shown_[at - gap];
                at -= gap;
            }

            shown_[at] = moved;
        }
    }

    return shown();
}

} // namespace reborn::menu
