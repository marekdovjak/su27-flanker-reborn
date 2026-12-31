#include "app/Flight.h"

#include "app/Files.h"
#include "app/FlightPictures.h"
#include "app/ModernPictures.h"
#include "app/NetGame.h"
#include "app/Settings.h"
#include "app/SmoothPictures.h"
#include "platform/Platform.h"
#include "scene/FlightViews.h"
#include "sim/GameData.h"

#include <array>

namespace reborn::app
{

namespace
{
constexpr int kExitFailed = 1;
} // namespace

std::span<const uint8_t> FolderFiles::file(std::string_view name)
{
    const std::string key(name);
    auto found = files_.find(key);

    if (found == files_.end())
    {
        std::vector<uint8_t> bytes;
        std::string error;

        if (!readWholeFile(pathIn(folder_, name), bytes, error))
        {
            bytes.clear();
        }

        found = files_.emplace(key, std::move(bytes)).first;
    }

    return found->second;
}

void AppHost::log(std::string_view line)
{
    platform::log(std::string(line).c_str());
}

std::span<uint8_t> AppHost::memory(size_t size)
{
    blocks_.push_back(std::make_unique<uint8_t[]>(size));
    return {blocks_.back().get(), size};
}

bool readFlightFiles(const Options& options, FlightFiles& files, sim::FlightSetup& setup)
{
    const bool playing = !options.play.empty();
    const std::string& name = playing ? options.play : options.mission;

    // The flight's file: the path as given, else in the game folder, else in its MISSION folder.
    std::string error;
    const std::array<std::string, 3> candidates{name, pathIn(options.gameFolder, name),
                                                pathIn(pathIn(options.gameFolder, "MISSION"), name)};
    bool found = false;

    for (size_t i = 0; i < candidates.size() && !found && !name.empty(); ++i)
    {
        if (i > 0 && isAbsolutePath(name))
        {
            break;
        }

        if (readWholeFile(candidates[i], files.bytes, error))
        {
            files.path = candidates[i];
            found = true;
        }
    }

    if (!options.join.empty())
    {
        // The flight comes from the host; the file is this player's own of its mission.
        files.path = "the host's mission";

        if (!found && !name.empty())
        {
            platform::log(
                (name + ": cannot be read in the current folder, the game folder or its MISSION folder").c_str());

            return false;
        }
    }
    else if (!found)
    {
        platform::log((name + ": cannot be read in the current folder, the game folder or its MISSION folder").c_str());
        return false;
    }

    // The scripted controls' and the clock's traces; the rest is sim's run (sim.md "A flight run headless"), the
    // same in reborn-headless.
    if (!options.controlsFrom.empty() && !readWholeFile(options.controlsFrom, files.controls, error))
    {
        platform::log(error.c_str());
        return false;
    }

    if (!options.clockFrom.empty() && !readWholeFile(options.clockFrom, files.clock, error))
    {
        platform::log(error.c_str());
        return false;
    }

    files.joystickCalibrationPath = options.joystickCalibration;

    if (!options.joystickCalibration.empty() &&
        !readWholeFile(options.joystickCalibration, files.joystickCalibration, error))
    {
        platform::log(error.c_str());
        return false;
    }

    files.writer = std::string("reborn ") + REBORN_VERSION;

    // --view <view>: the view's key at the first step, before the script's own keys.
    files.keys = options.viewKeys.empty()
                     ? options.keys
                     : (options.keys.empty() ? options.viewKeys : options.viewKeys + "," + options.keys);
    setup.play = playing;
    setup.path = files.path;
    setup.file = files.bytes;
    setup.controlsPath = options.controlsFrom;
    setup.controls = files.controls;
    setup.keys = files.keys;
    setup.joystick = options.joystick;

    if (!options.mirrors.empty())
    {
        sim::mirrorsUseOf(options.mirrors, setup.mirrors);
    }

    setup.sideColours = options.sideMarks == "colours";
    setup.watchIncoming = options.watchIncoming;
    setup.joystickCalibrationPath = files.joystickCalibrationPath;
    setup.joystickCalibration = files.joystickCalibration;
    setup.clockPath = options.clockFrom;
    setup.clock = files.clock;
    setup.irregularPictures = options.irregularPictures;
    setup.steps = options.steps;
    setup.seed = options.seed;
    setup.objectDetail = options.objectDetail;
    setup.split = options.split;
    setup.rates = options.rates;
    setup.corrections = options.corrections.value_or(data::Corrections{});
    setup.writer = files.writer;
    setup.trace = options.trace.empty() ? nullptr : &files.trace;
    setup.debriefing = options.debriefing.empty() ? nullptr : &files.debriefing;

    return true;
}

bool writeFlightTrace(const Options& options, const FlightFiles& files, uint32_t steps)
{
    if (options.trace.empty())
    {
        return true;
    }

    std::vector<uint8_t> bytes = files.traceHead.bytes();

    bytes.insert(bytes.end(), files.trace.bytes().begin(), files.trace.bytes().end());

    std::string error;

    if (!writeWholeFile(options.trace, bytes, error))
    {
        platform::log(error.c_str());
        return false;
    }

    platform::log(("Wrote " + options.trace + ": " + std::to_string(steps) + " steps").c_str());

    return true;
}

bool writeFlightDebriefing(const std::string& path, const FlightFiles& files)
{
    std::string error;

    if (!writeWholeFile(path, files.debriefing.bytes(), error))
    {
        platform::log(error.c_str());
        return false;
    }

    platform::log(("Wrote " + path + ": the flight's debriefing").c_str());

    return true;
}

bool TrackFile::open(const std::string& path, std::string& error)
{
    path_ = path;
    failed_ = false;
    open_ = file_.open(path.c_str());

    if (!open_)
    {
        error = path + ": cannot be made (" + platform::lastError() + ")";
    }

    return open_;
}

bool TrackFile::write(std::span<const uint8_t> bytes)
{
    if (!open_ || failed_ || !file_.write(bytes.data(), bytes.size()))
    {
        failed_ = true;
        return false;
    }

    return true;
}

bool TrackFile::close(std::string& error)
{
    if (!open_)
    {
        return true;
    }

    open_ = false;

    const bool closed = file_.close();

    if (failed_ || !closed)
    {
        error = path_ + ": cannot be written (" + platform::lastError() + ")";
        return false;
    }

    return true;
}

void TrackFile::drop()
{
    if (!open_)
    {
        return;
    }

    open_ = false;
    file_.close();

    if (!platform::removeFile(path_.c_str()))
    {
        platform::log((path_ + ": cannot be deleted (" + platform::lastError() + ")").c_str());
    }
}

bool isNetworkTrack(const FlightFiles& files, int32_t& player)
{
    data::Mission mission;

    if (mission.open(files.bytes, data::MissionStart::Play) != data::MissionError::None || !mission.isNetworkGame())
    {
        return false;
    }

    player = mission.networkPlayer();

    return true;
}

bool openFlightTrack(const std::string& path, FlightFiles& files, sim::FlightSetup& setup)
{
    std::string error;

    if (!files.track.open(path, error))
    {
        platform::log(error.c_str());
        return false;
    }

    setup.track = &files.track;

    return true;
}

bool closeFlightTrack(FlightFiles& files)
{
    if (!files.track.isOpen())
    {
        return true;
    }

    std::string error;

    if (!files.track.close(error))
    {
        platform::log(error.c_str());
        return false;
    }

    platform::log(("Wrote " + files.track.path() + ": the flight as a track").c_str());

    return true;
}

int runHeadlessFlight(const Options& options)
{
    FlightFiles files(options);
    sim::FlightSetup setup;

    if (!readFlightFiles(options, files, setup) ||
        (!options.record.empty() && !openFlightTrack(options.record, files, setup)))
    {
        return kExitFailed;
    }

    NetGame netGame;

    if (int32_t player = 0; !options.play.empty() && isNetworkTrack(files, player))
    {
        netGame.play(player);
        setup.network = &netGame.session();
    }

    // --pictures: the world's pictures at the manifest's steps, drawn as the reference frames are recorded (the drawn
    // poses without the older files' prediction, app.md).
    std::unique_ptr<FlightPictures> pictures;
    std::unique_ptr<ModernPictures> modern;
    std::unique_ptr<SmoothPictures> smooth;

    if (!options.pictures.empty())
    {
        std::vector<uint8_t> manifest;
        std::string error;

        if (!readWholeFile(options.pictureSteps, manifest, error))
        {
            platform::log(error.c_str());
            return kExitFailed;
        }

        const size_t slash = files.path.find_last_of("/\\");

        pictures = std::make_unique<FlightPictures>(
            options.pictures, files.writer, slash == std::string::npos ? files.path : files.path.substr(slash + 1),
            files.files, files.host);

        if (!pictures->setSteps(std::string(manifest.begin(), manifest.end()), error))
        {
            platform::log((options.pictureSteps + ": " + error).c_str());
            return kExitFailed;
        }

        setup.pictures = pictures.get();
        setup.drawnPrediction = false;

        // With --renderer modern: the modern pictures of the same snapshots beside the frames, in a hidden window;
        // with classic-smooth classic smooth's.
        if (options.glPictures && options.renderer == "classic-smooth")
        {
            smooth = std::make_unique<SmoothPictures>(*pictures, options.pictures);

            if (!smooth->open(options))
            {
                return kExitFailed;
            }

            setup.pictures = smooth.get();
        }
        else if (options.glPictures)
        {
            modern = std::make_unique<ModernPictures>(*pictures, options.pictures);

            if (!modern->open(options, loadSettings(options), std::string(manifest.begin(), manifest.end())))
            {
                return kExitFailed;
            }

            setup.pictures = modern.get();
        }
    }

    // Without them the views alone: what they leave the steps.
    scene::FlightViews views;

    if (setup.pictures == nullptr)
    {
        setup.pictures = &views;
    }

    const sim::FlightOutcome outcome = sim::runFlight(files.files, setup, files.host);
    const bool recorded = closeFlightTrack(files);

    if (outcome.exitCode != 0)
    {
        return outcome.exitCode;
    }

    if (pictures)
    {
        std::string error;

        if (!pictures->finish(error))
        {
            platform::log(error.c_str());
            return kExitFailed;
        }

        platform::log(
            ("Wrote " + std::to_string(pictures->framesWritten()) + " pictures into " + options.pictures).c_str());

        if (smooth && !smooth->finish(error))
        {
            platform::log(error.c_str());
            return kExitFailed;
        }

        if (modern)
        {
            if (!modern->finish(error))
            {
                platform::log(error.c_str());
                return kExitFailed;
            }

            platform::log(("Wrote " + std::to_string(modern->written()) + " modern pictures into " + options.pictures +
                           " (modern.txt; with the overlay modern-overlay.txt)")
                              .c_str());
        }
    }

    const bool traced = writeFlightTrace(options, files, outcome.traceSteps);
    const bool debriefed = options.debriefing.empty() || writeFlightDebriefing(options.debriefing, files);

    return traced && debriefed && recorded ? 0 : kExitFailed;
}

} // namespace reborn::app
