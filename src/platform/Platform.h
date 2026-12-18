// The platform: the program's start, window, GL context, input, files, log. Knows nothing of the game
// (.claude/docs/platform.md). One backend per platform: sdl/ (SDL3: Windows, macOS, iOS, Android); symbian/ later (M8).
// Only standard headers the portable libraries may use: render/gl includes this file.
#pragma once

#include <cstddef>
#include <cstdint>

namespace reborn::platform
{

// The program's own main: the backend's entry point calls it with the command line in UTF-8. Defined by the program.
int programMain(int argc, char** argv);

// The backend and its library's version, for the log: "SDL 3.4.22".
const char* backendName();

// One line of the log (the console and the debugger's output); the text in UTF-8, without the line's end.
void log(const char* text);

// The backend's last error, for a message.
const char* lastError();

// The video and input of the backend: before a window is opened, closed after the last one.
bool startVideo();
void stopVideo();

struct WindowSettings
{
    const char* title = "";
    int32_t width = 1280; // in the desktop's units (points), scaled for high pixel density
    int32_t height = 720;
    bool resizable = true;
};

// A window with an OpenGL 3.3 core context, made current; vsync when the display offers it.
class Window
{
public:
    Window() = default;
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    // false with lastError() when the window or its context cannot be had.
    bool open(const WindowSettings& settings);
    void close();
    bool isOpen() const
    {
        return window_ != nullptr;
    }

    // Shows what was drawn: waits for the display when vsync is on.
    void swap();
    // The size of the drawing area in pixels.
    void pixelSize(int32_t& width, int32_t& height) const;

private:
    void* window_ = nullptr;
    void* context_ = nullptr;
};

// A function of the current GL context by its name; null when the driver has none.
void* glProcAddress(const char* name);

// The keys the program knows so far.
enum class Key : uint8_t
{
    Unknown,
    Escape,
    F1,
    F2,
    F3,
    F4,
    F5,
    F6,
    F7,
    F8,
    F9,
    F10,
    F11,
    F12,
};

enum class EventType : uint8_t
{
    Quit,    // the window was closed or the system ends the program
    KeyDown, // with key and repeat
    KeyUp,
};

struct Event
{
    EventType type = EventType::Quit;
    Key key = Key::Unknown;
    bool repeat = false; // a key held down
};

// The next event, false when none waits.
bool pollEvent(Event& event);

// A file read from its start to its end.
class InputFile
{
public:
    InputFile() = default;
    ~InputFile();
    InputFile(const InputFile&) = delete;
    InputFile& operator=(const InputFile&) = delete;

    // The path in UTF-8. false when it cannot be opened, lastError() the system's reason (without the path).
    bool open(const char* path);
    void close();

    // Up to size bytes into buffer: their count; 0 at the end, or after an error (failed() is true then).
    size_t read(void* buffer, size_t size);
    bool failed() const
    {
        return failed_;
    }

private:
    void* stream_ = nullptr;
    bool failed_ = false;
};

} // namespace reborn::platform
