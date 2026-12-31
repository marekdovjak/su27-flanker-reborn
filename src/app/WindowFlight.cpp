#include "app/WindowFlight.h"

#include "app/Callsign.h"
#include "app/Capture.h"
#include "app/ControlKeys.h"
#include "app/ControlsFile.h"
#include "app/Display.h"
#include "app/Files.h"
#include "app/Film.h"
#include "app/Flight.h"
#include "app/FlightAudio.h"
#include "app/FlightControls.h"
#include "app/FlightGamepad.h"
#include "app/FlightGraphics.h"
#include "app/FlightNotice.h"
#include "app/FlightPictures.h"
#include "app/FlightTouch.h"
#include "app/FlightVideo.h"
#include "app/FrameTimesFile.h"
#include "app/LoopClock.h"
#include "app/ModernPictures.h"
#include "app/NetGame.h"
#include "app/NumpadByAlt.h"
#include "app/PicturePace.h"
#include "app/Reports.h"
#include "app/Seconds.h"
#include "app/Settings.h"
#include "app/VirtualJoystick.h"
#include "data/MissionSummary.h"
#include "data/TraceKeys.h"
#include "platform/Platform.h"
#include "render/classic/FramePresenter.h"
#include "render/modern/ModernRenderer.h"
#include "render/modern/OverlayLayout.h"
#include "scene/OutsideLook.h"
#include "sim/Keys.h"
#include "sim/World.h"

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reborn::app
{

namespace
{
constexpr int kExitFailed = 1;
constexpr uint64_t kFilmStartUs = 1000000; // the clock at a filmed flight's start
constexpr uint16_t kScanEscape = 0x01;
constexpr uint16_t kScanF12 = 0x58; // F12's place (set 1): the program's key, never the game's
// The report key's place: PrtScn (extended 0x37); Shift+F12 the same where Windows takes PrtScn. Never the game's.
constexpr uint16_t kScanPrintScreen = platform::kScanCodeExtended | 0x37;
constexpr uint16_t kScanLeftShift = 0x2A;
constexpr uint16_t kScanRightShift = 0x36;
constexpr uint16_t kScanCtrl = 0x1D;
constexpr uint16_t kScanRightCtrl = platform::kScanCodeExtended | 0x1D;
constexpr uint16_t kScanQ = 0x10; // with Ctrl the game's own end of the flight
// --press's name of the report key (the window's own, not a key of the trace's names).
constexpr std::string_view kPressReportName = "prtscn";
constexpr std::string_view kPressRenewName = "renew";
// --press's name of the left Alt (the names of the keys give Alt's code, the right Ctrl's in the window) and the code
// that stands for it in the script read: no key of the names has it.
constexpr std::string_view kPressAltName = "leftalt";
constexpr std::string_view kPressAltScript = "0x7f";
constexpr uint8_t kPressAltCode = 0x7F;
constexpr uint16_t kScanLeftAlt = 0x38;
// How long --press holds a key given in seconds without its own time.
constexpr int64_t kPressHeldMs = 30;
// The ground made anew for another relief of the hills while the flight waits at the page of the graphics: this much of
// a picture's time and so many of its larger steps (app.md "The pages over a flight").
constexpr uint64_t kGroundWaitingUs = 6000;
constexpr uint32_t kGroundWaitingSteps = 64;

// The picture's modes F12 cycles, in its order.
enum class Mode : uint8_t
{
    Modern,
    Classic,       // classic flat
    ClassicSmooth, // classic smooth
};

const char* modeName(Mode mode)
{
    return mode == Mode::Modern ? "the modern picture" : mode == Mode::Classic ? "classic flat" : "classic smooth";
}

Mode nextMode(Mode mode)
{
    return mode == Mode::Modern ? Mode::Classic : mode == Mode::Classic ? Mode::ClassicSmooth : Mode::Modern;
}

render::modern::SmoothWay smoothWay(data::SmoothSetting smooth)
{
    return smooth == data::SmoothSetting::Interpolate ? render::modern::SmoothWay::Interpolate
           : smooth == data::SmoothSetting::Predict   ? render::modern::SmoothWay::Predict
                                                      : render::modern::SmoothWay::Off;
}

data::FrameTimesSmooth frameTimesSmooth(render::modern::SmoothWay way)
{
    return way == render::modern::SmoothWay::Interpolate ? data::FrameTimesSmooth::Interpolate
           : way == render::modern::SmoothWay::Predict   ? data::FrameTimesSmooth::Predict
                                                         : data::FrameTimesSmooth::Off;
}

int64_t rounded(double v)
{
    return static_cast<int64_t>(v < 0.0 ? v - 0.5 : v + 0.5);
}

std::string baseName(const std::string& path)
{
    const size_t slash = path.find_last_of("/\\");

    return slash == std::string::npos ? path : path.substr(slash + 1);
}

bool sameName(std::string_view a, std::string_view b)
{
    if (a.size() != b.size())
    {
        return false;
    }

    for (size_t i = 0; i < a.size(); ++i)
    {
        const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; };

        if (lower(a[i]) != lower(b[i]))
        {
            return false;
        }
    }

    return true;
}

// --press: the keys given as the window's, each at the start of a picture (Name@picture[+pictures]: pressed before
// that frame of the flight, let go so many frames later); `prtscn@picture` the report key at that picture's refresh
// (into `reports`, the pictures' numbers), `renew@picture` the graphics made anew as after the system took them
// (`renewals`); false with the reason logged.
// An entry with seconds (Name@<seconds>s[+<seconds>s]) is given by the loop's clock instead of the pictures' numbers:
// before the first frame at or after that moment (into `timed`).
struct TimedPress
{
    int64_t atMs = 0;
    uint8_t code = 0;
    bool pressed = false;
};

// Seconds of a --press entry ("12.5s") in ms; nothing for any other text.
std::optional<int64_t> pressMs(std::string_view text)
{
    if (text.empty() || (text.back() != 's' && text.back() != 'S'))
    {
        return std::nullopt;
    }

    text.remove_suffix(1);

    return secondsToMs(text);
}

bool readPresses(const std::string& given, std::vector<data::ScriptedKey>& presses, std::vector<int64_t>& reports,
                 std::vector<int64_t>& renewals, std::vector<TimedPress>& timed)
{
    // The report key's entries taken out first: the rest is the trace's key script.
    std::string script;

    for (size_t start = 0; start <= given.size();)
    {
        const size_t comma = std::min(given.find(',', start), given.size());
        std::string entry = given.substr(start, comma - start);
        size_t at = entry.find('@');

        if (at != std::string::npos && sameName(std::string_view(entry).substr(0, at), kPressAltName))
        {
            entry.replace(0, at, kPressAltScript);
            at = kPressAltScript.size();
        }

        const bool renewal =
            at != std::string::npos && sameName(std::string_view(entry).substr(0, at), kPressRenewName);

        if (renewal || (at != std::string::npos && sameName(std::string_view(entry).substr(0, at), kPressReportName)))
        {
            const std::string number = entry.substr(
                at + 1, entry.find('+') == std::string::npos ? std::string::npos : entry.find('+') - at - 1);

            if (number.empty() || number.find_first_not_of("0123456789") != std::string::npos || number.size() > 9)
            {
                platform::log(("--press: '" + entry + "' is no prtscn@picture or renew@picture").c_str());
                return false;
            }

            (renewal ? renewals : reports).push_back(std::stoll(number));
        }
        else if (at != std::string::npos && (entry.back() == 's' || entry.back() == 'S'))
        {
            // The key's name read as the script's, at step 0; the moments here.
            const std::string_view times = std::string_view(entry).substr(at + 1);
            const size_t plus = times.find('+');
            const std::optional<int64_t> from = pressMs(times.substr(0, plus));
            const std::optional<int64_t> held =
                plus == std::string_view::npos ? std::optional<int64_t>(kPressHeldMs) : pressMs(times.substr(plus + 1));
            std::array<data::ScriptedKey, 4> key{};
            size_t badAt = 0;

            if (!from || !held || !data::parseKeyScript(entry.substr(0, at) + "@0", key, badAt))
            {
                platform::log(("--press: '" + entry + "' is no key Name@<seconds>s[+<seconds>s]").c_str());
                return false;
            }

            timed.push_back({*from, key[0].code, true});
            timed.push_back({*from + *held, key[0].code, false});
        }
        else if (!entry.empty())
        {
            script += (script.empty() ? "" : ",") + entry;
        }

        start = comma + 1;
    }

    std::stable_sort(timed.begin(), timed.end(),
                     [](const TimedPress& x, const TimedPress& y) { return x.atMs < y.atMs; });

    if (script.empty())
    {
        return true;
    }

    presses.resize(2 * (script.size() / 3 + 1));

    size_t badAt = 0;
    const std::optional<size_t> count = data::parseKeyScript(script, presses, badAt);

    if (!count)
    {
        platform::log(("--press: '" + script + "' is no key Name@picture[+pictures] (at character " +
                       std::to_string(badAt + 1) + ")")
                          .c_str());

        return false;
    }

    presses.resize(*count);

    return true;
}

// --mouse: the mouse's and the fingers' gestures given as the window's, each before a frame (kind@picture[=values]:
// drag=dx/dy a drag with the left button, wheel=notches, swipe=dx/dy a finger's drag, pinch=percent two fingers apart
// by that percent of their distance, reset the middle button, click=dx/dy the mouse moved there and its left button
// clicked, touch=control[/dx/dy][+pictures] a finger at a touch control, into `touches`); false with the reason logged.
struct MouseEntry
{
    enum class Kind : uint8_t
    {
        Drag,
        Wheel,
        Swipe,
        Pinch,
        Reset,
        Click
    };
    Kind kind = Kind::Drag;
    int64_t picture = 0;
    int32_t a = 0;
    int32_t b = 0;
};

bool readMouse(const std::string& given, std::vector<MouseEntry>& entries, std::vector<TouchEntry>& touches)
{
    const auto number = [](const std::string& text, int32_t& out)
    {
        if (text.empty() || text.size() > 7 || text.find_first_not_of("-0123456789") != std::string::npos ||
            text.find('-', 1) != std::string::npos || text == "-")
        {
            return false;
        }

        out = static_cast<int32_t>(std::stol(text));

        return true;
    };

    for (size_t start = 0; start < given.size();)
    {
        const size_t comma = std::min(given.find(',', start), given.size());
        const std::string entry = given.substr(start, comma - start);

        start = comma + 1;

        const size_t at = entry.find('@');
        const size_t equals = entry.find('=');
        const std::string kind = entry.substr(0, at);
        const std::string picture =
            at == std::string::npos
                ? std::string()
                : entry.substr(at + 1, equals == std::string::npos ? std::string::npos : equals - at - 1);
        const std::string values = equals == std::string::npos ? std::string() : entry.substr(equals + 1);
        MouseEntry made;
        int32_t frame = 0;
        bool ok = at != std::string::npos && number(picture, frame) && frame >= 0;

        made.picture = frame;

        const size_t slash = values.find('/');

        const auto pair = [&]()
        {
            return slash != std::string::npos && number(values.substr(0, slash), made.a) &&
                   number(values.substr(slash + 1), made.b);
        };

        if (ok && sameName(kind, "touch"))
        {
            TouchEntry touch;

            touch.picture = frame;

            if (readTouchEntry(values, touch))
            {
                touches.push_back(touch);
                continue;
            }

            ok = false;
        }
        else if (ok && sameName(kind, "drag"))
        {
            made.kind = MouseEntry::Kind::Drag;
            ok = pair();
        }
        else if (ok && sameName(kind, "swipe"))
        {
            made.kind = MouseEntry::Kind::Swipe;
            ok = pair();
        }
        else if (ok && sameName(kind, "wheel"))
        {
            made.kind = MouseEntry::Kind::Wheel;
            ok = number(values, made.a);
        }
        else if (ok && sameName(kind, "pinch"))
        {
            made.kind = MouseEntry::Kind::Pinch;
            ok = number(values, made.a) && made.a > 0;
        }
        else if (ok && sameName(kind, "click"))
        {
            made.kind = MouseEntry::Kind::Click;
            ok = pair();
        }
        else if (ok && sameName(kind, "reset"))
        {
            made.kind = MouseEntry::Kind::Reset;
            ok = values.empty();
        }
        else
        {
            ok = false;
        }

        if (!ok)
        {
            platform::log(("--mouse: '" + entry +
                           "' is no drag@picture=dx/dy, wheel@picture=notches, swipe@picture=dx/dy, "
                           "pinch@picture=percent, click@picture=dx/dy, reset@picture or "
                           "touch@picture=control[/dx/dy][+pictures]")
                              .c_str());

            return false;
        }

        entries.push_back(made);
    }

    std::stable_sort(entries.begin(), entries.end(),
                     [](const MouseEntry& x, const MouseEntry& y) { return x.picture < y.picture; });

    return true;
}

// The events a --mouse entry gives, as the window would (places about the middle of a window of the size given).
std::vector<platform::Event> mouseEvents(const MouseEntry& entry, int32_t width, int32_t height)
{
    std::vector<platform::Event> events;
    const float cx = static_cast<float>(width) / 2.0f;
    const float cy = static_cast<float>(height) / 2.0f;

    const auto add = [&](platform::EventType type, float x, float y)
    {
        platform::Event e;

        e.type = type;
        e.x = x;
        e.y = y;
        events.push_back(e);

        return &events.back();
    };

    const float a = static_cast<float>(entry.a);
    const float b = static_cast<float>(entry.b);

    switch (entry.kind)
    {
    case MouseEntry::Kind::Drag:
    {
        add(platform::EventType::MouseDown, cx, cy)->button = platform::MouseButton::Left;

        platform::Event* motion = add(platform::EventType::MouseMotion, cx + a, cy + b);

        motion->dx = a;
        motion->dy = b;
        motion->buttons = 1u << static_cast<uint8_t>(platform::MouseButton::Left);
        add(platform::EventType::MouseUp, cx + a, cy + b)->button = platform::MouseButton::Left;

        break;
    }

    case MouseEntry::Kind::Wheel:
        add(platform::EventType::MouseWheel, cx, cy)->wheel = a;
        break;

    case MouseEntry::Kind::Swipe:
    {
        add(platform::EventType::FingerDown, cx, cy)->finger = 1;

        platform::Event* motion = add(platform::EventType::FingerMotion, cx + a, cy + b);

        motion->finger = 1;
        motion->dx = a;
        motion->dy = b;
        add(platform::EventType::FingerUp, cx + a, cy + b)->finger = 1;

        break;
    }

    case MouseEntry::Kind::Pinch:
    {
        const float apart = static_cast<float>(height) / 8.0f;

        add(platform::EventType::FingerDown, cx - apart / 2.0f, cy)->finger = 1;
        add(platform::EventType::FingerDown, cx + apart / 2.0f, cy)->finger = 2;

        const float x = cx - apart / 2.0f + apart * a / 100.0f;
        platform::Event* motion = add(platform::EventType::FingerMotion, x, cy);

        motion->finger = 2;
        motion->dx = x - (cx + apart / 2.0f);
        add(platform::EventType::FingerUp, x, cy)->finger = 2;
        add(platform::EventType::FingerUp, cx - apart / 2.0f, cy)->finger = 1;

        break;
    }

    case MouseEntry::Kind::Reset:
        add(platform::EventType::MouseDown, cx, cy)->button = platform::MouseButton::Middle;
        add(platform::EventType::MouseUp, cx, cy)->button = platform::MouseButton::Middle;
        break;

    case MouseEntry::Kind::Click:
    {
        platform::Event* motion = add(platform::EventType::MouseMotion, cx + a, cy + b);

        motion->dx = a;
        motion->dy = b;
        add(platform::EventType::MouseDown, cx + a, cy + b)->button = platform::MouseButton::Left;
        add(platform::EventType::MouseUp, cx + a, cy + b)->button = platform::MouseButton::Left;

        break;
    }
    }

    return events;
}

// The window's picture as drawn (the bound framebuffer, the bottom row first) read back; empty when it cannot be.
std::vector<uint8_t> readWindowPicture(const render::gl::Functions& f, int32_t width, int32_t height)
{
    std::vector<uint8_t> rgba(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);

    if (width <= 0 || height <= 0)
    {
        return {};
    }

    while (f.getError() != render::gl::kNoError)
    {
    }

    f.pixelStorei(render::gl::kPackAlignment, 4);
    f.readPixels(0, 0, width, height, render::gl::kRgba, render::gl::kUnsignedByte, rgba.data());

    if (f.getError() != render::gl::kNoError)
    {
        return {};
    }

    return rgba;
}
} // namespace

namespace
{
// While the host is waited for in the menu's window: false once the person closed it, pressed Escape or
// clicked or touched it.
bool readDevices(const std::string& script, std::vector<DeviceEntry>& entries)
{
    std::string wrong;

    if (!readDeviceScript(script, entries, wrong))
    {
        platform::log(("--device-script: '" + wrong +
                       "' is no button1@picture[+pictures], hat1-up@picture[+pictures] or "
                       "axis1@picture=percent[+pictures] of a joystick with 16 buttons, a hat and 4 axes")
                          .c_str());

        return false;
    }

    return true;
}

bool stillWaits()
{
    platform::Event event;

    while (platform::pollEvent(event))
    {
        if (event.type == platform::EventType::Quit || event.type == platform::EventType::MouseDown ||
            event.type == platform::EventType::FingerDown ||
            (event.type == platform::EventType::KeyDown &&
             (event.key == platform::Key::Escape || event.key == platform::Key::Back)))
        {
            return false;
        }
    }

    return true;
}
} // namespace

platform::WindowSettings flightWindow(const Options& options, const data::ProgramSettings& settings)
{
    platform::WindowSettings window;

    window.context = options.glEs2 ? platform::GlContext::Es2 : platform::GlContext::Core33;
    window.samples = static_cast<int32_t>(settings.antialiasing);
    window.fullscreen = settings.fullscreen;
    window.hidden = options.hiddenWindow;

    if (options.windowWidth != 0 && options.video.empty()) // the video's pictures are drawn off the window
    {
        window.width = options.windowWidth;
        window.height = options.windowHeight;
    }

    // The display clock waits for nothing.
    window.swapInterval = options.displayClock != 0                   ? platform::SwapInterval::Off
                          : settings.swap == data::SwapSetting::Off   ? platform::SwapInterval::Off
                          : settings.swap == data::SwapSetting::Vsync ? platform::SwapInterval::Vsync
                                                                      : platform::SwapInterval::Adaptive;

    return window;
}

int runWindowFlight(const Options& options, Display* shared, FlightNews* news)
{
    // The next flight of the same start opens the joystick of its own (app.md "The start").
    struct Joysticks
    {
        ~Joysticks()
        {
            platform::stopJoysticks();
        }
    } joysticks;

    FlightFiles files(options);
    sim::FlightSetup setup;
    std::vector<data::ScriptedKey> presses;
    std::vector<int64_t> pressedReports;  // --press's report key: the pictures' numbers
    std::vector<int64_t> renewals;        // --press's `renew`, the same
    std::vector<TimedPress> timedPresses; // --press's keys given in seconds
    std::string capture;
    std::vector<MouseEntry> mouseScript; // --mouse
    std::vector<TouchEntry> touchScript; // its fingers at the touch controls
    std::vector<GamepadEntry> gamepadScript;
    std::vector<DeviceEntry> deviceScript;

    if (!readFlightFiles(options, files, setup) ||
        !readPresses(options.press, presses, pressedReports, renewals, timedPresses) ||
        !readMouse(options.mouse, mouseScript, touchScript) ||
        !readGamepadScript(options.gamepadScript, gamepadScript) || !readDevices(options.deviceScript, deviceScript) ||
        !capturePath(options, capture))
    {
        return kExitFailed;
    }

    data::ProgramSettings settings = loadSettings(options); // the page of the graphics changes them in the flight

    // The flight written as a track (app.md "The settings"): --record's file, else with the settings' record a
    // mission's into the user's folder's tracks (one the host sent has no file's name).
    std::string trackPath = options.record;
    const bool network = options.hosts || !options.join.empty();

    if (trackPath.empty() && settings.record && (!options.mission.empty() || network) &&
        !trackPathFor(options, options.join.empty() ? std::string_view(files.path) : "joined", trackPath))
    {
        return kExitFailed;
    }

    if (!trackPath.empty() && !openFlightTrack(trackPath, files, setup))
    {
        return kExitFailed;
    }

    // Without a flight (no host answers, the mission is damaged) no empty recording is left.
    struct TrackOfNone
    {
        TrackFile& track;
        bool began = false;

        ~TrackOfNone()
        {
            if (!began)
            {
                track.drop();
            }
        }
    } trackOfNone{files.track};

    // The keys the window gives go into the trace's scripted controls: its head is written at the end.
    if (!options.trace.empty())
    {
        setup.traceHead = &files.traceHead;
    }

    // The debriefing, as the original leaves its debrf.tmp after every flight.
    setup.debriefing = &files.debriefing;
    setup.notes = news != nullptr ? news->notes : nullptr;

    // The joysticks (app.md "The joystick", controls.md): every one connected, unless the flight is scripted (a script
    // is the pilot: --keys, --controls-from, --press, --joystick), the window hidden (the tests') or the setting says
    // off; the calibration --joystick-calibration's, else the user's folder's joywin.ini, else the default one.
    const bool scripted = !options.keys.empty() || !options.controlsFrom.empty() || !options.press.empty() ||
                          !options.joystick.empty() || !options.mouse.empty() || !options.gamepadScript.empty() ||
                          !options.deviceScript.empty();

    // The player's assignments, and the devices they are for: the platform's, or --device-script's one.
    data::Controls controls;

    loadControls(options, controls);

    FlightControls flightControls(controls, usualAxes(settings));
    Devices devices;
    bool devicesRead = false;

    const auto devicesNow = [&](int64_t picture, data::DeviceState& given) -> std::span<const data::DeviceState>
    {
        if (!deviceScript.empty())
        {
            given = scriptedDevice(deviceScript, picture);
            return {&given, 1};
        }

        return devicesRead ? devices.read() : std::span<const data::DeviceState>();
    };

    // A gamepad (gamepad.md): read as one beside the joysticks, unless the setting has it a joystick like any other.
    bool gamepadRead = false;

    // The mirrors: --mirrors' (readFlightFiles), else the settings'.
    if (options.mirrors.empty())
    {
        setup.mirrors = settings.mirrors == data::MirrorsSetting::Off    ? sim::MirrorsUse::Off
                        : settings.mirrors == data::MirrorsSetting::Game ? sim::MirrorsUse::Game
                                                                         : sim::MirrorsUse::On;
    }

    if (options.sideMarks.empty())
    {
        setup.sideColours = settings.sideMarks == data::SideMarksSetting::Colours;
    }

    // (The original's bugs fixed: --corrections' alone (readFlightFiles); the menu gives its flights the settings' so.
    // A track has its own.)
    setup.joystickUse = settings.joystick == data::JoystickSetting::Off    ? sim::JoystickUse::Off
                        : settings.joystick == data::JoystickSetting::Game ? sim::JoystickUse::Game
                                                                           : sim::JoystickUse::On;

    if (settings.joystick != data::JoystickSetting::Off && !scripted && !options.hiddenWindow && options.frames != 0)
    {
        const bool gamepads = settings.gamepad == data::GamepadSetting::On;

        devicesRead = platform::startJoysticks(gamepads);
        gamepadRead = devicesRead && gamepads;

        if (!devicesRead)
        {
            platform::log((std::string("No joystick: ") + platform::lastError()).c_str());
        }
    }

    const auto logDevices = [&flightControls]()
    {
        for (const std::string& line : flightControls.takeNews())
        {
            platform::log(line.c_str());
        }
    };

    {
        // The axes the flight begins with; no function is asked for yet.
        ControlKeys nobody(controls, [](uint16_t, bool, bool) {});
        data::DeviceState given;

        flightControls.refresh(devicesNow(0, given), 0, false, true, nobody);
        logDevices();

        // A real joystick's stick; a gamepad's assigned one lies over the pad's virtual joystick (below).
        if (flightControls.stick())
        {
            setup.windowJoystick = flightControls.device();
            setup.windowJoystickStart = flightControls.reading();
        }

        std::string user;

        if (flightControls.anyAxis() && deviceScript.empty() && options.joystickCalibration.empty() &&
            userFolder(options, user))
        {
            std::string error;
            const std::string path = pathIn(user, data::kJoystickCalibrationName);

            if (readWholeFile(path, files.joystickCalibration, error))
            {
                files.joystickCalibrationPath = path;
                setup.joystickCalibrationPath = files.joystickCalibrationPath;
                setup.joystickCalibration = files.joystickCalibration;
                platform::log(("The joystick's calibration: " + path).c_str());
            }
        }
    }

    // A network game: a player who joins waits for the host's mission here (for its objects once the world is loaded).
    NetGame netGame;
    const NetGame::GoOn goOn = shared != nullptr ? &stillWaits : nullptr;

    if (network)
    {
        std::vector<uint8_t> own;

        if (!options.join.empty())
        {
            own.swap(files.bytes);
            setup.file = {};
        }

        if (!netGame.open(options, std::move(own)) || (netGame.joins() && !netGame.waitForMission(goOn)))
        {
            return netGame.givenUp() ? 0 : kExitFailed;
        }

        setup.network = &netGame.session();
        setup.joined = netGame.joins() ? &netGame.session().mission() : nullptr;
        setup.callsign = playerCallsign(options.callsign, settings);

        if (options.hosts)
        {
            const data::MissionSummary summary = data::summariseMission(files.bytes, data::MissionFileKind::Mission);

            if (summary.joinable)
            {
                // A mission without a title goes by its file's name, as in the menu's list.
                std::string_view title = summary.title();

                if (title.empty())
                {
                    title = options.mission;
                    title = title.substr(title.find_last_of("/\\") + 1); // (nothing found: + 1 is 0)
                    title = title.substr(0, title.rfind('.'));
                }

                netGame.tell(title, summary.against(), setup.callsign);
            }
        }
    }
    else if (int32_t player = 0; !options.play.empty() && isNetworkTrack(files, player))
    {
        netGame.play(player);
        setup.network = &netGame.session();
    }

    // Words over the picture: who is there, told to the host; when the player's flight comes (below, once loaded).
    FlightNotice notice;

    if (options.hosts)
    {
        notice.startHost(netGame.session(), options.hiddenWindow);
    }

    const bool inAir = setup.joined != nullptr ? startsInAir(setup.joined->group) : playerStartsInAir(files.bytes);

    // The controls for fingers (touch.md): a joystick of their own under a real one's readings.
    FlightTouch touch;
    const sim::JoystickDevice realJoystick = setup.windowJoystick;

    if (touchWanted(options, settings, scripted))
    {
        const bool flies = options.play.empty();

        touch.start(flies, inAir, options.hiddenWindow, std::move(touchScript));

        if (flies && options.joystick.empty() && options.controlsFrom.empty())
        {
            setup.windowJoystickStart = touch.reading(&flightControls.reading(), flightControls.device());
            setup.windowJoystick = virtualJoystick();
            setup.joystickUse = sim::JoystickUse::On;
        }
    }
    else if (!touchScript.empty())
    {
        platform::log("--mouse: touch@ needs --touch on");
        return kExitFailed;
    }

    // The gamepad moves the touch controls' virtual joystick, or one of its own when it is there at the start and no
    // joystick is.
    FlightGamepad gamepad;

    // Axes without a stick (pedals, a throttle's lever): the virtual joystick has the stick, for the keys.
    const bool loneAxes =
        flightControls.anyAxis() && !realJoystick.present && !touch.on() && setup.joystickUse == sim::JoystickUse::On;

    if (gamepadRead || !gamepadScript.empty() || loneAxes)
    {
        const bool flies = options.play.empty();

        gamepad.setAssigned(flightControls.padButtons(), flightControls.padAxes());
        gamepad.start(flies, inAir, std::move(gamepadScript), touch.on() ? &touch.stick() : nullptr);

        if (flies && !touch.on() && (gamepad.connected() || loneAxes) && !realJoystick.present &&
            options.joystick.empty() && options.controlsFrom.empty())
        {
            gamepad.flyAlone();
            setup.windowJoystickStart = gamepad.reading(&flightControls.reading(), flightControls.device());
            setup.windowJoystick = virtualJoystick();
            setup.joystickUse = sim::JoystickUse::On;
        }
    }

    // The pages over the picture (app.md "The pages over a flight"): the flight waits while one is open,
    // but not the players of a network game, nor a run of so many frames without a script that closes it.
    const bool waitsForPage = !network && (options.frames < 0 || !options.graphicsScript.empty());
    FlightGraphics graphics(options, touch.on(), waitsForPage);

    if (!platform::touchDevice())
    {
        graphics.setControls(&controls, usualAxes(settings));
    }

    const bool joystickAsGame = settings.joystick == data::JoystickSetting::Game; // until the next flight

    if (!graphics.readScript())
    {
        return kExitFailed;
    }

    const std::string flightName = baseName(files.path);
    FlightPictures pictures("", files.writer, flightName, files.files, files.host);
    Mode mode = settings.renderer == data::RendererSetting::Classic         ? Mode::Classic
                : settings.renderer == data::RendererSetting::ClassicSmooth ? Mode::ClassicSmooth
                                                                            : Mode::Modern;

    pictures.drawEveryPicture(mode == Mode::Classic);

    if (!pictures.drawSmooth(mode == Mode::ClassicSmooth))
    {
        platform::log(std::string(pictures.error()).c_str());
        return kExitFailed;
    }

    setup.pictures = &pictures;

    sim::FlightRun run(files.files, setup, files.host);

    // The others are told of the end while the world is still here.
    struct Leaving
    {
        NetGame& game;

        ~Leaving()
        {
            game.close();
        }
    } leaving{netGame};

    if (!run.open())
    {
        run.finish();
        return kExitFailed;
    }

    if (!options.mission.empty() && !options.hosts && !netGame.joins())
    {
        notice.startMission(run.world(), options.hiddenWindow);
    }

    if (netGame.joins() && !netGame.waitForFlight(goOn))
    {
        run.finish();
        return netGame.givenUp() ? 0 : kExitFailed;
    }

    trackOfNone.began = true;

    if (news != nullptr)
    {
        news->began = true;
    }

    if (touch.on())
    {
        platform::log("The touch controls are on");
    }

    if (gamepad.connected() && options.play.empty())
    {
        platform::log(run.joystickReads() ? "The gamepad flies the aircraft"
                                          : "The gamepad flies the aircraft by the keyboard's keys");
    }

    if (realJoystick.present)
    {
        platform::log(run.joystickReads() ? "The joystick flies the aircraft (Ctrl+C centres it)"
                                          : "The joystick does not fly the aircraft (the setting joystick, su27.ini)");
    }

    if (!pictures.error().empty())
    {
        platform::log(pictures.error().c_str());
        return kExitFailed;
    }

    // --frames 0: the flight loaded, no window, no frame.
    Display own;
    Display& display = shared != nullptr ? *shared : own;

    // The modern renderer keeps its backdrop's corners (about 100 KB): on the heap.
    const std::unique_ptr<render::modern::ModernRenderer> modernMade_ =
        std::make_unique<render::modern::ModernRenderer>();
    render::modern::ModernRenderer& modern = *modernMade_;
    GpuTimer gpuTimer;
    FrameTimesFile frameTimes;
    bool modernMade = false;

    // What the flight makes in GL, given back however it ends: the menu's window goes on after it.
    struct Made
    {
        Display& display;
        bool keepsWindow;
        render::modern::ModernRenderer& modern;
        GpuTimer& gpuTimer;
        FlightTouch& touch;
        FlightNotice& notice;
        FlightGraphics& graphics;
        bool there = true;

        void giveBack()
        {
            if (!there)
            {
                return;
            }

            there = false;
            gpuTimer.destroy();
            touch.destroyPainter();
            notice.destroyPainter();
            graphics.dropGl();
            modern.destroy();

            if (keepsWindow)
            {
                display.dropRenderers();
            }
            else
            {
                display.close();
            }
        }

        ~Made()
        {
            giveBack();
        }
    } made{display, shared != nullptr, modern, gpuTimer, touch, notice, graphics};

    const uint32_t displayClock = options.displayClock;

    // The renderers in the window's context, from what the flight holds; false logged.
    const auto makePictures = [&]()
    {
        std::array<char, 1024> glLog{};

        if (!modern.create(display.gl, glLog.data(), glLog.size()))
        {
            platform::log((std::string("The modern renderer cannot be made: ") + glLog.data()).c_str());
            return false;
        }

        if (!display.makeSmooth() || (touch.on() && !touch.makePainter(display.gl)) ||
            (notice.on() && !notice.makePainter(display.gl)) || !graphics.makeGl(display.gl))
        {
            return false;
        }

        setUpModern(modern, pictures, settings, gathersDraws(options));
        modern.setSmooth(smoothWay(settings.smooth));
        modern.setDepthBits(display.window.depthBits());
        modern.setClock(&platform::microseconds); // the parts' times (the frame times' build_us)
        modern.setStencilBits(display.window.stencilBits());
        display.presenter.setPicture(pictures.frame(), FlightPictures::kWidth, FlightPictures::kHeight);
        display.presenter.setPalette(pictures.palette());

        return true;
    };

    if (options.frames != 0)
    {
        platform::WindowSettings window = flightWindow(options, settings);
        const std::string title = "Su-27 Flanker Reborn " REBORN_VERSION ": " + flightName;

        window.title = title.c_str();
        window.functionKeys = {"Cockpit", "Outside", "Tower",  "Ground", "Weapon", "Chase",
                               "Chase W", "Ships",   "Target", "Map",    "Clock",  "Picture"};

        if (!(shared != nullptr ? display.takeOver(window, true) : display.open(window, true)))
        {
            return kExitFailed;
        }

        if (!makePictures())
        {
            return kExitFailed;
        }

        modernMade = true;

        if (!options.frameTimes.empty())
        {
            gpuTimer.create(display.gl);

            data::FrameTimesHead head;
            const std::string writer = files.writer;

            head.writer = writer;
            head.displayMilliHz = display.window.refreshMilliHz();
            head.displayClockHz = displayClock;

            if (!frameTimes.open(options.frameTimes, head))
            {
                return kExitFailed;
            }
        }

        const uint32_t milliHz = display.window.refreshMilliHz();
        int32_t pixelsWide = 0;
        int32_t pixelsHigh = 0;

        display.window.pixelSize(pixelsWide, pixelsHigh);
        platform::log(
            (std::string("The picture: ") + modeName(mode) + "; the display " +
             (milliHz != 0 ? std::to_string(milliHz / 1000) + "." + std::to_string(milliHz % 1000 / 100) + " Hz"
                           : std::string("of an unknown rate")) +
             (displayClock != 0 ? ", the loop's clock " + std::to_string(displayClock) + " Hz" : "") +
             (options.irregularRefreshes >= 0
                  ? " at irregular refreshes (seed " + std::to_string(options.irregularRefreshes) + ")"
                  : "") +
             ", " + std::to_string(display.window.samples()) + " samples, " + std::to_string(pixelsWide) + " x " +
             std::to_string(pixelsHigh) + " pixels; smooth motion " +
             std::string(data::smoothSettingName(settings.smooth)) +
             (settings.frameLimit != 0 && displayClock == 0
                  ? "; at most " + std::to_string(settings.frameLimit) + " pictures a second"
                  : ""))
                .c_str());
    }

    // The loop, at every refresh of the display: the events; the next simulation frame when it is due (paced as the
    // original: FrameClock::pace at its start, present at its end; at most 32 a second); the picture of the mode
    // shown from the latest frame; the swap. The window left pauses the flight (not with --frames: a test's run must
    // not hang on where the keyboard is).
    sim::World& world = run.world();
    sim::FrameClock& clock = world.frameClock;

    // The sound (app.md "The sound"): it reads the world after each frame and never writes it.
    FlightAudio sound;

    if (options.frames != 0)
    {
        sound.start(options, settings, files.files, world);
    }

    // --video: the refreshes' pictures and the sound into files (app.md "The flight's video").
    FlightVideo video;
    std::vector<uint8_t> videoPicture;

    if (!video.open(options))
    {
        return kExitFailed;
    }

    // The pages over the flight are there but in a video, whose flight nobody watches; a script's are filmed with it.
    const bool filmed = video.isOpen() && !options.graphicsScript.empty();
    const bool hasPages = !video.isOpen() || filmed;
    std::optional<Mode> filmedMode; // of the film's last picture

    struct ClockHeld
    {
        ~ClockHeld()
        {
            platform::holdClock(0);
        }
    } clockHeld;

    // (The players of a network game share the time: it goes on.)
    const bool pauseWhenLeft = options.frames < 0 && !video.isOpen() && !network;

    // The classic pictures' size in the window (the setting classic-size).
    const render::classic::PictureFit classicFit = settings.classicSize == data::ClassicSizeSetting::Whole
                                                       ? render::classic::PictureFit::Whole
                                                       : render::classic::PictureFit::Fill;

    // Classic smooth's picture shown (render-classic.md "Classic smooth: the picture drawn"): a new one taken at the
    // refresh after it was made, drawn by GL into the smooth renderer's target (once each), or its 8-bit frame
    // through the presenter; a picture of fewer than 6 calls keeps what is shown, as the original's present does.
    bool smoothOnFrame = false;
    uint32_t smoothSeen = 0;
    uint32_t smoothDrawn = 0;

    const auto showSmooth = [&](bool force)
    {
        const uint32_t version = pictures.smoothVersion();

        if (version == 0 || (version == smoothSeen && !force))
        {
            return;
        }

        smoothSeen = version;

        switch (pictures.smoothShown())
        {
        case render::classic::FlightPictures::SmoothShown::Gl:
            if (version != smoothDrawn && pictures.smoothPicture() != nullptr)
            {
                display.smooth.draw(*pictures.smoothPicture());
                smoothDrawn = version;
            }

            smoothOnFrame = false;
            break;

        case render::classic::FlightPictures::SmoothShown::Frame:
            display.presenter.setPicture(pictures.smoothFrame(), FlightPictures::kWidth, FlightPictures::kHeight);
            display.presenter.setPalette(pictures.palette());
            smoothOnFrame = true;
            break;

        case render::classic::FlightPictures::SmoothShown::Kept:
        case render::classic::FlightPictures::SmoothShown::None:
            break;
        }
    };

    bool joystickMoved = false;    // by a hand, since the last frame
    bool cellsLeftOutTold = false; // the snapshot's room for the changed cells was passed: logged once
    sim::WindowKeys windowKeys;
    NumpadByAlt numpad;          // the numpad's keys by the others (app.md "Without a numpad")
    sim::WindowKeys pastAltKeys; // what it gives past the window's rule of the Alts: never told of one
    std::vector<uint8_t> keys;   // the window's codes for the next frame
    size_t nextPress = 0;
    size_t nextTimed = 0;
    int64_t frames = 0;
    uint64_t refreshes = 0;
    uint32_t switches = 0;      // F12 pressed, not taken yet
    uint32_t reportsWanted = 0; // the report key pressed, not taken yet
    bool shiftHeld[2] = {false, false};
    size_t nextReport = 0;
    size_t nextRenewal = 0;
    Reports reports;
    std::string reportFolder;
    const std::string flightStem = flightName.substr(0, flightName.find_last_of('.'));
    uint64_t switched = 0;  // F12's switches taken
    uint64_t missedAll = 0; // refreshes missed
    bool running = options.frames != 0;
    bool first = true;

    // Set where something failed, right after its reason was logged: the first reason is kept for the flight's last
    // line, which a box without a console and the menu's message show (app.md "The start").
    struct Failed
    {
        bool is = false;
        std::string why;

        Failed& operator=(bool on)
        {
            if (on && !is)
            {
                why = platform::lastLogLine();
            }

            is = is || on;

            return *this;
        }

        explicit operator bool() const
        {
            return is;
        }
    } failed;

    bool windowLeft = false;

    // The next modern picture of the world is drawn with its whole ground (app.md "A flight in the window"): a flight's
    // first, and the first after the graphics were made anew. Not on a tablet or a phone, where it takes too long.
    bool wholeGround = !platform::touchDevice();
    std::array<uint8_t, 2> codes{};

    // The loop's clock (app/LoopClock.h): it stands while the flight waits for the page of the graphics.
    LoopClock loopClock(&platform::microseconds, displayClock, options.irregularRefreshes);
    const uint64_t startUs = loopClock.startUs();
    uint64_t latestFrameUs = startUs; // the loop's clock when the latest frame ran

    // The loop's clock at the moment the latest frame stands for: when it was due (the pacing's), so the simulation's
    // time of the frame and the loop's clock since that moment give the picture's moment (the smooth motion's).
    uint64_t latestDueUs = startUs;
    const scene::FrameSnapshot* shown = nullptr; // what the modern picture is drawn from (from the first frame)
    uint64_t lastSwapUs = 0;

    const auto giveKey = [&](uint16_t place, bool pressed, bool pastAlt = false)
    {
        sim::WindowKeys& window = pastAlt ? pastAltKeys : windowKeys;
        const size_t count = pressed ? window.pressed(place, codes) : window.released(place, codes);

        keys.insert(keys.end(), codes.begin(), codes.begin() + static_cast<std::ptrdiff_t>(count));
    };

    // The outside view by the mouse and touch (scene.md "The outside view by the mouse and touch"): the gestures move
    // the look's target while the outside view is shown and the mode's setting is on (the modern picture's, classic
    // flat's); the views take the target at each frame (classic flat follows the frames), the modern picture the look
    // eased at each refresh. Nothing of it reaches the simulation.
    scene::OutsideLookControl look;

    look.setSettings(scene::outsideLookSettings(settings));

    // The numpad's own steps in the modern picture: the camera shown follows them evenly at each refresh, and a key
    // held is given again at the frames, not by the keyboard's repeat (scene.md "The numpad's steps followed").
    scene::OutsideFollow follow;

    follow.setEaseMs(settings.outsideEase);

    scene::CameraKeysHeld cameraKeys;
    std::array<bool, 2> ctrlHeld{};
    const auto zoomKey = [](uint16_t place) { return place == 0x37 || place == 0x135; };

    const auto cameraKeysEven = [&]()
    {
        const scene::FrameSnapshot& latest = pictures.snapshot();

        return mode == Mode::Modern && settings.outsideEase != 0 && latest.viewDrawn && latest.camera.outside.placed;
    };

    const auto windowKey = [&](uint16_t pressedPlace, bool pressed, bool repeat)
    {
        const NumpadByAlt::Given given = pressed ? numpad.pressed(pressedPlace) : numpad.released(pressedPlace);
        const uint16_t place = given.place;

        if (touch.key(place, pressed, ctrlHeld[0] || ctrlHeld[1]) ||
            gamepad.key(place, pressed, ctrlHeld[0] || ctrlHeld[1]))
        {
            return;
        }

        if (scene::CameraKeysHeld::cameraKey(place))
        {
            if (!pressed)
            {
                cameraKeys.released(place);
            }
            else if (!repeat || !cameraKeys.held(place))
            {
                cameraKeys.pressed(place); // a repeat alone: held since before the window was left
            }
            else if (cameraKeysEven())
            {
                return;
            }
        }

        giveKey(place, pressed, given.pastAlt);

        // Without a numpad: the cursor's keys and the radar zoom's move the camera too (the modern picture), beside
        // what they do in the game. The cursor's turn the view by one step themselves, in a mission, in the original's
        // way; the rest is given here. With Ctrl they trim the aircraft.
        if (place == kScanCtrl || place == kScanRightCtrl)
        {
            ctrlHeld[place == kScanRightCtrl ? 1 : 0] = pressed;
        }

        const uint16_t standsFor = scene::CameraKeysHeld::standsFor(place);

        if (standsFor == 0)
        {
            return;
        }

        if (!pressed)
        {
            cameraKeys.released(place);
        }
        else if (!cameraKeys.held(place) && !ctrlHeld[0] && !ctrlHeld[1])
        {
            cameraKeys.pressed(place);

            const bool turnsItself = !zoomKey(standsFor) && options.play.empty();

            if (!repeat && !turnsItself && cameraKeysEven())
            {
                giveKey(standsFor, true);
            }
        }
    };

    scene::TouchGestures touches;
    bool dragging = false; // the left or right button held since it was pressed in the window
    size_t nextMouse = 0;
    uint64_t lookDrags = 0;
    uint64_t lookWheels = 0;
    uint64_t lookPinches = 0;
    uint64_t lookResets = 0;
    uint64_t mapClicks = 0;
    uint64_t lastRefreshUs = 0;

    // The map's cursor and click (scene.md "The map and the clock"): the mouse's place, or a finger's, in the
    // original's 640 x 480 screen as the mode shows it (classic flat's picture placed by the presenter, the modern
    // overlay's 4:3 at the height), within it.
    const auto mapPointer = [&](const platform::Event& e, bool click)
    {
        if (pictures.snapshot().view != scene::ViewKind::Map)
        {
            return;
        }

        int32_t width = 0;
        int32_t height = 0;

        display.window.pixelSize(width, height);

        double x = 0.0;
        double y = 0.0;

        if (mode != Mode::Modern)
        {
            const render::classic::PicturePlace place = render::classic::picturePlace(
                width, height, FlightPictures::kWidth, FlightPictures::kHeight, classicFit);

            if (place.width <= 0 || place.height <= 0)
            {
                return;
            }

            x = (e.x - place.x) * FlightPictures::kWidth / place.width;
            y = (e.y - place.y) * FlightPictures::kHeight / place.height;
        }
        else
        {
            const render::modern::OverlayMapping mapping = render::modern::overlayMapping(width, height);

            x = (e.x - mapping.left) / mapping.scale;
            y = e.y / mapping.scale;
        }

        const auto within = [](double v, int32_t size)
        {
            return v < 0.0 ? 0 : v >= size ? size - 1 : static_cast<int32_t>(v);
        };

        pictures.setMapPointer(within(x, FlightPictures::kWidth), within(y, FlightPictures::kHeight), click);

        if (click)
        {
            ++mapClicks;
        }
    };

    // The outside views (F2, F4, F5, F8) with the setting of the mode shown on: the camera is turned by the look.
    const auto lookTurned = [&]()
    {
        return (mode == Mode::Modern ? settings.outsideMouse : settings.outsideMouseClassic) &&
               pictures.snapshot().camera.outside.placed;
    };

    const auto pointer = [&](const platform::Event& e)
    {
        if (touch.pointer(e))
        {
            return;
        }

        const bool on = lookTurned();
        int32_t width = 0;
        int32_t height = 0;

        display.window.pixelSize(width, height);

        const double perHeight = height > 0 ? 1.0 / height : 0.0;
        scene::TouchGestures::Gesture gesture;

        switch (e.type)
        {
        case platform::EventType::MouseDown:
            if (e.button == platform::MouseButton::Left)
            {
                mapPointer(e, true);
            }

            if (e.button == platform::MouseButton::Left || e.button == platform::MouseButton::Right)
            {
                dragging = true;
            }
            else if (e.button == platform::MouseButton::Middle && on)
            {
                look.reset();
                ++lookResets;
            }

            return;

        case platform::EventType::MouseUp:
            if (e.button == platform::MouseButton::Left || e.button == platform::MouseButton::Right)
            {
                dragging = false;
            }

            return;

        case platform::EventType::MouseMotion:
        {
            mapPointer(e, false);

            const uint8_t held = (1u << static_cast<uint8_t>(platform::MouseButton::Left)) |
                                 (1u << static_cast<uint8_t>(platform::MouseButton::Right));

            if (dragging && (e.buttons & held) != 0 && on && (e.dx != 0.0f || e.dy != 0.0f))
            {
                look.drag(e.dx * perHeight, e.dy * perHeight);
                ++lookDrags;
            }

            return;
        }

        case platform::EventType::MouseWheel:
            if (on && e.wheel != 0.0f)
            {
                look.wheel(e.wheel);
                ++lookWheels;
            }

            return;

        case platform::EventType::FingerDown:
            mapPointer(e, true);
            touches.down(e.finger, e.x, e.y);

            return;

        case platform::EventType::FingerUp:
            touches.up(e.finger);
            return;

        case platform::EventType::FingerMotion:
            gesture = touches.move(e.finger, e.x, e.y);
            break;

        default:
            return;
        }

        if (on && gesture.drag)
        {
            look.drag(gesture.dx * perHeight, gesture.dy * perHeight);
            ++lookDrags;
        }

        if (on && gesture.pinch)
        {
            look.pinch(gesture.ratio);
            ++lookPinches;
        }
    };

    // The pages over the picture opened and closed. While the flight waits for them the loop's clock stands, so the
    // flight goes on from the moment it was left at, as if they had never been open.
    using OverPage = menu::SettingsPages::OverPage;
    std::optional<OverPage> pageWanted;
    std::vector<uint16_t> pageKeys; // the keys pressed on a page: none of the flight's until they are let go
    std::array<bool, 2> ctrlDown{}; // on a page too, where the flight's own ctrlHeld does not see it

    // The flight ended by the game's own key, whoever may command (the players of a network game are told).
    const auto endFlight = [&]()
    {
        giveKey(kScanCtrl, true, true);
        giveKey(kScanQ, true, true); // the next frame is the last: nothing is left to be let go
    };

    const auto openPage = [&](OverPage page)
    {
        if (!graphics.open(display.gl, page))
        {
            if (page == OverPage::Pause)
            {
                endFlight(); // no menu to end it from
            }

            return;
        }

        touch.windowLeft();
        touches.clear();
        dragging = false;
        cameraKeys.clear();

        // (The numpad's stand-ins stay known: a key held, R for the throttle, is let go as what it was pressed as.)
        gamepad.setAside(true);

        if (waitsForPage)
        {
            loopClock.stand();
            clock.pause();
            sound.pause();
            modern.setGroundBudget(kGroundWaitingUs, kGroundWaitingSteps);
        }

        platform::log(page == OverPage::Pause ? "The pause's menu is open" : "The page of the graphics is open");
    };

    // The controls assigned on the page: the flight's from now on. What a device held is let go; a key held lets go of
    // what it began.
    bool controlsChanged = false;

    const auto takeControls = [&]()
    {
        if (graphics.takeControls(controls))
        {
            flightControls.changed();
            controlsChanged = true;
        }
    };

    const auto closePages = [&]()
    {
        graphics.close();
        takeControls();
        gamepad.setAside(false);

        if (waitsForPage)
        {
            loopClock.goOn();
            modern.setGroundBudget(render::modern::ModernGround::kBuildBudgetUs);

            if (!windowLeft || !pauseWhenLeft) // left meanwhile: it waits for the window now
            {
                clock.resumeAfterPause();
                sound.resume();
            }
        }

        platform::log("Back to the flight");
    };

    // The keyboard's keys that are the program's or the page's; false: the flight's.
    const auto takesKey = [&](const platform::Event& e)
    {
        const bool down = e.type == platform::EventType::KeyDown;

        if (e.scanCode == kScanCtrl || e.scanCode == kScanRightCtrl)
        {
            ctrlDown[e.scanCode == kScanRightCtrl ? 1 : 0] = down;
        }

        const auto held = std::find(pageKeys.begin(), pageKeys.end(), e.scanCode);

        if (!down)
        {
            const bool pages = held != pageKeys.end();

            if (pages)
            {
                pageKeys.erase(held);
            }

            if (graphics.isOpen())
            {
                graphics.event(e);
            }

            return pages || e.scanCode == FlightGraphics::kScanKey || (e.key == platform::Key::Escape && hasPages);
        }

        // Escape: the pause's menu (not in a video, whose flight nobody watches).
        if (e.key == platform::Key::Escape && !graphics.isOpen() && hasPages)
        {
            if (held == pageKeys.end())
            {
                pageKeys.push_back(e.scanCode);
            }

            if (!e.repeat)
            {
                pageWanted = OverPage::Pause;
            }

            return true;
        }

        // Ctrl+Q ends the flight from a page as from the flight.
        if (e.scanCode == kScanQ && (ctrlDown[0] || ctrlDown[1]) && graphics.isOpen() && !e.repeat)
        {
            pageKeys.push_back(e.scanCode);
            closePages();
            endFlight();

            return true;
        }

        if (e.scanCode == FlightGraphics::kScanKey)
        {
            if (held == pageKeys.end())
            {
                pageKeys.push_back(e.scanCode);
            }

            if (!e.repeat && graphics.isOpen())
            {
                closePages();
            }
            else if (!e.repeat && !pageWanted && hasPages)
            {
                pageWanted = OverPage::Graphics;
            }

            return true;
        }

        if (!graphics.isOpen())
        {
            return held != pageKeys.end(); // held since the page: nothing until it is let go
        }

        if (held == pageKeys.end() && !e.repeat)
        {
            pageKeys.push_back(e.scanCode);
            graphics.event(e);
        }
        else if (held != pageKeys.end())
        {
            graphics.event(e);
        }

        return true;
    };

    // A key as the game's own keyboard has it, whatever the player pressed for it: the program's first, then the
    // game's.
    const auto keyGiven = [&](const platform::Event& event)
    {
        if (event.scanCode == kScanLeftShift || event.scanCode == kScanRightShift)
        {
            shiftHeld[event.scanCode == kScanRightShift ? 1 : 0] = event.type == platform::EventType::KeyDown;
        }

        if (event.key == platform::Key::Back)
        {
            if (graphics.isOpen())
            {
                graphics.event(event);
            }
            else if (event.type == platform::EventType::KeyDown && !event.repeat)
            {
                if (touch.on())
                {
                    touch.back(); // the touch controls' own menu
                }
                else if (!video.isOpen())
                {
                    pageWanted = OverPage::Pause;
                }
            }
        }
        else if (event.key == platform::Key::F12 || event.scanCode == kScanF12 || event.scanCode == kScanPrintScreen)
        {
            // F12 is the program's: the picture's mode at this refresh, never the game's; PrtScn and
            // Shift+F12 the report key.
            if (event.type == platform::EventType::KeyDown && !event.repeat)
            {
                if (event.scanCode == kScanPrintScreen || shiftHeld[0] || shiftHeld[1])
                {
                    ++reportsWanted;
                }
                else
                {
                    ++switches;
                }
            }
        }
        else if (event.scanCode != 0 && !takesKey(event))
        {
            windowKey(event.scanCode, event.type == platform::EventType::KeyDown, event.repeat);
        }
    };

    // The player's assignments before it (controls.md "Before the game"). An event that passes keeps what the platform
    // said of it (its key by the layout, for a page over the flight).
    const platform::Event* fromKeyboard = nullptr;

    ControlKeys controlKeys(controls,
                            [&](uint16_t place, bool pressed, bool repeat)
                            {
                                platform::Event given;
                                if (fromKeyboard != nullptr && fromKeyboard->scanCode == place)
                                {
                                    given = *fromKeyboard;
                                }
                                given.type = pressed ? platform::EventType::KeyDown : platform::EventType::KeyUp;
                                given.scanCode = place;
                                given.repeat = repeat;
                                if (given.key == platform::Key::Unknown && place == kScanEscape)
                                {
                                    given.key = platform::Key::Escape;
                                }
                                keyGiven(given);
                            });

    const uint8_t graphicsFunction = data::controlFunctionOf("graphics");
    const uint8_t endFunction = data::controlFunctionOf("end");

    const auto keyFromKeyboard = [&](const platform::Event& event)
    {
        const bool down = event.type == platform::EventType::KeyDown;

        if (event.scanCode == 0 || event.key == platform::Key::Back)
        {
            keyGiven(event);
            return;
        }

        // A page over the flight has the keyboard as it is, but for the key that opens and closes GRAPHICS (unless the
        // page uses it) and Ctrl+Q, where it still ends the flight. One that waits for a key has them all.
        if (graphics.isOpen() && down && !data::isModifierPlace(event.scanCode))
        {
            if (graphics.waitsForKey())
            {
                if (std::find(pageKeys.begin(), pageKeys.end(), event.scanCode) == pageKeys.end())
                {
                    pageKeys.push_back(event.scanCode);
                }

                graphics.event(event);

                return;
            }

            const uint8_t function = controlKeys.functionOf(event.scanCode);
            const bool pages = PageInput().key(event.key, event.scanCode, false, false).has_value();

            if (function != graphicsFunction || pages)
            {
                const bool ends = event.scanCode == kScanQ && (ctrlDown[0] || ctrlDown[1]);

                if (event.scanCode != FlightGraphics::kScanKey && (!ends || function == endFunction))
                {
                    keyGiven(event);
                }

                return;
            }

            if (graphics.asks())
            {
                return;
            }
        }

        fromKeyboard = &event;
        controlKeys.key(event.scanCode, down, event.repeat);
        fromKeyboard = nullptr;
    };

    // The axes the flight's joystick was loaded with: another one assigned is the next flight's. A track played has
    // none of the player's.
    const auto flightAxes = [&]() -> uint32_t
    {
        const sim::JoystickDevice& has = setup.windowJoystick;

        if (!options.play.empty())
        {
            return menu::ControlsPage::kEveryAxis;
        }

        const uint32_t stick = has.present ? 1u << data::kAxisRoll | 1u << data::kAxisPitch : 0u;
        const uint32_t others =
            (has.rudder ? 1u << data::kAxisRudder : 0u) | (has.throttle ? 1u << data::kAxisThrottle : 0u);

        return run.joystickReads() ? stick | others : 0u;
    };

    // What the page changed: from this picture on. The window's own samples are settled when it opens, so another
    // number of them is the world's (ModernRenderer::setWorldSamples).
    const auto takeGraphics = [&]()
    {
        const data::ProgramSettings before = settings;

        if (!graphics.takeChanges(settings))
        {
            return;
        }

        setModernSettings(modern, pictures, settings, &before);

        if (settings.antialiasing != before.antialiasing)
        {
            modern.setWorldSamples(static_cast<int32_t>(settings.antialiasing));
        }

        sound.change(options, before, settings, files.files, world, clock.paused);
    };

    // The flight's picture of now into the framebuffer bound (a script's `shot`, a filmed page): the ground whole, so
    // that the same settings give the same picture.
    const auto picture = [&](int32_t width, int32_t height, int32_t depthBits, int32_t stencilBits)
    {
        if (mode == Mode::Modern)
        {
            modern.setDepthBits(depthBits);
            modern.setStencilBits(stencilBits);
            modern.setGroundWhole(true);
            modern.draw(*shown, static_cast<int64_t>(loopClock.us() - latestDueUs), width, height);
            modern.setGroundWhole(false);
            modern.setDepthBits(display.window.depthBits());
            modern.setStencilBits(display.window.stencilBits());

            return;
        }

        // The classic pictures go into what they know as the window's framebuffer.
        render::gl::GLint bound = 0;

        display.gl.getIntegerv(render::gl::kFramebufferBinding, &bound);

        const auto window = std::exchange(display.gl.windowFramebuffer, static_cast<render::gl::GLuint>(bound));

        if (mode == Mode::Classic || smoothOnFrame)
        {
            display.presenter.draw(width, height, classicFit);
        }
        else
        {
            display.smooth.present(width, height, classicFit);
        }

        display.gl.windowFramebuffer = window;
    };

    // The limit of pictures a second (app.md "The pictures' pace"), by the wall clock alone.
    PicturePace pace;

    while (running)
    {
        if (displayClock == 0)
        {
            // Waited before the keys and the clock are read, so that the picture shows the latest of both.
            const bool waits = display.window.swapInterval() != platform::SwapInterval::Off;

            pace.set(settings.frameLimit, waits ? display.window.refreshMilliHz() : 0);

            const uint64_t nowNs = platform::microseconds() * 1000;
            const uint64_t startNs = pace.next(nowNs);

            if (startNs > nowNs)
            {
                platform::sleepExactly((startNs - nowNs) / 1000);
            }
        }

        if (filmed)
        {
            const uint64_t filmUs = kFilmStartUs + refreshes * 1000000u / displayClock;

            platform::holdClock(filmUs);
            graphics.film(options.windowWidth != 0 ? options.windowWidth : FlightPictures::kWidth,
                          options.windowWidth != 0 ? options.windowHeight : FlightPictures::kHeight, filmUs);
        }

        platform::Event event;

        while (graphics.scripted(event) || platform::pollEvent(event))
        {
            switch (event.type)
            {
            case platform::EventType::Text: // typed text is the menu's
            case platform::EventType::Edit:
                break;

            case platform::EventType::Quit:
                running = false;
                break;

            case platform::EventType::MouseDown:
            case platform::EventType::MouseUp:
            case platform::EventType::MouseMotion:
            case platform::EventType::MouseWheel:
            case platform::EventType::FingerDown:
            case platform::EventType::FingerUp:
            case platform::EventType::FingerMotion:
                if (graphics.isOpen())
                {
                    graphics.event(event);
                }
                else
                {
                    pointer(event);
                }

                break;

            case platform::EventType::FocusLost:
                if (graphics.isOpen())
                {
                    graphics.event(event);
                }

                dragging = false;
                touches.clear();
                touch.windowLeft();
                gamepad.windowLeft();
                cameraKeys.clear();
                numpad.clear();
                flightControls.letGo(controlKeys);
                controlKeys.clear();
                ctrlHeld = {};
                ctrlDown = {};
                windowLeft = true;
                break;

            case platform::EventType::FocusGained:
                windowLeft = false;

                if (clock.paused && !loopClock.stands())
                {
                    clock.resumeAfterPause();
                    sound.resume();
                    platform::log("Back in the window: the flight goes on");
                }

                break;

            case platform::EventType::KeyDown:
            case platform::EventType::KeyUp:
                keyFromKeyboard(event);
                break;
            }
        }

        if (!running)
        {
            break;
        }

        // The system took the context and gave an empty one (Android), or --press's `renew`: everything of GL again.
        // (A script's: a new context in truth, so that a thing not made again shows.)
        for (; nextRenewal < renewals.size() && renewals[nextRenewal] <= frames; ++nextRenewal)
        {
            if (!display.window.remakeContext())
            {
                platform::log((std::string("No new OpenGL context: ") + platform::lastError()).c_str());
                failed = true;
            }
        }

        if (failed)
        {
            break;
        }

        const bool renewed = display.window.contextRenewed();

        if (renewed)
        {
            // (The caller is told at once: the platform's one telling of it is used up, also when what follows fails.)
            if (news != nullptr)
            {
                news->renewed = true;
            }

            // All of the old given back before anything new is made: its names are nobody's in the new context.
            const bool timed = gpuTimer.on();

            gpuTimer.destroy();
            touch.destroyPainter();
            notice.destroyPainter();
            graphics.dropGl();
            modern.destroy();

            if (!display.renew(true) || !makePictures())
            {
                failed = true;
                break;
            }

            if (timed)
            {
                gpuTimer.create(display.gl);
            }

            smoothSeen = 0;
            smoothDrawn = 0;
            smoothOnFrame = false;
            wholeGround = !platform::touchDevice();
            platform::log("The graphics were made anew");
        }

        // Left before its first picture, the flight pauses once that is shown: else the window stays black.
        if (windowLeft && pauseWhenLeft && !clock.paused && refreshes != 0)
        {
            clock.pause();
            sound.pause();
            platform::log("The window was left: the flight paused");
        }

        if (video.isOpen())
        {
            video.sound(refreshes, sound);

            if (video.past(refreshes))
            {
                break;
            }
        }

        // A page over the flight: asked for once there is a picture to lie over; what it changed is of this refresh's
        // picture.
        if (pageWanted && shown != nullptr)
        {
            const OverPage page = *std::exchange(pageWanted, std::nullopt);

            if (!graphics.isOpen())
            {
                openPage(page);
            }
        }

        if (graphics.isOpen())
        {
            platform::GamepadState pad;

            if (platform::gamepadState(pad); pad.connected)
            {
                graphics.gamepad(pad);
            }

            menu::OverFlight over;

            over.renderer = mode == Mode::Modern    ? data::RendererSetting::Modern
                            : mode == Mode::Classic ? data::RendererSetting::Classic
                                                    : data::RendererSetting::ClassicSmooth;
            over.fullscreen = display.window.fullscreen();
            over.waits = waitsForPage;
            over.edgesNow = display.gl.features.multisample;
            takeGraphics(); // before the script's `shot`
            over.axes = flightAxes();

            data::DeviceState givenNow;

            if (!graphics.refresh(display.window, over, devicesNow(frames, givenNow), picture))
            {
                failed = true;
                break;
            }

            takeGraphics();
            takeControls();

            if (const std::optional<data::RendererSetting> asked = graphics.rendererAsked())
            {
                // As often as F12 takes to come to it.
                const Mode wanted = *asked == data::RendererSetting::Classic         ? Mode::Classic
                                    : *asked == data::RendererSetting::ClassicSmooth ? Mode::ClassicSmooth
                                                                                     : Mode::Modern;

                switches = 0;

                for (Mode at = mode; at != wanted; at = nextMode(at))
                {
                    ++switches;
                }
            }

            if (const std::optional<bool> asked = graphics.fullscreenAsked();
                asked && !options.hiddenWindow && *asked != display.window.fullscreen())
            {
                display.window.setFullscreen(*asked);
            }

            if (graphics.closeAsked())
            {
                closePages();

                if (graphics.endAsked())
                {
                    endFlight();
                }
            }
        }

        const uint64_t refreshUs = loopClock.us();
        const uint64_t pictureUs = loopClock.pictureUs();
        const uint32_t now = static_cast<uint32_t>(refreshUs / 1000);
        const bool frameDue = !clock.paused && (first || static_cast<int32_t>(now - clock.nextDueMs) >= 0);

        if (frameDue)
        {
            // --press: the keys given before this frame, as the window gives them (F12 the program's).
            const auto press = [&](uint8_t code, bool pressed)
            {
                platform::Event given;

                given.type = pressed ? platform::EventType::KeyDown : platform::EventType::KeyUp;
                given.scanCode = code == kPressAltCode ? kScanLeftAlt : sim::windowScanCode(code);
                given.key = given.scanCode == kScanEscape ? platform::Key::Escape : platform::Key::Unknown;
                keyFromKeyboard(given);
            };

            for (; nextPress < presses.size() && presses[nextPress].step <= static_cast<uint64_t>(frames); ++nextPress)
            {
                press(presses[nextPress].code, presses[nextPress].pressed);
            }

            const int64_t sinceStartMs = static_cast<int64_t>((refreshUs - startUs) / 1000);

            for (; nextTimed < timedPresses.size() && timedPresses[nextTimed].atMs <= sinceStartMs; ++nextTimed)
            {
                press(timedPresses[nextTimed].code, timedPresses[nextTimed].pressed);
            }
        }

        // The devices: what was pressed on them since the last refresh. (The first one was read before the load.)
        if (devicesRead || !deviceScript.empty())
        {
            data::DeviceState given;
            const bool joysticksToo = !joystickAsGame || run.joystickReads();

            flightControls.setAside(graphics.showsControls());
            flightControls.refresh(devicesNow(frames, given), refreshUs, !graphics.isOpen(), joysticksToo, controlKeys);
            logDevices();
            gamepad.setAssigned(flightControls.padButtons(), flightControls.padAxes());
            joystickMoved = joystickMoved || flightControls.moved();
        }

        const double sinceLastUs = lastRefreshUs == 0 ? 0.0 : static_cast<double>(refreshUs - lastRefreshUs);

        if (gamepad.on())
        {
            const bool turned = lookTurned();

            gamepad.refresh(frames, world, pictures.snapshot().view, turned, sinceLastUs, flightControls.stick());

            const scene::GamepadControls& pad = gamepad.controls();

            if (pad.moved())
            {
                touch.hide();
            }

            if (pad.pauseAsked() && !graphics.isOpen() && !video.isOpen())
            {
                pageWanted = OverPage::Pause;
            }

            if (turned && pad.turnReset())
            {
                look.reset();
            }

            if (turned && (pad.turnX() != 0.0 || pad.turnY() != 0.0))
            {
                look.drag(pad.turnX(), pad.turnY());
            }

            if (frameDue)
            {
                gamepad.giveKeys(world, !run.joystickReads(),
                                 [&](uint16_t place, bool pressed) { giveKey(place, pressed, true); });
            }
        }

        if (touch.on())
        {
            touch.refresh(display.window, world, pictures.snapshot().view, pictures.overlay(), sinceLastUs);

            if (frameDue)
            {
                touch.script(frames);
                touch.giveKeys(world, [&](uint16_t place, bool pressed) { giveKey(place, pressed, true); });
            }

            switches += touch.pictureSwitches();

            if (touch.pauseAsked() && !video.isOpen())
            {
                pageWanted = OverPage::Pause;
            }

            if (touch.graphicsAsked() && !pageWanted && !video.isOpen())
            {
                pageWanted = OverPage::Graphics;
            }
        }

        // --press's report key at its picture's refresh.
        for (; nextReport < pressedReports.size() && pressedReports[nextReport] <= frames; ++nextReport)
        {
            ++reportsWanted;
        }

        // F12: modern, classic flat and classic smooth in turn, from this refresh on.
        const bool switchedNow = switches != 0;
        const Mode before = mode;

        for (; switches != 0; --switches)
        {
            mode = nextMode(mode);
            ++switched;
            platform::log((std::string("F12: ") + modeName(mode)).c_str());
        }

        if (mode != before)
        {
            pictures.drawEveryPicture(mode == Mode::Classic);

            if (!pictures.drawSmooth(mode == Mode::ClassicSmooth))
            {
                platform::log(std::string(pictures.error()).c_str());
                failed = true;

                break;
            }
        }

        int64_t frameUs = -1;

        if (frameDue && mode == Mode::Modern && frames > 0 && !scripted &&
            notice.takesOutsideView(world, pictures.snapshot()))
        {
            // Nobody's cockpit yet, but somebody to look at: F2 as if the player had pressed it.
            keys.push_back(sim::kKeyF2);
            keys.push_back(sim::kKeyF2 | sim::kKeyReleased);
        }

        if (frameDue)
        {
            // --mouse: the gestures given before this frame, as the window gives them.
            for (; nextMouse < mouseScript.size() && mouseScript[nextMouse].picture <= frames; ++nextMouse)
            {
                int32_t width = 0;
                int32_t height = 0;

                display.window.pixelSize(width, height);

                for (const platform::Event& e : mouseEvents(mouseScript[nextMouse], width, height))
                {
                    pointer(e);
                }
            }

            // The look's target into the views for this frame, read back as they limited it.
            pictures.setOutsideLook(look.target());
        }

        if (frameDue)
        {
            first = false;

            std::array<scene::CameraKeysHeld::Again, scene::CameraKeysHeld::kKeys> again{};

            // None with a key that takes another view in this frame: it would reach that view.
            const bool viewChosen =
                std::any_of(keys.begin(), keys.end(), [](uint8_t code)
                            { return (code >= sim::kKeyF1 && code <= sim::kKeyF10) || code == sim::kKeyF11; });
            const size_t againKeys = cameraKeys.frame(refreshUs, cameraKeysEven() && !viewChosen, again);

            for (size_t i = 0; i < againKeys; ++i)
            {
                for (uint32_t n = 0; n < again[i].times; ++n)
                {
                    giveKey(again[i].place, true);
                }
            }

            for (const uint8_t code : keys)
            {
                run.windowKey(code);
            }

            keys.clear();

            if (run.joystickReads())
            {
                // A joystick gone keeps its last readings (until it comes back), or leaves them to the touch controls
                // and the gamepad, which also flies in its place once it was the last one moved.
                if (joystickMoved)
                {
                    touch.hide();
                    gamepad.joystickMoved();
                }

                // (While the pad's own layout flies in the joystick's place, the pad's assigned axes stay.)
                const sim::JoystickDevice realHas =
                    gamepad.overJoystick() ? flightControls.padDevice() : flightControls.device();
                const sim::JoystickReading* const flying =
                    flightControls.anyAxis() ? &flightControls.reading() : nullptr;

                if (touch.on())
                {
                    run.windowJoystick(touch.reading(flying, realHas));
                }
                else if (gamepad.alone() || gamepad.overJoystick())
                {
                    run.windowJoystick(sim::joystickRead(setup.windowJoystick, gamepad.reading(flying, realHas)));
                }
                else if (realHas.present || (controlsChanged && realJoystick.present))
                {
                    run.windowJoystick(flightControls.reading());
                }

                joystickMoved = false;
            }

            // The frame was due at the pacing's moment (none yet at the first, or later than a second: now); its time
            // stands for that moment and the lateness the pacing adds to its advance (after a picture that came late:
            // without it the pictures' moment ran ahead for a frame and then stood as long as the hitch had been).
            const int32_t lateMs = static_cast<int32_t>(now - clock.nextDueMs);
            const int32_t catchUpMs = clock.advanceLatenessMs() < lateMs ? clock.advanceLatenessMs() : lateMs;

            latestDueUs = clock.nextDueMs == 0 || lateMs < 0 || lateMs > 1000
                              ? refreshUs
                              : (refreshUs / 1000 - static_cast<uint64_t>(lateMs - catchUpMs)) * 1000;

            const uint64_t frameStart = platform::microseconds();
            const bool flying = run.windowFrame(now);

            frameUs = static_cast<int64_t>(platform::microseconds() - frameStart);
            ++frames;
            latestFrameUs = refreshUs;
            sound.frame(world);

            if (pictures.snapshot().cellsLeftOut != 0 && !cellsLeftOutTold)
            {
                cellsLeftOutTold = true;
                platform::log(("The picture has no room for " + std::to_string(pictures.snapshot().cellsLeftOut) +
                               " of the map's squares the mission changed: its units there are not drawn")
                                  .c_str());
            }

            look.limitTo(pictures.outsideLook());

            if (modernMade)
            {
                shown = &notice.shown(world, pictures.snapshot(), pictures.mapFiles());
                modern.takeFrame(*shown); // whatever is shown: the smooth motion keeps the latest steps
            }

            clock.present(static_cast<uint32_t>(loopClock.us() / 1000));

            if (options.alignFrames)
            {
                // The next frame onto the nearest step's moment: each step's state known at its moment (the
                // smooth motion's delay a step, not a step and the frames' spacing).
                clock.alignNextToStep();
            }

            if (!pictures.error().empty())
            {
                platform::log(pictures.error().c_str());
                failed = true;

                break;
            }

            if (!flying || (options.frames > 0 && frames >= options.frames))
            {
                running = false;
            }
        }

        // The look shown, eased to its target by the loop's clock (the modern picture's; classic flat follows the
        // frames).
        const double sinceRefreshUs = lastRefreshUs == 0 ? 0.0 : static_cast<double>(refreshUs - lastRefreshUs);

        look.ease(sinceRefreshUs);
        lastRefreshUs = refreshUs;

        // The numpad's steps followed in the modern picture alone (the report key's modern picture beside a classic one
        // shows the camera as the classic one does).
        scene::OutsideLag lag;

        if (mode == Mode::Modern && pictures.snapshot().viewDrawn)
        {
            const scene::FrameSnapshot& latest = pictures.snapshot();
            const scene::OutsideLag ahead =
                cameraKeysEven() ? cameraKeys.ahead(refreshUs, world.keys.modifiers, latest.camera.outside)
                                 : scene::OutsideLag{};

            lag = follow.follow(static_cast<uint32_t>(latest.view), latest.camera.subject.id, latest.camera.outside,
                                sinceRefreshUs, ahead);
        }
        else
        {
            follow.forget();
        }

        modern.setOutsideLook(look.shown(), lag);
        modern.setPictureTime(loopClock.pictureUs());

        // --video: no picture in the window; the refresh's own, off it, when it is one of those written.
        if (video.isOpen())
        {
            if (video.wanted(refreshes))
            {
                int32_t width = FlightPictures::kWidth;
                int32_t height = FlightPictures::kHeight;

                if (mode == Mode::Modern && options.windowWidth != 0)
                {
                    width = options.windowWidth;
                    height = options.windowHeight;
                }

                bool drawn = false;

                if (filmed && options.windowWidth != 0)
                {
                    // Every mode as the window has it, at the video's one size, with the page and the hand over it.
                    width = options.windowWidth;
                    height = options.windowHeight;
                    modern.setBackground(pictures.background(), pictures.backgroundVersion());

                    if (mode == Mode::Classic)
                    {
                        pictures.drawLatest(world);
                        display.presenter.setPicture(pictures.frame(), FlightPictures::kWidth, FlightPictures::kHeight);
                        display.presenter.setPalette(pictures.palette());
                    }
                    else if (mode == Mode::ClassicSmooth)
                    {
                        // The refresh of the change itself may be one the video leaves out.
                        if (mode != filmedMode && !frameDue)
                        {
                            pictures.drawLatestSmooth(world);
                        }

                        showSmooth(mode != filmedMode);
                    }

                    filmedMode = mode;

                    drawn = pictureOffWindow(
                        display.gl, width, height,
                        [&](int32_t depthBits, int32_t stencilBits)
                        {
                            picture(width, height, depthBits, stencilBits);
                            graphics.draw(width, height);
                        },
                        videoPicture, static_cast<int32_t>(settings.antialiasing));
                }
                else if (videoPicture.resize(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
                         mode == Mode::Modern)
                {
                    modern.setBackground(pictures.background(), pictures.backgroundVersion());
                    drawn = modern.capture(*shown, static_cast<int64_t>(refreshUs - latestDueUs), width, height,
                                           videoPicture, static_cast<int32_t>(settings.antialiasing));
                }
                else if (mode == Mode::Classic)
                {
                    pictures.drawLatest(world); // drawn already when the frame ran in classic flat
                    display.presenter.setPicture(pictures.frame(), FlightPictures::kWidth, FlightPictures::kHeight);
                    display.presenter.setPalette(pictures.palette());
                    drawn = display.presenter.capture(videoPicture);
                }
                else
                {
                    showSmooth(mode != before);
                    drawn =
                        smoothOnFrame ? display.presenter.capture(videoPicture) : display.smooth.capture(videoPicture);
                }

                if (!drawn)
                {
                    platform::log("The video's picture cannot be drawn: the driver draws no picture off the window");
                }

                if (!drawn || !video.picture(videoPicture, width, height))
                {
                    failed = true;
                    break;
                }
            }

            sound.refresh();
            ++refreshes;
            loopClock.refreshed();

            continue;
        }

        // The picture of the mode shown from the latest frame.
        int32_t width = 0;
        int32_t height = 0;

        display.window.pixelSize(width, height);

        const uint64_t drawStart = platform::microseconds();
        const bool gpuMeasured = frameTimes.isOpen() && gpuTimer.begin();

        // The report key: the modern picture of this refresh read back as drawn (drawn first in classic flat's
        // mode, then classic's over it), classic flat's picture of the same step and its frame; the files are
        // written on a thread of their own.
        const bool reportNow = reportsWanted != 0 && frames > 0 && modernMade;

        modern.setBackground(pictures.background(), pictures.backgroundVersion());

        ReportPictures report;
        uint64_t reportUs = 0;
        bool waitsForGround = false;

        if (mode == Mode::Classic)
        {
            if (reportNow)
            {
                const uint64_t start = platform::microseconds();

                modern.draw(*shown, static_cast<int64_t>(refreshUs - latestDueUs), width, height);
                report.modern = readWindowPicture(display.gl, width, height);
                reportUs += platform::microseconds() - start;
            }

            if (frameDue || mode != before)
            {
                pictures.drawLatest(world); // drawn already when the frame ran in classic flat
                display.presenter.setPicture(pictures.frame(), FlightPictures::kWidth, FlightPictures::kHeight);
                display.presenter.setPalette(pictures.palette());
            }

            display.presenter.draw(width, height, classicFit);
        }
        else if (mode == Mode::ClassicSmooth)
        {
            if (reportNow)
            {
                const uint64_t start = platform::microseconds();

                modern.draw(*shown, static_cast<int64_t>(refreshUs - latestDueUs), width, height);
                report.modern = readWindowPicture(display.gl, width, height);
                reportUs += platform::microseconds() - start;
            }

            if (mode != before && !frameDue)
            {
                pictures.drawLatestSmooth(world); // made already when the frame ran in classic smooth
            }

            showSmooth(mode != before);

            if (smoothOnFrame)
            {
                display.presenter.draw(width, height, classicFit);
            }
            else
            {
                display.smooth.present(width, height, classicFit);
            }
        }
        else
        {
            // The flight does not go on until the picture with its whole ground is shown (the players of a network game
            // share the time).
            const bool whole = wholeGround && shown->worldDrawn;

            waitsForGround = whole && !network && !loopClock.stands();

            if (waitsForGround)
            {
                loopClock.stand();
            }

            modern.setGroundWhole(whole);
            modern.draw(*shown, static_cast<int64_t>(refreshUs - latestDueUs), width, height);
            modern.setGroundWhole(false);
            wholeGround = wholeGround && !whole;

            if (reportNow)
            {
                const uint64_t start = platform::microseconds();

                report.modern = readWindowPicture(display.gl, width, height);
                reportUs += platform::microseconds() - start;
            }
        }

        notice.refresh(display.window, world, static_cast<uint32_t>(refreshUs / 1000), touch.on());
        notice.draw(width, height, touch.layout()); // under an open list of the controls

        if (graphics.isOpen())
        {
            graphics.draw(width, height); // in the touch controls' place
        }
        else
        {
            touch.draw(width, height);
        }

        if (gpuMeasured)
        {
            gpuTimer.end();
        }

        const int64_t cpuUs = static_cast<int64_t>(platform::microseconds() - drawStart);
        const uint64_t swapStart = platform::microseconds();

        display.window.swap();

        const uint64_t swapEnd = platform::microseconds();

        if (waitsForGround)
        {
            loopClock.goOn();
        }

        // The report's classic picture and frame after the swap (the picture shown waits for none of it).
        if (reportNow)
        {
            reportsWanted = 0;

            const uint64_t start = platform::microseconds();

            if (reportFolder.empty())
            {
                std::string user;

                if (userFolder(options, user))
                {
                    reportFolder = pathIn(user, "Screenshots");
                }
            }

            report.base =
                reportFolder.empty() ? std::string() : Reports::nextBase(reportFolder, flightStem, pictures.step());

            if (!report.base.empty())
            {
                report.step = pictures.step();
                report.width = width;
                report.height = height;

                if (report.modern.empty())
                {
                    report.missing = "the modern picture (it cannot be read back)";
                }

                std::string error;

                if (pictures.latestFrame(world, report.frame, error))
                {
                    report.classic.assign(pictures.frame().begin(), pictures.frame().end());
                    report.classicWidth = FlightPictures::kWidth;
                    report.classicHeight = FlightPictures::kHeight;
                    report.palette = pictures.palette();
                }
                else
                {
                    report.missing +=
                        (report.missing.empty() ? "" : "; ") + std::string("classic flat's picture (") + error + ")";
                }

                const uint64_t afterUs = platform::microseconds() - start;
                const auto ms = [](uint64_t us)
                { return std::to_string(us / 1000) + "." + std::to_string(us / 100 % 10); };

                platform::log(("The report key: step " + std::to_string(report.step) + "; the picture read back " +
                               ms(reportUs) + " ms before the swap, classic flat's picture and frame " + ms(afterUs) +
                               " ms after it; the files to " + report.base + "-*")
                                  .c_str());
                reports.start(std::move(report));
            }
        }

        // The refresh's times: missed refreshes by the swap's interval against the display's period (vsync only), past
        // those the limit gives each picture.
        const uint32_t milliHz = display.window.refreshMilliHz();
        const platform::SwapInterval swap = display.window.swapInterval();
        const int64_t intervalUs = refreshes == 0 ? 0 : static_cast<int64_t>(swapEnd - lastSwapUs);
        uint32_t missed = 0;

        if (displayClock == 0 && milliHz != 0 && swap != platform::SwapInterval::Off && refreshes != 0)
        {
            const int64_t periodUs = static_cast<int64_t>(1000000000ull / milliHz);
            const int64_t each = pace.refreshesEach();

            if (intervalUs * 2 > periodUs * (2 * each + 1))
            {
                missed = static_cast<uint32_t>((intervalUs + periodUs / 2) / periodUs - each);
            }
        }

        missedAll += missed;
        lastSwapUs = swapEnd;

        if (frameTimes.isOpen())
        {
            data::FrameTimeRecord record;

            record.refresh = refreshes;
            record.timeUs = static_cast<int64_t>(pictureUs - startUs);
            record.intervalUs = intervalUs;
            record.swap = displayClock != 0                       ? data::FrameTimesSwap::Clock
                          : swap == platform::SwapInterval::Off   ? data::FrameTimesSwap::Off
                          : swap == platform::SwapInterval::Vsync ? data::FrameTimesSwap::Vsync
                                                                  : data::FrameTimesSwap::Adaptive;
            record.cpuUs = cpuUs;
            record.frameUs = frameUs;
            record.step = pictures.step();
            record.sinceUs = static_cast<int64_t>(refreshUs - latestFrameUs);
            record.missed = missed;
            record.mode = mode == Mode::Modern    ? data::FrameTimesMode::Modern
                          : mode == Mode::Classic ? data::FrameTimesMode::Classic
                                                  : data::FrameTimesMode::ClassicSmooth;
            record.switched = switchedNow;

            if (mode == Mode::Modern)
            {
                // The smooth motion's measures (M5 step 8): the drawn state behind the picture's moment, and
                // prediction's correction of the camera's subject when a step came (world units are 1/32 m).
                const render::modern::SmoothReport& smooth = modern.motion().report();

                record.smooth = frameTimesSmooth(smooth.way);
                record.behindUs = rounded(smooth.behindUs());
                record.jumpMm = rounded(smooth.subjectJumpUnits * 1000.0 / 32.0);
                record.jumpMilliDegrees = rounded(smooth.subjectJumpDegrees * 1000.0);

                // The picture's parts' CPU times (the renderer's report, its clock the platform's).
                const render::modern::DrawReport& parts = modern.report();

                record.groundUs = parts.groundUs;
                record.buildUs = parts.ground.buildUs;
                record.objectsUs = parts.objectsUs;
                record.passesUs = parts.passesUs;
                record.overlayUs = parts.overlayUs;
                record.models = static_cast<int64_t>(parts.objects.draws);
            }

            frameTimes.add(record, gpuMeasured);
            frameTimes.flush(gpuTimer, false);
        }

        sound.refresh();
        ++refreshes;
        loopClock.refreshed();
        reports.poll(options.hiddenWindow ? nullptr : &display.window);

        if (displayClock == 0 && swapEnd - swapStart < 200 && pace.periodNs() == 0)
        {
            platform::sleep(1); // no vsync (or a hidden window): no busy loop
        }
    }

    // --capture: the last picture shown, read back at its own size (classic flat: 640 x 480 through the frame
    // presenter, with its 8-bit picture beside it; classic smooth: its target, or its 8-bit frame through the
    // presenter; modern: the window's size).
    if (!capture.empty() && frames > 0 && !failed)
    {
        std::string error;

        if (touch.on() || notice.on() || graphics.isOpen())
        {
            // The window's whole picture with what lies over it (the controls, the notice, the page), drawn once more.
            int32_t width = 0;
            int32_t height = 0;

            display.window.pixelSize(width, height);

            if (mode == Mode::Modern)
            {
                modern.draw(*shown, static_cast<int64_t>(loopClock.us() - latestDueUs), width, height);
            }
            else if (mode == Mode::Classic || smoothOnFrame)
            {
                display.presenter.draw(width, height, classicFit);
            }
            else
            {
                display.smooth.present(width, height, classicFit);
            }

            notice.draw(width, height, touch.layout());

            if (graphics.isOpen())
            {
                graphics.draw(width, height);
            }
            else
            {
                touch.draw(width, height);
            }

            const std::vector<uint8_t> rgba = readWindowPicture(display.gl, width, height);

            if (rgba.empty())
            {
                platform::log("The capture cannot be read back from the window");
                failed = true;
            }
            else if (!writeWholeFile(capture, bmpFromBottomUpRgba(rgba, width, height), error))
            {
                platform::log(error.c_str());
                failed = true;
            }
            else
            {
                platform::log(("Wrote " + capture + ": the window's picture of step " +
                               std::to_string(pictures.step()) +
                               (graphics.isOpen() ? " with the page of the graphics, "
                                : touch.on()      ? " with the touch controls, "
                                                  : " with the notice, ") +
                               std::to_string(width) + " x " + std::to_string(height))
                                  .c_str());
            }
        }
        else if (mode == Mode::ClassicSmooth)
        {
            std::vector<uint8_t> rgba(static_cast<size_t>(FlightPictures::kWidth) * FlightPictures::kHeight * 4);

            if (!(smoothOnFrame ? display.presenter.capture(rgba) : display.smooth.capture(rgba)))
            {
                platform::log("The capture cannot be drawn: the driver draws no picture off the window");
                failed = true;
            }
            else if (!writeWholeFile(capture,
                                     bmpFromBottomUpRgba(rgba, FlightPictures::kWidth, FlightPictures::kHeight), error))
            {
                platform::log(error.c_str());
                failed = true;
            }
            else
            {
                platform::log(("Wrote " + capture + ": classic smooth's picture of step " +
                               std::to_string(pictures.step()) + (smoothOnFrame ? " (its 8-bit frame), " : ", ") +
                               std::to_string(FlightPictures::kWidth) + " x " + std::to_string(FlightPictures::kHeight))
                                  .c_str());
            }
        }
        else if (mode == Mode::Classic)
        {
            std::vector<uint8_t> rgba(static_cast<size_t>(FlightPictures::kWidth) * FlightPictures::kHeight * 4);

            if (!display.presenter.capture(rgba))
            {
                platform::log("The capture cannot be drawn: the driver draws no picture off the window");
                failed = true;
            }
            else if (!writeWholeFile(capture,
                                     bmpFromBottomUpRgba(rgba, FlightPictures::kWidth, FlightPictures::kHeight), error))
            {
                platform::log(error.c_str());
                failed = true;
            }
            else
            {
                platform::log(("Wrote " + capture + ": the picture of step " + std::to_string(pictures.step()) + ", " +
                               std::to_string(FlightPictures::kWidth) + " x " + std::to_string(FlightPictures::kHeight))
                                  .c_str());

                // Beside it the 8-bit picture the presenter was given, as a frame (frames.md): what it must show.
                const std::string frame =
                    (capture.size() > 4 ? capture.substr(0, capture.size() - 4) : capture) + "-frame.bmp";

                if (!pictures.writeShownFrame(world, frame, error))
                {
                    platform::log(error.c_str());
                    failed = true;
                }
                else
                {
                    platform::log(("Wrote " + frame + ": its 8-bit picture and palette").c_str());
                }
            }
        }
        else
        {
            int32_t width = 0;
            int32_t height = 0;

            display.window.pixelSize(width, height);

            std::vector<uint8_t> rgba(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
            const uint64_t nowUs = loopClock.us();

            if (width <= 0 || height <= 0 ||
                !modern.capture(*shown, static_cast<int64_t>(nowUs - latestDueUs), width, height, rgba))
            {
                platform::log("The capture cannot be drawn: the driver draws no picture off the window");
                failed = true;
            }
            else if (!writeWholeFile(capture, bmpFromBottomUpRgba(rgba, width, height), error))
            {
                platform::log(error.c_str());
                failed = true;
            }
            else
            {
                platform::log(("Wrote " + capture + ": the modern picture of step " + std::to_string(pictures.step()) +
                               ", " + std::to_string(width) + " x " + std::to_string(height))
                                  .c_str());
            }
        }
    }

    if (!video.close())
    {
        failed = true;
    }

    if (std::string error; filmed && !writeHeard(options.video + ".heard", graphics.hand(), error))
    {
        platform::log(error.c_str());
        failed = true;
    }

    reports.poll(options.hiddenWindow || !display.window.isOpen() ? nullptr : &display.window, true);

    if (!frameTimes.close(gpuTimer))
    {
        failed = true;
    }
    else if (!options.frameTimes.empty() && options.frames != 0)
    {
        platform::log(("Wrote " + options.frameTimes + ": " + std::to_string(refreshes) + " refreshes").c_str());
    }

    sound.stop();
    graphics.close(); // what was changed last is written
    made.giveBack();

    if (const std::string over = netGame.close(); news != nullptr)
    {
        news->gameOver = over;
    }

    const sim::FlightOutcome outcome = run.finish();

    platform::log(("Ended after " + std::to_string(frames) + " pictures").c_str());

    if (refreshes != 0)
    {
        platform::log(("Refreshes: " + std::to_string(refreshes) + ", " + std::to_string(missedAll) +
                       " missed; F12 switched " + std::to_string(switched) + " times")
                          .c_str());
    }

    if (lookDrags + lookWheels + lookPinches + lookResets != 0 || !mouseScript.empty())
    {
        const scene::OutsideLook& at = look.target();
        const auto degrees = [](double angle)
        { return std::to_string(static_cast<int64_t>(angle * 360.0 / scene::kAngleTurn + (angle < 0 ? -0.5 : 0.5))); };

        platform::log(("The outside view's look: " + std::to_string(lookDrags + lookWheels + lookPinches + lookResets) +
                       " gestures taken (" + std::to_string(lookDrags) + " drags, " + std::to_string(lookWheels) +
                       " wheel turns, " + std::to_string(lookPinches) + " pinches, " + std::to_string(lookResets) +
                       " resets); at the end heading " + degrees(at.heading) + ", pitch " + degrees(at.pitch) +
                       " degrees, distance " + std::to_string(static_cast<int64_t>(at.zoom * 100.0 + 0.5)) + " %")
                          .c_str());
    }

    if (touch.on())
    {
        platform::log(touch.summary().c_str());
    }

    if (gamepad.on())
    {
        platform::log(gamepad.summary().c_str());
    }

    if (const std::string page = graphics.summary(); !page.empty())
    {
        platform::log(page.c_str());
    }

    if (mapClicks != 0)
    {
        platform::log(("The map: " + std::to_string(mapClicks) + " clicks").c_str());
    }

    if (reports.written() + reports.failed() != 0)
    {
        platform::log(("Reports: " + std::to_string(reports.written()) + " written, " +
                       std::to_string(reports.failed()) + " not whole")
                          .c_str());
    }

    const bool recorded = closeFlightTrack(files);
    std::string notWritten = recorded ? std::string() : std::string(platform::lastLogLine());

    if (failed || outcome.exitCode != 0)
    {
        // Again as the last line: what a box without a console shows (app.md "The start").
        const std::string why = !pictures.error().empty() ? std::string(pictures.error())
                                : !failed.why.empty()     ? failed.why
                                                          : std::string("the reason is above");

        platform::log(("The flight failed: " + why).c_str());

        return kExitFailed;
    }

    const bool traced = writeFlightTrace(options, files, outcome.traceSteps);

    notWritten = traced || !notWritten.empty() ? notWritten : std::string(platform::lastLogLine());

    std::string debriefing = options.debriefing;

    if (debriefing.empty())
    {
        std::string user;

        if (!userFolder(options, user))
        {
            return kExitFailed;
        }

        debriefing = pathIn(user, "debrf.tmp");
    }

    const bool debriefed = writeFlightDebriefing(debriefing, files);

    notWritten = debriefed || !notWritten.empty() ? notWritten : std::string(platform::lastLogLine());

    if (!debriefed || !traced || !recorded)
    {
        // (The reason once more as the last line: what was written after it is not what went wrong.)
        platform::log(("The flight's files were not all written: " + notWritten).c_str());

        return kExitFailed;
    }

    if (news != nullptr)
    {
        news->debriefing = files.debriefing.bytes();
    }

    return 0;
}

} // namespace reborn::app
