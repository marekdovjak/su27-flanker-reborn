#include "menu/Encyclopedia.h"

#include "data/GameText.h"

namespace reborn::menu
{

using Group = EncyclopediaGroup;
using data::kObjectKinds;

namespace
{
constexpr size_t kNone = static_cast<size_t>(-1);

// The kinds the original's encyclopedia does not show, by what they are.
struct Kinds
{
    uint16_t from;
    uint16_t to;
    Group group;
};

constexpr std::array<Kinds, 9> kOthers{{
    {64, 65, Group::AirDefence}, // the radars that only stand there
    {82, 83, Group::Weapons},    // the rockets' and the gun's pods, which SU27.EXE has no name for
    {98, 98, Group::AirDefence},
    {152, 160, Group::Vehicles}, // the cars and the trucks
    {162, 169, Group::Vehicles}, // the trains and their wagons
    {193, 195, Group::AirDefence},
    {206, 206, Group::Weapons},
    {239, 239, Group::None}, // a cluster's part, too small to have a shape
    {329, 329, Group::Weapons},
}};

// The names SU27.EXE has for what is no thing of its own.
bool isNamed(std::string_view name)
{
    return !name.empty() && name != "-" && name != "None" && name != "shell" && name != "destroyed object" &&
           !name.starts_with("unknown ");
}

Group groupOf(size_t kind, const data::EditorObject& object, bool told, bool anyNames)
{
    if (!anyNames)
    {
        return told ? Group::Others : Group::None;
    }

    const uint8_t part = object.part;

    if ((part & data::kPartAircraft) != 0)
    {
        return Group::Aircraft;
    }

    if ((part & (data::kPartAirDefence | data::kPartRadar)) != 0)
    {
        return Group::AirDefence;
    }

    if ((part & data::kPartShip) != 0)
    {
        return Group::Ships;
    }

    if ((part & data::kPartWeapon) != 0)
    {
        return Group::Weapons;
    }

    if ((part & data::kPartShown) != 0)
    {
        return Group::Vehicles;
    }

    for (const Kinds& kinds : kOthers)
    {
        if (kind >= kinds.from && kind <= kinds.to)
        {
            return kinds.group;
        }
    }

    return told ? Group::Others : isNamed(object.nameText()) ? Group::Buildings : Group::None;
}

char small(char c)
{
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool before(const Encyclopedia::Entry& a, const Encyclopedia::Entry& b)
{
    if (a.group != b.group)
    {
        return a.group < b.group;
    }

    const std::string_view x = a.title.text();
    const std::string_view y = b.title.text();

    for (size_t i = 0; i < x.size() && i < y.size(); ++i)
    {
        if (small(x[i]) != small(y[i]))
        {
            return small(x[i]) < small(y[i]);
        }
    }

    return x.size() < y.size();
}
} // namespace

std::string_view encyclopediaGroupName(EncyclopediaGroup group)
{
    constexpr std::array<std::string_view, kEncyclopediaGroups> kNames{"AIRCRAFT", "AIR DEFENCE", "SHIPS",  "VEHICLES",
                                                                       "WEAPONS",  "BUILDINGS",   "OBJECTS"};

    return group < Group::None ? kNames[static_cast<size_t>(group)] : std::string_view();
}

void Encyclopedia::make(std::span<const uint8_t> tech, const data::EditorObjectTable& objects,
                        const std::array<bool, kObjectKinds>& seen)
{
    (void)texts_.read(tech);
    names_ = objects;
    count_ = 0;

    bool anyNames = false;

    for (const data::EditorObject& object : names_)
    {
        anyNames = anyNames || !object.nameText().empty();
    }

    // The kinds with a text or a place in the original's encyclopedia first; the others may be versions of them.
    std::array<size_t, kObjectKinds> entryOf{};

    entryOf.fill(kNone);

    std::array<uint16_t, kObjectKinds> leader{}; // an entry's first kind, whose title it has

    const auto isOf = [&](size_t kind, size_t entry, Group group)
    {
        if (entries_[entry].group != group)
        {
            return false;
        }

        for (size_t other = 1; other < kObjectKinds; ++other)
        {
            if (entryOf[other] == entry &&
                ((isNamed(name(kind)) && name(other) == name(kind)) ||
                 (texts_.of(kind).isThere() && texts_.of(other).title == texts_.of(kind).title)))
            {
                return true;
            }
        }

        return false;
    };

    for (const bool main : {true, false})
    {
        for (size_t kind = 1; kind < kObjectKinds; ++kind)
        {
            const bool told = texts_.of(kind).isThere();
            const bool shown = (names_[kind].part & data::kPartShown) != 0;

            if ((told || shown) != main || (!told && !seen[kind]))
            {
                continue;
            }

            Group group = groupOf(kind, names_[kind], told, anyNames);
            size_t entry = kNone;

            for (size_t i = 0; i < count_ && entry == kNone && group != Group::None; ++i)
            {
                // These two groups are only the rest: the same thing in another one takes it there.
                const bool rest = group == Group::Buildings || group == Group::Others;

                if (isOf(kind, i, rest ? entries_[i].group : group))
                {
                    entry = i;
                }
            }

            if (entry == kNone && group != Group::None)
            {
                entry = count_++;
                entries_[entry] = {};
                entries_[entry].group = group;
                leader[entry] = static_cast<uint16_t>(kind);
            }

            if (entry != kNone)
            {
                entryOf[kind] = entry;
                ++entries_[entry].count;
            }
        }
    }

    for (size_t i = 0; i < count_; ++i)
    {
        Words<64>& title = entries_[i].title;
        std::array<char, 64> bytes{};
        const std::string_view told = texts_.of(leader[i]).title;
        const std::string_view name = this->name(leader[i]);

        title.add({bytes.data(), data::gameTextToUtf8(told.empty() ? name : told, data::GameTextLines::One, bytes)});

        if (told.empty() && !title.empty())
        {
            const char first = bytes[0] >= 'a' && bytes[0] <= 'z' ? static_cast<char>(bytes[0] - 'a' + 'A') : bytes[0];
            Words<64> large;

            large.add({&first, 1}).add(title.text().substr(1));
            title = large;
        }
    }

    // In their order, each with its kinds beside each other.
    std::array<uint16_t, kObjectKinds> order{};

    for (size_t i = 0; i < count_; ++i)
    {
        size_t at = i;

        for (; at > 0 && before(entries_[i], entries_[order[at - 1]]); --at)
        {
            order[at] = order[at - 1];
        }

        order[at] = static_cast<uint16_t>(i);
    }

    const std::array<Entry, kObjectKinds> made = entries_;
    uint16_t next = 0;

    for (size_t i = 0; i < count_; ++i)
    {
        entries_[i] = made[order[i]];
        entries_[i].first = next;

        for (size_t kind = 1; kind < kObjectKinds; ++kind)
        {
            if (entryOf[kind] == order[i])
            {
                kinds_[next++] = static_cast<uint16_t>(kind);
            }
        }
    }
}

std::optional<Encyclopedia::Place> Encyclopedia::find(size_t kind) const
{
    for (size_t i = 0; i < count_; ++i)
    {
        for (size_t version = 0; version < entries_[i].count; ++version)
        {
            if (kinds_[entries_[i].first + version] == kind)
            {
                return Place{i, version};
            }
        }
    }

    return std::nullopt;
}

std::string_view Encyclopedia::lines(const Entry& entry, size_t version) const
{
    const std::string_view own = texts_.of(kind(entry, version)).lines;

    for (size_t i = 0; own.empty() && i < entry.count; ++i)
    {
        if (const std::string_view other = texts_.of(kind(entry, i)).lines; !other.empty())
        {
            return other;
        }
    }

    return own;
}

} // namespace reborn::menu
