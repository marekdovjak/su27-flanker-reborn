#include "app/Flight.h"

#include "app/Files.h"
#include "data/Mission.h"
#include "data/Sha256.h"
#include "data/Trace.h"
#include "data/TraceKeys.h"
#include "data/TrackSteps.h"
#include "platform/Platform.h"
#include "sim/GameData.h"
#include "sim/TraceRecorder.h"
#include "sim/World.h"
#include "core/Random.h"
#include "core/X86.h"

#include <array>
#include <cstdarg>
#include <cstdio>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reborn::app
{

namespace
{
void logf(const char* format, ...)
{
    char text[1024];
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(text, sizeof text, format, arguments);
    va_end(arguments);
    platform::log(text);
}

std::string text(std::string_view view)
{
    return std::string(view);
}

constexpr int kExitOk = 0;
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

// The map's blocks from a library, each read once and kept while the flight runs (the ground keeps their bytes).
class LibraryMapFiles final : public sim::MapFiles
{
public:
    explicit LibraryMapFiles(const data::Library& library) : library_(library) {}

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        const std::string key(name);
        auto found = files_.find(key);
        if (found == files_.end())
        {
            std::vector<uint8_t> bytes;
            if (const std::optional<data::LibraryEntry> entry = library_.find(name))
            {
                bytes.resize(entry->size);
                if (library_.read(*entry, bytes) != data::LibraryRead::Ok)
                {
                    bytes.clear();
                }
            }
            found = files_.emplace(key, std::move(bytes)).first;
        }
        return found->second;
    }

private:
    const data::Library& library_;
    std::map<std::string, std::vector<uint8_t>> files_;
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
    logf("%s: cannot be read in the current folder, the game folder or its MISSION folder", name.c_str());
    return false;
}

// The frame loop's listener: after each step the trace's record, the script's keys of the next step into the key queue
// (the original reads them at the loop's top), the end at the quit (the end dialog) or at the step limit.
class HeadlessRun final : public sim::FrameListener
{
public:
    HeadlessRun(sim::TraceRecorder* recorder, const std::vector<data::ScriptedKey>& keys, uint32_t steps)
        : recorder_(recorder), keys_(keys), steps_(steps)
    {
    }

    void pushKeys(sim::World& world)
    {
        for (; nextKey_ < keys_.size() && keys_[nextKey_].step <= done; ++nextKey_)
        {
            const data::ScriptedKey& key = keys_[nextKey_];
            world.keyQueue.push(key.pressed ? key.code : static_cast<uint8_t>(key.code | sim::kKeyReleased));
        }
    }

    bool afterStep(sim::World& world) override
    {
        if (recorder_ != nullptr)
        {
            error = recorder_->record(world, done);
            if (error != data::TraceWriteError::None)
            {
                return false;
            }
        }
        ++done;
        if (world.flightEnd == sim::kFlightQuit)
        {
            quit = true; // the end dialog: the next key read ends the flight
            return false;
        }
        if (done >= steps_)
        {
            return false;
        }
        pushKeys(world);
        return true;
    }

    uint32_t done = 0;
    bool quit = false;
    data::TraceWriteError error = data::TraceWriteError::None;

private:
    sim::TraceRecorder* recorder_;
    const std::vector<data::ScriptedKey>& keys_;
    uint32_t steps_;
    size_t nextKey_ = 0;
};

std::string baseName(const std::string& path)
{
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}
} // namespace

int runHeadlessFlight(const Options& options)
{
    const bool playing = !options.play.empty();
    const std::string& name = playing ? options.play : options.mission;

    // The game's data.
    FolderFiles files(options.gameFolder);
    auto game = std::make_unique<sim::GameData>();
    std::vector<uint8_t> scratch(2 * 0x10000);
    const sim::GameDataResult loaded = sim::loadGameData(files, *game, scratch);
    if (loaded.error != sim::GameDataError::None)
    {
        logf("%s: %s", text(loaded.file).c_str(), text(sim::gameDataErrorText(loaded.error)).c_str());
        return kExitFailed;
    }

    // The flight's file.
    std::string path;
    std::vector<uint8_t> bytes;
    if (!readFlightFile(options, name, path, bytes))
    {
        return kExitFailed;
    }
    const std::string fileName = baseName(path);
    data::Mission mission;
    const data::MissionError opened = mission.open(bytes, playing ? data::MissionStart::Play : data::MissionStart::Fly);
    if (opened != data::MissionError::None)
    {
        logf("%s: %s (at byte %zu)", path.c_str(), text(data::missionErrorText(opened)).c_str(), mission.badOffset());
        return kExitFailed;
    }
    if (mission.recordsEnd() == data::MissionRecordsEnd::PastEnd)
    {
        logf("Warning: %s is damaged: a record runs past the file's end; read as the original reads it, without the "
             "records from there on",
             fileName.c_str());
    }
    data::TrackSteps track;
    bool isTrack = false;
    if (playing)
    {
        if (!mission.isTrack())
        {
            logf("Warning: %s has no step records: played as a mission flown without keys", fileName.c_str());
            if (options.steps < 0)
            {
                logf("%s: a file without step records needs --steps", fileName.c_str());
                return kExitFailed;
            }
        }
        else
        {
            const data::TrackError trackError = track.open(bytes, mission.stepsOffset());
            if (trackError != data::TrackError::None)
            {
                logf("%s: %s (at byte %zu)", path.c_str(), text(data::trackErrorText(trackError)).c_str(),
                     track.badOffset());
                return kExitFailed;
            }
            isTrack = true;
            if (track.end() == data::TrackEnd::CutShort)
            {
                logf("Warning: %s is damaged: it ends inside its last step record; read as the original reads it",
                     fileName.c_str());
            }
        }
    }

    // The scripted controls: another trace's (a mission flown by a script) or a key script.
    std::vector<uint8_t> controlsBytes;
    data::TraceReader controlsTrace;
    std::vector<data::TraceControl> controls;
    std::vector<data::ScriptedKey> scriptedKeys;
    std::vector<std::string> controlNames;
    if (!options.controlsFrom.empty())
    {
        std::string error;
        if (!readWholeFile(options.controlsFrom, controlsBytes, error))
        {
            logf("%s", error.c_str());
            return kExitFailed;
        }
        const data::TraceError traceError = controlsTrace.open(controlsBytes);
        if (traceError != data::TraceError::None)
        {
            logf("%s: %s", options.controlsFrom.c_str(), text(data::traceErrorText(traceError)).c_str());
            return kExitFailed;
        }
        for (uint32_t i = 0; i < controlsTrace.controlCount(); ++i)
        {
            controls.push_back(controlsTrace.control(i));
        }
        // Version 1 knows only keys: each a key of the frame before its step.
        for (const data::TraceControl& control : controls)
        {
            const std::string_view controlName = control.control;
            std::optional<uint8_t> code;
            if (controlName.substr(0, data::kTraceKeyPrefix.size()) == data::kTraceKeyPrefix)
            {
                code = data::traceKeyCode(controlName.substr(data::kTraceKeyPrefix.size()));
            }
            if (!code || (control.value != 0 && control.value != 1))
            {
                logf("%s: the scripted control %s = %d is no key pressed (1) or let go (0)",
                     options.controlsFrom.c_str(), text(controlName).c_str(), static_cast<int>(control.value));
                return kExitFailed;
            }
            scriptedKeys.push_back({control.step, *code, control.value != 0});
        }
    }
    else if (!options.keys.empty())
    {
        std::vector<data::ScriptedKey> parsed(2 * (options.keys.size() / 3 + 1));
        size_t badAt = 0;
        const std::optional<size_t> count = data::parseKeyScript(options.keys, parsed, badAt);
        if (!count)
        {
            logf("--keys: '%s' is no key Name@step[+held] (at character %zu)", options.keys.c_str(), badAt + 1);
            return kExitFailed;
        }
        parsed.resize(*count);
        scriptedKeys = parsed;
        controlNames.reserve(scriptedKeys.size());
        for (const data::ScriptedKey& key : scriptedKeys)
        {
            std::array<char, 4> nameScratch{};
            controlNames.push_back(std::string(data::kTraceKeyPrefix) +
                                   text(data::traceKeyName(key.code, nameScratch)));
            controls.push_back({key.step, controlNames.back(), key.pressed ? 1 : 0});
        }
    }

    // The clock's input: each step's time from another trace (its frames as the original's clock gave them).
    std::vector<uint8_t> clockBytes;
    data::TraceReader clockTrace;
    std::vector<int64_t> stepTimes;
    if (!options.clockFrom.empty())
    {
        std::string error;
        if (!readWholeFile(options.clockFrom, clockBytes, error))
        {
            logf("%s", error.c_str());
            return kExitFailed;
        }
        const data::TraceError traceError = clockTrace.open(clockBytes);
        if (traceError != data::TraceError::None)
        {
            logf("%s: %s", options.clockFrom.c_str(), text(data::traceErrorText(traceError)).c_str());
            return kExitFailed;
        }
        const std::optional<size_t> timeField = clockTrace.stepFields().find("time.ms");
        if (!timeField)
        {
            logf("%s: no step field time.ms: no clock to fly by", options.clockFrom.c_str());
            return kExitFailed;
        }
        const data::TraceField& field = clockTrace.stepFields().field(*timeField);
        data::TraceCursor cursor = clockTrace.steps();
        data::TraceStep step;
        while (cursor.next(step))
        {
            stepTimes.push_back(data::traceValue(field, step.values).asInt());
        }
    }

    // The world.
    auto world = std::make_unique<sim::World>(*game);
    sim::LoadOptions load;
    load.start = playing ? data::MissionStart::Play : data::MissionStart::Fly;
    load.seed = options.seed;
    load.split = !options.clockFrom.empty() ? sim::LoadOptions::kSplitFromClock
                                            : static_cast<int8_t>(options.split < 0 ? 0 : options.split);
    load.track = isTrack ? &track : nullptr;
    const sim::LoadResult result = world->load(mission, load);
    if (result.error != sim::LoadError::None)
    {
        logf("%s: %s", fileName.c_str(), text(sim::loadErrorText(result.error)).c_str());
        return kExitFailed;
    }
    // The ground under the flight, from the map in the map's slot.
    LibraryMapFiles mapFiles(world->demoMap ? game->demoMapLibrary : game->mapLibrary);
    auto ground = std::make_unique<sim::Ground>(mapFiles);
    world->ground = ground.get();

    // How many steps: a track's to its end (its last record is read in the step after its last whole step, unless the
    // clock passes it by), a mission's --steps.
    uint32_t steps = isTrack ? track.lastStep() + 1 : 0;
    if (options.steps >= 0 && (!isTrack || static_cast<uint64_t>(options.steps) < steps))
    {
        steps = static_cast<uint32_t>(options.steps);
    }

    // The trace's head.
    MemorySink sink;
    sim::TraceRecorder recorder(sink);
    const bool tracing = !options.trace.empty();
    const std::string writer = std::string("reborn ") + REBORN_VERSION;
    std::array<char, 65> sha{};
    data::sha256ToHex(data::Sha256::of(bytes), sha);
    const std::string mode = text(data::missionVersionText(world->version));
    const bool clockSplit = world->version == data::MissionVersion::FM15 && world->forcedSplit < 0;
    const std::string split = world->version != data::MissionVersion::FM15 ? std::string("none")
                              : clockSplit ? std::string("clock")
                                           : "forced " + std::to_string(static_cast<unsigned>(world->split));
    const std::string seed = std::to_string(world->head.stamp);
    if (tracing)
    {
        sim::TraceRunInfo info;
        info.writer = writer;
        info.flight = playing && isTrack ? "track" : "mission";
        info.flightFile = fileName;
        info.sha256 = std::string_view(sha.data(), 64);
        info.mode = mode;
        info.split = split;
        info.seed = seed;
        info.controls = controls;
        info.timeField = clockSplit;
        const data::TraceWriteError error = recorder.begin(info);
        if (error != data::TraceWriteError::None)
        {
            logf("The trace's head: %s", text(data::traceWriteErrorText(error)).c_str());
            return kExitFailed;
        }
    }

    // The frames: headless a picture after each step (its time the next step's first ms), or each step's frame at the
    // time the clock trace gives; with --irregular-pictures, pictures that move no step put between by chance.
    if (!stepTimes.empty() && stepTimes.size() < steps)
    {
        steps = static_cast<uint32_t>(stepTimes.size());
    }
    HeadlessRun run(tracing ? &recorder : nullptr, scriptedKeys, steps);
    core::random::SimRandom pictureChance;
    pictureChance.seed(static_cast<uint32_t>(options.irregularPictures < 0 ? 0 : options.irregularPictures));
    run.pushKeys(*world);
    bool ended = false;
    uint32_t pictures = 0;
    uint32_t emptyPictures = 0;
    while (run.done < steps)
    {
        world->beginFrame();
        sim::FrameClock& time = world->frameClock;
        const int64_t frameTime = stepTimes.empty() ? time.firstMsOfStep(core::x86::add(world->clock, 1u))
                                                    : stepTimes[run.done];
        if (options.irregularPictures >= 0)
        {
            // Up to two pictures before it, each at a time before the next step's start.
            const int64_t before = time.firstMsOfStep(core::x86::add(world->clock, 1u)) - 1;
            for (int16_t extra = static_cast<int16_t>(pictureChance.draw(3)); extra > 0 && time.timeMs < before; --extra)
            {
                const int64_t at = time.timeMs + static_cast<int64_t>(pictureChance.draw(static_cast<int32_t>(
                                                     before - time.timeMs < 0x7FFF ? before - time.timeMs : 0x7FFF))) + 1;
                const uint32_t stepsBefore = run.done;
                ++pictures;
                if (world->runSteps(at - time.timeMs, &run) != sim::FrameEnd::Going)
                {
                    break;
                }
                emptyPictures += run.done == stepsBefore ? 1u : 0u;
                world->beginFrame();
            }
        }
        const uint32_t before = run.done;
        ++pictures;
        const sim::FrameEnd end = world->runSteps(frameTime - time.timeMs, &run);
        if (run.error != data::TraceWriteError::None)
        {
            logf("The trace's step %u: %s", static_cast<unsigned>(run.done),
                 text(data::traceWriteErrorText(run.error)).c_str());
            return kExitFailed;
        }
        if (end == sim::FrameEnd::FlightEnded || run.quit)
        {
            ended = true;
            break;
        }
        if (run.done == before && end == sim::FrameEnd::Going)
        {
            logf("%s: the time %lld of step %u reaches no step: the clock trace is not this flight's",
                 options.clockFrom.c_str(), static_cast<long long>(frameTime), static_cast<unsigned>(run.done));
            return kExitFailed;
        }
    }
    const uint32_t done = run.done;

    // A track's end and its own quit finish it, as the script's last step finishes a mission flown; the game's quit
    // in a mission flown and a step limit before a track's end cut it short.
    const bool trackEnded = ended && world->flightEnd == sim::kFlightTrackEnded;
    const bool trackQuit = ended && isTrack && world->flightEnd == sim::kFlightQuit;
    const bool limited = !ended && isTrack;
    const std::string endText = trackEnded  ? std::string("the track's end")
                                : trackQuit ? std::string("the track's own quit")
                                : ended     ? "the game ended the flight (" + std::to_string(world->flightEnd) + ")"
                                : limited   ? std::string("a step limit")
                                            : std::string();
    logf("%s %s: %s, %u steps%s%s", playing ? "Played" : "Flew", fileName.c_str(), mode.c_str(),
         static_cast<unsigned>(done), endText.empty() ? "" : ", ended by ", endText.c_str());
    if (options.irregularPictures >= 0 || !stepTimes.empty())
    {
        logf("Pictures: %u, %u of them put between without a step", static_cast<unsigned>(pictures),
             static_cast<unsigned>(emptyPictures));
    }
    if (isTrack)
    {
        logf("The track's records read: %u of %u", static_cast<unsigned>(world->track.recordsRead()),
             static_cast<unsigned>(track.recordCount()));
    }
    if (world->aiAircraftNotMade != 0 || result.units != 0)
    {
        logf("Not made yet: %u AI aircraft, %u units and objects of the mission", world->aiAircraftNotMade,
             result.units);
    }
    if (tracing)
    {
        const data::TraceWriteError error = recorder.finish(
            (ended && !trackEnded && !trackQuit) || limited ? data::TraceEnd::CutShort : data::TraceEnd::Finished,
            endText);
        std::string writeError;
        if (error != data::TraceWriteError::None)
        {
            logf("The trace's end: %s", text(data::traceWriteErrorText(error)).c_str());
            return kExitFailed;
        }
        if (!writeWholeFile(options.trace, sink.bytes(), writeError))
        {
            logf("%s", writeError.c_str());
            return kExitFailed;
        }
        logf("Wrote %s: %u steps", options.trace.c_str(), static_cast<unsigned>(recorder.stepCount()));
    }
    return kExitOk;
}

} // namespace reborn::app
