// Su-27 Flanker Reborn: the program (.claude/docs/app.md): the command line, then by the start's plan the menu with its
// flights, one flight in the window or without one, or the data viewer and its capture; the exit code, and a failure's
// reason in a box where nobody sees the log.
#include "app/Capture.h"
#include "app/CommandLine.h"
#include "app/Display.h"
#include "app/Files.h"
#include "app/Flight.h"
#include "app/GameCopy.h"
#include "app/MenuWindow.h"
#include "app/Settings.h"
#include "app/Start.h"
#include "app/StartPlan.h"
#include "app/ViewerPages.h"
#include "app/WindowFlight.h"
#include "data/MissionSummary.h"
#include "platform/Platform.h"
#include "render/classic/FramePresenter.h"
#include "render/gl/Gl.h"

#include <cstdarg>
#include <cstdio>
#include <span>
#include <string>
#include <vector>

namespace
{
// A line of the log, formatted as printf does.
void logf(const char* format, ...)
{
    char text[1024];
    va_list arguments;

    va_start(arguments, format);
    std::vsnprintf(text, sizeof text, format, arguments);
    va_end(arguments);
    reborn::platform::log(text);
}

enum ExitCode : int
{
    kExitOk = 0,
    kExitFailed = 1,      // the game was not found, or its data, the window, GL or the capture could not be had
    kExitCommandLine = 2, // a wrong command line
};

// The data viewer's state: its pages and the one shown.
struct Viewer
{
    reborn::app::ViewerPages pages;
    int32_t page = 0;
    std::string capturePath; // empty: no capture
};

void showPage(const Viewer& viewer, reborn::render::classic::FramePresenter& presenter,
              reborn::platform::Window& window)
{
    const reborn::app::ViewerPage& page = viewer.pages.pages[static_cast<size_t>(viewer.page)];

    presenter.setPicture(page.indices, page.width, page.height);
    presenter.setPalette(page.palette);
    logf("Page %d of %d: %s, %s", viewer.page + 1, static_cast<int>(viewer.pages.pages.size()), page.name.c_str(),
         page.description.c_str());

    const std::string title = "Su-27 Flanker Reborn " REBORN_VERSION ": " + page.name;

    window.setTitle(title.c_str());
}

// The page shown, read back at its own size and written as BMP.
bool writeCapture(const Viewer& viewer, const reborn::render::classic::FramePresenter& presenter)
{
    const reborn::app::ViewerPage& page = viewer.pages.pages[static_cast<size_t>(viewer.page)];
    std::vector<uint8_t> rgba(static_cast<size_t>(page.width) * static_cast<size_t>(page.height) * 4);

    if (!presenter.capture(rgba))
    {
        logf("The capture cannot be drawn: the driver draws no picture off the window");
        return false;
    }

    const std::vector<uint8_t> bmp = reborn::app::bmpFromBottomUpRgba(rgba, page.width, page.height);
    std::string error;

    if (!reborn::app::writeWholeFile(viewer.capturePath, bmp, error))
    {
        logf("%s", error.c_str());
        return false;
    }

    logf("Wrote %s: %s, %d x %d", viewer.capturePath.c_str(), page.name.c_str(), page.width, page.height);

    return true;
}

int run(const reborn::app::Options& options, Viewer* viewer)
{
    using namespace reborn;

    // --frames 0 shows nothing: no window at all, but a hidden one for a capture's GL context.
    const bool capture = viewer != nullptr && !viewer->capturePath.empty();

    if (options.frames == 0 && !capture)
    {
        logf("Ended after 0 pictures");
        return kExitOk;
    }

    app::Display display;
    platform::WindowSettings settings;

    settings.context = options.glEs2 ? platform::GlContext::Es2 : platform::GlContext::Core33;
    settings.title = "Su-27 Flanker Reborn " REBORN_VERSION;
    settings.hidden = options.frames == 0 || options.hiddenWindow;

    if (options.windowWidth != 0)
    {
        settings.width = options.windowWidth;
        settings.height = options.windowHeight;
    }

    if (!settings.hidden)
    {
        settings.fullscreen = app::loadSettings(options).fullscreen; // the settings', or --fullscreen
    }

    if (!display.open(settings, viewer != nullptr))
    {
        return kExitFailed;
    }

    render::classic::FramePresenter& presenter = display.presenter;
    platform::Window& window = display.window;
    const render::gl::Functions& gl = display.gl;

    if (viewer != nullptr)
    {
        showPage(*viewer, presenter, window);

        if (capture && !writeCapture(*viewer, presenter))
        {
            return kExitFailed;
        }
    }

    int64_t frames = 0;
    bool running = options.frames != 0;

    while (running)
    {
        platform::Event event;

        while (platform::pollEvent(event))
        {
            if (event.type == platform::EventType::Quit)
            {
                running = false;
            }
            else if (event.type == platform::EventType::KeyDown && event.key == platform::Key::F12 && !event.repeat)
            {
                // F12 cycles the pictures of a flight (app.md "A flight in the window"); here only logged.
                logf("F12: the picture's mode (a flight's)");
            }
            else if (event.type == platform::EventType::KeyDown && viewer != nullptr)
            {
                const int32_t last = static_cast<int32_t>(viewer->pages.pages.size()) - 1;
                int32_t page = viewer->page;

                switch (event.key)
                {
                case platform::Key::Right:
                case platform::Key::PageDown:
                    page = page < last ? page + 1 : 0;
                    break;
                case platform::Key::Left:
                case platform::Key::PageUp:
                    page = page > 0 ? page - 1 : last;
                    break;
                case platform::Key::Home:
                    page = 0;
                    break;
                case platform::Key::End:
                    page = last;
                    break;
                case platform::Key::Escape:
                    running = false;
                    break;
                default:
                    break;
                }

                if (page != viewer->page)
                {
                    viewer->page = page;
                    showPage(*viewer, presenter, window);
                }
            }
        }

        int32_t width = 0;
        int32_t height = 0;

        window.pixelSize(width, height);

        if (viewer != nullptr)
        {
            presenter.draw(width, height);
        }
        else
        {
            gl.viewport(0, 0, width, height);
            gl.clearColor(0.16f, 0.27f, 0.42f, 1.0f);
            gl.clear(render::gl::kColorBufferBit);
        }

        window.swap();

        ++frames;

        if (options.frames >= 0 && frames >= options.frames)
        {
            running = false;
        }
    }

    logf("Ended after %lld pictures", static_cast<long long>(frames));

    return kExitOk;
}

// The viewer's pages and where its capture goes; false when it cannot run.
bool prepareViewer(const reborn::app::Options& options, Viewer& viewer)
{
    using namespace reborn;
    std::string error;

    if (!app::loadViewerPages(options.gameFolder, viewer.pages, error))
    {
        logf("%s", error.c_str());
        return false;
    }

    for (const std::string& problem : viewer.pages.problems)
    {
        logf("Left out: %s", problem.c_str());
    }

    if (!options.viewFile.empty())
    {
        viewer.page = app::findViewerPage(viewer.pages.pages, options.viewFile);

        if (viewer.page < 0)
        {
            std::string names;

            for (const app::ViewerPage& page : viewer.pages.pages)
            {
                names += (names.empty() ? "" : ", ") + page.name;
            }

            logf("%s: not a page of the viewer; its pages: %s", options.viewFile.c_str(), names.c_str());

            return false;
        }
    }

    return app::capturePath(options, viewer.capturePath);
}

// The program by its plan (app.md "The start"); the exit code. logFile: the log's file made, empty with a console.
int runProgram(int argc, char** argv, reborn::app::Options& options, reborn::app::Dialogs& dialogs,
               std::string& logFile)
{
    using namespace reborn;
    std::string error;

    options.glEs2 = platform::nativeContext() == platform::GlContext::Es2; // --gl asks for another

    const bool parsed = app::parseCommandLine(argc, argv, options, error);

    if (!options.help && !options.version)
    {
        logFile = app::startLogFile(options);
    }

    if (!parsed)
    {
        std::fputs(app::usage(), stderr);
        logf("%s", error.c_str());

        return kExitCommandLine;
    }

    data::namePlainSides(options.plainSideNames);

    if (options.help)
    {
        std::fputs(app::usage(), stdout);
        return kExitOk;
    }

    if (options.version)
    {
        std::puts("Su-27 Flanker Reborn " REBORN_VERSION);
        return kExitOk;
    }

    logf("Su-27 Flanker Reborn %s (%s)", REBORN_VERSION, platform::backendName());

    if (!options.dialogAnswers.empty() && !dialogs.readAnswers(options.dialogAnswers))
    {
        return kExitFailed;
    }

    app::StartFacts facts;

    facts.attended = options.attended;
    facts.flight = !options.play.empty() || !options.mission.empty() || !options.join.empty();
    facts.view = options.view;
    facts.frames = options.frames >= 0;
    facts.gameGiven = !options.gameFolder.empty();
    facts.script = options.headless || options.hiddenWindow || options.steps >= 0 || options.frames >= 0 ||
                   !options.pictures.empty() || !options.keys.empty() || !options.controlsFrom.empty() ||
                   !options.press.empty() || !options.video.empty();
    facts.staysOpen = *platform::sharedFolder() != 0;

    std::string found; // the game's folder where the command line names none

    if (!facts.gameGiven && app::planStart(facts).game != app::StartGame::None)
    {
        found = app::gameFolderOfSettings(options);
        facts.gameInSettings = !found.empty();

        if (!facts.gameInSettings)
        {
            found = app::gameFolderByProgram();
            facts.gameByProgram = !found.empty();
        }
    }

    const app::StartPlan plan = app::planStart(facts);

    if (plan.run == app::StartRun::Nothing)
    {
        logf("Nothing to run: --play <track>, --mission <file>, --view or --frames <n> (--help)");
        return kExitCommandLine;
    }

    if (plan.game == app::StartGame::Missing)
    {
        logf(facts.view ? "--view needs the game: --game <folder>" : "a flight needs the game: --game <folder>");
        return kExitCommandLine;
    }

    if (!facts.gameGiven)
    {
        options.gameFolder = found;
    }

    // The video on through the whole start: the dialogs sharp on a scaled display, the flights' windows one by one.
    struct Video
    {
        bool on = false;

        ~Video()
        {
            if (on)
            {
                platform::stopVideo();
            }
        }
    } video;

    if (plan.run == app::StartRun::AskedFlights)
    {
        video.on = platform::startVideo();

        if (!video.on)
        {
            logf("The video cannot be started: %s", platform::lastError());
            return kExitFailed;
        }

        const app::Asked asked = options.gameFolder.empty() && platform::copiesFolders()
                                     ? app::copyGame(options, dialogs)
                                     : app::findGame(options, dialogs);

        if (asked != app::Asked::Done)
        {
            return asked == app::Asked::Quit ? kExitOk : kExitFailed;
        }

        // The dialogs' answers from a file: the missions chosen in the file's dialog, without the menu.
        return options.dialogAnswers.empty() ? app::runMenu(options, logFile)
                                             : app::runAskedFlights(options, dialogs, logFile);
    }

    std::string problems;

    if (plan.game == app::StartGame::None)
    {
        logf("No game folder given (--game <folder>): running without the game");
    }
    else if (!app::checkGame(options.gameFolder, problems))
    {
        return kExitFailed;
    }

    if (plan.run == app::StartRun::Flight)
    {
        return options.headless || options.glPictures ? app::runHeadlessFlight(options) : app::runWindowFlight(options);
    }

    if (plan.run == app::StartRun::Viewer)
    {
        Viewer viewer;

        if (!prepareViewer(options, viewer))
        {
            return kExitFailed;
        }

        return run(options, &viewer);
    }

    return run(options, nullptr);
}
} // namespace

int reborn::platform::programMain(int argc, char** argv)
{
    nameProgram("Su-27 Flanker Reborn");

    const char* off = environment("REBORN_NO_DIALOGS");
    app::Options options;

    options.attended =
        app::attendedStart(std::span<const char* const>(argv, static_cast<size_t>(argc)), off != nullptr && *off != 0);

    app::Dialogs dialogs;
    std::string logFile;
    const int code = runProgram(argc, argv, options, dialogs, logFile);

    // A person who started it from the desktop sees no log: the reason in a box.
    if (code != kExitOk && options.attended && !hasConsole())
    {
        dialogs.showMessage(MessageKind::Error, app::failureText("The program ended with an error.", logFile));
    }

    return code;
}
