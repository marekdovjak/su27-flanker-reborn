// What the encyclopedia tells of (.claude/docs/encyclopedia.md "The list"): the objects of the game that have a name,
// in groups, each once with its versions, and the texts of the player's TECH.DAT. Knows no page and no files. Portable.
#pragma once

#include "core/Types.h"
#include "data/EditorTables.h"
#include "data/ObjectKinds.h"
#include "data/TechTexts.h"
#include "menu/Words.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::menu
{

enum class EncyclopediaGroup : uint8_t
{
    Aircraft,
    AirDefence, // with the radars
    Ships,
    Vehicles, // with the trains
    Weapons,  // with what else an aircraft carries
    Buildings,
    Others, // without the player's SU27.EXE nothing says what a text is about
    None,
};
inline constexpr size_t kEncyclopediaGroups = static_cast<size_t>(EncyclopediaGroup::None);
std::string_view encyclopediaGroupName(EncyclopediaGroup group);

class Encyclopedia
{
public:
    struct Entry
    {
        Words<64> title;
        EncyclopediaGroup group = EncyclopediaGroup::None;
        uint16_t first = 0; // of the kinds in the entries' order
        uint16_t count = 0; // its versions: kinds of the same title or the same name
    };

    struct Place
    {
        size_t entry = 0;
        size_t version = 0;
    };

    // `tech`: TECH.DAT's bytes, which must outlive this (empty: the player has none). `objects`: SU27.EXE's names and
    // groups (all empty without it). `seen`: the kinds whose model has something to look at; the others are left out
    // unless they have a text.
    void make(std::span<const uint8_t> tech, const data::EditorObjectTable& objects,
              const std::array<bool, data::kObjectKinds>& seen);

    // By the group, then by the title.
    std::span<const Entry> entries() const
    {
        return std::span(entries_).first(count_);
    }

    uint16_t kind(const Entry& entry, size_t version) const
    {
        return kinds_[entry.first + (version < entry.count ? version : 0)];
    }

    std::optional<Place> find(size_t kind) const;
    // The kind's own text, else its entry's; empty: the game has none.
    std::string_view lines(const Entry& entry, size_t version) const;

    // The kind's name in SU27.EXE.
    std::string_view name(size_t kind) const
    {
        return kind < names_.size() ? names_[kind].nameText() : std::string_view();
    }

    const data::TechTexts& texts() const
    {
        return texts_;
    }

private:
    data::TechTexts texts_;
    data::EditorObjectTable names_{};
    std::array<Entry, data::kObjectKinds> entries_{};
    std::array<uint16_t, data::kObjectKinds> kinds_{};
    size_t count_ = 0;
};

} // namespace reborn::menu
