#include "sim/HeadlessFlight.h"

#include "core/Random.h"
#include "core/X86.h"
#include "data/Library.h"
#include "data/Map.h"
#include "data/Mission.h"
#include "data/Sha256.h"
#include "data/TraceKeys.h"
#include "data/TrackSteps.h"
#include "sim/FrameClock.h"
#include "sim/Ground.h"
#include "sim/Keys.h"
#include "sim/TraceRecorder.h"
#include "sim/World.h"

#include <array>
#include <initializer_list>
#include <new>
#include <optional>
#include <utility>

namespace reborn::sim
{

namespace
{
// A line of the log built in place: text and numbers appended, cut at its size.
class Line
{
public:
    Line& operator<<(std::string_view text)
    {
        for (const char c : text)
        {
            if (length_ < text_.size())
            {
                text_[length_++] = c;
            }
        }
        return *this;
    }
    Line& operator<<(uint64_t number)
    {
        std::array<char, 20> digits{};
        size_t count = 0;
        do
        {
            digits[count++] = static_cast<char>('0' + number % 10);
            number /= 10;
        } while (number != 0);
        while (count > 0)
        {
            const char digit = digits[--count];
            *this << std::string_view(&digit, 1);
        }
        return *this;
    }
    Line& operator<<(uint32_t number)
    {
        return *this << static_cast<uint64_t>(number);
    }
    Line& operator<<(int32_t number)
    {
        if (number < 0)
        {
            *this << std::string_view("-");
            return *this << (0 - static_cast<uint64_t>(static_cast<int64_t>(number)));
        }
        return *this << static_cast<uint64_t>(number);
    }
    // Thousandths as a decimal with three places ("1.234").
    Line& thousandths(uint64_t value)
    {
        *this << value / 1000 << std::string_view(".");
        const uint64_t part = value % 1000;
        if (part < 100)
        {
            *this << std::string_view("0");
        }
        if (part < 10)
        {
            *this << std::string_view("0");
        }
        return *this << part;
    }
    std::string_view view() const
    {
        return std::string_view(text_.data(), length_);
    }

private:
    std::array<char, 512> text_{};
    size_t length_ = 0;
};

// An object made in the host's memory and destroyed at the end of the run.
template <typename T>
class Made
{
public:
    Made() = default;
    Made(const Made&) = delete;
    Made& operator=(const Made&) = delete;
    ~Made()
    {
        if (object_ != nullptr)
        {
            object_->~T();
        }
    }

    template <typename... Arguments>
    bool make(FlightHost& host, Arguments&&... arguments)
    {
        const std::span<uint8_t> memory = host.memory(sizeof(T));
        if (memory.size() < sizeof(T) || reinterpret_cast<uintptr_t>(memory.data()) % alignof(T) != 0)
        {
            return false;
        }
        object_ = new (memory.data()) T(std::forward<Arguments>(arguments)...);
        return true;
    }
    T* operator->() const
    {
        return object_;
    }
    T& operator*() const
    {
        return *object_;
    }

private:
    T* object_ = nullptr;
};

// The map's blocks from a library, each read once into the host's memory and kept while the flight runs (the ground
// keeps spans into their bytes).
class KeptMapFiles final : public MapFiles
{
public:
    static constexpr size_t kMaxBlocks = 2048;

    KeptMapFiles(const data::Library& library, FlightHost& host) : library_(library), host_(host) {}

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        for (size_t i = 0; i < count_; ++i)
        {
            if (blocks_[i].name.view() == name)
            {
                return blocks_[i].bytes;
            }
        }
        std::span<const uint8_t> bytes;
        if (const std::optional<data::LibraryEntry> entry = library_.find(name))
        {
            const std::span<uint8_t> memory = host_.memory(entry->size);
            if (memory.size() < entry->size)
            {
                full_ = true;
            }
            else if (library_.read(*entry, memory) == data::LibraryRead::Ok)
            {
                bytes = memory.first(entry->size);
            }
        }
        if (count_ == kMaxBlocks || name.size() > blocks_[0].name.text.size())
        {
            full_ = true;
            return bytes;
        }
        Block& block = blocks_[count_++];
        for (size_t i = 0; i < name.size(); ++i)
        {
            block.name.text[i] = name[i];
        }
        block.name.length = static_cast<uint8_t>(name.size());
        block.bytes = bytes;
        return bytes;
    }

    // A block that could not be kept (no memory, or more blocks than kMaxBlocks): the run is not the original's.
    bool full() const
    {
        return full_;
    }

private:
    struct Block
    {
        data::MapFileName name;
        std::span<const uint8_t> bytes;
    };

    const data::Library& library_;
    FlightHost& host_;
    std::array<Block, kMaxBlocks> blocks_{};
    size_t count_ = 0;
    bool full_ = false;
};

// The file's own name: what follows its last '/' or '\'.
std::string_view baseName(std::string_view path)
{
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string_view::npos ? path : path.substr(slash + 1);
}

// The scripted keys of a trace's controls or a key script, at most this many (a reference flight has a few hundred).
constexpr size_t kMaxScriptedKeys = 16384;
// The steps a clock trace gives times for, at most this many (an hour at 16 steps a second, and more).
constexpr size_t kMaxClockSteps = 1u << 20;
// A key's control name, `key.` and its name.
constexpr size_t kControlName = 32;

// An array of T in the host's memory (T trivially destructible), empty when there is none.
template <typename T>
std::span<T> array(FlightHost& host, size_t count)
{
    const std::span<uint8_t> memory = host.memory(count * sizeof(T) + 1);
    if (memory.size() <= count * sizeof(T) || reinterpret_cast<uintptr_t>(memory.data()) % alignof(T) != 0)
    {
        return {};
    }
    T* const first = reinterpret_cast<T*>(memory.data());
    for (size_t i = 0; i < count; ++i)
    {
        new (first + i) T();
    }
    return std::span<T>(first, count);
}

// The frame loop's listener: after each step the trace's record, the script's keys of the next step into the key queue
// (the original reads them at the loop's top), the end at the quit (the end dialog) or at the step limit; with timing,
// each step's ticks from the frame's start or the step before (its record left out).
class HeadlessRun final : public FrameListener
{
public:
    HeadlessRun(TraceRecorder* recorder, std::span<const data::ScriptedKey> keys, uint32_t steps, FlightHost* timer,
                FlightOutcome& outcome)
        : recorder_(recorder), keys_(keys), steps_(steps), timer_(timer), outcome_(outcome)
    {
    }

    void pushKeys(World& world)
    {
        for (; nextKey_ < keys_.size() && keys_[nextKey_].step <= done; ++nextKey_)
        {
            const data::ScriptedKey& key = keys_[nextKey_];
            world.keyQueue.push(key.pressed ? key.code : static_cast<uint8_t>(key.code | kKeyReleased));
        }
    }

    // A frame starts: its time counts to its first step.
    void frameStarts()
    {
        mark_ = timer_ != nullptr ? timer_->ticks() : 0;
    }

    bool afterStep(World& world) override
    {
        if (timer_ != nullptr)
        {
            const uint64_t spent = timer_->ticks() - mark_;
            outcome_.allTicks += spent;
            if (spent > outcome_.slowestTicks || done == 0)
            {
                outcome_.slowestTicks = spent;
                outcome_.slowestStep = done;
            }
        }
        if (recorder_ != nullptr)
        {
            error = recorder_->record(world, done);
            if (error != data::TraceWriteError::None)
            {
                return false;
            }
        }
        ++done;
        if (world.flightEnd == kFlightQuit)
        {
            quit = true; // the end dialog: the next key read ends the flight
            return false;
        }
        if (done >= steps_)
        {
            return false;
        }
        pushKeys(world);
        frameStarts();
        return true;
    }

    uint32_t done = 0;
    bool quit = false;
    data::TraceWriteError error = data::TraceWriteError::None;

private:
    TraceRecorder* recorder_;
    std::span<const data::ScriptedKey> keys_;
    uint32_t steps_;
    FlightHost* timer_;
    FlightOutcome& outcome_;
    size_t nextKey_ = 0;
    uint64_t mark_ = 0;
};

FlightOutcome failed(FlightOutcome outcome)
{
    outcome.exitCode = 1;
    return outcome;
}

void logNoMemory(FlightHost& host)
{
    host.log("The flight needs more memory than the program has");
}
} // namespace

FlightOutcome runFlight(GameFiles& files, const FlightSetup& setup, FlightHost& host)
{
    FlightOutcome outcome;
    const bool playing = setup.play;

    // The game's data.
    Made<GameData> game;
    const std::span<uint8_t> scratch = host.memory(2 * 0x10000);
    if (!game.make(host) || scratch.size() < 2 * 0x10000)
    {
        logNoMemory(host);
        return failed(outcome);
    }
    const GameDataResult loaded = loadGameData(files, *game, scratch);
    if (loaded.error != GameDataError::None)
    {
        host.log((Line() << loaded.file << std::string_view(": ") << gameDataErrorText(loaded.error)).view());
        return failed(outcome);
    }

    // The flight's file.
    const std::string_view fileName = baseName(setup.path);
    Made<data::Mission> mission;
    Made<data::TrackSteps> track;
    if (!mission.make(host) || !track.make(host))
    {
        logNoMemory(host);
        return failed(outcome);
    }
    const data::MissionError opened =
        mission->open(setup.file, playing ? data::MissionStart::Play : data::MissionStart::Fly);
    if (opened != data::MissionError::None)
    {
        host.log((Line() << setup.path << std::string_view(": ") << data::missionErrorText(opened)
                         << std::string_view(" (at byte ") << static_cast<uint64_t>(mission->badOffset())
                         << std::string_view(")"))
                     .view());
        return failed(outcome);
    }
    if (mission->recordsEnd() == data::MissionRecordsEnd::PastEnd)
    {
        host.log((Line() << std::string_view("Warning: ") << fileName
                         << std::string_view(" is damaged: a record runs past the file's end; read as the original "
                                             "reads it, without the records from there on"))
                     .view());
    }
    bool isTrack = false;
    if (playing)
    {
        if (!mission->isTrack())
        {
            host.log((Line() << std::string_view("Warning: ") << fileName
                             << std::string_view(" has no step records: played as a mission flown without keys"))
                         .view());
            if (setup.steps < 0)
            {
                host.log(
                    (Line() << fileName << std::string_view(": a file without step records needs --steps")).view());
                return failed(outcome);
            }
        }
        else
        {
            const data::TrackError trackError = track->open(setup.file, mission->stepsOffset());
            if (trackError != data::TrackError::None)
            {
                host.log((Line() << setup.path << std::string_view(": ") << data::trackErrorText(trackError)
                                 << std::string_view(" (at byte ") << static_cast<uint64_t>(track->badOffset())
                                 << std::string_view(")"))
                             .view());
                return failed(outcome);
            }
            isTrack = true;
            if (track->end() == data::TrackEnd::CutShort)
            {
                host.log((Line() << std::string_view("Warning: ") << fileName
                                 << std::string_view(" is damaged: it ends inside its last step record; read as the "
                                                     "original reads it"))
                             .view());
            }
        }
    }

    // The scripted controls: another trace's (a mission flown by a script; version 1 knows only keys, each a key of
    // the frame before its step) or a key script.
    Made<data::TraceReader> controlsTrace;
    Made<data::TraceReader> clockTrace;
    if (!controlsTrace.make(host) || !clockTrace.make(host))
    {
        logNoMemory(host);
        return failed(outcome);
    }
    std::span<data::TraceControl> controls;
    std::span<data::ScriptedKey> scriptedKeys;
    if (!setup.controls.empty())
    {
        const data::TraceError traceError = controlsTrace->open(setup.controls);
        if (traceError != data::TraceError::None)
        {
            host.log(
                (Line() << setup.controlsPath << std::string_view(": ") << data::traceErrorText(traceError)).view());
            return failed(outcome);
        }
        const uint32_t count = controlsTrace->controlCount();
        if (count > kMaxScriptedKeys)
        {
            host.log((Line() << setup.controlsPath << std::string_view(": more than ")
                             << static_cast<uint64_t>(kMaxScriptedKeys) << std::string_view(" scripted controls"))
                         .view());
            return failed(outcome);
        }
        controls = array<data::TraceControl>(host, count);
        scriptedKeys = array<data::ScriptedKey>(host, count);
        if (controls.size() != count || scriptedKeys.size() != count)
        {
            logNoMemory(host);
            return failed(outcome);
        }
        for (uint32_t i = 0; i < count; ++i)
        {
            const data::TraceControl control = controlsTrace->control(i);
            controls[i] = control;
            const std::string_view controlName = control.control;
            std::optional<uint8_t> code;
            if (controlName.substr(0, data::kTraceKeyPrefix.size()) == data::kTraceKeyPrefix)
            {
                code = data::traceKeyCode(controlName.substr(data::kTraceKeyPrefix.size()));
            }
            if (!code || (control.value != 0 && control.value != 1))
            {
                host.log((Line() << setup.controlsPath << std::string_view(": the scripted control ") << controlName
                                 << std::string_view(" = ") << control.value
                                 << std::string_view(" is no key pressed (1) or let go (0)"))
                             .view());
                return failed(outcome);
            }
            scriptedKeys[i] = data::ScriptedKey{control.step, *code, control.value != 0};
        }
    }
    else if (!setup.keys.empty())
    {
        const size_t capacity = 2 * (setup.keys.size() / 3 + 1);
        const std::span<data::ScriptedKey> parsed = capacity <= 2 * kMaxScriptedKeys
                                                        ? array<data::ScriptedKey>(host, capacity)
                                                        : std::span<data::ScriptedKey>();
        if (parsed.size() != capacity)
        {
            logNoMemory(host);
            return failed(outcome);
        }
        size_t badAt = 0;
        const std::optional<size_t> count = data::parseKeyScript(setup.keys, parsed, badAt);
        if (!count)
        {
            host.log((Line() << std::string_view("--keys: '") << setup.keys
                             << std::string_view("' is no key Name@step[+held] (at character ")
                             << static_cast<uint64_t>(badAt + 1) << std::string_view(")"))
                         .view());
            return failed(outcome);
        }
        scriptedKeys = parsed.first(*count);
        controls = array<data::TraceControl>(host, *count);
        const std::span<char> names = array<char>(host, *count * kControlName);
        if (controls.size() != *count || names.size() != *count * kControlName)
        {
            logNoMemory(host);
            return failed(outcome);
        }
        for (size_t i = 0; i < *count; ++i)
        {
            std::array<char, 4> nameScratch{};
            const std::string_view keyName = data::traceKeyName(scriptedKeys[i].code, nameScratch);
            char* const name = names.data() + i * kControlName;
            size_t length = 0;
            for (const std::string_view part : {data::kTraceKeyPrefix, keyName})
            {
                for (const char c : part)
                {
                    if (length < kControlName)
                    {
                        name[length++] = c;
                    }
                }
            }
            controls[i] = data::TraceControl{scriptedKeys[i].step, std::string_view(name, length),
                                             scriptedKeys[i].pressed ? 1 : 0};
        }
    }

    // The clock's input: each step's time from another trace (its frames as the original's clock gave them).
    std::span<int64_t> stepTimes;
    if (!setup.clock.empty())
    {
        const data::TraceError traceError = clockTrace->open(setup.clock);
        if (traceError != data::TraceError::None)
        {
            host.log((Line() << setup.clockPath << std::string_view(": ") << data::traceErrorText(traceError)).view());
            return failed(outcome);
        }
        const std::optional<size_t> timeField = clockTrace->stepFields().find("time.ms");
        if (!timeField)
        {
            host.log(
                (Line() << setup.clockPath << std::string_view(": no step field time.ms: no clock to fly by")).view());
            return failed(outcome);
        }
        const data::TraceField& field = clockTrace->stepFields().field(*timeField);
        size_t count = 0;
        data::TraceStep step;
        for (data::TraceCursor cursor = clockTrace->steps(); cursor.next(step) && count <= kMaxClockSteps;)
        {
            ++count;
        }
        stepTimes = count <= kMaxClockSteps ? array<int64_t>(host, count) : std::span<int64_t>();
        if (stepTimes.size() != count)
        {
            logNoMemory(host);
            return failed(outcome);
        }
        size_t at = 0;
        for (data::TraceCursor cursor = clockTrace->steps(); at < count && cursor.next(step); ++at)
        {
            stepTimes[at] = data::traceValue(field, step.values).asInt();
        }
    }

    // The world.
    Made<World> world;
    if (!world.make(host, *game))
    {
        logNoMemory(host);
        return failed(outcome);
    }
    LoadOptions load;
    load.start = playing ? data::MissionStart::Play : data::MissionStart::Fly;
    load.seed = setup.seed;
    load.split =
        !setup.clock.empty() ? LoadOptions::kSplitFromClock : static_cast<int8_t>(setup.split < 0 ? 0 : setup.split);
    load.track = isTrack ? &*track : nullptr;
    const LoadResult result = world->load(*mission, load);
    if (result.error != LoadError::None)
    {
        host.log((Line() << fileName << std::string_view(": ") << loadErrorText(result.error)).view());
        return failed(outcome);
    }
    // The ground under the flight, from the map in the map's slot.
    Made<KeptMapFiles> mapFiles;
    Made<Ground> ground;
    if (!mapFiles.make(host, world->demoMap ? game->demoMapLibrary : game->mapLibrary, host) ||
        !ground.make(host, *mapFiles))
    {
        logNoMemory(host);
        return failed(outcome);
    }
    world->ground = &*ground;
    world->drawnPrediction = setup.drawnPrediction;
    if (setup.pictures != nullptr)
    {
        setup.pictures->firstPicture(*world);
    }
    // A picture after a frame that went on: drawn, then its end (the time of day; the palette).
    const auto picture = [&](FrameEnd end)
    {
        if (end != FrameEnd::Going)
        {
            return;
        }
        if (setup.pictures != nullptr)
        {
            setup.pictures->picture(*world);
        }
        const bool coloursChanged = world->endPicture();
        if (setup.pictures != nullptr)
        {
            setup.pictures->pictureEnd(*world, coloursChanged);
        }
    };

    // How many steps: a track's to its end (its last record is read in the step after its last whole step, unless the
    // clock passes it by), a mission's --steps.
    uint32_t steps = isTrack ? track->lastStep() + 1 : 0;
    if (setup.steps >= 0 && (!isTrack || static_cast<uint64_t>(setup.steps) < steps))
    {
        steps = static_cast<uint32_t>(setup.steps);
    }

    // The trace's head.
    Made<TraceRecorder> recorder;
    const bool tracing = setup.trace != nullptr;
    if (tracing && !recorder.make(host, *setup.trace))
    {
        logNoMemory(host);
        return failed(outcome);
    }
    std::array<char, 65> sha{};
    data::sha256ToHex(data::Sha256::of(setup.file), sha);
    const std::string_view mode = data::missionVersionText(world->version);
    const bool clockSplit = world->version == data::MissionVersion::FM15 && world->forcedSplit < 0;
    Line split;
    if (world->version != data::MissionVersion::FM15)
    {
        split << std::string_view("none");
    }
    else if (clockSplit)
    {
        split << std::string_view("clock");
    }
    else
    {
        split << std::string_view("forced ") << static_cast<uint32_t>(world->split);
    }
    Line seed;
    seed << world->head.stamp;
    if (tracing)
    {
        TraceRunInfo info;
        info.writer = setup.writer;
        info.flight = playing && isTrack ? "track" : "mission";
        info.flightFile = fileName;
        info.sha256 = std::string_view(sha.data(), 64);
        info.mode = mode;
        info.split = split.view();
        info.seed = seed.view();
        info.controls = controls;
        info.timeField = clockSplit;
        const data::TraceWriteError error = recorder->begin(info);
        if (error != data::TraceWriteError::None)
        {
            host.log((Line() << std::string_view("The trace's head: ") << data::traceWriteErrorText(error)).view());
            return failed(outcome);
        }
    }

    // The frames: headless a picture after each step (its time the next step's first ms), or each step's frame at the
    // time the clock trace gives; with irregular pictures, pictures that move no step put between by chance.
    if (!stepTimes.empty() && stepTimes.size() < steps)
    {
        steps = static_cast<uint32_t>(stepTimes.size());
    }
    const bool timing = setup.time && host.ticksPerSecond() != 0;
    HeadlessRun run(tracing ? &*recorder : nullptr, scriptedKeys, steps, timing ? &host : nullptr, outcome);
    core::random::SimRandom pictureChance;
    pictureChance.seed(static_cast<uint32_t>(setup.irregularPictures < 0 ? 0 : setup.irregularPictures));
    run.pushKeys(*world);
    bool ended = false;
    uint32_t pictures = 0;
    uint32_t emptyPictures = 0;
    while (run.done < steps)
    {
        run.frameStarts();
        world->beginFrame();
        FrameClock& time = world->frameClock;
        const int64_t frameTime =
            stepTimes.empty() ? time.firstMsOfStep(core::x86::add(world->clock, 1u)) : stepTimes[run.done];
        if (setup.irregularPictures >= 0)
        {
            // Up to two pictures before it, each at a time before the next step's start.
            const int64_t before = time.firstMsOfStep(core::x86::add(world->clock, 1u)) - 1;
            for (int16_t extra = static_cast<int16_t>(pictureChance.draw(3)); extra > 0 && time.timeMs < before;
                 --extra)
            {
                const int64_t at = time.timeMs +
                                   static_cast<int64_t>(pictureChance.draw(static_cast<int32_t>(
                                       before - time.timeMs < 0x7FFF ? before - time.timeMs : 0x7FFF))) +
                                   1;
                const uint32_t stepsBefore = run.done;
                ++pictures;
                const FrameEnd extraEnd = world->runSteps(at - time.timeMs, &run);
                picture(extraEnd);
                if (extraEnd != FrameEnd::Going)
                {
                    break;
                }
                emptyPictures += run.done == stepsBefore ? 1u : 0u;
                run.frameStarts();
                world->beginFrame();
            }
        }
        const uint32_t stepsBefore = run.done;
        ++pictures;
        const FrameEnd end = world->runSteps(frameTime - time.timeMs, &run);
        picture(end);
        if (run.error != data::TraceWriteError::None)
        {
            host.log((Line() << std::string_view("The trace's step ") << run.done << std::string_view(": ")
                             << data::traceWriteErrorText(run.error))
                         .view());
            return failed(outcome);
        }
        if (end == FrameEnd::FlightEnded || run.quit)
        {
            ended = true;
            break;
        }
        if (run.done == stepsBefore && end == FrameEnd::Going)
        {
            host.log((Line() << setup.clockPath << std::string_view(": the time ")
                             << static_cast<uint64_t>(frameTime < 0 ? 0 : frameTime) << std::string_view(" of step ")
                             << run.done << std::string_view(" reaches no step: the clock trace is not this flight's"))
                         .view());
            return failed(outcome);
        }
    }
    const uint32_t done = run.done;
    outcome.steps = done;

    // A track's end and its own quit finish it, as the script's last step finishes a mission flown; the game's quit
    // in a mission flown and a step limit before a track's end cut it short.
    const bool trackEnded = ended && world->flightEnd == kFlightTrackEnded;
    const bool trackQuit = ended && isTrack && world->flightEnd == kFlightQuit;
    const bool limited = !ended && isTrack;
    Line endText;
    if (trackEnded)
    {
        endText << std::string_view("the track's end");
    }
    else if (trackQuit)
    {
        endText << std::string_view("the track's own quit");
    }
    else if (ended)
    {
        endText << std::string_view("the game ended the flight (") << world->flightEnd << std::string_view(")");
    }
    else if (limited)
    {
        endText << std::string_view("a step limit");
    }
    Line played;
    played << (playing ? std::string_view("Played ") : std::string_view("Flew ")) << fileName << std::string_view(": ")
           << mode << std::string_view(", ") << done << std::string_view(" steps");
    if (!endText.view().empty())
    {
        played << std::string_view(", ended by ") << endText.view();
    }
    host.log(played.view());
    if (setup.irregularPictures >= 0 || !stepTimes.empty())
    {
        host.log((Line() << std::string_view("Pictures: ") << pictures << std::string_view(", ") << emptyPictures
                         << std::string_view(" of them put between without a step"))
                     .view());
    }
    if (isTrack)
    {
        host.log((Line() << std::string_view("The track's records read: ")
                         << static_cast<uint32_t>(world->track.recordsRead()) << std::string_view(" of ")
                         << static_cast<uint32_t>(track->recordCount()))
                     .view());
    }
    if (world->aiAircraftNotMade != 0 || result.units != 0)
    {
        host.log((Line() << std::string_view("Not made yet: ") << static_cast<uint32_t>(world->aiAircraftNotMade)
                         << std::string_view(" AI aircraft, ") << result.units
                         << std::string_view(" units and objects of the mission"))
                     .view());
    }
    if (mapFiles->full())
    {
        host.log((Line() << std::string_view("A map block could not be kept (no memory, or more than ")
                         << static_cast<uint64_t>(KeptMapFiles::kMaxBlocks)
                         << std::string_view(" blocks): the flight is not the original's"))
                     .view());
        return failed(outcome);
    }
    if (timing && done != 0)
    {
        // In microseconds, written as milliseconds with three places.
        const uint64_t perSecond = host.ticksPerSecond();
        Line timed;
        timed << std::string_view("Steps timed: the slowest ");
        timed.thousandths(outcome.slowestTicks * 1000000 / perSecond);
        timed << std::string_view(" ms (step ") << outcome.slowestStep << std::string_view("), on average ");
        timed.thousandths(outcome.allTicks * 1000000 / perSecond / done);
        timed << std::string_view(" ms, all ");
        timed.thousandths(outcome.allTicks * 1000 / perSecond);
        timed << std::string_view(" s");
        host.log(timed.view());
    }
    if (tracing)
    {
        const data::TraceWriteError error = recorder->finish(
            (ended && !trackEnded && !trackQuit) || limited ? data::TraceEnd::CutShort : data::TraceEnd::Finished,
            endText.view());
        if (error != data::TraceWriteError::None)
        {
            host.log((Line() << std::string_view("The trace's end: ") << data::traceWriteErrorText(error)).view());
            return failed(outcome);
        }
        outcome.traceSteps = recorder->stepCount();
    }
    outcome.exitCode = 0;
    return outcome;
}

namespace
{
// A whole decimal number of at most 18 digits.
bool readNumber(std::string_view text, int64_t& number)
{
    if (text.empty() || text.size() > 18)
    {
        return false;
    }
    int64_t value = 0;
    for (const char c : text)
    {
        if (c < '0' || c > '9')
        {
            return false;
        }
        value = value * 10 + (c - '0');
    }
    number = value;
    return true;
}
} // namespace

FlightArgumentsError parseFlightArguments(std::span<const std::string_view> words, FlightArguments& arguments)
{
    bool headless = false;
    for (size_t i = 0; i < words.size(); ++i)
    {
        const std::string_view word = words[i];
        if (word == "--headless")
        {
            headless = true;
            continue;
        }
        if (word == "--time")
        {
            arguments.time = true;
            continue;
        }
        const bool text = word == "--game" || word == "--play" || word == "--mission" || word == "--trace" ||
                          word == "--controls-from" || word == "--keys" || word == "--clock-from";
        const bool number =
            word == "--steps" || word == "--seed" || word == "--split" || word == "--irregular-pictures";
        if (!text && !number)
        {
            return {"unknown option: ", word};
        }
        if (i + 1 >= words.size())
        {
            return {"a value is missing after ", word};
        }
        const std::string_view value = words[++i];
        if (text)
        {
            if (value.empty())
            {
                return {"a value is missing after ", word};
            }
            std::string_view& target = word == "--game"         ? arguments.game
                                       : word == "--play"       ? arguments.play
                                       : word == "--mission"    ? arguments.mission
                                       : word == "--trace"      ? arguments.trace
                                       : word == "--keys"       ? arguments.keys
                                       : word == "--clock-from" ? arguments.clockFrom
                                                                : arguments.controlsFrom;
            target = value;
            continue;
        }
        int64_t read = 0;
        if (!readNumber(value, read))
        {
            return {"not a whole number of 0 or more: ", value};
        }
        if (word == "--steps")
        {
            arguments.steps = read;
        }
        else if (word == "--seed")
        {
            if (read > 0xFFFFFFFF)
            {
                return {"--seed needs a number below 2^32: ", value};
            }
            arguments.seed = static_cast<uint32_t>(read);
        }
        else if (word == "--irregular-pictures")
        {
            arguments.irregularPictures = read;
        }
        else
        {
            if (read > 7)
            {
                return {"--split needs a number from 0 to 7: ", value};
            }
            arguments.split = static_cast<int32_t>(read);
        }
    }
    static_cast<void>(headless); // the program has no window anyway; taken for reborn's command line
    if (arguments.game.empty())
    {
        return {"a flight needs the game: --game <folder>", {}};
    }
    if (arguments.play.empty() == arguments.mission.empty())
    {
        return {"one flight: --play <track> or --mission <file>", {}};
    }
    if (arguments.mission.empty() && (arguments.seed != 0 || arguments.split >= 0 || !arguments.controlsFrom.empty() ||
                                      !arguments.keys.empty() || !arguments.clockFrom.empty()))
    {
        return {"--seed, --split, --controls-from, --keys and --clock-from need --mission: a track carries its own",
                {}};
    }
    if (!arguments.keys.empty() && !arguments.controlsFrom.empty())
    {
        return {"--keys and --controls-from: one script at a time", {}};
    }
    if (!arguments.clockFrom.empty() && arguments.split >= 0)
    {
        return {"--clock-from and --split: the split is the clock's", {}};
    }
    if (!arguments.mission.empty() && arguments.steps < 0)
    {
        return {"--mission needs --steps: a mission flown without a pilot has no end of its own yet", {}};
    }
    return {};
}

std::string_view flightArgumentsUsage()
{
    return "--game <folder> --play <track> [--trace <file>] [--steps <n>] [--time]\n"
           "--game <folder> --mission <file> --steps <n> [--seed <n>] [--split <n>]\n"
           "    [--controls-from <trace> | --keys <script>] [--clock-from <trace>] [--irregular-pictures <seed>]\n"
           "    [--trace <file>] [--time]\n"
           "  --game <folder>   the folder of Su-27 Flanker SCE 1.5\n"
           "  --play <track>    a track played (a path, or a name in the game folder or its MISSION folder)\n"
           "  --mission <file>  a mission flown (found as --play's track)\n"
           "  --trace <file>    the flight's state trace, written after every step\n"
           "  --steps <n>       at most n steps (a track: up to its last record)\n"
           "  --seed <n>        a mission's seed (the original takes the system's time)\n"
           "  --split <n>       FM15's 1/128 s part of every step, 0..7 (default 0)\n"
           "  --controls-from <trace>  the scripted controls of that trace into this one's head\n"
           "  --keys <script>   scripted keys: Name@step[+held],... (pressed at that step, let go held steps later)\n"
           "  --clock-from <trace>  the split from the clock: each step's frame at that trace's time.ms\n"
           "  --irregular-pictures <seed>  pictures that move no step put between the frames, by chance\n"
           "  --time            every step timed, the slowest logged\n"
           "  --headless        taken and ignored, as reborn's command line has it\n";
}

} // namespace reborn::sim
