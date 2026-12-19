// The SDL3 backend of the platform (.claude/docs/platform.md).
#include "platform/Platform.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <string>
#include <string_view>

namespace reborn::platform
{

const char* backendName()
{
    static char name[32];
    if (name[0] == '\0')
    {
        const int version = SDL_GetVersion();
        std::snprintf(name, sizeof name, "SDL %d.%d.%d", SDL_VERSIONNUM_MAJOR(version), SDL_VERSIONNUM_MINOR(version),
                      SDL_VERSIONNUM_MICRO(version));
    }
    return name;
}

void log(const char* text)
{
    SDL_Log("%s", text);
}

const char* lastError()
{
    return SDL_GetError();
}

bool startVideo()
{
    return SDL_InitSubSystem(SDL_INIT_VIDEO);
}

void stopVideo()
{
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

// ---- the window

Window::~Window()
{
    close();
}

bool Window::open(const WindowSettings& settings)
{
    close();
    SDL_GL_ResetAttributes();
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

    SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (settings.resizable)
    {
        flags |= SDL_WINDOW_RESIZABLE;
    }
    if (settings.hidden)
    {
        flags |= SDL_WINDOW_HIDDEN;
    }
    SDL_Window* window = SDL_CreateWindow(settings.title, settings.width, settings.height, flags);
    if (window == nullptr)
    {
        return false;
    }
    SDL_GLContext context = SDL_GL_CreateContext(window);
    if (context == nullptr)
    {
        SDL_DestroyWindow(window);
        return false;
    }
    window_ = window;
    context_ = context;
    // Adaptive vsync where there is one, else vsync; without either the program runs as fast as it draws.
    if (!SDL_GL_SetSwapInterval(-1))
    {
        SDL_GL_SetSwapInterval(1);
    }
    return true;
}

void Window::close()
{
    if (context_ != nullptr)
    {
        SDL_GL_DestroyContext(static_cast<SDL_GLContext>(context_));
        context_ = nullptr;
    }
    if (window_ != nullptr)
    {
        SDL_DestroyWindow(static_cast<SDL_Window*>(window_));
        window_ = nullptr;
    }
}

void Window::swap()
{
    SDL_GL_SwapWindow(static_cast<SDL_Window*>(window_));
}

void Window::setTitle(const char* title)
{
    SDL_SetWindowTitle(static_cast<SDL_Window*>(window_), title);
}

void Window::pixelSize(int32_t& width, int32_t& height) const
{
    int w = 0;
    int h = 0;
    SDL_GetWindowSizeInPixels(static_cast<SDL_Window*>(window_), &w, &h);
    width = w;
    height = h;
}

void* glProcAddress(const char* name)
{
    return reinterpret_cast<void*>(SDL_GL_GetProcAddress(name));
}

// ---- input

namespace
{
Key keyOf(SDL_Scancode scancode)
{
    switch (scancode)
    {
    case SDL_SCANCODE_ESCAPE:
        return Key::Escape;
    case SDL_SCANCODE_LEFT:
        return Key::Left;
    case SDL_SCANCODE_RIGHT:
        return Key::Right;
    case SDL_SCANCODE_PAGEUP:
        return Key::PageUp;
    case SDL_SCANCODE_PAGEDOWN:
        return Key::PageDown;
    case SDL_SCANCODE_HOME:
        return Key::Home;
    case SDL_SCANCODE_END:
        return Key::End;
    case SDL_SCANCODE_F1:
        return Key::F1;
    case SDL_SCANCODE_F2:
        return Key::F2;
    case SDL_SCANCODE_F3:
        return Key::F3;
    case SDL_SCANCODE_F4:
        return Key::F4;
    case SDL_SCANCODE_F5:
        return Key::F5;
    case SDL_SCANCODE_F6:
        return Key::F6;
    case SDL_SCANCODE_F7:
        return Key::F7;
    case SDL_SCANCODE_F8:
        return Key::F8;
    case SDL_SCANCODE_F9:
        return Key::F9;
    case SDL_SCANCODE_F10:
        return Key::F10;
    case SDL_SCANCODE_F11:
        return Key::F11;
    case SDL_SCANCODE_F12:
        return Key::F12;
    default:
        return Key::Unknown;
    }
}
} // namespace

bool pollEvent(Event& event)
{
    SDL_Event sdlEvent;
    while (SDL_PollEvent(&sdlEvent))
    {
        switch (sdlEvent.type)
        {
        case SDL_EVENT_QUIT:
            event = {EventType::Quit, Key::Unknown, false};
            return true;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            // Keys by their place on the keyboard (scancodes), whatever its layout: as the original reads them.
            event = {sdlEvent.type == SDL_EVENT_KEY_DOWN ? EventType::KeyDown : EventType::KeyUp,
                     keyOf(sdlEvent.key.scancode), sdlEvent.key.repeat};
            return true;
        default:
            break; // not used yet
        }
    }
    return false;
}

// ---- files

namespace
{
// SDL says "Couldn't open <path>: <the system's reason>": the caller names the path, the error keeps the reason.
void keepOnlyTheReason()
{
    const std::string_view error = SDL_GetError();
    const std::string_view prefix = "Couldn't open ";
    const size_t reason = error.find(": ", prefix.size());
    if (error.substr(0, prefix.size()) == prefix && reason != std::string_view::npos)
    {
        const std::string text(error.substr(reason + 2));
        SDL_SetError("%s", text.c_str());
    }
}
} // namespace

const char* userFolder(const char* organisation, const char* application)
{
    static std::string folder;
    if (folder.empty())
    {
        char* path = SDL_GetPrefPath(organisation, application);
        if (path == nullptr)
        {
            return nullptr;
        }
        folder = path;
        SDL_free(path);
    }
    return folder.c_str();
}

bool makeFolder(const char* path)
{
    return SDL_CreateDirectory(path);
}

InputFile::~InputFile()
{
    close();
}

bool InputFile::open(const char* path)
{
    close();
    failed_ = false;
    stream_ = SDL_IOFromFile(path, "rb");
    if (stream_ == nullptr)
    {
        keepOnlyTheReason();
    }
    return stream_ != nullptr;
}

void InputFile::close()
{
    if (stream_ != nullptr)
    {
        SDL_CloseIO(static_cast<SDL_IOStream*>(stream_));
        stream_ = nullptr;
    }
}

size_t InputFile::read(void* buffer, size_t size)
{
    if (stream_ == nullptr || failed_)
    {
        return 0;
    }
    SDL_IOStream* stream = static_cast<SDL_IOStream*>(stream_);
    const size_t count = SDL_ReadIO(stream, buffer, size);
    if (count == 0 && SDL_GetIOStatus(stream) == SDL_IO_STATUS_ERROR)
    {
        failed_ = true;
    }
    return count;
}

OutputFile::~OutputFile()
{
    close();
}

bool OutputFile::open(const char* path)
{
    close();
    stream_ = SDL_IOFromFile(path, "wb");
    if (stream_ == nullptr)
    {
        keepOnlyTheReason();
    }
    return stream_ != nullptr;
}

bool OutputFile::write(const void* bytes, size_t size)
{
    if (stream_ == nullptr)
    {
        SDL_SetError("the file is not open");
        return false;
    }
    return SDL_WriteIO(static_cast<SDL_IOStream*>(stream_), bytes, size) == size;
}

bool OutputFile::close()
{
    if (stream_ == nullptr)
    {
        return true;
    }
    const bool closed = SDL_CloseIO(static_cast<SDL_IOStream*>(stream_));
    stream_ = nullptr;
    return closed;
}

} // namespace reborn::platform
