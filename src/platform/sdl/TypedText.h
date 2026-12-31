// Typed text's parts without a window (.claude/docs/platform.md "Typed text"): the keys that edit it, a long text cut
// into events, a clipboard's line ends.
#pragma once

#include "platform/Platform.h"

#include <SDL3/SDL_keyboard.h>

#include <string>
#include <string_view>

namespace reborn::platform
{

// The key's command for the text: `command` the system's own modifier (Ctrl; Command on Apple's). None with an Alt
// held too: AltGr, which writes letters, comes as Ctrl and Alt on Windows.
constexpr EditCommand editCommandOf(SDL_Keycode key, SDL_Keymod held, SDL_Keymod command)
{
    constexpr SDL_Keymod kAll = SDL_KMOD_CTRL | SDL_KMOD_GUI | SDL_KMOD_ALT | SDL_KMOD_MODE;

    if ((held & command) == 0 || (held & kAll & ~command) != 0)
    {
        return EditCommand::None;
    }

    const bool shift = (held & SDL_KMOD_SHIFT) != 0;

    switch (key)
    {
    case SDLK_C:
        return shift ? EditCommand::None : EditCommand::Copy;
    case SDLK_X:
        return shift ? EditCommand::None : EditCommand::Cut;
    case SDLK_V:
        return shift ? EditCommand::None : EditCommand::Paste;
    case SDLK_A:
        return shift ? EditCommand::None : EditCommand::SelectAll;
    case SDLK_Z:
        return shift ? EditCommand::Redo : EditCommand::Undo;
    case SDLK_Y:
        return shift ? EditCommand::None : EditCommand::Redo;
    default:
        return EditCommand::None;
    }
}

// The most bytes from the start of `text` that are whole letters and fit into `room`; a text that is no UTF-8 is cut
// at `room`.
constexpr size_t wholeLetters(std::string_view text, size_t room)
{
    if (text.size() <= room)
    {
        return text.size();
    }

    size_t end = room;

    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
    {
        --end;
    }

    return end == 0 ? room : end;
}

// "\r\n" and "\r" made "\n".
inline std::string withPlainLineEnds(std::string_view text)
{
    std::string plain;

    plain.reserve(text.size());

    for (size_t i = 0; i < text.size(); ++i)
    {
        if (text[i] != '\r')
        {
            plain += text[i];
        }
        else if (i + 1 == text.size() || text[i + 1] != '\n')
        {
            plain += '\n';
        }
    }

    return plain;
}

} // namespace reborn::platform
