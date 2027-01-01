// The portable part of the headless program on Symbian: a flight's command line read into sim's runner, the files
// and the trace through the Symbian part (tools/symbian/shared/Bridge.h, FlightIo.h). Built as the portable libraries
// are (allow-list headers).
#include "HeadlessRun.h"

#include "FlightIo.h"
#include "render/classic/FlightPictures.h"
#include "scene/FlightViews.h"
#include "sim/HeadlessFlight.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::headless
{

namespace
{
using bridge::FolderFiles;
using bridge::Host;
using bridge::Io;
using bridge::log;
using bridge::Path;
using bridge::readFile;

// The pictures' frames, each a whole file in the folder of --pictures.
class PictureFolder final : public render::classic::PictureFiles
{
public:
    PictureFolder(Io& io, std::string_view folder) : io_(io), folder_(folder) {}
    bool write(std::string_view name, std::span<const uint8_t> bytes) override
    {
        Path path;

        path.folder(folder_).add(name);

        return io_.writeFile(io_.context, path.view().data(), static_cast<unsigned>(path.view().size()), bytes.data(),
                             static_cast<unsigned>(bytes.size()));
    }

private:
    Io& io_;
    std::string_view folder_;
};

class TraceFile final : public data::TraceSink
{
public:
    explicit TraceFile(Io& io) : io_(io) {}
    bool write(std::span<const uint8_t> bytes) override
    {
        return io_.writeTrace(io_.context, bytes.data(), static_cast<unsigned>(bytes.size()));
    }

private:
    Io& io_;
};
} // namespace

int runFlightLine(bridge::Io& io, const char* line, unsigned length)
{
    bridge::FlightLine words;
    sim::FlightArguments arguments;

    if (!words.split(io, std::string_view(line, length)) || !words.arguments(io, arguments))
    {
        return 2;
    }

    // The flight's file: the path as given, else in the game folder, else in its MISSION folder.
    const bool playing = !arguments.play.empty();
    std::span<const uint8_t> file;
    Path foundPath;

    if (!bridge::findFlightFile(io, arguments, file, foundPath))
    {
        return 1;
    }

    const Path* found = &foundPath;
    std::span<const uint8_t> controls;

    if (!arguments.controlsFrom.empty() && !readFile(io, arguments.controlsFrom, controls))
    {
        Path message;

        message.add(arguments.controlsFrom).add(": cannot be read");
        log(io, message.view());

        return 1;
    }

    std::span<const uint8_t> clock;

    if (!arguments.clockFrom.empty() && !readFile(io, arguments.clockFrom, clock))
    {
        Path message;

        message.add(arguments.clockFrom).add(": cannot be read");
        log(io, message.view());

        return 1;
    }

    std::span<const uint8_t> manifest;

    if (!arguments.pictureSteps.empty() && !readFile(io, arguments.pictureSteps, manifest))
    {
        Path message;

        message.add(arguments.pictureSteps).add(": cannot be read");
        log(io, message.view());

        return 1;
    }

    // --view <view>: the view's key at the first step, before the script's own keys.
    Path keys;

    if (!arguments.viewKeys.empty())
    {
        keys.add(arguments.viewKeys);

        if (!arguments.keys.empty())
        {
            keys.add(",").add(arguments.keys);
        }

        if (keys.full())
        {
            log(io, "The key script is too long");
            return 2;
        }
    }

    if (!arguments.debriefing.empty())
    {
        log(io, "--debriefing is not written by this program");
        return 2;
    }

    if (!arguments.record.empty())
    {
        log(io, "--record is not written by this program");
        return 2;
    }

    const bool tracing = !arguments.trace.empty();

    if (tracing && !io.openTrace(io.context, arguments.trace.data(), static_cast<unsigned>(arguments.trace.size())))
    {
        Path message;

        message.add(arguments.trace).add(": cannot be written");
        log(io, message.view());

        return 1;
    }

    FolderFiles files(io, arguments.game);
    Host host(io);
    TraceFile trace(io);
    sim::FlightSetup setup;

    setup.play = playing;
    setup.path = found->view();
    setup.file = file;
    setup.controlsPath = arguments.controlsFrom;
    setup.controls = controls;
    setup.keys = !arguments.viewKeys.empty() ? keys.view() : arguments.keys;
    setup.joystick = arguments.joystick; // its calibration the default (no file of it read here)
    setup.clockPath = arguments.clockFrom;
    setup.clock = clock;
    setup.irregularPictures = arguments.irregularPictures;
    setup.mirrors = arguments.mirrors;
    setup.steps = arguments.steps;
    setup.seed = arguments.seed;
    setup.split = arguments.split;
    setup.rates = arguments.rates;
    setup.corrections = arguments.corrections;
    setup.objectDetail = arguments.objectDetail;
    setup.writer = "reborn-headless " REBORN_VERSION;
    setup.trace = tracing ? &trace : nullptr;
    setup.time = arguments.time;

    // --pictures: the classic renderer's pictures at the manifest's steps, drawn as the reference frames are recorded
    // (the drawn poses without the older files' prediction); with --time their drawing timed.
    PictureFolder folder(io, arguments.pictures);
    std::optional<render::classic::FlightPictures> made;
    const bool picturing = !arguments.pictures.empty();

    if (picturing)
    {
        using Size = render::classic::FlightPictures::PictureSize;
        render::classic::FlightPictures& pictures =
            made.emplace(files, host, arguments.smallPictures ? Size::Small : Size::Full);
        const std::string_view path = found->view();
        size_t slash = path.size();

        while (slash > 0 && path[slash - 1] != '\\' && path[slash - 1] != '/')
        {
            --slash;
        }

        pictures.setProperties(setup.writer, path.substr(slash));

        if (arguments.time)
        {
            pictures.timePictures();
        }

        if (!pictures.setSteps(std::string_view(reinterpret_cast<const char*>(manifest.data()), manifest.size()),
                               folder))
        {
            Path message;

            message.add(arguments.pictureSteps).add(": ").add(pictures.error());
            log(io, message.view());

            return 1;
        }

        setup.pictures = &pictures;
        setup.drawnPrediction = false;
    }

    // Without them the views alone: what they leave the steps.
    scene::FlightViews views;

    if (setup.pictures == nullptr)
    {
        setup.pictures = &views;
    }

    const sim::FlightOutcome outcome = sim::runFlight(files, setup, host);
    const bool closed = !tracing || io.closeTrace(io.context);

    if (outcome.exitCode != 0)
    {
        return outcome.exitCode;
    }

    if (picturing)
    {
        render::classic::FlightPictures& pictures = *made;

        if (!pictures.finish())
        {
            Path message;

            message.add(pictures.error());
            log(io, message.view());

            return 1;
        }

        Path message;

        message.add("Wrote ");
        message.number(pictures.framesWritten());
        message.add(" pictures into ").add(arguments.pictures);
        log(io, message.view());
    }

    if (!closed)
    {
        Path message;

        message.add(arguments.trace).add(": cannot be written");
        log(io, message.view());

        return 1;
    }

    if (tracing)
    {
        Path message;

        message.add("Wrote ").add(arguments.trace).add(": ");
        message.number(outcome.traceSteps);
        message.add(" steps");
        log(io, message.view());
    }

    return 0;
}

} // namespace reborn::headless
