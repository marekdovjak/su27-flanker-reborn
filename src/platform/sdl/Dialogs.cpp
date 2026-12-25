// The system's dialogs through SDL (.claude/docs/platform.md "The dialogs"): each waits for its answer, the events
// pumped meanwhile and dropped after it.
#include "platform/Platform.h"
#include "platform/sdl/FileList.h"
#include "platform/sdl/PathCase.h"

#include <SDL3/SDL.h>

#include <atomic>
#include <string>
#include <vector>

namespace reborn::platform
{

namespace
{
// What the last path dialog gave: DialogPath::path points into it.
std::string& dialogPath()
{
    static std::string path;
    return path;
}

struct Asked
{
    std::atomic<bool> done{false};
    DialogAnswer answer = DialogAnswer::Failed;
    std::string path;
    std::string error;
};

// SDL calls it from a thread of its own on Windows: a list with a path, an empty one (cancelled), or null (an error).
void SDLCALL answered(void* userdata, const char* const* files, int /*filter*/)
{
    Asked& asked = *static_cast<Asked*>(userdata);
    if (files == nullptr)
    {
        asked.error = SDL_GetError(); // the error is this thread's
    }
    else if (files[0] == nullptr)
    {
        asked.answer = DialogAnswer::Cancelled;
    }
    else
    {
        asked.answer = DialogAnswer::Chosen;
        asked.path = files[0];
    }
    asked.done = true;
}

// What came for the program while a dialog was open (a key, the last window's closing) is nobody's.
void dropEvents()
{
    SDL_PumpEvents();
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
}

DialogPath ask(SDL_FileDialogType type, const char* title, const char* accept, const char* folder,
               std::span<const FileFilter> filters)
{
    std::string location = folder != nullptr ? folder : "";
#if defined(_WIN32)
    // The shell takes only backslashes.
    for (char& c : location)
    {
        c = c == '/' ? '\\' : c;
    }
    const char separator = '\\';
#else
    const char separator = '/';
#endif
    while (location.size() > 3 && location.back() == separator)
    {
        location.pop_back();
    }
    if (type != SDL_FILEDIALOG_OPENFOLDER && !location.empty() && location.back() != separator)
    {
        location += separator; // a folder, not a file's name in the one above
    }
    std::vector<SDL_DialogFileFilter> list;
    for (const FileFilter& filter : filters)
    {
        list.push_back({filter.name, filter.extensions});
    }
    dropEvents();
    Asked asked;
    const SDL_PropertiesID properties = SDL_CreateProperties();
    SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_TITLE_STRING, title);
    SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_ACCEPT_STRING, accept);
    if (!location.empty())
    {
        SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_LOCATION_STRING, location.c_str());
    }
    if (!list.empty())
    {
        SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, list.data());
        SDL_SetNumberProperty(properties, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, static_cast<Sint64>(list.size()));
    }
    SDL_ShowFileDialogWithProperties(type, answered, &asked, properties);
    while (!asked.done)
    {
        SDL_PumpEvents();
        SDL_Delay(10);
    }
    SDL_DestroyProperties(properties);
    dropEvents();
    if (asked.answer == DialogAnswer::Failed)
    {
        SDL_SetError("%s", asked.error.c_str());
    }
    dialogPath() = asked.path;
    return {asked.answer, dialogPath().c_str()};
}
} // namespace

DialogPath askFolder(const char* title, const char* accept, const char* folder)
{
    return ask(SDL_FILEDIALOG_OPENFOLDER, title, accept, folder, {});
}

DialogPath askFile(const char* title, const char* folder, std::span<const FileFilter> filters)
{
#if defined(SDL_PLATFORM_IOS)
    std::string there = pathInAnyCase(folder);
    std::string error;
    dropEvents();
    const bool chosen = chooseFromList(title, there.empty() ? folder : there, filters, dialogPath(), error);
    dropEvents();
    if (!chosen)
    {
        SDL_SetError("%s", error.c_str());
        return {DialogAnswer::Failed, ""};
    }
    return {DialogAnswer::Chosen, dialogPath().c_str()};
#else
    return ask(SDL_FILEDIALOG_OPENFILE, title, nullptr, folder, filters);
#endif
}

bool showMessage(MessageKind kind, const char* title, const char* text)
{
    const bool shown = SDL_ShowSimpleMessageBox(
        kind == MessageKind::Error ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_INFORMATION, title, text, nullptr);
    dropEvents();
    return shown;
}

bool askQuestion(const char* title, const char* text, const char* yes, const char* no)
{
    const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, yes},
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, no},
    };
    SDL_MessageBoxData box{};
    box.flags = SDL_MESSAGEBOX_WARNING | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT;
    box.title = title;
    box.message = text;
    box.numbuttons = 2;
    box.buttons = buttons;
    int chosen = 0;
    const bool shown = SDL_ShowMessageBox(&box, &chosen);
    dropEvents();
    return shown && chosen == 1;
}

} // namespace reborn::platform
