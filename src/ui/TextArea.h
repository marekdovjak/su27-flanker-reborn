// The text a field is typed into (.claude/docs/ui.md "Fields of text"): put in, taken out, the cursor and the
// selection's other end; and the lines of a long one. Used by Ui::field and Ui::textArea. Portable.
#pragma once

#include "core/Types.h"

#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::ui
{

struct EditedText
{
    std::span<char> room;
    size_t& length;
    size_t& caret;
    size_t& anchor; // the selection's other end; the cursor's own place: nothing selected
    bool changed = false;

    std::string_view words() const
    {
        return {room.data(), length};
    }

    size_t low() const
    {
        return caret < anchor ? caret : anchor;
    }

    size_t high() const
    {
        return caret < anchor ? anchor : caret;
    }

    bool selected() const
    {
        return caret != anchor;
    }

    void moveTo(size_t at, bool select)
    {
        caret = at;
        anchor = select ? anchor : at;
    }

    void take(size_t from, size_t to);
    // In place of what is selected; false: no room, nothing was done. `lines`: line ends stay ("\r\n" is one), else
    // they are spaces, as a tab always is.
    bool put(std::string_view more, bool lines);
    void erase();       // Backspace
    void deleteAfter(); // Delete
    void selectWord(size_t at);
};

struct TextLine
{
    size_t start = 0;
    size_t end = 0;  // without the space or the line's end it breaks at
    size_t next = 0; // where the line after it starts
    size_t index = 0;
    bool last = false;

    // The cursor there stands on this line.
    bool has(size_t at) const
    {
        return at >= start && (at < next || last);
    }
};

// The first line of the text at the width, and the one after a line. A text always has one; after a line's end at the
// text's end there is one more, empty.
TextLine firstLine(std::string_view text, float size, float width);
TextLine lineAfter(const TextLine& line, std::string_view text, float size, float width);

} // namespace reborn::ui
