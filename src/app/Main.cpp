// Su-27 Flanker Reborn: the program (.claude/docs/app.md). So far: the command line, the check of the game folder,
// a window with a GL 3.3 context cleared to one colour, F12 logged.
#include "app/CommandLine.h"
#include "app/GameCheck.h"
#include "data/GameFiles.h"
#include "platform/Platform.h"
#include "render/gl/Gl.h"

#include <cstdarg>
#include <cstdio>
#include <string>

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
    kExitFailed = 1,      // the game was not found, or the window or GL could not be had
    kExitCommandLine = 2, // a wrong command line
};

int run(const reborn::app::Options& options)
{
    using namespace reborn;

    if (!platform::startVideo())
    {
        logf("The video cannot be started: %s", platform::lastError());
        return kExitFailed;
    }
    platform::Window window;
    platform::WindowSettings settings;
    settings.title = "Su-27 Flanker Reborn";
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
        }

        int32_t width = 0;
        int32_t height = 0;
        window.pixelSize(width, height);
        gl.viewport(0, 0, width, height);
        gl.clearColor(0.16f, 0.27f, 0.42f, 1.0f);
        gl.clear(render::gl::kColorBufferBit);
        window.swap();

        ++frames;
        if (options.frames >= 0 && frames >= options.frames)
        {
            running = false;
        }
    }
    logf("Ended after %lld pictures", static_cast<long long>(frames));
    window.close();
    platform::stopVideo();
    return kExitOk;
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
    return run(options);
}
