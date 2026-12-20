// The platform: the program's start, window, GL context, input, files and the user's folder, log. Knows nothing of the
// game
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
    bool hidden = false; // never shown: its GL context draws only into pictures of its own (a capture)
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
    // The title in UTF-8.
    void setTitle(const char* title);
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
    Left,
    Right,
    PageUp,
    PageDown,
    Home,
    End,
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
    Quit,       // the window was closed or the system ends the program
    KeyDown,    // with key, scanCode and repeat
    KeyUp,      // with key and scanCode
    FocusLost,  // the window no longer has the keyboard (another window in front, minimised)
    FocusGained // the window has the keyboard again
};

// A key's place as the PC keyboard's scan code (set 1) names it, whatever the layout: kScanCodeExtended added for a
// key whose code comes after 0xE0 (the arrows, the right Ctrl and Alt, the numpad's / and Enter, ...).
constexpr uint16_t kScanCodeExtended = 0x100;

struct Event
{
    EventType type = EventType::Quit;
    Key key = Key::Unknown;
    uint16_t scanCode = 0; // 0: a key without a place on the PC keyboard
    bool repeat = false;   // a key held down
};

// The next event, false when none waits.
bool pollEvent(Event& event);

// A monotonic clock in milliseconds from some moment before the first call.
uint64_t milliseconds();
// The program waits at least so many milliseconds.
void sleep(uint32_t ms);

// The user's folder of the platform, where the program writes its files (Windows: the user's application data),
// made when it is missing; the path in UTF-8 ends with the platform's separator. Null with lastError() when it cannot
// be had. The names are the folder's parts: an organisation and the application.
const char* userFolder(const char* organisation, const char* application);

// A folder and any missing folders above it; true when it is there afterwards.
bool makeFolder(const char* path);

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

// A file written from its start, made or emptied when opened.
class OutputFile
{
public:
    OutputFile() = default;
    ~OutputFile();
    OutputFile(const OutputFile&) = delete;
    OutputFile& operator=(const OutputFile&) = delete;

    // The path in UTF-8. false when it cannot be made, lastError() the system's reason (without the path).
    bool open(const char* path);
    // All size bytes, or false with lastError().
    bool write(const void* bytes, size_t size);
    // false when the last bytes could not be written, lastError() the reason.
    bool close();

private:
    void* stream_ = nullptr;
};

} // namespace reborn::platform
