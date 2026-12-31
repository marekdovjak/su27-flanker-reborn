// The SDL3 backend of the platform (.claude/docs/platform.md).
#include "platform/Platform.h"
#include "platform/sdl/CommandKeys.h"
#include "platform/sdl/GivenFiles.h"
#include "platform/sdl/HidAxes.h"
#include "platform/sdl/PathCase.h"
#include "platform/sdl/TouchBar.h"
#include "platform/sdl/TypedText.h"

#include <SDL3/SDL.h>

#include <array>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace reborn::platform
{

#if defined(_WIN32)
// WindowsClipboard.cpp (windows.h kept out of this file).
bool setWindowsClipboardPicture(void* hwnd, std::span<const uint8_t> rgbaBottomUp, int32_t width, int32_t height,
                                std::span<const uint8_t> png);
// WindowsShare.cpp
bool shareWindowsFile(void* hwnd, const char* path, const char* title, std::string& error);
// WindowsConsole.cpp
void startWindowsConsole();
bool windowsErrorStream();
void writeWindowsLog(std::string_view line);
#else
#if defined(__APPLE__)
// AppleShare.mm
bool shareAppleFile(SDL_Window* window, const char* path, const WindowBox& from, std::string& error);
// AppleFiles.mm
void startAppleFiles();
void setAppleDrops(SDL_Window* window, bool takes);
#endif

#if defined(SDL_PLATFORM_ANDROID)
// AndroidShare.cpp
bool shareAndroidFile(const char* path, const char* title, std::string& error);
#endif

// PosixConsole.cpp
void startPosixConsole();
bool posixErrorStream();
void writePosixLog(std::string_view line);
#endif

void nameProgram(const char* name)
{
    SDL_SetAppMetadataProperty(SDL_PROP_APP_METADATA_NAME_STRING, name);
}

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

// ---- the log

namespace
{
struct LogState
{
    std::string waiting; // the lines before the log's file was opened (kept only without a console)
    SDL_IOStream* file = nullptr;
};

LogState logState;
std::mutex lastLineLock;
std::string lastLine;

// SDL calls it for the program's lines and its own, one at a time.
void SDLCALL writeLogLine(void* /*userdata*/, [[maybe_unused]] int category, SDL_LogPriority priority,
                          const char* message)
{
    const std::string line = std::string(priority >= SDL_LOG_PRIORITY_ERROR  ? "ERROR: "
                                         : priority == SDL_LOG_PRIORITY_WARN ? "WARNING: "
                                                                             : "") +
                             message;

    // Not SDL's own output: on Windows it attaches the program to its parent's console, and writes nothing to a stream
    // redirected when there is no console; on the Mac it is NSLog, with the time and the process before each line.
#if defined(_WIN32)
    writeWindowsLog(line);
#else
    if (hasConsole())
    {
        writePosixLog(line);
    }
#endif

#if defined(SDL_PLATFORM_ANDROID)
    SDL_GetDefaultLogOutputFunction()(nullptr, category, priority, message); // the system's log (adb logcat) too
#endif

    if (hasConsole())
    {
        return;
    }

    if (logState.file == nullptr)
    {
        logState.waiting += line + "\n";
        return;
    }

    SDL_WriteIO(logState.file, (line + "\n").data(), line.size() + 1);
    SDL_FlushIO(logState.file); // whole up to its last line whatever ends the program
}
} // namespace

// Main.cpp: before and after programMain.
void startLog()
{
#if defined(_WIN32)
    startWindowsConsole();
#else
    startPosixConsole();
#endif

    SDL_SetLogOutputFunction(writeLogLine, nullptr);
}

void stopLog()
{
    if (logState.file != nullptr)
    {
        SDL_CloseIO(logState.file);
        logState.file = nullptr;
    }
}

void log(const char* text)
{
    {
        const std::lock_guard<std::mutex> held(lastLineLock);

        lastLine = text;
    }

    SDL_Log("%s", text);
}

const char* lastLogLine()
{
    static std::string line;
    const std::lock_guard<std::mutex> held(lastLineLock);

    line = lastLine;

    return line.c_str();
}

bool hasConsole()
{
#if defined(_WIN32)
    return windowsErrorStream();
#else
    return posixErrorStream();
#endif
}

const char* environment(const char* name)
{
    return SDL_getenv(name);
}

const char* lastError()
{
    return SDL_GetError();
}

namespace
{
// The program is behind another (iOS, where a call of OpenGL ends it; Android, where the window is taken from it):
// nothing goes on until it is back.
std::atomic<bool> inBackground{false};
bool newContext = false; // Window::contextRenewed

#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
// The system tells it within the event pump and waits for the answer: what was drawn is finished first.
bool SDLCALL watchBackground(void* /*userdata*/, SDL_Event* event)
{
    if (event->type == SDL_EVENT_WILL_ENTER_BACKGROUND || event->type == SDL_EVENT_DID_ENTER_BACKGROUND)
    {
        using Finish = void (*)();
        const auto finish = reinterpret_cast<Finish>(SDL_GL_GetProcAddress("glFinish"));

        if (SDL_GL_GetCurrentContext() != nullptr && finish != nullptr)
        {
            finish();
        }

        inBackground = event->type == SDL_EVENT_DID_ENTER_BACKGROUND;
    }
    else if (event->type == SDL_EVENT_WILL_ENTER_FOREGROUND || event->type == SDL_EVENT_TERMINATING)
    {
        inBackground = false; // back, or ended there by the system: its quit is to be read
    }

    return true;
}
#endif

void waitInBackground()
{
    while (inBackground)
    {
        SDL_PumpEvents();
        SDL_Delay(20);
    }
}
} // namespace

namespace
{
#if !defined(SDL_PLATFORM_IOS) && !defined(SDL_PLATFORM_ANDROID) // those have a way of their own
// The system's drop onto the window, or a file opened with the program (the Mac), which comes without a window: taken
// as SDL gets it, so that no loop that throws events away (a dialog's) loses one.
bool SDLCALL watchGivenFiles(void* /*userdata*/, SDL_Event* event)
{
    if (event->type == SDL_EVENT_DROP_FILE && event->drop.data != nullptr)
    {
        const bool dropped = event->drop.windowID != 0;

        if (!dropped || dropsWanted())
        {
            holdFileAt(event->drop.data, dropped);
        }
    }

    return true;
}
#endif
} // namespace

bool startVideo()
{
#if !defined(SDL_PLATFORM_IOS) && !defined(SDL_PLATFORM_ANDROID)
    SDL_RemoveEventWatch(watchGivenFiles, nullptr); // once, whatever the number of starts
    SDL_AddEventWatch(watchGivenFiles, nullptr);
    SDL_SetEventEnabled(SDL_EVENT_DROP_TEXT, false); // a text dropped is nothing here

#if !defined(__APPLE__)
    SDL_SetEventEnabled(SDL_EVENT_DROP_FILE, dropsWanted());
#endif
#endif

#if defined(__APPLE__)
    startAppleFiles();
#endif

#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
    SDL_RemoveEventWatch(watchBackground, nullptr); // once, whatever the number of starts
    SDL_AddEventWatch(watchBackground, nullptr);
#endif

#if defined(SDL_PLATFORM_ANDROID)
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1"); // a key of the program (Key::Back), not the program's end
#endif

#if defined(SDL_PLATFORM_IOS)
    // The system's own gestures from the edges wait for a second swipe (SDL asks for it by itself only for a
    // fullscreen window): a finger at an edge flies the aircraft.
    SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR, "2");
#endif

    return SDL_InitSubSystem(SDL_INIT_VIDEO);
}

void stopVideo()
{
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

// ---- the joystick

namespace
{
SDL_Gamepad* openGamepad = nullptr;
SDL_InitFlags joysticksStarted = 0; // SDL_INIT_GAMEPAD, SDL_INIT_JOYSTICK or none

// deviceStates' own: each a joystick, a gamepad also one.
struct OpenDevice
{
    SDL_JoystickID id = 0;
    SDL_Joystick* joystick = nullptr;
    SDL_Gamepad* gamepad = nullptr;
    // The axes as the device itself told them when it was opened, each for as long as the system has not heard of
    // it (toldAxes' bit): "The axes before the device's first report".
    std::array<int16_t, DeviceState::kMaxAxes> told{};
    uint32_t toldAxes = 0;
};

std::array<OpenDevice, kMaxDevices> openDevices{};
size_t openDeviceCount = 0;

void closeDevice(OpenDevice& device)
{
    if (device.gamepad != nullptr)
    {
        SDL_CloseGamepad(device.gamepad);
    }

    if (device.joystick != nullptr)
    {
        SDL_CloseJoystick(device.joystick);
    }

    device = {};
}

#if defined(_WIN32)
// Windows knows where a joystick's axes stand only from the first report the device sends, which most send when
// something on them moves: until then every axis reads its middle, a throttle's lever half its way. The device itself
// is asked for a report here, once, when all its axes read so.
void askAxes(OpenDevice& device)
{
    const int count = SDL_GetNumJoystickAxes(device.joystick);

    if (count <= 0 || static_cast<size_t>(count) > DeviceState::kMaxAxes)
    {
        return;
    }

    for (int a = 0; a < count; ++a)
    {
        if (SDL_GetJoystickAxis(device.joystick, a) != 0)
        {
            return; // the system has heard of it
        }
    }

    const char* const path = SDL_GetJoystickPath(device.joystick);

    if (path == nullptr || SDL_hid_init() != 0)
    {
        return;
    }

    if (SDL_hid_device* const hid = SDL_hid_open_path(path); hid != nullptr)
    {
        std::array<uint8_t, 4096> descriptor{};
        const int size = SDL_hid_get_report_descriptor(hid, descriptor.data(), descriptor.size());
        HidAxes axes;

        if (size > 0 && hidAxesOf({descriptor.data(), static_cast<size_t>(size)}, axes) &&
            axes.count == static_cast<size_t>(count))
        {
            std::array<uint8_t, 1024> report{};
            int got = 0;

            for (size_t a = 0; a < axes.count; ++a)
            {
                const HidAxis& axis = axes.axes[a];

                if (!axis.known)
                {
                    continue;
                }

                if (got <= 0 || report[0] != axis.reportId)
                {
                    report = {};
                    report[0] = axis.reportId;
                    got = SDL_hid_get_input_report(hid, report.data(), report.size());
                }

                int16_t value = 0;

                if (got > 0 && hidAxisValue(axis, {report.data(), static_cast<size_t>(got)}, value))
                {
                    device.told[a] = value;
                    device.toldAxes |= 1u << a;
                }
            }
        }

        SDL_hid_close(hid);
    }

    SDL_hid_exit();
}
#endif

// Read as a gamepad. A stick, a throttle or a wheel stays a joystick, even if SDL has a gamepad's mapping for it.
bool isGamepad(SDL_JoystickID id)
{
    if (joysticksStarted != SDL_INIT_GAMEPAD || !SDL_IsGamepad(id))
    {
        return false;
    }

    const SDL_JoystickType type = SDL_GetJoystickTypeForID(id);

    return type != SDL_JOYSTICK_TYPE_FLIGHT_STICK && type != SDL_JOYSTICK_TYPE_THROTTLE &&
           type != SDL_JOYSTICK_TYPE_WHEEL;
}

// The first device connected that is a gamepad, or that is none; 0 without one.
SDL_JoystickID firstDevice(bool gamepad)
{
    int count = 0;
    SDL_JoystickID* ids = SDL_GetJoysticks(&count);
    SDL_JoystickID found = 0;

    for (int i = 0; ids != nullptr && i < count && found == 0; ++i)
    {
        found = isGamepad(ids[i]) == gamepad ? ids[i] : 0;
    }

    SDL_free(ids);

    return found;
}

// In the order of GamepadState::Button.
constexpr struct
{
    SDL_GamepadButton button;
    GamepadState::Button bit;
} kPadButtons[] = {
    {SDL_GAMEPAD_BUTTON_SOUTH, GamepadState::kSouth},
    {SDL_GAMEPAD_BUTTON_EAST, GamepadState::kEast},
    {SDL_GAMEPAD_BUTTON_WEST, GamepadState::kWest},
    {SDL_GAMEPAD_BUTTON_NORTH, GamepadState::kNorth},
    {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, GamepadState::kLeftShoulder},
    {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, GamepadState::kRightShoulder},
    {SDL_GAMEPAD_BUTTON_LEFT_STICK, GamepadState::kLeftStick},
    {SDL_GAMEPAD_BUTTON_RIGHT_STICK, GamepadState::kRightStick},
    {SDL_GAMEPAD_BUTTON_DPAD_UP, GamepadState::kUp},
    {SDL_GAMEPAD_BUTTON_DPAD_DOWN, GamepadState::kDown},
    {SDL_GAMEPAD_BUTTON_DPAD_LEFT, GamepadState::kLeft},
    {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, GamepadState::kRight},
    {SDL_GAMEPAD_BUTTON_BACK, GamepadState::kBack},
    {SDL_GAMEPAD_BUTTON_START, GamepadState::kStart},
};

void copyName(const char* name, char (&to)[64])
{
    for (size_t i = 0; name != nullptr && name[i] != '\0' && i + 1 < sizeof(to); ++i)
    {
        to[i] = name[i];
    }
}
} // namespace

bool startJoysticks(bool gamepads)
{
    // A keyboard with a cross of arrows, a television's remote control: no gamepad, which has a stick.
    SDL_SetHint(SDL_HINT_TV_REMOTE_AS_JOYSTICK, "0");

    if (joysticksStarted == 0)
    {
        const SDL_InitFlags wanted = gamepads ? SDL_INIT_GAMEPAD : SDL_INIT_JOYSTICK;

        joysticksStarted = SDL_InitSubSystem(wanted) ? wanted : 0;
    }

    return joysticksStarted != 0;
}

void stopJoysticks()
{
    if (openGamepad != nullptr)
    {
        SDL_CloseGamepad(openGamepad);
        openGamepad = nullptr;
    }

    for (size_t i = 0; i < openDeviceCount; ++i)
    {
        closeDevice(openDevices[i]);
    }

    openDeviceCount = 0;

    if (joysticksStarted != 0)
    {
        SDL_QuitSubSystem(joysticksStarted);
        joysticksStarted = 0;
    }
}

void gamepadState(GamepadState& state)
{
    state = {};

    if (joysticksStarted != SDL_INIT_GAMEPAD)
    {
        return;
    }

    SDL_UpdateGamepads();

    if (openGamepad != nullptr && !SDL_GamepadConnected(openGamepad))
    {
        SDL_CloseGamepad(openGamepad);
        openGamepad = nullptr;
    }

    if (openGamepad == nullptr)
    {
        const SDL_JoystickID id = firstDevice(true);

        openGamepad = id != 0 ? SDL_OpenGamepad(id) : nullptr;

        if (openGamepad == nullptr)
        {
            return;
        }
    }

    state.connected = true;

    const auto axis = [](SDL_GamepadAxis which) { return SDL_GetGamepadAxis(openGamepad, which); };

    state.leftX = axis(SDL_GAMEPAD_AXIS_LEFTX);
    state.leftY = axis(SDL_GAMEPAD_AXIS_LEFTY);
    state.rightX = axis(SDL_GAMEPAD_AXIS_RIGHTX);
    state.rightY = axis(SDL_GAMEPAD_AXIS_RIGHTY);
    state.leftTrigger = axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
    state.rightTrigger = axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);

    for (const auto& [button, bit] : kPadButtons)
    {
        state.pressed |= SDL_GetGamepadButton(openGamepad, button) ? static_cast<uint32_t>(bit) : 0u;
    }

    copyName(SDL_GetGamepadName(openGamepad), state.name);
}

size_t deviceStates(std::span<DeviceState, kMaxDevices> states)
{
    if (joysticksStarted == 0)
    {
        return 0;
    }

    SDL_UpdateJoysticks();

    size_t kept = 0;

    for (size_t i = 0; i < openDeviceCount; ++i)
    {
        if (SDL_JoystickConnected(openDevices[i].joystick))
        {
            openDevices[kept++] = openDevices[i];
        }
        else
        {
            closeDevice(openDevices[i]);
        }
    }

    openDeviceCount = kept;

    int count = 0;
    SDL_JoystickID* ids = SDL_GetJoysticks(&count);

    for (int i = 0; ids != nullptr && i < count && openDeviceCount < kMaxDevices; ++i)
    {
        bool open = false;

        for (size_t k = 0; k < openDeviceCount; ++k)
        {
            open = open || openDevices[k].id == ids[i];
        }

        if (open)
        {
            continue;
        }

        OpenDevice device;

        device.id = ids[i];
        device.joystick = SDL_OpenJoystick(ids[i]);
        device.gamepad = isGamepad(ids[i]) ? SDL_OpenGamepad(ids[i]) : nullptr;

        if (device.joystick == nullptr)
        {
            closeDevice(device);
            continue;
        }

#if defined(_WIN32)
        if (device.gamepad == nullptr)
        {
            askAxes(device);
        }
#endif

        openDevices[openDeviceCount++] = device;
    }

    SDL_free(ids);

    for (size_t i = 0; i < openDeviceCount; ++i)
    {
        OpenDevice& device = openDevices[i];
        DeviceState& state = states[i];

        state = {};
        state.vendor = SDL_GetJoystickVendor(device.joystick);
        state.product = SDL_GetJoystickProduct(device.joystick);
        state.gamepad = device.gamepad != nullptr;

        const char* const padName = state.gamepad ? SDL_GetGamepadName(device.gamepad) : nullptr;

        copyName(padName != nullptr ? padName : SDL_GetJoystickName(device.joystick), state.name);

        if (state.gamepad)
        {
            constexpr SDL_GamepadAxis kAxes[] = {SDL_GAMEPAD_AXIS_LEFTX,        SDL_GAMEPAD_AXIS_LEFTY,
                                                 SDL_GAMEPAD_AXIS_RIGHTX,       SDL_GAMEPAD_AXIS_RIGHTY,
                                                 SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER};

            for (const SDL_GamepadAxis axis : kAxes)
            {
                state.axes[state.axisCount++] = SDL_GetGamepadAxis(device.gamepad, axis);
            }

            for (const auto& [button, bit] : kPadButtons)
            {
                state.pressed |= SDL_GetGamepadButton(device.gamepad, button) ? static_cast<uint64_t>(bit) : 0u;
                ++state.buttonCount;
            }

            continue;
        }

        const auto atLeast0 = [](int n) { return n > 0 ? static_cast<uint32_t>(n) : 0u; };

        state.axisCount = atLeast0(SDL_GetNumJoystickAxes(device.joystick));

        for (uint32_t a = 0; a < state.axisCount && a < DeviceState::kMaxAxes; ++a)
        {
            state.axes[a] = SDL_GetJoystickAxis(device.joystick, static_cast<int>(a));

            // What the device told of an axis stands for it until the system's own reading leaves its first place.
            if ((device.toldAxes & (1u << a)) != 0)
            {
                if (state.axes[a] == 0)
                {
                    state.axes[a] = device.told[a];
                }
                else
                {
                    device.toldAxes &= ~(1u << a);
                }
            }
        }

        state.buttonCount = atLeast0(SDL_GetNumJoystickButtons(device.joystick));

        for (uint32_t b = 0; b < state.buttonCount && b < 64; ++b)
        {
            state.pressed |= SDL_GetJoystickButton(device.joystick, static_cast<int>(b)) ? uint64_t{1} << b : 0u;
        }

        state.hatCount = atLeast0(SDL_GetNumJoystickHats(device.joystick));

        for (uint32_t h = 0; h < state.hatCount && h < DeviceState::kMaxHats; ++h)
        {
            static_assert(SDL_HAT_UP == 1 && SDL_HAT_RIGHT == 2 && SDL_HAT_DOWN == 4 && SDL_HAT_LEFT == 8);

            state.hats[h] = SDL_GetJoystickHat(device.joystick, static_cast<int>(h));
        }
    }

    return openDeviceCount;
}

// ---- the sound

bool startAudio(const char* driver)
{
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, driver != nullptr && driver[0] != '\0' ? driver : nullptr);
    return SDL_InitSubSystem(SDL_INIT_AUDIO);
}

void stopAudio()
{
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

const char* audioDriver()
{
    const char* name = SDL_GetCurrentAudioDriver();

    return name != nullptr ? name : "";
}

uint32_t audioDeviceRate()
{
    SDL_AudioSpec spec{};
    int frames = 0;

    if (!SDL_GetAudioDeviceFormat(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &frames) || spec.freq <= 0)
    {
        return 0;
    }

    return static_cast<uint32_t>(spec.freq);
}

namespace
{
// AudioStream::stream_: SDL's stream and its gaps, counted on the device's thread.
struct OpenStream
{
    SDL_AudioStream* sdl = nullptr;
    std::atomic<bool> fed{false}; // samples put since the last gap
    std::atomic<uint32_t> gaps{0};
};

OpenStream* opened(void* stream)
{
    return static_cast<OpenStream*>(stream);
}

// SDL asks before it takes from the stream; what is missing it plays as silence. One gap until the next samples,
// however long.
void SDLCALL countGaps(void* stream, SDL_AudioStream* /*sdl*/, int missing, int /*wanted*/)
{
    if (missing > 0 && opened(stream)->fed.exchange(false))
    {
        ++opened(stream)->gaps;
    }
}
} // namespace

AudioStream::~AudioStream()
{
    close();
}

bool AudioStream::open(AudioFormat format, uint32_t rate)
{
    close();

    SDL_AudioSpec spec{};

    spec.format = format == AudioFormat::Unsigned8 ? SDL_AUDIO_U8 : SDL_AUDIO_F32;
    spec.channels = 1;
    spec.freq = static_cast<int>(rate);

    OpenStream* stream = new OpenStream;

    stream_ = stream;
    stream->sdl = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, countGaps, stream);

    if (stream->sdl == nullptr || !SDL_ResumeAudioStreamDevice(stream->sdl))
    {
        close();
        return false;
    }

    return true;
}

void AudioStream::close()
{
    if (stream_ != nullptr)
    {
        SDL_DestroyAudioStream(opened(stream_)->sdl); // the device closed with it: no call of countGaps after
        delete opened(stream_);
        stream_ = nullptr;
    }
}

bool AudioStream::put(std::span<const uint8_t> bytes)
{
    if (stream_ == nullptr ||
        !SDL_PutAudioStreamData(opened(stream_)->sdl, bytes.data(), static_cast<int>(bytes.size())))
    {
        return false;
    }

    opened(stream_)->fed = true;

    return true;
}

uint32_t AudioStream::queuedBytes() const
{
    if (stream_ == nullptr)
    {
        return 0;
    }

    const int queued = SDL_GetAudioStreamQueued(opened(stream_)->sdl);

    return queued > 0 ? static_cast<uint32_t>(queued) : 0;
}

void AudioStream::clear()
{
    if (stream_ != nullptr)
    {
        opened(stream_)->fed = false;
        SDL_ClearAudioStream(opened(stream_)->sdl);
    }
}

void AudioStream::setGain(float gain)
{
    if (stream_ != nullptr)
    {
        SDL_SetAudioStreamGain(opened(stream_)->sdl, gain);
    }
}

uint32_t AudioStream::gaps() const
{
    return stream_ != nullptr ? opened(stream_)->gaps.load() : 0;
}

// ---- the window

Window::~Window()
{
    close();
}

namespace
{
// The window's Alt+Enter (pollEvent); a new window starts without a key held.
AltEnter altEnter;

// The kind of the field typed into, and what of a long text typed waits for the next events.
TextKind textKind = TextKind::Line;
std::string typedRest;

// The attributes of the context asked: the kind, the depth and stencil buffers and the samples.
void setAttributes(const WindowSettings& settings, int32_t stencilBits, int32_t samples)
{
    SDL_GL_ResetAttributes();

    if (settings.context == GlContext::Es2)
    {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    }
    else
    {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    }

    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, settings.depthBits);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, stencilBits);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, samples > 1 ? 1 : 0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, samples > 1 ? samples : 0);
}
} // namespace

GlContext nativeContext()
{
#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
    return GlContext::Es2;
#else
    return GlContext::Core33;
#endif
}

bool touchDevice()
{
#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
    return true;
#else
    return false;
#endif
}

bool drawsAreDear()
{
#if defined(SDL_PLATFORM_ANDROID)
    return true;
#elif defined(SDL_PLATFORM_IOS)
    return !SDL_IsTablet();
#else
    return false;
#endif
}

const char* deviceKind()
{
#if defined(SDL_PLATFORM_IOS)
    return SDL_IsTablet() ? "iPad" : "iPhone";
#elif defined(SDL_PLATFORM_ANDROID)
    return SDL_IsTablet() ? "Android tablet" : "Android phone";
#elif defined(SDL_PLATFORM_WINDOWS)
    return "Windows PC";
#elif defined(SDL_PLATFORM_MACOS)
    return "Mac";
#else
    return "Linux PC";
#endif
}

#if defined(SDL_PLATFORM_LINUX)
namespace
{
// A program carries no picture of its own there: the file icon.png beside it. Without it, or where the desktop takes
// none from a window, the window has the desktop's own.
void showIconBeside(SDL_Window* window)
{
    const char* folder = SDL_GetBasePath();
    SDL_Surface* icon = folder != nullptr ? SDL_LoadPNG((std::string(folder) + "icon.png").c_str()) : nullptr;

    if (icon != nullptr)
    {
        SDL_SetWindowIcon(window, icon);
        SDL_DestroySurface(icon);
    }
}
} // namespace
#endif

bool Window::open(const WindowSettings& settings)
{
    close();
    altEnter = {};

    SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_HIGH_PIXEL_DENSITY;

    if (settings.resizable)
    {
        flags |= SDL_WINDOW_RESIZABLE;
    }

    if (settings.hidden)
    {
        flags |= SDL_WINDOW_HIDDEN;
    }
    else if (settings.fullscreen || nativeContext() == GlContext::Es2)
    {
        // SDL's fullscreen without a display mode: borderless over the desktop; the iPad's, the iPhone's and Android's
        // window is the whole screen anyway, and so without the system's line of the time and the battery.
        flags |= SDL_WINDOW_FULLSCREEN;
    }

    // The samples asked, else half as many, down to none: a driver without them refuses the pixel format, or gives a
    // context with none at all (Windows: SDL then takes a format chosen without them); then the same again without the
    // stencil buffer.
    SDL_Window* window = nullptr;
    SDL_GLContext context = nullptr;

    for (int32_t stencilBits = settings.stencilBits; context == nullptr; stencilBits = 0)
    {
        for (int32_t samples = settings.samples > 1 ? settings.samples : 0;; samples /= 2)
        {
            setAttributes(settings, stencilBits, samples > 1 ? samples : 0);
            window = SDL_CreateWindow(settings.title, settings.width, settings.height, flags);

            if (window != nullptr)
            {
                context = SDL_GL_CreateContext(window);

                int got = 0;
                const bool without = context != nullptr && samples > 1 &&
                                     SDL_GL_GetAttribute(SDL_GL_MULTISAMPLESAMPLES, &got) && got <= 1;

                if (context != nullptr && !without)
                {
                    break;
                }

                if (context != nullptr)
                {
                    SDL_GL_DestroyContext(context);
                    context = nullptr;
                }

                SDL_DestroyWindow(window);
                window = nullptr;
            }

            if (samples <= 1)
            {
                break;
            }
        }

        if (context == nullptr && stencilBits == 0)
        {
            return false;
        }
    }

    window_ = window;
    context_ = context;

#if defined(__APPLE__)
    setAppleDrops(window, dropsWanted()); // SDL lets every window take them
#endif

#if defined(SDL_PLATFORM_LINUX)
    showIconBeside(window);
#endif

    int value = 0;

    samples_ = SDL_GL_GetAttribute(SDL_GL_MULTISAMPLESAMPLES, &value) && value > 1 ? value : 0;
    value = 0;
    depthBits_ = SDL_GL_GetAttribute(SDL_GL_DEPTH_SIZE, &value) ? value : 0;
    value = 0;
    stencilBits_ = SDL_GL_GetAttribute(SDL_GL_STENCIL_SIZE, &value) ? value : 0;

    // Without the swap interval asked the program still runs, only paced otherwise.
    swapInterval_ = SwapInterval::Off;
    setSwapInterval(settings.swapInterval);

    if (settings.functionKeys[0] != nullptr)
    {
        setFunctionKeys(settings.functionKeys);
    }

    return true;
}

void Window::setFunctionKeys([[maybe_unused]] const std::array<const char*, 12>& names)
{
#if defined(SDL_PLATFORM_MACOS)
    if (window_ != nullptr)
    {
        showFunctionKeys(static_cast<SDL_Window*>(window_), names);
    }
#endif
}

bool Window::seen() const
{
    return window_ != nullptr && (SDL_GetWindowFlags(static_cast<SDL_Window*>(window_)) &
                                  (SDL_WINDOW_HIDDEN | SDL_WINDOW_MINIMIZED | SDL_WINDOW_OCCLUDED)) == 0;
}

bool Window::setSwapInterval(SwapInterval interval)
{
#if defined(SDL_PLATFORM_IOS)
    // SDL has no swap interval there: the system shows a picture at a refresh and the swap waits for it, always.
    swapInterval_ = SwapInterval::Vsync;

    return interval == SwapInterval::Vsync;
#else
    if (interval == SwapInterval::Adaptive)
    {
        if (SDL_GL_SetSwapInterval(-1))
        {
            swapInterval_ = SwapInterval::Adaptive;
            return true;
        }

        interval = SwapInterval::Vsync;
        setSwapInterval(interval);

        return false;
    }

    if (!SDL_GL_SetSwapInterval(interval == SwapInterval::Vsync ? 1 : 0))
    {
        return false;
    }

    swapInterval_ = interval;

    return true;
#endif
}

namespace
{
// The clipboard's PNG elsewhere: SDL asks for its bytes when a program pastes, so they are kept until the next.
std::vector<uint8_t>& clipboardPng()
{
    static std::vector<uint8_t> bytes;

    return bytes;
}

const void* clipboardData(void* /*userdata*/, const char* mimeType, size_t* size)
{
    if (std::string_view(mimeType) != "image/png" || clipboardPng().empty())
    {
        *size = 0;
        return nullptr;
    }

    *size = clipboardPng().size();

    return clipboardPng().data();
}
} // namespace

bool Window::copyPicture(std::span<const uint8_t> rgbaBottomUp, int32_t width, int32_t height,
                         std::span<const uint8_t> png)
{
    if (window_ == nullptr)
    {
        return false;
    }

#if defined(_WIN32)
    void* hwnd = SDL_GetPointerProperty(SDL_GetWindowProperties(static_cast<SDL_Window*>(window_)),
                                        SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);

    return hwnd != nullptr && setWindowsClipboardPicture(hwnd, rgbaBottomUp, width, height, png);
#else
    (void)rgbaBottomUp;
    (void)width;
    (void)height;

    if (png.empty())
    {
        return false;
    }

    clipboardPng().assign(png.begin(), png.end());

    static const char* const types[] = {"image/png"};

    return SDL_SetClipboardData(clipboardData, nullptr, nullptr, types, 1);
#endif
}

const char* shareWays()
{
#if defined(_WIN32)
    return "Nearby devices, mail and your other apps";
#elif defined(__APPLE__)
    return "AirDrop, Messages, Mail and your other apps";
#elif defined(SDL_PLATFORM_ANDROID)
    return "Quick Share, messages, mail and your other apps";
#else
    return "";
#endif
}

bool Window::shareFile(const char* path, const char* title, const WindowBox& from)
{
    if (window_ == nullptr)
    {
        return SDL_SetError("there is no window");
    }

#if defined(_WIN32)
    (void)from; // it lies in the middle

    void* hwnd = SDL_GetPointerProperty(SDL_GetWindowProperties(static_cast<SDL_Window*>(window_)),
                                        SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    std::string error;

    return shareWindowsFile(hwnd, path, title, error) || SDL_SetError("%s", error.c_str());
#elif defined(__APPLE__)
    (void)title; // the system names the file by itself

    std::string error;

    return shareAppleFile(static_cast<SDL_Window*>(window_), path, from, error) || SDL_SetError("%s", error.c_str());
#elif defined(SDL_PLATFORM_ANDROID)
    (void)from; // it comes up from the bottom

    std::string error;

    return shareAndroidFile(path, title, error) || SDL_SetError("%s", error.c_str());
#else
    (void)from;
    (void)path;
    (void)title;

    return SDL_SetError("this system has no window for it");
#endif
}

void Window::takeDrops(bool takes)
{
    wantDrops(takes);

#if defined(__APPLE__)
    // Not by SDL's event as below: the same one brings a file opened with the program, which waits even in a flight.
    if (window_ != nullptr)
    {
        setAppleDrops(static_cast<SDL_Window*>(window_), takes);
    }
#elif !defined(SDL_PLATFORM_ANDROID)
    SDL_SetEventEnabled(SDL_EVENT_DROP_FILE, takes); // SDL then tells the system for each window
#endif
}

void Window::giveFile(const char* path, bool dropped)
{
#if !defined(SDL_PLATFORM_IOS) && !defined(SDL_PLATFORM_ANDROID)
    if (dropped && window_ != nullptr)
    {
        if (SDL_EventEnabled(SDL_EVENT_DROP_FILE)) // as SDL asks before it makes one
        {
            SDL_Event event{};

            event.type = SDL_EVENT_DROP_FILE;
            event.drop.windowID = SDL_GetWindowID(static_cast<SDL_Window*>(window_));
            event.drop.data = path; // read by the watch before this returns
            SDL_PushEvent(&event);
        }

        return;
    }
#endif

    if (!dropped || dropsWanted())
    {
        holdFileAt(path, dropped);
    }
}

bool Window::setFullscreen(bool fullscreen)
{
    SDL_Window* window = static_cast<SDL_Window*>(window_);

    if (window == nullptr || (SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN) != 0)
    {
        return false;
    }

    // No display mode: borderless fullscreen over the desktop, the desktop's mode kept.
    SDL_SetWindowFullscreenMode(window, nullptr);

    return SDL_SetWindowFullscreen(window, fullscreen);
}

uint32_t Window::refreshMilliHz() const
{
    if (window_ == nullptr)
    {
        return 0;
    }

    const SDL_DisplayID display = SDL_GetDisplayForWindow(static_cast<SDL_Window*>(window_));
    const SDL_DisplayMode* mode = display != 0 ? SDL_GetCurrentDisplayMode(display) : nullptr;

    if (mode == nullptr || mode->refresh_rate <= 0.0f)
    {
        return 0;
    }

    if (mode->refresh_rate_numerator > 0 && mode->refresh_rate_denominator > 0)
    {
        return static_cast<uint32_t>((static_cast<uint64_t>(mode->refresh_rate_numerator) * 1000 +
                                      static_cast<uint64_t>(mode->refresh_rate_denominator) / 2) /
                                     static_cast<uint64_t>(mode->refresh_rate_denominator));
    }

    return static_cast<uint32_t>(mode->refresh_rate * 1000.0f + 0.5f);
}

bool Window::fullscreen() const
{
    return window_ != nullptr && (SDL_GetWindowFlags(static_cast<SDL_Window*>(window_)) & SDL_WINDOW_FULLSCREEN) != 0;
}

bool Window::startText(const TextField& field)
{
    SDL_Window* window = static_cast<SDL_Window*>(window_);

    if (window == nullptr)
    {
        return false;
    }

    // The place first: the keyboard comes up beside it. In the window's units, not its pixels.
    const float density = SDL_GetWindowPixelDensity(window);
    const float unit = density > 0.0f ? 1.0f / density : 1.0f;
    const SDL_Rect area{static_cast<int>(field.x * unit), static_cast<int>(field.y * unit),
                        static_cast<int>(field.width * unit), static_cast<int>(field.height * unit)};

    SDL_SetTextInputArea(window, &area, static_cast<int>(field.caret * unit));

    if (SDL_TextInputActive(window) && textKind == field.kind)
    {
        return true;
    }

    const SDL_PropertiesID properties = SDL_CreateProperties();

    SDL_SetNumberProperty(properties, SDL_PROP_TEXTINPUT_TYPE_NUMBER,
                          field.kind == TextKind::Number ? SDL_TEXTINPUT_TYPE_NUMBER : SDL_TEXTINPUT_TYPE_TEXT);

    // The text as the player types it: names of places and aircraft are no words to put right.
    SDL_SetBooleanProperty(properties, SDL_PROP_TEXTINPUT_AUTOCORRECT_BOOLEAN, false);
    SDL_SetBooleanProperty(properties, SDL_PROP_TEXTINPUT_MULTILINE_BOOLEAN, field.kind == TextKind::Lines);

    const bool started = SDL_StartTextInputWithProperties(window, properties);

    SDL_DestroyProperties(properties);
    textKind = field.kind;

    return started;
}

void Window::stopText()
{
    typedRest.clear();

    if (window_ != nullptr)
    {
        SDL_StopTextInput(static_cast<SDL_Window*>(window_));
    }
}

bool Window::textStarted() const
{
    return window_ != nullptr && SDL_TextInputActive(static_cast<SDL_Window*>(window_));
}

bool Window::screenKeyboard() const
{
    return window_ != nullptr && SDL_ScreenKeyboardShown(static_cast<SDL_Window*>(window_));
}

const char* clipboardText()
{
    static std::string text;
    char* held = SDL_GetClipboardText();

    text = held != nullptr ? withPlainLineEnds(held) : std::string();
    SDL_free(held);

    return text.c_str();
}

bool copyText(const char* text)
{
    return SDL_SetClipboardText(text);
}

bool Window::contextRenewed()
{
    const bool renewed = newContext;

    newContext = false;

    if (renewed && context_ != nullptr)
    {
        context_ = SDL_GL_GetCurrentContext();
    }

    return renewed;
}

bool Window::remakeContext()
{
    if (window_ == nullptr || context_ == nullptr)
    {
        return false;
    }

    // (The attributes the window was made with still stand: the new context is of the same kind.)
    SDL_GL_DestroyContext(static_cast<SDL_GLContext>(context_));
    context_ = SDL_GL_CreateContext(static_cast<SDL_Window*>(window_));

    if (context_ == nullptr)
    {
        return false;
    }

    const SwapInterval interval = swapInterval_;

    swapInterval_ = SwapInterval::Off;
    setSwapInterval(interval);
    newContext = true;

    return true;
}

void Window::close()
{
    typedRest.clear();
    contextRenewed(); // the one to destroy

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

float Window::displayScale() const
{
    const float scale = SDL_GetWindowDisplayScale(static_cast<SDL_Window*>(window_));

    return scale > 0.0f ? scale : 1.0f;
}

WindowEdges Window::safeEdges() const
{
    SDL_Window* const window = static_cast<SDL_Window*>(window_);
    SDL_Rect safe{};
    int wide = 0;
    int high = 0;

    if (!SDL_GetWindowSafeArea(window, &safe) || !SDL_GetWindowSize(window, &wide, &high))
    {
        return {};
    }

    // SDL gives them in the window's units, the pixels are finer by its density.
    const float density = SDL_GetWindowPixelDensity(window);
    const auto pixels = [density](int units) { return units > 0 ? static_cast<float>(units) * density : 0.0f; };

    return {pixels(safe.x), pixels(safe.y), pixels(wide - safe.x - safe.w), pixels(high - safe.y - safe.h)};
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
    case SDL_SCANCODE_AC_BACK:
        return Key::Back;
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

// SDL's scancodes (the USB keyboard's usage codes, by the key's place) as the PC keyboard's scan codes (set 1).
uint16_t pcScanCode(SDL_Scancode scancode)
{
    constexpr uint16_t e = kScanCodeExtended;

    // The letters A..Z.
    static constexpr uint8_t kLetters[26] = {0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17,
                                             0x24, 0x25, 0x26, 0x32, 0x31, 0x18, 0x19, 0x10, 0x13,
                                             0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C};

    if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z)
    {
        return kLetters[scancode - SDL_SCANCODE_A];
    }

    if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_0)
    {
        return static_cast<uint16_t>(0x02 + (scancode - SDL_SCANCODE_1));
    }

    if (scancode >= SDL_SCANCODE_F1 && scancode <= SDL_SCANCODE_F10)
    {
        return static_cast<uint16_t>(0x3B + (scancode - SDL_SCANCODE_F1));
    }

    switch (scancode)
    {
    case SDL_SCANCODE_RETURN:
        return 0x1C;
    case SDL_SCANCODE_ESCAPE:
        return 0x01;
    case SDL_SCANCODE_BACKSPACE:
        return 0x0E;
    case SDL_SCANCODE_TAB:
        return 0x0F;
    case SDL_SCANCODE_SPACE:
        return 0x39;
    case SDL_SCANCODE_MINUS:
        return 0x0C;
    case SDL_SCANCODE_EQUALS:
        return 0x0D;
    case SDL_SCANCODE_LEFTBRACKET:
        return 0x1A;
    case SDL_SCANCODE_RIGHTBRACKET:
        return 0x1B;
    case SDL_SCANCODE_BACKSLASH:
    case SDL_SCANCODE_NONUSHASH:
        return 0x2B;
    case SDL_SCANCODE_SEMICOLON:
        return 0x27;
    case SDL_SCANCODE_APOSTROPHE:
        return 0x28;
    case SDL_SCANCODE_GRAVE:
        return 0x29;
    case SDL_SCANCODE_COMMA:
        return 0x33;
    case SDL_SCANCODE_PERIOD:
        return 0x34;
    case SDL_SCANCODE_SLASH:
        return 0x35;
    case SDL_SCANCODE_CAPSLOCK:
        return 0x3A;
    case SDL_SCANCODE_F11:
        return 0x57;
    case SDL_SCANCODE_F12:
        return 0x58;
    case SDL_SCANCODE_PRINTSCREEN:
        return e | 0x37;
    case SDL_SCANCODE_SCROLLLOCK:
        return 0x46;
    case SDL_SCANCODE_PAUSE:
        return 0x45;
    case SDL_SCANCODE_INSERT:
        return e | 0x52;
    case SDL_SCANCODE_HOME:
        return e | 0x47;
    case SDL_SCANCODE_PAGEUP:
        return e | 0x49;
    case SDL_SCANCODE_DELETE:
        return e | 0x53;
    case SDL_SCANCODE_END:
        return e | 0x4F;
    case SDL_SCANCODE_PAGEDOWN:
        return e | 0x51;
    case SDL_SCANCODE_RIGHT:
        return e | 0x4D;
    case SDL_SCANCODE_LEFT:
        return e | 0x4B;
    case SDL_SCANCODE_DOWN:
        return e | 0x50;
    case SDL_SCANCODE_UP:
        return e | 0x48;
    case SDL_SCANCODE_NUMLOCKCLEAR:
        return e | 0x45;
    case SDL_SCANCODE_KP_DIVIDE:
        return e | 0x35;
    case SDL_SCANCODE_KP_MULTIPLY:
        return 0x37;
    case SDL_SCANCODE_KP_MINUS:
        return 0x4A;
    case SDL_SCANCODE_KP_PLUS:
        return 0x4E;
    case SDL_SCANCODE_KP_ENTER:
        return e | 0x1C;
    case SDL_SCANCODE_KP_1:
        return 0x4F;
    case SDL_SCANCODE_KP_2:
        return 0x50;
    case SDL_SCANCODE_KP_3:
        return 0x51;
    case SDL_SCANCODE_KP_4:
        return 0x4B;
    case SDL_SCANCODE_KP_5:
        return 0x4C;
    case SDL_SCANCODE_KP_6:
        return 0x4D;
    case SDL_SCANCODE_KP_7:
        return 0x47;
    case SDL_SCANCODE_KP_8:
        return 0x48;
    case SDL_SCANCODE_KP_9:
        return 0x49;
    case SDL_SCANCODE_KP_0:
        return 0x52;
    case SDL_SCANCODE_KP_PERIOD:
        return 0x53;
    case SDL_SCANCODE_NONUSBACKSLASH:
        return 0x56;
    case SDL_SCANCODE_APPLICATION:
        return e | 0x5D;
    case SDL_SCANCODE_LCTRL:
        return 0x1D;
    case SDL_SCANCODE_LSHIFT:
        return 0x2A;
    case SDL_SCANCODE_LALT:
        return 0x38;
    case SDL_SCANCODE_LGUI:
        return e | 0x5B;
    case SDL_SCANCODE_RCTRL:
        return e | 0x1D;
    case SDL_SCANCODE_RSHIFT:
        return 0x36;
    case SDL_SCANCODE_RALT:
        return e | 0x38;
    case SDL_SCANCODE_RGUI:
        return e | 0x5C;
    default:
        return 0;
    }
}
} // namespace

void keyLetter(uint16_t scanCode, char (&letter)[16])
{
    letter[0] = '\0';

    for (int i = SDL_SCANCODE_A; i < SDL_SCANCODE_COUNT && scanCode != 0; ++i)
    {
        const SDL_Scancode scancode = static_cast<SDL_Scancode>(i);

        if (pcScanCode(scancode) != scanCode)
        {
            continue;
        }

        const SDL_Keycode key = SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false);

        // The keys that write have their letter as their code; a dead key and the others have none.
        if (key <= 0x20 || key == 0x7F || (key & (SDLK_SCANCODE_MASK | SDLK_EXTENDED_MASK)) != 0)
        {
            return;
        }

        SDL_strlcpy(letter, SDL_GetKeyName(key), sizeof(letter));

        return;
    }
}

AltEnter::Action AltEnter::key(bool pressed, bool repeat, int enter, bool altHeld)
{
    if (enter < 0 || enter > 1)
    {
        return Action::Pass;
    }

    const uint8_t bit = static_cast<uint8_t>(1u << enter);

    if (!pressed)
    {
        if ((swallowed_ & bit) != 0)
        {
            swallowed_ = static_cast<uint8_t>(swallowed_ & ~bit);
            return Action::Swallow;
        }

        return Action::Pass;
    }

    if ((swallowed_ & bit) != 0)
    {
        return Action::Swallow; // its repeats while held
    }

    if (altHeld && !repeat)
    {
        swallowed_ = static_cast<uint8_t>(swallowed_ | bit);
        return Action::Switch;
    }

    return Action::Pass;
}

namespace
{
// The window's pixels per unit of its coordinates (SDL's mouse places are in the window's units, not its pixels).
float pixelDensity(SDL_WindowID id)
{
    SDL_Window* window = SDL_GetWindowFromID(id);
    const float density = window != nullptr ? SDL_GetWindowPixelDensity(window) : 0.0f;

    return density > 0.0f ? density : 1.0f;
}

MouseButton mouseButton(uint8_t button)
{
    switch (button)
    {
    case SDL_BUTTON_LEFT:
        return MouseButton::Left;
    case SDL_BUTTON_MIDDLE:
        return MouseButton::Middle;
    case SDL_BUTTON_RIGHT:
        return MouseButton::Right;
    default:
        return MouseButton::Other;
    }
}

uint8_t mouseButtons(SDL_MouseButtonFlags state)
{
    uint8_t buttons = 0;
    const MouseButton all[] = {MouseButton::Left, MouseButton::Middle, MouseButton::Right};
    const SDL_MouseButtonFlags masks[] = {SDL_BUTTON_LMASK, SDL_BUTTON_MMASK, SDL_BUTTON_RMASK};

    for (size_t i = 0; i < 3; ++i)
    {
        if ((state & masks[i]) != 0)
        {
            buttons = static_cast<uint8_t>(buttons | (1u << static_cast<uint8_t>(all[i])));
        }
    }

    if ((state & ~(SDL_BUTTON_LMASK | SDL_BUTTON_MMASK | SDL_BUTTON_RMASK)) != 0)
    {
        buttons = static_cast<uint8_t>(buttons | (1u << static_cast<uint8_t>(MouseButton::Other)));
    }

    return buttons;
}
} // namespace

namespace
{
bool windowClosing = false; // its close asked for: the quit SDL makes of the last window's close follows
bool programEnds = false;

#if defined(SDL_PLATFORM_APPLE)
constexpr SDL_Keymod kEditModifier = SDL_KMOD_GUI;
#else
constexpr SDL_Keymod kEditModifier = SDL_KMOD_CTRL;
#endif

// The next part of the text typed as an event.
void takeTyped(Event& event)
{
    event = Event{};
    event.type = EventType::Text;

    const size_t length = wholeLetters(typedRest, event.text.size() - 1);

    typedRest.copy(event.text.data(), length);
    typedRest.erase(0, length);
}
} // namespace

bool quitAsked()
{
    return programEnds;
}

bool pollEvent(Event& event)
{
    if (!typedRest.empty())
    {
        takeTyped(event);
        return true;
    }

#if !defined(SDL_PLATFORM_ANDROID)
    waitInBackground();
#endif // on Android what came before (the window left: the flight's pause) is given first, the wait is at the end

    SDL_Event sdlEvent;

    while (SDL_PollEvent(&sdlEvent))
    {
        switch (sdlEvent.type)
        {
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            windowClosing = true;
            break;

        case SDL_EVENT_QUIT:
            programEnds = programEnds || !windowClosing;
            windowClosing = false;
            event = {EventType::Quit, Key::Unknown, 0, false};

            return true;

        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
        {
            const SDL_Scancode scancode = sdlEvent.key.scancode;
            const int enter = scancode == SDL_SCANCODE_RETURN ? 0 : scancode == SDL_SCANCODE_KP_ENTER ? 1 : -1;
            const AltEnter::Action action = altEnter.key(sdlEvent.type == SDL_EVENT_KEY_DOWN, sdlEvent.key.repeat,
                                                         enter, (sdlEvent.key.mod & SDL_KMOD_ALT) != 0);

            if (action == AltEnter::Action::Switch)
            {
                SDL_Window* window = SDL_GetWindowFromID(sdlEvent.key.windowID);

                if (window != nullptr && (SDL_GetWindowFlags(window) & SDL_WINDOW_HIDDEN) == 0)
                {
                    const bool on = (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) == 0;

                    SDL_SetWindowFullscreenMode(window, nullptr);
                    SDL_SetWindowFullscreen(window, on);
                    log(on ? "Alt+Enter: fullscreen" : "Alt+Enter: in a window");
                }
            }

            if (action != AltEnter::Action::Pass)
            {
                break;
            }

            // A field open: Ctrl+C and its like edit its text. Their letting go passes, as every key's.
            if (sdlEvent.type == SDL_EVENT_KEY_DOWN)
            {
                SDL_Window* window = SDL_GetWindowFromID(sdlEvent.key.windowID);
                const EditCommand edit = window != nullptr && SDL_TextInputActive(window)
                                             ? editCommandOf(sdlEvent.key.key, sdlEvent.key.mod, kEditModifier)
                                             : EditCommand::None;

                if (edit != EditCommand::None)
                {
                    event = Event{};
                    event.type = EventType::Edit;
                    event.edit = edit;

                    return true;
                }
            }

#if defined(SDL_PLATFORM_APPLE)
            // A key pressed with Command is one a MacBook has not (keyByCommand), pressed and let go at once, or the
            // system's (Command+H, Command+Q), as one with an Alt on Windows; its own letting go passes: it may have
            // been pressed before.
            if (sdlEvent.type == SDL_EVENT_KEY_DOWN && (sdlEvent.key.mod & SDL_KMOD_GUI) != 0)
            {
                const SDL_Scancode standsFor = keyByCommand(scancode, sdlEvent.key.mod);

                if (standsFor == SDL_SCANCODE_UNKNOWN)
                {
                    break;
                }

                SDL_Event letGo = sdlEvent;

                letGo.type = SDL_EVENT_KEY_UP;
                letGo.key.scancode = standsFor;
                letGo.key.down = false;
                letGo.key.repeat = false;
                SDL_PushEvent(&letGo);
                event = {EventType::KeyDown, keyOf(standsFor), pcScanCode(standsFor), sdlEvent.key.repeat};

                return true;
            }
#endif

            // Keys by their place on the keyboard (scancodes), whatever its layout: as the original reads them.
            event = {sdlEvent.type == SDL_EVENT_KEY_DOWN ? EventType::KeyDown : EventType::KeyUp,
                     keyOf(sdlEvent.key.scancode), pcScanCode(sdlEvent.key.scancode), sdlEvent.key.repeat};

            return true;
        }

        case SDL_EVENT_TEXT_INPUT:
        {
            SDL_Window* window = SDL_GetWindowFromID(sdlEvent.text.windowID);

            if (window == nullptr || !SDL_TextInputActive(window) || sdlEvent.text.text == nullptr ||
                sdlEvent.text.text[0] == '\0')
            {
                break;
            }

            typedRest = sdlEvent.text.text;
            takeTyped(event);

            return true;
        }

        case SDL_EVENT_RENDER_DEVICE_RESET:
            newContext = true; // SDL made it itself: the system had taken the one before
            log("The system took the window's OpenGL context: a new one");
            break;

        case SDL_EVENT_WINDOW_FOCUS_LOST:
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            event = {sdlEvent.type == SDL_EVENT_WINDOW_FOCUS_LOST ? EventType::FocusLost : EventType::FocusGained,
                     Key::Unknown, 0, false};

            return true;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
        {
            if (sdlEvent.button.which == SDL_TOUCH_MOUSEID)
            {
                break; // made by the system of a finger: the finger's own events come
            }

            event = Event{};
            event.type = sdlEvent.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? EventType::MouseDown : EventType::MouseUp;
            event.button = mouseButton(sdlEvent.button.button);

            const float density = pixelDensity(sdlEvent.button.windowID);

            event.x = sdlEvent.button.x * density;
            event.y = sdlEvent.button.y * density;

            return true;
        }

        case SDL_EVENT_MOUSE_MOTION:
        {
            if (sdlEvent.motion.which == SDL_TOUCH_MOUSEID)
            {
                break;
            }

            event = Event{};
            event.type = EventType::MouseMotion;

            const float density = pixelDensity(sdlEvent.motion.windowID);

            event.x = sdlEvent.motion.x * density;
            event.y = sdlEvent.motion.y * density;
            event.dx = sdlEvent.motion.xrel * density;
            event.dy = sdlEvent.motion.yrel * density;
            event.buttons = mouseButtons(sdlEvent.motion.state);

            return true;
        }

        case SDL_EVENT_MOUSE_WHEEL:
        {
            if (sdlEvent.wheel.which == SDL_TOUCH_MOUSEID)
            {
                break;
            }

            event = Event{};
            event.type = EventType::MouseWheel;
            event.wheelTurned = sdlEvent.wheel.direction == SDL_MOUSEWHEEL_FLIPPED;
            event.wheel = event.wheelTurned ? -sdlEvent.wheel.y : sdlEvent.wheel.y;

            const float density = pixelDensity(sdlEvent.wheel.windowID);

            event.x = sdlEvent.wheel.mouse_x * density;
            event.y = sdlEvent.wheel.mouse_y * density;

            return true;
        }

        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_CANCELED:
        case SDL_EVENT_FINGER_MOTION:
        {
            // The finger's place over the window's area (0..1) in the area's pixels.
            int width = 0;
            int height = 0;
            SDL_Window* window = SDL_GetWindowFromID(sdlEvent.tfinger.windowID);

            if (window == nullptr || !SDL_GetWindowSizeInPixels(window, &width, &height))
            {
                break;
            }

            event = Event{};
            event.type = sdlEvent.type == SDL_EVENT_FINGER_DOWN     ? EventType::FingerDown
                         : sdlEvent.type == SDL_EVENT_FINGER_MOTION ? EventType::FingerMotion
                                                                    : EventType::FingerUp;
            event.finger = static_cast<uint64_t>(sdlEvent.tfinger.fingerID);
            event.x = sdlEvent.tfinger.x * static_cast<float>(width);
            event.y = sdlEvent.tfinger.y * static_cast<float>(height);
            event.dx = sdlEvent.tfinger.dx * static_cast<float>(width);
            event.dy = sdlEvent.tfinger.dy * static_cast<float>(height);

            return true;
        }

        default:
            break; // not used yet
        }
    }

    waitInBackground(); // the poll itself may have put the program there

    return false;
}

namespace
{
std::atomic<uint64_t> heldUs{0};
} // namespace

uint64_t milliseconds()
{
    return microseconds() / 1000;
}

uint64_t microseconds()
{
    const uint64_t held = heldUs;

    return held != 0 ? held : SDL_GetTicksNS() / 1000;
}

void holdClock(uint64_t us)
{
    heldUs = us;
}

void sleep(uint32_t ms)
{
    SDL_Delay(ms);
}

void sleepExactly(uint64_t us)
{
    SDL_DelayPrecise(us * 1000);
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

#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
    // Where the person finds them: the settings, the log, the tracks. Without that folder where the system keeps them.
    if (folder.empty() && *sharedFolder() != '\0')
    {
        folder = std::string(sharedFolder()) + application + "/";

        if (!SDL_CreateDirectory(folder.c_str()))
        {
            folder.clear();
            return nullptr;
        }
    }
#endif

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

const char* programFolder()
{
    const char* folder = SDL_GetBasePath();

    if (folder == nullptr)
    {
        return "";
    }

#if defined(SDL_PLATFORM_MACOS)
    // In a bundle SDL gives its Resources: the folder the bundle lies in is what a person sees as the program's.
    static std::string outside;

    outside = folder;

    const size_t bundle = outside.rfind(".app/Contents/");
    const size_t slash = bundle == std::string::npos ? std::string::npos : outside.rfind('/', bundle);

    if (slash != std::string::npos)
    {
        outside.resize(slash + 1);
        return outside.c_str();
    }
#endif

    return folder;
}

const char* sharedFolder()
{
#if defined(SDL_PLATFORM_IOS)
    const char* folder = SDL_GetUserFolder(SDL_FOLDER_DOCUMENTS);

    return folder != nullptr ? folder : "";
#elif defined(SDL_PLATFORM_ANDROID)
    // The app's own folder in the storage a computer sees over the cable: Android/data/<the app>/files.
    static std::string folder;

    if (folder.empty())
    {
        const char* path = SDL_GetAndroidExternalStoragePath();

        folder = path != nullptr ? std::string(path) + "/" : "";
    }

    return folder.c_str();
#else
    return "";
#endif
}

bool listFolder(const char* folder, void (*entry)(void* user, const char* name, bool isFolder), void* user)
{
    struct Given
    {
        void (*entry)(void* user, const char* name, bool isFolder);
        void* user;
    } given{entry, user};

    const auto each = [](void* userdata, const char* in, const char* name) -> SDL_EnumerationResult
    {
        const Given& to = *static_cast<const Given*>(userdata);
        SDL_PathInfo info{};
        const std::string path = std::string(in) + name; // `in` ends with the separator

        to.entry(to.user, name, SDL_GetPathInfo(path.c_str(), &info) && info.type == SDL_PATHTYPE_DIRECTORY);

        return SDL_ENUM_CONTINUE;
    };

    return SDL_EnumerateDirectory(folder, each, &given);
}

bool renameFile(const char* from, const char* to)
{
    return SDL_RenamePath(from, to);
}

bool removeFile(const char* path)
{
    return SDL_RemovePath(path);
}

bool openLogFile(const char* path)
{
    SDL_IOStream* file = SDL_IOFromFile(path, "wb");

    if (file == nullptr)
    {
        keepOnlyTheReason();
        return false;
    }

    stopLog();
    SDL_WriteIO(file, logState.waiting.data(), logState.waiting.size());
    SDL_FlushIO(file);
    logState.waiting.clear();
    logState.file = file;

    return true;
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

#if !defined(_WIN32)
        // The game's files have their names in the case of whoever copied them; Windows finds them so itself.
        const std::string reason = SDL_GetError();
        const std::string there = pathInAnyCase(path);

        if (!there.empty() && there != path)
        {
            stream_ = SDL_IOFromFile(there.c_str(), "rb");
        }

        if (stream_ == nullptr)
        {
            SDL_SetError("%s", reason.c_str());
        }
#endif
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
