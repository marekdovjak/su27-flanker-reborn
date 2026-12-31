// The texts about the objects in the player's TECH.DAT (.claude/docs/encyclopedia.md "The texts"): an entry for each
// object kind that has one, a title and its lines in two columns. Nothing of them is copied: every view is into the
// file's bytes, in the game's letters (data/GameText.h makes them UTF-8). Portable.
#pragma once

#include "core/Types.h"
#include "data/ObjectKinds.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::data
{

struct TechText
{
    std::string_view title;
    std::string_view lines; // for nextTechLine

    bool isThere() const
    {
        return !title.empty();
    }
};

class TechTexts
{
public:
    // Reads the file, whose bytes must outlive this. Whatever they hold is taken as far as it makes sense: an entry of
    // no object kind and a second one of the same kind are left out, the last one of a file cut short ends with it.
    // False when there is no entry at all.
    bool read(std::span<const uint8_t> file);

    const TechText& of(size_t kind) const; // an empty one when there is none

    size_t count() const
    {
        return count_;
    }

    size_t leftOut() const // the entries of no kind and the second ones
    {
        return leftOut_;
    }

private:
    std::array<TechText, kObjectKinds> texts_{};
    size_t count_ = 0;
    size_t leftOut_ = 0;
};

struct TechLine
{
    std::string_view label; // the first column, without the blanks at its ends
    std::string_view value; // the second one; empty: the line has none
    bool deeper = false;    // it belongs to a line above: it starts with a blank
};

// The next line of `lines`, which moves past it; false at the end. An empty line has neither column.
bool nextTechLine(std::string_view& lines, TechLine& line);

} // namespace reborn::data
