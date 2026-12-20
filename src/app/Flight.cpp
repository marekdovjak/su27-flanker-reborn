#include "app/Flight.h"

#include "app/Files.h"
#include "app/FlightPictures.h"
#include "platform/Platform.h"
#include "sim/GameData.h"
#include "sim/HeadlessFlight.h"

#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reborn::app
{

namespace
{
constexpr int kExitFailed = 1;

// The game folder's files, each read once and kept while the flight runs.
class FolderFiles final : public sim::GameFiles
{
public:
    explicit FolderFiles(std::string folder) : folder_(std::move(folder)) {}

    std::span<const uint8_t> file(std::string_view name) override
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

private:
    std::string folder_;
    std::map<std::string, std::vector<uint8_t>> files_;
};

// The run's log through the platform, its memory from the heap.
class AppHost final : public sim::FlightHost
{
public:
    void log(std::string_view line) override
    {
        platform::log(std::string(line).c_str());
    }
    std::span<uint8_t> memory(size_t size) override
    {
        blocks_.push_back(std::make_unique<uint8_t[]>(size));
        return {blocks_.back().get(), size};
    }

private:
    std::vector<std::unique_ptr<uint8_t[]>> blocks_;
};

// A trace written into memory, then into its file at the end.
class MemorySink final : public data::TraceSink
{
public:
    bool write(std::span<const uint8_t> bytes) override
    {
        bytes_.insert(bytes_.end(), bytes.begin(), bytes.end());
        return true;
    }
    const std::vector<uint8_t>& bytes() const
    {
        return bytes_;
    }

private:
    std::vector<uint8_t> bytes_;
};

// The flight's file: the path as given, else in the game folder, else in its MISSION folder.
bool readFlightFile(const Options& options, const std::string& name, std::string& path, std::vector<uint8_t>& bytes)
{
    std::string error;
    const std::array<std::string, 3> candidates{name, pathIn(options.gameFolder, name),
                                                pathIn(pathIn(options.gameFolder, "MISSION"), name)};
    for (size_t i = 0; i < candidates.size(); ++i)
    {
        if (i > 0 && isAbsolutePath(name))
        {
            break;
        }
        if (readWholeFile(candidates[i], bytes, error))
        {
            path = candidates[i];
            return true;
        }
    }
    platform::log((name + ": cannot be read in the current folder, the game folder or its MISSION folder").c_str());
    return false;
}
} // namespace

int runHeadlessFlight(const Options& options)
{
    const bool playing = !options.play.empty();
    const std::string& name = playing ? options.play : options.mission;
    FolderFiles files(options.gameFolder);
    AppHost host;

    // The flight's file, the scripted controls' and the clock's traces; the rest is sim's headless run (sim.md "A
    // flight run headless"), the same in reborn-headless.
    std::string path;
    std::vector<uint8_t> bytes;
    if (!readFlightFile(options, name, path, bytes))
    {
        return kExitFailed;
    }
    std::vector<uint8_t> controls;
    if (!options.controlsFrom.empty())
    {
        std::string error;
        if (!readWholeFile(options.controlsFrom, controls, error))
        {
            platform::log(error.c_str());
            return kExitFailed;
        }
    }
    std::vector<uint8_t> clock;
    if (!options.clockFrom.empty())
    {
        std::string error;
        if (!readWholeFile(options.clockFrom, clock, error))
        {
            platform::log(error.c_str());
            return kExitFailed;
        }
    }
    MemorySink sink;
    const std::string writer = std::string("reborn ") + REBORN_VERSION;
    sim::FlightSetup setup;
    setup.play = playing;
    setup.path = path;
    setup.file = bytes;
    setup.controlsPath = options.controlsFrom;
    setup.controls = controls;
    // --view outside: the outside view's key at the first step, before the script's own keys.
    const std::string keys =
        options.outsideView ? (options.keys.empty() ? std::string("F2@0") : "F2@0," + options.keys) : options.keys;
    setup.keys = keys;
    setup.clockPath = options.clockFrom;
    setup.clock = clock;
    setup.irregularPictures = options.irregularPictures;
    setup.steps = options.steps;
    setup.seed = options.seed;
    setup.split = options.split;
    setup.writer = writer;
    setup.trace = options.trace.empty() ? nullptr : &sink;

    // --pictures: the world's pictures at the manifest's steps, drawn as the reference frames are recorded (the drawn
    // poses without the older files' prediction, verification.md "Known differences").
    std::unique_ptr<FlightPictures> pictures;
    if (!options.pictures.empty())
    {
        std::vector<uint8_t> manifest;
        std::string error;
        if (!readWholeFile(options.pictureSteps, manifest, error))
        {
            platform::log(error.c_str());
            return kExitFailed;
        }
        const size_t slash = path.find_last_of("/\\");
        pictures = std::make_unique<FlightPictures>(options.pictures, writer,
                                                    slash == std::string::npos ? path : path.substr(slash + 1), files);
        if (!pictures->setSteps(std::string(manifest.begin(), manifest.end()), error))
        {
            platform::log((options.pictureSteps + ": " + error).c_str());
            return kExitFailed;
        }
        setup.pictures = pictures.get();
        setup.drawnPrediction = false;
    }

    const sim::FlightOutcome outcome = sim::runFlight(files, setup, host);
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
        platform::log(("Wrote " + std::to_string(pictures->framesWritten()) + " pictures into " + options.pictures)
                          .c_str());
    }
    if (!options.trace.empty())
    {
        std::string error;
        if (!writeWholeFile(options.trace, sink.bytes(), error))
        {
            platform::log(error.c_str());
            return kExitFailed;
        }
        platform::log(("Wrote " + options.trace + ": " + std::to_string(outcome.traceSteps) + " steps").c_str());
    }
    return 0;
}

} // namespace reborn::app
