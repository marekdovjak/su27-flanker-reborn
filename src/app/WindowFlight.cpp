#include "app/WindowFlight.h"

#include "app/Capture.h"
#include "app/Display.h"
#include "app/Files.h"
#include "app/Flight.h"
#include "app/FlightPictures.h"
#include "data/TraceKeys.h"
#include "platform/Platform.h"
#include "sim/Keys.h"
#include "sim/World.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace reborn::app
{

namespace
{
constexpr int kExitFailed = 1;

std::string baseName(const std::string& path)
{
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

// --press: the keys given as the window's, each at the start of a picture (Name@picture[+pictures]: pressed before
// that frame of the flight, let go so many frames later); false with the reason logged.
bool readPresses(const std::string& script, std::vector<data::ScriptedKey>& presses)
{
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
} // namespace

int runWindowFlight(const Options& options)
{
    FlightFiles files(options);
    sim::FlightSetup setup;
    std::vector<data::ScriptedKey> presses;
    std::string capture;
    if (!readFlightFiles(options, files, setup) || !readPresses(options.press, presses) ||
        !capturePath(options, capture))
    {
        return kExitFailed;
    }
    // The keys the window gives go into the trace's scripted controls: its head is written at the end.
    if (!options.trace.empty())
    {
        setup.traceHead = &files.traceHead;
    }
    const std::string flightName = baseName(files.path);
    FlightPictures pictures("", files.writer, flightName, files.files, files.host);
    pictures.drawEveryPicture();
    setup.pictures = &pictures;

    sim::FlightRun run(files.files, setup, files.host);
    if (!run.open())
    {
        run.finish();
        return kExitFailed;
    }
    if (!pictures.error().empty())
    {
        platform::log(pictures.error().c_str());
        return kExitFailed;
    }

    // --frames 0: the flight loaded, no window, no frame.
    Display display;
    if (options.frames != 0)
    {
        platform::WindowSettings settings;
        settings.context = options.glEs2 ? platform::GlContext::Es2 : platform::GlContext::Core33;
        const std::string title = "Su-27 Flanker Reborn: " + flightName;
        settings.title = title.c_str();
        if (!display.open(settings, true))
        {
            return kExitFailed;
        }
        display.presenter.setPicture(pictures.frame(), FlightPictures::kWidth, FlightPictures::kHeight);
        display.presenter.setPalette(pictures.palette());
    }

    // The frames: each due as the pacing says (FrameClock::pace at its start, present at its end; at most 32 a
    // second), its picture shown at every refresh of the display until the next. The window left pauses the flight
    // (not with --frames: a test's run must not hang on where the keyboard is).
    sim::World& world = run.world();
    sim::FrameClock& clock = world.frameClock;
    const bool pauseWhenLeft = options.frames < 0;
    sim::WindowKeys windowKeys;
    std::vector<uint8_t> keys; // the window's codes for the next frame
    size_t nextPress = 0;
    int64_t frames = 0;
    bool running = options.frames != 0;
    bool first = true;
    bool failed = false;
    std::array<uint8_t, 2> codes{};
    while (running)
    {
        platform::Event event;
        while (platform::pollEvent(event))
        {
            switch (event.type)
            {
            case platform::EventType::Quit:
                running = false;
                break;
            case platform::EventType::FocusLost:
                if (pauseWhenLeft && !clock.paused)
                {
                    clock.pause();
                    platform::log("The window was left: the flight paused");
                }
                break;
            case platform::EventType::FocusGained:
                if (clock.paused)
                {
                    clock.resumeAfterPause();
                    platform::log("Back in the window: the flight goes on");
                }
                break;
            case platform::EventType::KeyDown:
            case platform::EventType::KeyUp:
                if (event.key == platform::Key::F12)
                {
                    // F12 is the program's: the picture's mode (modern comes in M5), never the game's.
                    if (event.type == platform::EventType::KeyDown && !event.repeat)
                    {
                        platform::log("F12: the picture's mode (classic flat; the modern picture comes later)");
                    }
                }
                else if (event.scanCode != 0)
                {
                    const size_t count = event.type == platform::EventType::KeyDown
                                             ? windowKeys.pressed(event.scanCode, codes)
                                             : windowKeys.released(event.scanCode, codes);
                    keys.insert(keys.end(), codes.begin(), codes.begin() + static_cast<std::ptrdiff_t>(count));
                }
                break;
            }
        }
        if (!running)
        {
            break;
        }

        const uint32_t now = static_cast<uint32_t>(platform::milliseconds());
        if (!clock.paused && (first || static_cast<int32_t>(now - clock.nextDueMs) >= 0))
        {
            first = false;
            // --press: the keys given before this frame, as the window gives them.
            for (; nextPress < presses.size() && presses[nextPress].step <= static_cast<uint64_t>(frames); ++nextPress)
            {
                const uint16_t place = sim::windowScanCode(presses[nextPress].code);
                const size_t count =
                    presses[nextPress].pressed ? windowKeys.pressed(place, codes) : windowKeys.released(place, codes);
                keys.insert(keys.end(), codes.begin(), codes.begin() + static_cast<std::ptrdiff_t>(count));
            }
            for (const uint8_t code : keys)
            {
                run.windowKey(code);
            }
            keys.clear();
            const bool flying = run.windowFrame(now);
            ++frames;
            clock.present(static_cast<uint32_t>(platform::milliseconds()));
            if (!pictures.error().empty())
            {
                platform::log(pictures.error().c_str());
                failed = true;
                break;
            }
            display.presenter.setPicture(pictures.frame(), FlightPictures::kWidth, FlightPictures::kHeight);
            display.presenter.setPalette(pictures.palette());
            if (!flying || (options.frames > 0 && frames >= options.frames))
            {
                running = false;
            }
        }
        const uint64_t before = platform::milliseconds();
        display.present();
        if (platform::milliseconds() - before < 2)
        {
            platform::sleep(1); // no vsync (or a hidden window): no busy loop
        }
    }
    // --capture: the last picture shown, read back at its own size through the frame presenter.
    if (!capture.empty() && frames > 0 && !failed)
    {
        std::vector<uint8_t> rgba(static_cast<size_t>(FlightPictures::kWidth) * FlightPictures::kHeight * 4);
        std::string error;
        if (!display.presenter.capture(rgba))
        {
            platform::log("The capture cannot be drawn: the driver draws no picture off the window");
            failed = true;
        }
        else if (!writeWholeFile(capture, bmpFromBottomUpRgba(rgba, FlightPictures::kWidth, FlightPictures::kHeight),
                                 error))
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
    display.close();

    const sim::FlightOutcome outcome = run.finish();
    platform::log(("Ended after " + std::to_string(frames) + " pictures").c_str());
    if (failed || outcome.exitCode != 0)
    {
        return kExitFailed;
    }
    return writeFlightTrace(options, files, outcome.traceSteps) ? 0 : kExitFailed;
}

} // namespace reborn::app
