// The platform: the program's start, window, GL context, input, files and the user's folder, log. Knows nothing of the
// game
// (.claude/docs/platform.md). One backend per platform: sdl/ (SDL3: Windows, macOS, iOS, Android); symbian/ later (M8).
// Only standard headers the portable libraries may use: render/gl includes this file.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::platform
{

// The program's own main: the backend's entry point calls it with the command line in UTF-8. Defined by the program.
int programMain(int argc, char** argv);

// The program's name where the system shows it beside its sound (Linux's mixer): given once, before the video and the sound.
void nameProgram(const char* name);

// The backend and its library's version, for the log: "SDL 3.4.22".
const char* backendName();

// One line of the log (the console and the debugger's output, or the log's file); the text in UTF-8, without the
// line's end.
void log(const char* text);
// Whether somebody can read the log as it is written: the program has a console or an error stream redirected. False:
// started from the desktop.
bool hasConsole();
// Without a console: the log goes on into this file (made or emptied), the lines so far first. False with lastError().
bool openLogFile(const char* path);
// The line logged last (a failure's reason); valid until the next.
const char* lastLogLine();

// The backend's last error, for a message.
const char* lastError();

// A variable of the program's environment; null when it is not set.
const char* environment(const char* name);

// The dialogs (platform.md "The dialogs"): each waits for the person's answer; the events that come meanwhile are
// dropped. The video started before the first, or on Windows they are blurred on a scaled display. Texts in UTF-8.
enum class DialogAnswer : uint8_t
{
    Chosen,
    Cancelled,
    Failed // the dialog could not be shown: lastError()
};
struct DialogPath
{
    DialogAnswer answer = DialogAnswer::Cancelled;
    const char* path = ""; // what was chosen; valid until the next dialog
};
struct FileFilter
{
    const char* name = "";       // "Missions (*.mis)"
    const char* extensions = ""; // "mis;trk", in any case
};
enum class MessageKind : uint8_t
{
    Information,
    Error
};
// A folder, or a file that is there; `folder` the one shown first (empty: the system's choice), `accept` the button's
// name.
DialogPath askFolder(const char* title, const char* accept, const char* folder);
DialogPath askFile(const char* title, const char* folder, std::span<const FileFilter> filters);
// Whether this system gives another program's folder only through its own window, to be copied (Android).
bool copiesFolders();
// The folder chosen in the system's window that holds every file of `needed` (names, their case free; it may lie a
// little below the one chosen), copied whole to the folder `to` with the progress shown under `title`; what `to` held
// before is replaced, and only by a whole copy. Failed: lastError() says why in words for the person.
DialogPath copyFolder(const char* title, const char* to, std::span<const char* const> needed);
// A message with an OK; false when it could not be shown.
bool showMessage(MessageKind kind, const char* title, const char* text);
// A question of two buttons: true for `yes`; false for `no`, for a box closed or not shown.
bool askQuestion(const char* title, const char* text, const char* yes, const char* no);

// The video and input of the backend: before a window is opened, closed after the last one.
bool startVideo();
void stopVideo();

// The sound's output (platform.md "Sound"): the system's sound started with a driver (empty: the system's choice;
// "dummy": a device that plays nothing, as fast as the clock, for the tests), then one stream of samples, one channel,
// that the system converts to its device and plays in its order. False with the reason in lastError().
bool startAudio(const char* driver);
void stopAudio();
// The driver in use ("wasapi", "dummy", ...); empty before startAudio.
const char* audioDriver();
// The samples a second of the default output device (0 unknown).
uint32_t audioDeviceRate();

enum class AudioFormat : uint8_t
{
    Unsigned8, // 0x80 silence
    Float32,   // -1 to 1
};

class AudioStream
{
public:
    AudioStream() = default;
    AudioStream(const AudioStream&) = delete;
    AudioStream& operator=(const AudioStream&) = delete;
    ~AudioStream();

    // On the default output device, playing at once; false with the reason in lastError().
    bool open(AudioFormat format, uint32_t rate);
    void close();
    bool isOpen() const
    {
        return stream_ != nullptr;
    }
    // Samples added at the stream's end.
    bool put(std::span<const uint8_t> bytes);
    // The bytes put and not yet taken by the device.
    uint32_t queuedBytes() const;
    // What was put and not taken dropped.
    void clear();
    // The volume: 1 as made, 0 silent.
    void setGain(float gain);
    // How often the device ran out of what was put since open: a gap heard each time. Not after clear().
    uint32_t gaps() const;

private:
    void* stream_ = nullptr;
};

// The kind of GL context a window gets.
enum class GlContext : uint8_t
{
    Core33, // desktop OpenGL 3.3, core profile
    Es2     // OpenGL ES 2.0 (a driver may give a later ES): the desktop driver's ES profile, Mesa's, Symbian's
};

// The kind this platform's system has of its own: Es2 on the iPad, the iPhone and Android, which have no desktop
// OpenGL.
GlContext nativeContext();

// Whether this platform's own device is flown by fingers: the iPad and the iPhone (and Android's).
bool touchDevice();
// Whether this platform's OpenGL drivers take so long over every draw that many small ones are better put together by
// the processor into one: Android's and the iPhone's, as measured on a tablet and a phone. Not a PC's nor the iPad's,
// as measured there; the Mac is not measured (render-modern.md "The objects gathered").
bool drawsAreDear();
// What this device is, in words for another person: "Windows PC", "Mac", "iPad", "iPhone", "Android tablet", ...; never
// its own name.
const char* deviceKind();

// What the system keeps for itself at the window's edges (the home indicator, the camera's notch), in pixels.
struct WindowEdges
{
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;
};

// A field for typed text in the window (platform.md "Typed text"): what is typed into it and its place in the drawing
// area's pixels, `caret` the text cursor's distance from its left edge. The system puts its own keyboard and its lists
// of words beside it, never over it.
enum class TextKind : uint8_t
{
    Line,  // one line
    Lines, // many: Enter breaks one
    Number // digits: the system's keyboard shows only those
};
struct TextField
{
    TextKind kind = TextKind::Line;
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
    float caret = 0.0f;
};

// A place in the window, in pixels from its upper left corner.
struct WindowBox
{
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
};

// The system's own window for giving a file to somebody (platform.md "Sharing a file"): what it offers, in a few words
// for its button; empty where there is none.
const char* shareWays();

// A file or a folder the system gives the program (platform.md "A file given by the system"): dropped onto the window
// (Window::takeDrops), or opened with the program or shared to it from another one. A file is read whole, once, as it
// comes; where it lay is not kept.
inline constexpr size_t kMostGivenBytes = size_t{16} * 1024 * 1024;
enum class GivenState : uint8_t
{
    Whole = 0,      // read to its end
    Folder = 1,     // nothing in it was looked at
    TooLarge = 2,   // more than kMostGivenBytes
    Unreadable = 3, // `error` says why
    NoRoom = 4      // `count` files more than are held at once, none of them read
};
struct GivenFile
{
    bool dropped = false; // onto the window; else opened with the program or shared to it
    GivenState state = GivenState::Unreadable;
    uint32_t count = 1;
    const char* name = ""; // its own, as the system or the other program says it: any text, no folders
    const char* error = "";
    std::span<const uint8_t> bytes{}; // when Whole
};
// The next one that came, false when none waits; valid until the next call. Those given together come one right after
// another. They wait as long as nobody asks, a flight long too.
bool nextGivenFile(GivenFile& file);

// How a swap waits for the display.
enum class SwapInterval : uint8_t
{
    Off,     // never: as fast as it draws
    Vsync,   // every refresh
    Adaptive // every refresh, but a late picture shown at once (vsync where the driver has not this)
};

struct WindowSettings
{
    const char* title = "";
    int32_t width = 1280; // in the desktop's units (points), scaled for high pixel density
    int32_t height = 720;
    bool resizable = true;
    bool hidden = false; // never shown: its GL context draws only into pictures of its own (a capture)
    GlContext context = GlContext::Core33;
    int32_t samples = 0;     // the window's multisampling, 0 none; fewer taken (down to none) when not had
    int32_t depthBits = 24;  // the window's depth buffer, 0 none
    int32_t stencilBits = 8; // the window's stencil buffer, 0 none; none taken when not had
    SwapInterval swapInterval = SwapInterval::Adaptive;
    bool fullscreen = false; // borderless over the whole display (Alt+Enter switches it)
    // What F1 to F12 do, a word each, for a keyboard that shows it (a MacBook's Touch Bar); none: nothing shown there.
    std::array<const char*, 12> functionKeys{};
};

// A window with its GL context (WindowSettings::context), made current.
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

    // Shows what was drawn: waits for the display as the swap interval says.
    void swap();
    // Whether the system took the context while the program was behind another and gave a new one, current now: true
    // once, after the events polled. Everything made by GL before is gone and is to be made again (Android).
    bool contextRenewed();
    // For a script's renewal (the tests): the window's context destroyed and a new, empty one made current, as the
    // system does on Android; contextRenewed() tells it then. False with lastError() when none can be made.
    bool remakeContext();
    // The title in UTF-8.
    void setTitle(const char* title);
    // What F1 to F12 do from now on (WindowSettings::functionKeys); none: nothing shown there.
    void setFunctionKeys(const std::array<const char*, 12>& names);
    // Whether any of it can be seen: not hidden, not put away, not covered whole (where the system tells).
    bool seen() const;
    // The size of the drawing area in pixels.
    void pixelSize(int32_t& width, int32_t& height) const;
    // The pixels of a point, in which a finger's reach is measured: 2 on an iPad, the display's scaling on Windows.
    float displayScale() const;
    // The edges the system keeps for itself; none where it keeps nothing.
    WindowEdges safeEdges() const;

    // The swap interval asked; false when the driver has not it (Adaptive falls back to Vsync first). swapInterval()
    // is the one in force.
    bool setSwapInterval(SwapInterval interval);
    SwapInterval swapInterval() const
    {
        return swapInterval_;
    }
    // A picture onto the system's clipboard (RGBA, the bottom row first, and the same as a PNG's bytes): on Windows
    // as a bitmap (CF_DIB) and the PNG (the format "PNG"), elsewhere the PNG (image/png). false when the clipboard
    // cannot be had.
    bool copyPicture(std::span<const uint8_t> rgbaBottomUp, int32_t width, int32_t height,
                     std::span<const uint8_t> png);
    // The system's own window for giving the file at `path` to somebody, under `title`, at the button `from`. It is
    // over the program, which goes on; the file has to stay until another is shared. false with lastError() when it
    // cannot be shown.
    bool shareFile(const char* path, const char* title, const WindowBox& from);
    // Whether files dropped onto the window are given to the program (nextGivenFile); not when it opens. While they are
    // not, the system shows so under the pointer.
    void takeDrops(bool takes);
    // A file or a folder given as the system would give it: for a script.
    void giveFile(const char* path, bool dropped);
    // Typed text for a field: from now on it comes as Text and Edit events, beside the keys; the field moved, or
    // another one, by calling it again. The system's keyboard comes up where there is no other. false when the system
    // refuses.
    bool startText(const TextField& field);
    void stopText();
    bool textStarted() const;
    // Whether the system's keyboard is over the window now.
    bool screenKeyboard() const;
    // Borderless fullscreen on the window's display, or the window as it was; false when it cannot be had. A hidden
    // window stays as it is.
    bool setFullscreen(bool fullscreen);
    bool fullscreen() const;
    // The refresh rate of the window's display in 1/1000 Hz as the system gives it; 0 when it is not known.
    uint32_t refreshMilliHz() const;
    // What the context got: the window's samples (0 none), depth bits and stencil bits.
    int32_t samples() const
    {
        return samples_;
    }
    int32_t depthBits() const
    {
        return depthBits_;
    }
    int32_t stencilBits() const
    {
        return stencilBits_;
    }

private:
    void* window_ = nullptr;
    void* context_ = nullptr;
    SwapInterval swapInterval_ = SwapInterval::Off;
    int32_t samples_ = 0;
    int32_t depthBits_ = 0;
    int32_t stencilBits_ = 0;
};

// Alt+Enter is the window's own key (fullscreen on and off), never the game's: the Enter (either: the main one or
// the numpad's) pressed with an Alt held switches, and that Enter's repeats and its letting go are swallowed too,
// whenever the Alt is let go. The backend gives every key event of the window through it. Portable (tested without
// a window).
class AltEnter
{
public:
    enum class Action : uint8_t
    {
        Pass,   // the event goes to the program
        Switch, // fullscreen switched; the event goes nowhere
        Swallow // the event goes nowhere
    };
    // A key event: pressed (or repeated) or let go, whether it is an Enter (0 the main one, 1 the numpad's, -1
    // another key) and whether an Alt is held.
    Action key(bool pressed, bool repeat, int enter, bool altHeld);

private:
    uint8_t swallowed_ = 0; // bit 0 the main Enter, bit 1 the numpad's: pressed with Alt, not let go yet
};

// A function of the current GL context by its name; null when the driver has none.
void* glProcAddress(const char* name);

// The keys the program knows so far.
enum class Key : uint8_t
{
    Unknown,
    Back, // Android's gesture or button "back": no key of the PC keyboard (its scan code 0), so no key of the game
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
    Quit,         // the window was closed or the system ends the program
    KeyDown,      // with key, scanCode and repeat
    KeyUp,        // with key and scanCode
    FocusLost,    // the window no longer has the keyboard (another window in front, minimised)
    FocusGained,  // the window has the keyboard again
    MouseDown,    // a mouse button pressed: button, x, y
    MouseUp,      // a mouse button let go: button, x, y
    MouseMotion,  // the mouse moved: x, y, dx, dy and the buttons held
    MouseWheel,   // the wheel turned: wheel notches (positive away from the player), x, y
    FingerDown,   // a finger on the touch screen: finger, x, y
    FingerUp,     // a finger lifted (or its touch cancelled): finger, x, y
    FingerMotion, // a finger moved: finger, x, y, dx, dy
    Text,         // text typed into the field (startText): text
    Edit,         // a key for the field's text with Ctrl (the Mac: Command), given instead of the key: edit
};

// What an Edit event asks for, by the letter on the key, not by its place (Z and Y change places between keyboards).
enum class EditCommand : uint8_t
{
    None,
    Copy,
    Cut,
    Paste,
    SelectAll,
    Undo,
    Redo
};

// The mouse's buttons (MouseDown, MouseUp) and their bits in Event::buttons (1 << button).
enum class MouseButton : uint8_t
{
    None,
    Left,
    Middle,
    Right,
    Other // the fourth and later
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
    // The mouse and the fingers, in the window's drawing area's pixels from its top left (pixelSize's): the place, the
    // move since the event before (motion), the wheel's notches, the button, the buttons held (motion: bit 1 << the
    // button), the finger's own number while it touches (the touch screen's events; the mouse events the system makes
    // of them are not given).
    MouseButton button = MouseButton::None;
    uint8_t buttons = 0;
    float x = 0.0f;
    float y = 0.0f;
    float dx = 0.0f;
    float dy = 0.0f;
    float wheel = 0.0f;
    // The system turns the wheel round for scrolling ("natural scrolling", the Mac's default, a touchpad's on Linux):
    // a list is to move the other way than the notches say. What is brought nearer by the wheel goes by the notches.
    bool wheelTurned = false;
    uint64_t finger = 0;
    // The text typed, in UTF-8 with a 0 after it: whole letters; a longer one comes as several events in a row.
    std::array<char, 32> text{};
    EditCommand edit = EditCommand::None;
};

// The next event, false when none waits.
bool pollEvent(Event& event);
// Whether a Quit so far was the whole program's (the Mac's Command+Q, the system going down), not one window closed: a
// program of several windows, one after another, then opens no other.
bool quitAsked();

// The clipboard's text in UTF-8, its lines ended with "\n"; empty when it holds none. Valid until the next call.
const char* clipboardText();
// A text onto the clipboard; false with lastError().
bool copyText(const char* text);

// The joystick (platform.md "The joystick"): the first one connected, opened when it comes and closed when it goes;
// its axes (each -32768..32767 as the device's own range is scaled) and buttons as they are now. startJoysticks
// before the first state (false with lastError() when the system has none); stopJoysticks after the flight.
struct JoystickState
{
    static constexpr uint32_t kMaxAxes = 8;
    bool connected = false;
    uint32_t axisCount = 0;   // the device's axes (the first kMaxAxes kept)
    int16_t axes[kMaxAxes]{}; // 0 past axisCount
    uint32_t buttonCount = 0;
    uint32_t pressed = 0; // bit i: button i held (the first 32)
    char name[64]{};      // the device's name in UTF-8, cut to fit
};

// With `gamepads` a device the system's gamepad layer knows is a gamepad (GamepadState) and no joystick; without, a
// joystick like any other.
bool startJoysticks(bool gamepads = false);
void stopJoysticks();
// The first joystick's state, after the events of the frame were polled; connected false when there is none.
void joystickState(JoystickState& state);

// A gamepad (platform.md "The gamepad"): the first one connected, its sticks, triggers and buttons by their standard
// places, whatever the device.
struct GamepadState
{
    // Bits of `pressed`; the face buttons by where they lie.
    enum Button : uint32_t
    {
        kSouth = 0x1, // Xbox A, PlayStation cross
        kEast = 0x2,
        kWest = 0x4,
        kNorth = 0x8,
        kLeftShoulder = 0x10,
        kRightShoulder = 0x20,
        kLeftStick = 0x40,
        kRightStick = 0x80,
        kUp = 0x100,
        kDown = 0x200,
        kLeft = 0x400,
        kRight = 0x800,
        kBack = 0x1000,
        kStart = 0x2000,
    };
    bool connected = false;
    // -32768..32767, to the right and down.
    int16_t leftX = 0;
    int16_t leftY = 0;
    int16_t rightX = 0;
    int16_t rightY = 0;
    // 0..32767.
    int16_t leftTrigger = 0;
    int16_t rightTrigger = 0;
    uint32_t pressed = 0;
    char name[64]{}; // in UTF-8, cut to fit
};
// Its state now, opened when it comes and closed when it goes; connected false without one, or when the joysticks were
// not started with gamepads.
void gamepadState(GamepadState& state);

// Every joystick and gamepad connected (platform.md "Every device"), each opened when it comes and closed when it goes.
struct DeviceState
{
    static constexpr size_t kMaxAxes = 16;
    static constexpr size_t kMaxHats = 4;
    uint16_t vendor = 0; // the USB's numbers of its maker and its product
    uint16_t product = 0;
    bool gamepad = false; // its axes and buttons then in GamepadState's order (the triggers last), without hats
    uint32_t axisCount = 0;
    uint32_t buttonCount = 0;
    uint32_t hatCount = 0;
    int16_t axes[kMaxAxes]{};
    uint8_t hats[kMaxHats]{}; // 1 up, 2 right, 4 down, 8 left
    uint64_t pressed = 0;     // bit i: button i held (the first 64)
    char name[64]{};          // in UTF-8, cut to fit
};
inline constexpr size_t kMaxDevices = 8;
// Their states now, in the order they came, after startJoysticks; their count.
size_t deviceStates(std::span<DeviceState, kMaxDevices> states);

// What the keyboard's layout writes with the key at this place (Event::scanCode) alone, as an upper-case name in UTF-8:
// "Z" or "Y", "\u00d4". Empty when it writes nothing, or cannot be known.
void keyLetter(uint16_t scanCode, char (&letter)[16]);

// A monotonic clock in milliseconds from some moment before the first call.
uint64_t milliseconds();
// The same clock in microseconds (the frame times).
uint64_t microseconds();
// Both stand at a moment of the caller's from now on (a script filmed); 0: the system's again.
void holdClock(uint64_t us);
// The program waits at least so many milliseconds.
void sleep(uint32_t ms);
// The program waits so many microseconds as exactly as the system can (its last part without giving the core away).
void sleepExactly(uint64_t us);

// The user's folder of the platform, where the program writes its files (Windows: the user's application data),
// made when it is missing; the path in UTF-8 ends with the platform's separator. Null with lastError() when it cannot
// be had. The names are the folder's parts: an organisation and the application.
const char* userFolder(const char* organisation, const char* application);

// The folder of the program's own file, ending with the separator (a Mac's bundle: the folder the .app lies in); empty
// when it is not known.
const char* programFolder();

// The folder a person puts files for the program into and finds the program's in, where the system gives each program
// one of its own: the iPad's and the iPhone's Files app shows it under the program's name. It ends with the separator;
// empty elsewhere.
const char* sharedFolder();

// Each entry of a folder given to `entry` with `user`, in no order; false with lastError().
bool listFolder(const char* folder, void (*entry)(void* user, const char* name, bool isFolder), void* user);

// A file moved or renamed, over one of that name; false with lastError().
bool renameFile(const char* from, const char* to);
// A file deleted for good; false with lastError().
bool removeFile(const char* path);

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

    // The path in UTF-8, its names in any case (on a system that tells capitals from small letters the names as
    // written first). false when it cannot be opened, lastError() the system's reason (without the path).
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
