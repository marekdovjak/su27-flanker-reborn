// Su-27 Flanker Reborn: the program (.claude/docs/app.md). So far: the command line, the check of the game folder,
// a window with a GL 3.3 context cleared to one colour, F12 logged; the data viewer and its capture; a flight run
// without a window and its state trace.
#include "app/Capture.h"
#include "app/CommandLine.h"
#include "app/Files.h"
#include "app/Flight.h"
#include "app/GameCheck.h"
#include "app/ViewerPages.h"
#include "data/GameFiles.h"
#include "platform/Platform.h"
#include "render/classic/FramePresenter.h"
#include "render/gl/Gl.h"

#include <cstdarg>
#include <cstdio>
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

// The user's folder's parts on the platform (Windows: %APPDATA%\<organisation>\<application>).
constexpr const char* kUserOrganisation = "Su27 Flanker Reborn";
constexpr const char* kUserApplication = "Reborn";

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
    const std::string title = "Su-27 Flanker Reborn: " + page.name;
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
    if (!platform::startVideo())
    {
        logf("The video cannot be started: %s", platform::lastError());
        return kExitFailed;
    }
    platform::Window window;
    platform::WindowSettings settings;
    settings.title = "Su-27 Flanker Reborn";
    settings.hidden = options.frames == 0;
    if (!window.open(settings))
    {
        logf("No window with OpenGL 3.3: %s", platform::lastError());
        platform::stopVideo();
        return kExitFailed;
    }
    render::gl::Functions gl;
    const char* missing = "";
    if (!render::gl::load(gl, &missing))
    {
        logf("The OpenGL driver lacks %s", missing);
        window.close();
        platform::stopVideo();
        return kExitFailed;
    }
    logf("OpenGL %s (%s, %s)", render::gl::contextString(gl, render::gl::kVersion),
         render::gl::contextString(gl, render::gl::kRenderer), render::gl::contextString(gl, render::gl::kVendor));

    render::classic::FramePresenter presenter;
    auto end = [&](int code)
    {
        presenter.destroy();
        window.close();
        platform::stopVideo();
        return code;
    };
    if (viewer != nullptr)
    {
        char log[1024];
        if (!presenter.create(gl, log, sizeof log))
        {
            logf("The viewer's shaders: %s", log);
            return end(kExitFailed);
        }
        showPage(*viewer, presenter, window);
        if (capture && !writeCapture(*viewer, presenter))
        {
            return end(kExitFailed);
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
                // F12 will cycle the picture: modern, classic flat, classic smooth (architecture.md).
                logf("F12: the picture's mode (its renderers come later)");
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
    return end(kExitOk);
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
    if (options.capture.empty())
    {
        return true;
    }
    if (app::isAbsolutePath(options.capture))
    {
        viewer.capturePath = options.capture;
        return true;
    }
    std::string folder = options.userFolder;
    if (folder.empty())
    {
        const char* platformFolder = platform::userFolder(kUserOrganisation, kUserApplication);
        if (platformFolder == nullptr)
        {
            logf("The user's folder cannot be had: %s", platform::lastError());
            return false;
        }
        folder = platformFolder;
    }
    else if (!platform::makeFolder(folder.c_str()))
    {
        logf("%s: the user's folder cannot be made (%s)", folder.c_str(), platform::lastError());
        return false;
    }
    viewer.capturePath = app::pathIn(folder, options.capture);
    return true;
}
} // namespace

int reborn::platform::programMain(int argc, char** argv)
{
    app::Options options;
    std::string error;
    if (!app::parseCommandLine(argc, argv, options, error))
    {
        logf("%s", error.c_str());
        std::fputs(app::usage(), stderr);
        return kExitCommandLine;
    }
    if (options.help)
    {
        std::fputs(app::usage(), stdout);
        return kExitOk;
    }

    logf("Su-27 Flanker Reborn %s (%s)", REBORN_VERSION, backendName());
    if (options.gameFolder.empty())
    {
        logf("No game folder given (--game <folder>): running without the game");
    }
    else
    {
        const app::GameCheck check = app::checkGameFolder(options.gameFolder);
        if (!check.found)
        {
            for (const std::string& problem : check.problems)
            {
                logf("%s", problem.c_str());
            }
            logf("%s was not found in %s", std::string(data::kGameName).c_str(), options.gameFolder.c_str());
            return kExitFailed;
        }
        logf("Found %s in %s", std::string(data::kGameName).c_str(), options.gameFolder.c_str());
    }
    if (!options.play.empty() || !options.mission.empty())
    {
        return app::runHeadlessFlight(options);
    }
    if (options.view)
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
