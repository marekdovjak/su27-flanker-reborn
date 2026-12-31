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
#include "sim/NetworkGame.h"
#include "sim/RemoteAircraft.h"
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
    std::array<Block, kMaxBlocks> blocks_;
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
// The joystick's readings of a trace's controls or a script, at most this many (each change of an input at a step is
// one: a flight with a joystick of about half an hour at five changes a step).
constexpr size_t kMaxJoystickReadings = size_t{1} << 18;

// A reading of a script applied to the readings a step sees.
void applyReading(JoystickReading& reading, const data::ScriptedJoystick& scripted)
{
    const int16_t value = static_cast<int16_t>(scripted.value);

    switch (scripted.input)
    {
    case data::JoystickInput::X:
        reading.x = value;
        break;
    case data::JoystickInput::Y:
        reading.y = value;
        break;
    case data::JoystickInput::Rudder:
        reading.rudder = value;
        break;
    case data::JoystickInput::Throttle:
        reading.throttle = value;
        break;
    case data::JoystickInput::Buttons:
        reading.buttons = static_cast<uint8_t>(scripted.value);
        break;
    case data::JoystickInput::Linear:
        reading.linear = static_cast<uint8_t>(scripted.value);
        break;
    }
}

int32_t readingValue(const JoystickReading& reading, data::JoystickInput input)
{
    switch (input)
    {
    case data::JoystickInput::X:
        return reading.x;
    case data::JoystickInput::Y:
        return reading.y;
    case data::JoystickInput::Rudder:
        return reading.rudder;
    case data::JoystickInput::Throttle:
        return reading.throttle;
    case data::JoystickInput::Buttons:
        return reading.buttons;
    case data::JoystickInput::Linear:
        return reading.linear;
    }

    return 0;
}

// The readings of a script's step 0 (the load's: the placing of the player's aircraft centres the joystick there),
// over the axes' middle and no button.
JoystickReading startReading(std::span<const data::ScriptedJoystick> readings)
{
    JoystickReading reading{data::kJoystickReadingCentre, data::kJoystickReadingCentre, data::kJoystickReadingCentre,
                            data::kJoystickReadingCentre, 0};

    for (const data::ScriptedJoystick& scripted : readings)
    {
        if (scripted.step != 0)
        {
            break;
        }

        applyReading(reading, scripted);
    }

    return reading;
}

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
    HeadlessRun(TraceRecorder* recorder, std::span<const data::ScriptedKey> keys,
                std::span<const data::ScriptedJoystick> readings, uint32_t steps, FlightHost* timer,
                FlightOutcome& outcome)
        : recorder_(recorder), keys_(keys), readings_(readings), steps_(steps), timer_(timer), outcome_(outcome)
    {
    }

    // The script's keys of the next step into the key queue, its joystick's readings of the next step into those the
    // steps see.
    void pushKeys(World& world)
    {
        for (; nextKey_ < keys_.size() && keys_[nextKey_].step <= done; ++nextKey_)
        {
            const data::ScriptedKey& key = keys_[nextKey_];

            world.keyQueue.push(key.pressed ? key.code : static_cast<uint8_t>(key.code | kKeyReleased));
        }

        for (; nextReading_ < readings_.size() && readings_[nextReading_].step <= done; ++nextReading_)
        {
            applyReading(world.input.joystick, readings_[nextReading_]);
        }
    }

    // Scripted keys whose step has come and that are not in the key queue yet.
    bool keysDue() const
    {
        return nextKey_ < keys_.size() && keys_[nextKey_].step <= done;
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

        if (world.debriefing != nullptr)
        {
            world.debriefing->stepDone();
        }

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
    std::span<const data::ScriptedJoystick> readings_;
    uint32_t steps_;
    FlightHost* timer_;
    FlightOutcome& outcome_;
    size_t nextKey_ = 0;
    size_t nextReading_ = 0;
    uint64_t mark_ = 0;
};

// The scripted keys as the trace's controls (`key.<name>`: 1 pressed, 0 let go), their names in the host's memory;
// empty when there is no memory for them (and none are wanted).
std::span<data::TraceControl> keyControls(FlightHost& host, std::span<const data::ScriptedKey> keys)
{
    const std::span<data::TraceControl> controls = array<data::TraceControl>(host, keys.size());
    const std::span<char> names = array<char>(host, keys.size() * kControlName);

    if (controls.size() != keys.size() || names.size() != keys.size() * kControlName)
    {
        return {};
    }

    for (size_t i = 0; i < keys.size(); ++i)
    {
        std::array<char, 4> nameScratch{};
        const std::string_view keyName = data::traceKeyName(keys[i].code, nameScratch);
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

        controls[i] = data::TraceControl{keys[i].step, std::string_view(name, length), keys[i].pressed ? 1 : 0};
    }

    return controls;
}

// The joystick's readings as the trace's controls (`joy.<input>`).
std::span<data::TraceControl> joystickControls(FlightHost& host, std::span<const data::ScriptedJoystick> readings)
{
    const std::span<data::TraceControl> controls = array<data::TraceControl>(host, readings.size());

    if (controls.size() != readings.size())
    {
        return {};
    }

    for (size_t i = 0; i < readings.size(); ++i)
    {
        controls[i] =
            data::TraceControl{readings[i].step, data::traceJoystickName(readings[i].input), readings[i].value};
    }

    return controls;
}

// Two lists of controls by their step into one, the first's first within a step; empty when there is no memory for it
// (and both are not empty).
std::span<data::TraceControl> mergeControls(FlightHost& host, std::span<const data::TraceControl> first,
                                            std::span<const data::TraceControl> second)
{
    const std::span<data::TraceControl> all = array<data::TraceControl>(host, first.size() + second.size());

    if (all.size() != first.size() + second.size())
    {
        return {};
    }

    size_t a = 0;
    size_t b = 0;

    for (data::TraceControl& control : all)
    {
        const bool fromFirst = b == second.size() || (a < first.size() && first[a].step <= second[b].step);

        control = fromFirst ? first[a++] : second[b++];
    }

    return all;
}

// The head's words of a device: `x y`, then `throttle` and `rudder` when it has them.
void writeDevice(Line& line, const JoystickDevice& device)
{
    line << std::string_view("x y");

    if (device.throttle)
    {
        line << std::string_view(" throttle");
    }

    if (device.rudder)
    {
        line << std::string_view(" rudder");
    }
}

// A device of the head's words; nothing for others.
std::optional<JoystickDevice> readDevice(std::string_view words)
{
    JoystickDevice device{true, false, false};
    bool x = false;
    bool y = false;
    size_t at = 0;

    while (at < words.size())
    {
        size_t end = words.find(' ', at);

        if (end == std::string_view::npos)
        {
            end = words.size();
        }

        const std::string_view word = words.substr(at, end - at);
        bool& seen = word == "x" ? x : word == "y" ? y : word == "throttle" ? device.throttle : device.rudder;

        if ((word != "x" && word != "y" && word != "throttle" && word != "rudder") || seen)
        {
            return std::nullopt;
        }

        seen = true;
        at = end + 1;
    }

    if (!x || !y)
    {
        return std::nullopt;
    }

    return device;
}

void writeHex(Line& line, std::span<const uint8_t> bytes)
{
    constexpr std::string_view kDigits = "0123456789abcdef";

    for (const uint8_t byte : bytes)
    {
        line << kDigits.substr(byte >> 4, 1) << kDigits.substr(byte & 0xF, 1);
    }
}

std::optional<std::array<uint8_t, data::kJoystickCalibrationSize>> readHex(std::string_view text)
{
    std::array<uint8_t, data::kJoystickCalibrationSize> bytes{};

    if (text.size() != 2 * bytes.size())
    {
        return std::nullopt;
    }

    for (size_t i = 0; i < text.size(); ++i)
    {
        const char c = text[i];
        const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;

        if (digit < 0)
        {
            return std::nullopt;
        }

        bytes[i / 2] = static_cast<uint8_t>(bytes[i / 2] << 4 | digit);
    }

    return bytes;
}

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

// The parts of a flight run, in the host's memory: what runFlight kept as its locals.
struct FlightRun::Parts
{
    // A key the window gave, kept for the trace's scripted controls: the step it was read before, its code.
    struct WindowKey
    {
        uint32_t step = 0;
        uint8_t code = 0;
    };

    // The trace's steps into the program's sink; with a head written at the end, the first head is dropped.
    class StepsSink final : public data::TraceSink
    {
    public:
        bool write(std::span<const uint8_t> bytes) override
        {
            return target == nullptr || target->write(bytes);
        }

        data::TraceSink* target = nullptr;
    };

    Parts(GameFiles& gameFiles, const FlightSetup& flightSetup, FlightHost& flightHost)
        : files(gameFiles), setup(flightSetup), host(flightHost)
    {
    }

    void picture(FrameEnd end);
    bool frameEnded(FrameEnd end);
    bool chooseJoystick();
    bool quitFirst();

    FlightOutcome failed()
    {
        failedRun = true;
        return sim::failed(outcome);
    }

    GameFiles& files;
    const FlightSetup& setup;
    FlightHost& host;
    FlightOutcome outcome;
    bool failedRun = false;
    bool opened = false;

    Made<GameData> game;
    Made<data::Mission> mission;
    Made<data::TrackSteps> track;
    Made<data::TraceReader> controlsTrace;
    Made<data::TraceReader> clockTrace;
    std::span<data::TraceControl> controls;
    std::span<data::ScriptedKey> scriptedKeys;
    std::span<data::ScriptedJoystick> joystickReadings; // the script's or the controls' trace's
    JoystickSetup joystick;
    Line joystickDevice;
    Line joystickCalibration;
    std::span<int64_t> stepTimes;
    // The clock trace's pictures (its step field pictures, the recorder's): before each step's frame, the pictures
    // drawn since the trace began; empty without the field.
    std::span<uint32_t> stepPictures;
    Made<GroundStore> groundStore; // before the world: it outlives the world's objects in it
    Made<AiStore> aiStore;         // the same
    Made<TrailStore> trailStore;   // the same
    Made<EffectStore> effectStore; // the same
    Made<WeaponStore> weaponStore; // the same
    Made<HitStore> hitStore;       // the same
    Made<RemoteStore> remoteStore; // the same, a network game's
    // The same; only with FlightSetup::debriefing.
    Made<DebriefingLog> debriefing;
    // The track written of the flight; only with FlightSetup::track.
    Made<data::TrackStepWriter> trackWriter;
    Made<World> world;
    LoadResult result;
    Made<KeptMapFiles> mapFiles;
    Made<Ground> ground;
    bool playing = false;
    bool isTrack = false;
    uint32_t steps = 0;

    StepsSink sink;
    Made<TraceRecorder> recorder;
    bool tracing = false;
    std::array<char, 65> sha{};
    Line split;
    Line rates;
    Line corrections;
    Line seed;
    TraceRunInfo info;
    bool timing = false;

    Made<HeadlessRun> run;
    core::random::SimRandom pictureChance;
    bool ended = false;
    uint32_t pictures = 0;
    uint32_t emptyPictures = 0;

    std::span<WindowKey> windowKeys;
    size_t windowKeyCount = 0;
    bool windowKeysCut = false;

    // The window's joystick's readings kept for the head (sim.md "The joystick"): each change at its step, the index
    // of each input's latest (a change in the same step overwrites it).
    std::span<data::ScriptedJoystick> windowReadings;
    size_t windowReadingCount = 0;
    bool windowReadingsCut = false;
    std::array<size_t, data::kJoystickInputs> latestReading{};
    JoystickReading windowKept;
};

// The flight's joystick (sim.md "The joystick"): the controls' trace's own, a script's, or the window's device as the
// setup says, with the program's calibration; whether it reads the controls by the original's rule. False (logged)
// when the controls' trace's joystick does not read.
bool FlightRun::Parts::chooseJoystick()
{
    joystick = {};

    if (!setup.controls.empty())
    {
        const std::optional<std::string_view> device = controlsTrace->property(data::kTraceJoystick);

        if (!device)
        {
            return true;
        }

        const std::optional<std::string_view> hex = controlsTrace->property(data::kTraceJoystickCalibration);
        const std::optional<JoystickDevice> read = readDevice(*device);
        const auto bytes = hex ? readHex(*hex) : std::nullopt;
        const auto calibration = bytes ? data::readJoystickCalibration(*bytes) : std::nullopt;

        if (!read || !calibration)
        {
            host.log((Line() << setup.controlsPath << std::string_view(": its joystick ('") << *device
                             << std::string_view("' and its calibration) does not read"))
                         .view());

            return false;
        }

        joystick = {true, *read, *calibration};

        return true;
    }

    JoystickUse use = setup.joystickUse;

    if (!joystickReadings.empty())
    {
        // A script is a joystick that answers, with the axes it names.
        joystick.device.present = true;

        for (const data::ScriptedJoystick& reading : joystickReadings)
        {
            joystick.device.throttle |= reading.input == data::JoystickInput::Throttle;
            joystick.device.rudder |= reading.input == data::JoystickInput::Rudder;
        }

        use = JoystickUse::On;
    }
    else
    {
        joystick.device = setup.windowJoystick;
    }

    const bool wanted = use == JoystickUse::On || (use == JoystickUse::Game && game->flyWithJoystick);

    if (!joystick.device.present || !wanted)
    {
        return true;
    }

    if (setup.joystickCalibration.empty())
    {
        joystick.calibration = joystickCalibrationFor(joystick.device);
    }
    else if (const auto calibration = data::readJoystickCalibration(setup.joystickCalibration))
    {
        joystick.calibration = *calibration;
    }
    else
    {
        host.log((Line() << setup.joystickCalibrationPath << std::string_view(": not ")
                         << static_cast<uint64_t>(data::kJoystickCalibrationSize)
                         << std::string_view(" bytes: the joystick does not read the controls (as the original)"))
                     .view());

        return true;
    }

    joystick.selected = true;

    return true;
}

// A picture after a frame that went on: drawn, then its end (the time of day; the palette).
void FlightRun::Parts::picture(FrameEnd end)
{
    if (end != FrameEnd::Going)
    {
        return;
    }

    if (setup.pictures != nullptr)
    {
        setup.pictures->picture(*world);
    }

    // The one value the radar screen's drawing leaves the steps (sim.md "What the simulation reads from the picture").
    world->player.fireControl.radarScreenPicture(*world);

    const bool coloursChanged = world->endPicture();

    if (setup.pictures != nullptr)
    {
        setup.pictures->pictureEnd(*world, coloursChanged);
    }
}

// After a frame and its picture: true when the flight is over (the trace failed, the game ended it, the quit).
bool FlightRun::Parts::frameEnded(FrameEnd end)
{
    if (run->error != data::TraceWriteError::None)
    {
        host.log((Line() << std::string_view("The trace's step ") << run->done << std::string_view(": ")
                         << data::traceWriteErrorText(run->error))
                     .view());
        failedRun = true;

        return true;
    }

    if (end == FrameEnd::FlightEnded || run->quit)
    {
        ended = true;
        return true;
    }

    return false;
}

// A frame's keys read first, before its steps: a quit among them (the end dialog) ends the flight at the frame's end
// without its steps, as a key script's quit, read after the step before, ends it (sim.md "A flight in a window").
bool FlightRun::Parts::quitFirst()
{
    world->readKeys();

    if (world->flightEnd != kFlightQuit)
    {
        return false;
    }

    world->endFrame();
    ended = true;

    return true;
}

FlightRun::FlightRun(GameFiles& files, const FlightSetup& setup, FlightHost& host) : host_(host)
{
    const std::span<uint8_t> memory = host.memory(sizeof(Parts));

    if (memory.size() >= sizeof(Parts) && reinterpret_cast<uintptr_t>(memory.data()) % alignof(Parts) == 0)
    {
        parts_ = new (memory.data()) Parts(files, setup, host);
    }
}

FlightRun::~FlightRun()
{
    if (parts_ != nullptr)
    {
        parts_->~Parts();
    }
}

World& FlightRun::world()
{
    return *parts_->world;
}

uint32_t FlightRun::stepsDone() const
{
    return parts_ != nullptr && parts_->opened ? parts_->run->done : 0;
}

bool FlightRun::open()
{
    if (parts_ == nullptr)
    {
        logNoMemory(host_);
        return false;
    }

    Parts& p = *parts_;
    const FlightSetup& setup = p.setup;
    FlightHost& host = p.host;

    p.playing = setup.play;

    const bool playing = p.playing;

    // The game's data.
    const std::span<uint8_t> scratch = host.memory(2 * 0x10000);

    if (!p.game.make(host) || scratch.size() < 2 * 0x10000)
    {
        logNoMemory(host);
        p.failed();

        return false;
    }

    const GameDataResult loaded = loadGameData(p.files, *p.game, scratch);

    if (loaded.error != GameDataError::None)
    {
        host.log((Line() << loaded.file << std::string_view(": ") << gameDataErrorText(loaded.error)).view());
        p.failed();

        return false;
    }

    if (!setup.callsign.empty())
    {
        p.game->callsign = {};

        for (size_t i = 0; i < setup.callsign.size() && i + 1 < p.game->callsign.size(); ++i)
        {
            p.game->callsign[i] = static_cast<uint8_t>(setup.callsign[i]);
        }
    }

    // The flight's file.
    const std::string_view fileName = baseName(setup.path);

    if (!p.mission.make(host) || !p.track.make(host))
    {
        logNoMemory(host);
        p.failed();

        return false;
    }

    const data::MissionError opened =
        setup.joined != nullptr
            ? data::MissionError::None
            : p.mission->open(setup.file, playing ? data::MissionStart::Play : data::MissionStart::Fly);

    if (opened != data::MissionError::None)
    {
        host.log((Line() << setup.path << std::string_view(": ") << data::missionErrorText(opened)
                         << std::string_view(" (at byte ") << static_cast<uint64_t>(p.mission->badOffset())
                         << std::string_view(")"))
                     .view());
        p.failed();

        return false;
    }

    if (p.mission->isNetworkGame() && (setup.network == nullptr || !setup.network->plays()))
    {
        host.log((Line() << fileName << std::string_view(": a recorded network game, which this program does not play"))
                     .view());
        p.failed();

        return false;
    }

    if (setup.track != nullptr && (playing || p.mission->recordsEnd() == data::MissionRecordsEnd::PastEnd))
    {
        // The original's recorder copies each record as it is read: past the file's end its read fails, its fatal
        // error 6.
        host.log((Line() << fileName
                         << std::string_view(playing ? ": a track played is not written as a track here (a mission "
                                                       "flown is)"
                                                     : ": a record runs past the file's end, which the original's "
                                                       "recorder stops at with its fatal error 6: not recorded"))
                     .view());
        p.failed();

        return false;
    }

    if (p.mission->recordsEnd() == data::MissionRecordsEnd::PastEnd)
    {
        host.log((Line() << std::string_view("Warning: ") << fileName
                         << std::string_view(" is damaged: a record runs past the file's end; read as the original "
                                             "reads it, without the records from there on"))
                     .view());
    }

    if (playing)
    {
        if (!p.mission->isTrack())
        {
            host.log((Line() << std::string_view("Warning: ") << fileName
                             << std::string_view(" has no step records: played as a mission flown without keys"))
                         .view());

            if (setup.steps < 0)
            {
                host.log(
                    (Line() << fileName << std::string_view(": a file without step records needs --steps")).view());
                p.failed();

                return false;
            }
        }
        else
        {
            const data::TrackError trackError = p.track->open(setup.file, p.mission->stepsOffset());

            if (trackError != data::TrackError::None)
            {
                host.log((Line() << setup.path << std::string_view(": ") << data::trackErrorText(trackError)
                                 << std::string_view(" (at byte ") << static_cast<uint64_t>(p.track->badOffset())
                                 << std::string_view(")"))
                             .view());
                p.failed();

                return false;
            }

            p.isTrack = true;

            if (p.track->end() == data::TrackEnd::CutShort)
            {
                host.log((Line() << std::string_view("Warning: ") << fileName
                                 << std::string_view(" is damaged: it ends inside its last step record; read as the "
                                                     "original reads it"))
                             .view());
            }
        }
    }

    const bool isTrack = p.isTrack;

    // The scripted controls: another trace's (a mission flown by a script: its keys, each a key of the frame before
    // its step, and its joystick's readings) or a key script and a joystick script.
    if (!p.controlsTrace.make(host) || !p.clockTrace.make(host))
    {
        logNoMemory(host);
        p.failed();

        return false;
    }

    if (!setup.controls.empty())
    {
        const data::TraceError traceError = p.controlsTrace->open(setup.controls);

        if (traceError != data::TraceError::None)
        {
            host.log(
                (Line() << setup.controlsPath << std::string_view(": ") << data::traceErrorText(traceError)).view());
            p.failed();

            return false;
        }

        const uint32_t count = p.controlsTrace->controlCount();

        if (count > kMaxScriptedKeys + kMaxJoystickReadings)
        {
            host.log((Line() << setup.controlsPath << std::string_view(": more than ")
                             << static_cast<uint64_t>(kMaxScriptedKeys + kMaxJoystickReadings)
                             << std::string_view(" scripted controls"))
                         .view());
            p.failed();

            return false;
        }

        p.controls = array<data::TraceControl>(host, count);

        uint32_t keyCount = 0;
        uint32_t readingCount = 0;

        for (uint32_t i = 0; i < count; ++i)
        {
            const bool joystick = p.controlsTrace->control(i).control.substr(0, data::kTraceJoystickPrefix.size()) ==
                                  data::kTraceJoystickPrefix;

            keyCount += joystick ? 0u : 1u;
            readingCount += joystick ? 1u : 0u;
        }

        if (keyCount > kMaxScriptedKeys || readingCount > kMaxJoystickReadings)
        {
            host.log((Line() << setup.controlsPath << std::string_view(": more than ")
                             << static_cast<uint64_t>(kMaxScriptedKeys) << std::string_view(" keys or ")
                             << static_cast<uint64_t>(kMaxJoystickReadings)
                             << std::string_view(" joystick readings in its scripted controls"))
                         .view());
            p.failed();

            return false;
        }

        p.scriptedKeys = array<data::ScriptedKey>(host, keyCount);
        p.joystickReadings = array<data::ScriptedJoystick>(host, readingCount);

        if (p.controls.size() != count || p.scriptedKeys.size() != keyCount ||
            p.joystickReadings.size() != readingCount)
        {
            logNoMemory(host);
            p.failed();

            return false;
        }

        size_t keyAt = 0;
        size_t readingAt = 0;

        for (uint32_t i = 0; i < count; ++i)
        {
            const data::TraceControl control = p.controlsTrace->control(i);

            p.controls[i] = control;

            const std::string_view controlName = control.control;

            if (const std::optional<data::JoystickInput> input = data::traceJoystickInput(controlName))
            {
                if (control.value < 0 || control.value > data::joystickInputMost(*input))
                {
                    host.log((Line() << setup.controlsPath << std::string_view(": the scripted control ") << controlName
                                     << std::string_view(" = ") << control.value
                                     << std::string_view(" is no joystick's reading"))
                                 .view());
                    p.failed();

                    return false;
                }

                p.joystickReadings[readingAt++] = data::ScriptedJoystick{control.step, *input, control.value};

                continue;
            }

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
                p.failed();

                return false;
            }

            p.scriptedKeys[keyAt++] = data::ScriptedKey{control.step, *code, control.value != 0};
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
            p.failed();

            return false;
        }

        size_t badAt = 0;
        const std::optional<size_t> count = data::parseKeyScript(setup.keys, parsed, badAt);

        if (!count)
        {
            host.log((Line() << std::string_view("--keys: '") << setup.keys
                             << std::string_view("' is no key Name@step[+held] (at character ")
                             << static_cast<uint64_t>(badAt + 1) << std::string_view(")"))
                         .view());
            p.failed();

            return false;
        }

        p.scriptedKeys = parsed.first(*count);
        p.controls = keyControls(host, p.scriptedKeys);

        if (p.controls.size() != *count)
        {
            logNoMemory(host);
            p.failed();

            return false;
        }
    }

    if (setup.controls.empty() && !setup.joystick.empty())
    {
        const size_t capacity = setup.joystick.size() / 5 + 1;
        const std::span<data::ScriptedJoystick> parsed = capacity <= kMaxJoystickReadings
                                                             ? array<data::ScriptedJoystick>(host, capacity)
                                                             : std::span<data::ScriptedJoystick>();

        if (parsed.size() != capacity)
        {
            logNoMemory(host);
            p.failed();

            return false;
        }

        size_t badAt = 0;
        const std::optional<size_t> count = data::parseJoystickScript(setup.joystick, parsed, badAt);

        if (!count)
        {
            host.log((Line() << std::string_view("--joystick: '") << setup.joystick
                             << std::string_view("' is no reading name=value@step (at character ")
                             << static_cast<uint64_t>(badAt + 1) << std::string_view(")"))
                         .view());
            p.failed();

            return false;
        }

        p.joystickReadings = parsed.first(*count);

        const std::span<data::TraceControl> readings = joystickControls(host, p.joystickReadings);
        const std::span<data::TraceControl> all = mergeControls(host, p.controls, readings);

        if (readings.size() != *count || all.size() != p.controls.size() + *count)
        {
            logNoMemory(host);
            p.failed();

            return false;
        }

        p.controls = all;
    }

    // The clock's input: each step's time from another trace (its frames as the original's clock gave them).
    if (!setup.clock.empty())
    {
        const data::TraceError traceError = p.clockTrace->open(setup.clock);

        if (traceError != data::TraceError::None)
        {
            host.log((Line() << setup.clockPath << std::string_view(": ") << data::traceErrorText(traceError)).view());
            p.failed();

            return false;
        }

        const std::optional<size_t> timeField = p.clockTrace->stepFields().find("time.ms");

        if (!timeField)
        {
            host.log(
                (Line() << setup.clockPath << std::string_view(": no step field time.ms: no clock to fly by")).view());
            p.failed();

            return false;
        }

        const data::TraceField& field = p.clockTrace->stepFields().field(*timeField);
        size_t count = 0;
        data::TraceStep step;

        for (data::TraceCursor cursor = p.clockTrace->steps(); cursor.next(step) && count <= kMaxClockSteps;)
        {
            ++count;
        }

        p.stepTimes = count <= kMaxClockSteps ? array<int64_t>(host, count) : std::span<int64_t>();

        if (p.stepTimes.size() != count)
        {
            logNoMemory(host);
            p.failed();

            return false;
        }

        // Each step's count of pictures too, when the trace has it (the original's pictures that ran no step).
        const std::optional<size_t> picturesField = p.clockTrace->stepFields().find("pictures");

        if (picturesField)
        {
            p.stepPictures = array<uint32_t>(host, count);

            if (p.stepPictures.size() != count)
            {
                logNoMemory(host);
                p.failed();

                return false;
            }
        }

        size_t at = 0;

        for (data::TraceCursor cursor = p.clockTrace->steps(); at < count && cursor.next(step); ++at)
        {
            p.stepTimes[at] = data::traceValue(field, step.values).asInt();

            if (picturesField)
            {
                p.stepPictures[at] = static_cast<uint32_t>(
                    data::traceValue(p.clockTrace->stepFields().field(*picturesField), step.values).asInt());
            }
        }
    }

    // The world.
    if (!p.world.make(host, *p.game, setup.rates))
    {
        logNoMemory(host);
        p.failed();

        return false;
    }

    World& world = *p.world;
    LoadOptions load;

    load.start = playing ? data::MissionStart::Play : data::MissionStart::Fly;

    // The ground under the flight and the map's cells, from the map in the map's slot (the load places the mission's
    // ground objects into their cells).
    const bool demoMap = setup.joined == nullptr && usesDemoMap(*p.mission, load.start);

    if (!p.mapFiles.make(host, demoMap ? p.game->demoMapLibrary : p.game->mapLibrary, host) ||
        !p.ground.make(host, *p.mapFiles) || !p.groundStore.make(host) || !p.aiStore.make(host) ||
        !p.trailStore.make(host) || !p.effectStore.make(host) || !p.weaponStore.make(host) || !p.hitStore.make(host))
    {
        logNoMemory(host);
        p.failed();

        return false;
    }

    load.mapFiles = &*p.mapFiles;
    load.ground = &*p.ground;
    load.groundStore = &*p.groundStore;
    load.aiStore = &*p.aiStore;
    load.trailStore = &*p.trailStore;
    load.effectStore = &*p.effectStore;
    load.weaponStore = &*p.weaponStore;
    load.hitStore = &*p.hitStore;

    if (setup.debriefing != nullptr)
    {
        if (!p.debriefing.make(host))
        {
            logNoMemory(host);
            p.failed();

            return false;
        }

        p.debriefing->keepNotes(setup.notes);
        load.debriefing = &*p.debriefing;
    }

    load.seed = setup.seed;
    load.corrections = setup.corrections;

    // A track is played as it was flown: with its own object detail when it names one.
    const int32_t recorded = setup.joined == nullptr && load.start == data::MissionStart::Play
                                 ? data::recordedObjectDetail(*p.mission)
                                 : data::kGameObjectDetail;

    load.objectDetail = recorded >= 0 ? recorded : setup.objectDetail;

    // With --clock-from the split is the clock's, unless one is forced too (a live reference recorded with the split
    // forced: its pictures' moments from its trace, its split the harness's).
    load.split = setup.split >= 0       ? static_cast<int8_t>(setup.split)
                 : !setup.clock.empty() ? LoadOptions::kSplitFromClock
                                        : int8_t{0};
    load.track = isTrack ? &*p.track : nullptr;

    if (!p.chooseJoystick())
    {
        p.failed();
        return false;
    }

    world.joystick = p.joystick;
    world.mirrors = setup.mirrors == MirrorsUse::On || (setup.mirrors == MirrorsUse::Game && p.game->mirrorsOption);
    world.sideColours = setup.sideColours;
    world.watchIncoming = setup.watchIncoming;
    world.input.joystick = !p.joystickReadings.empty() ? startReading(p.joystickReadings) : setup.windowJoystickStart;

    if (setup.network != nullptr)
    {
        if (!p.remoteStore.make(host))
        {
            logNoMemory(host);
            p.failed();

            return false;
        }

        load.network = setup.network;
        load.remoteStore = &*p.remoteStore;

        if (!setup.network->plays())
        {
            // The players share the time: a step's part is where it stands.
            load.split = LoadOptions::kSplitFromClock;
        }

        setup.network->begin(world);
    }

    p.result = setup.joined != nullptr ? world.loadJoined(*setup.joined, load) : world.load(*p.mission, load);

    if (p.result.error != LoadError::None)
    {
        host.log((Line() << fileName << std::string_view(": ") << loadErrorText(p.result.error)).view());
        p.failed();

        return false;
    }

    world.drawnPrediction = setup.drawnPrediction;

    // The track written: its head as the mission is read (the head as applied, its stamp the flight's seed), then a
    // record as each step ends.
    if (setup.track != nullptr)
    {
        if (!p.trackWriter.make(host))
        {
            logNoMemory(host);
            p.failed();

            return false;
        }

        const bool marked =
            setup.network == nullptr || data::writeNetworkGameMark(*setup.track, setup.network->ownPlayer());

        if (!marked || !(setup.joined != nullptr
                             ? data::writeJoinedTrackHead(*setup.track, world.head, setup.joined->title,
                                                          p.game->callsign, setup.joined->weather, setup.joined->group,
                                                          world.corrections, world.ownObjectDetail)
                             : data::writeTrackHead(*setup.track, *p.mission, world.head, p.game->callsign,
                                                    world.corrections, world.ownObjectDetail)))
        {
            host.log("The track cannot be written");
            p.failed();

            return false;
        }

        p.trackWriter->begin(*setup.track);
        world.recorder = &*p.trackWriter;
    }

    if (setup.network != nullptr)
    {
        setup.network->loaded(setup.joined != nullptr ? nullptr : &*p.mission);
        world.track.readJoining(world);
    }

    if (setup.pictures != nullptr)
    {
        setup.pictures->firstPicture(world);
    }

    // How many steps: a track's to its end (its last record is read in the step after its last whole step, unless the
    // clock passes it by); a mission's --steps, else as many as the controls' trace has, else no limit (a window's).
    uint32_t steps = UINT32_MAX;

    if (isTrack)
    {
        steps = p.track->lastStep() + 1;
    }
    else if (!setup.controls.empty())
    {
        steps = p.controlsTrace->stepCount();
    }

    if (setup.steps >= 0 && (!isTrack || static_cast<uint64_t>(setup.steps) < steps))
    {
        steps = static_cast<uint64_t>(setup.steps) > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>(setup.steps);
    }

    // The trace's head (with traceHead written at the end: the first one dropped).
    p.tracing = setup.trace != nullptr;

    if (p.tracing && !p.recorder.make(host, p.sink))
    {
        logNoMemory(host);
        p.failed();

        return false;
    }

    data::sha256ToHex(data::Sha256::of(setup.file), p.sha);

    const bool clockSplit = world.version == data::MissionVersion::FM15 && world.forcedSplit < 0;

    if (world.version != data::MissionVersion::FM15)
    {
        p.split << std::string_view("none");
    }
    else if (clockSplit)
    {
        p.split << std::string_view("clock");
    }
    else
    {
        p.split << std::string_view("forced ") << static_cast<uint32_t>(world.split);
    }

    p.seed << world.head.stamp;
    p.info.writer = setup.writer;
    p.info.flight = playing && isTrack ? "track" : "mission";
    p.info.flightFile = fileName;
    p.info.sha256 = std::string_view(p.sha.data(), 64);
    p.info.mode = data::missionVersionText(world.version);
    p.info.split = p.split.view();
    p.info.seed = p.seed.view();

    const SimRates original{};

    if (setup.rates.stepsPerSecond != original.stepsPerSecond ||
        setup.rates.flightModelSubSteps != original.flightModelSubSteps)
    {
        p.rates << "player " << setup.rates.subStepsPerSecond() << ", world "
                << static_cast<uint32_t>(setup.rates.stepsPerSecond);
        p.info.rates = p.rates.view();
    }

    for (const data::CorrectionName& one : data::kCorrectionNames)
    {
        if (world.corrections.has(one.correction))
        {
            p.corrections << std::string_view(p.corrections.view().empty() ? "" : ",") << one.name;
        }
    }

    p.info.corrections = p.corrections.view();
    p.info.controls = p.controls;

    if (p.joystick.selected)
    {
        writeDevice(p.joystickDevice, p.joystick.device);
        writeHex(p.joystickCalibration, data::joystickCalibrationBytes(p.joystick.calibration));
        p.info.joystick = p.joystickDevice.view();
        p.info.joystickCalibration = p.joystickCalibration.view();
    }

    p.info.timeField = clockSplit;

    if (p.tracing)
    {
        p.sink.target = setup.traceHead != nullptr ? nullptr : setup.trace;

        const data::TraceWriteError error = p.recorder->begin(p.info);

        p.sink.target = setup.trace;

        if (error != data::TraceWriteError::None)
        {
            host.log((Line() << std::string_view("The trace's head: ") << data::traceWriteErrorText(error)).view());
            p.failed();

            return false;
        }
    }

    // The window's keys kept for the head written at the end (with the script's, at most as many as a script holds).
    if (p.tracing && setup.traceHead != nullptr)
    {
        p.windowKeys = array<Parts::WindowKey>(host, kMaxScriptedKeys - p.controls.size());

        if (p.windowKeys.size() != kMaxScriptedKeys - p.controls.size())
        {
            logNoMemory(host);
            p.failed();

            return false;
        }
    }

    // The frames: headless a picture after each step (its time the next step's first ms), or each step's frame at the
    // time the clock trace gives; with irregular pictures, pictures that move no step put between by chance; in a
    // window by its clock. A mission flies as many steps as the clock trace has; a track to its end, its frames past
    // the clock trace's last step a picture after each step (the frame that reads its last record among them).
    if (!isTrack && !p.stepTimes.empty() && p.stepTimes.size() < steps)
    {
        steps = static_cast<uint32_t>(p.stepTimes.size());
    }

    p.steps = steps;
    p.timing = setup.time && host.ticksPerSecond() != 0;

    // The window's joystick's readings kept for the head written at the end: the start's at step 0.
    if (p.tracing && setup.traceHead != nullptr && p.joystick.selected && p.joystickReadings.empty())
    {
        p.windowReadings = array<data::ScriptedJoystick>(host, kMaxJoystickReadings);

        if (p.windowReadings.size() != kMaxJoystickReadings)
        {
            logNoMemory(host);
            p.failed();

            return false;
        }

        p.windowKept = world.input.joystick;

        for (size_t i = 0; i < data::kJoystickInputs; ++i)
        {
            const auto input = static_cast<data::JoystickInput>(i);

            if (input == data::JoystickInput::Linear && p.windowKept.linear == 0)
            {
                continue; // the original's way is not said; one chosen later is a control of its own step
            }

            p.latestReading[i] = p.windowReadingCount;
            p.windowReadings[p.windowReadingCount++] = {0, input, readingValue(p.windowKept, input)};
        }
    }

    if (!p.run.make(host, p.tracing ? &*p.recorder : nullptr, p.scriptedKeys, p.joystickReadings, steps,
                    p.timing ? &host : nullptr, p.outcome))
    {
        logNoMemory(host);
        p.failed();

        return false;
    }

    p.pictureChance.seed(static_cast<uint32_t>(setup.irregularPictures < 0 ? 0 : setup.irregularPictures));
    p.run->pushKeys(world);
    p.opened = true;

    return true;
}

bool FlightRun::headlessFrame()
{
    Parts& p = *parts_;

    if (!p.opened || p.failedRun || p.ended || p.run->done >= p.steps)
    {
        return false;
    }

    HeadlessRun& run = *p.run;
    World& world = *p.world;
    const FlightSetup& setup = p.setup;

    run.frameStarts();
    world.beginFrame();

    if (p.quitFirst())
    {
        return false;
    }

    FrameClock& time = world.frameClock;
    const int64_t frameTime =
        run.done >= p.stepTimes.size() ? time.firstMsOfStep(core::x86::add(world.clock, 1u)) : p.stepTimes[run.done];

    if (setup.irregularPictures >= 0)
    {
        // Up to two pictures before it, each at a time before the next step's start.
        const int64_t before = time.firstMsOfStep(core::x86::add(world.clock, 1u)) - 1;

        for (int16_t extra = static_cast<int16_t>(p.pictureChance.draw(3)); extra > 0 && time.timeMs < before; --extra)
        {
            const int64_t at = time.timeMs +
                               static_cast<int64_t>(p.pictureChance.draw(static_cast<int32_t>(
                                   before - time.timeMs < 0x7FFF ? before - time.timeMs : 0x7FFF))) +
                               1;
            const uint32_t stepsBefore = run.done;

            ++p.pictures;

            const FrameEnd extraEnd = world.runSteps(at - time.timeMs, &run);

            p.picture(extraEnd);

            if (extraEnd != FrameEnd::Going)
            {
                break;
            }

            p.emptyPictures += run.done == stepsBefore ? 1u : 0u;
            run.frameStarts();
            world.beginFrame();
        }
    }

    // The clock trace's pictures that ran no step before this frame: each at a time between the last frame's and this
    // one's, spread evenly and before the next step's start (the recording holds their count, not their times). The
    // pictures before the first step's count the load's first picture, which this program's first picture is.
    const uint32_t picturesBefore = run.done == 0                      ? 1u
                                    : run.done < p.stepPictures.size() ? p.stepPictures[run.done - 1] + 1u
                                                                       : 0u;

    if (run.done < p.stepPictures.size() && p.stepPictures[run.done] > picturesBefore)
    {
        const uint32_t between = p.stepPictures[run.done] - picturesBefore;
        const int64_t from = time.timeMs;
        const int64_t before = time.firstMsOfStep(core::x86::add(world.clock, 1u)) - 1;

        for (uint32_t k = 1; k <= between; ++k)
        {
            int64_t at = from + (frameTime - from) * static_cast<int64_t>(k) / static_cast<int64_t>(between + 1);

            at = at > before ? before : at;
            at = at < time.timeMs ? time.timeMs : at;

            const uint32_t stepsBefore = run.done;

            ++p.pictures;

            const FrameEnd emptyEnd = world.runSteps(at - time.timeMs, &run);

            p.picture(emptyEnd);

            if (p.frameEnded(emptyEnd))
            {
                return false;
            }

            p.emptyPictures += run.done == stepsBefore ? 1u : 0u;
            run.frameStarts();
            world.beginFrame();
        }
    }

    const uint32_t stepsBefore = run.done;

    ++p.pictures;

    const FrameEnd end = world.runSteps(frameTime - time.timeMs, &run);

    p.picture(end);

    if (p.frameEnded(end))
    {
        return false;
    }

    if (run.done == stepsBefore && end == FrameEnd::Going)
    {
        host_.log((Line() << setup.clockPath << std::string_view(": the time ")
                          << static_cast<uint64_t>(frameTime < 0 ? 0 : frameTime) << std::string_view(" of step ")
                          << run.done << std::string_view(" reaches no step: the clock trace is not this flight's"))
                      .view());
        p.failedRun = true;

        return false;
    }

    return run.done < p.steps;
}

void FlightRun::windowKey(uint8_t code)
{
    Parts& p = *parts_;

    if (!p.opened || !p.world->keyQueue.push(code) || p.windowKeys.empty())
    {
        return;
    }

    if (p.windowKeyCount == p.windowKeys.size())
    {
        if (!p.windowKeysCut)
        {
            p.windowKeysCut = true;
            host_.log((Line() << std::string_view("More than ") << static_cast<uint64_t>(p.windowKeys.size())
                              << std::string_view(" keys: the trace's scripted controls end there, it does not replay "
                                                  "from its controls"))
                          .view());
        }

        return;
    }

    p.windowKeys[p.windowKeyCount++] = Parts::WindowKey{p.run->done, code};
}

void FlightRun::windowJoystick(const JoystickReading& reading)
{
    Parts& p = *parts_;

    // The first step sees the start's readings (those the load centred the joystick at): only from the second on
    // the window's, so the trace's step 0 holds the start's alone.
    if (!p.opened || !p.joystick.selected || !p.joystickReadings.empty() || p.run->done == 0)
    {
        return;
    }

    p.world->input.joystick = reading;

    if (p.windowReadings.empty())
    {
        return;
    }

    for (size_t i = 0; i < data::kJoystickInputs; ++i)
    {
        const auto input = static_cast<data::JoystickInput>(i);
        const int32_t value = readingValue(reading, input);

        if (value == readingValue(p.windowKept, input))
        {
            continue;
        }

        data::ScriptedJoystick& latest = p.windowReadings[p.latestReading[i]];

        if (latest.step == p.run->done)
        {
            latest.value = value;
            continue;
        }

        if (p.windowReadingCount == p.windowReadings.size())
        {
            if (!p.windowReadingsCut)
            {
                p.windowReadingsCut = true;
                host_.log((Line() << std::string_view("More than ") << static_cast<uint64_t>(p.windowReadings.size())
                                  << std::string_view(" joystick readings: the trace's scripted controls end there, it "
                                                      "does not replay from its controls"))
                              .view());
            }

            return;
        }

        p.latestReading[i] = p.windowReadingCount;
        p.windowReadings[p.windowReadingCount++] = {p.run->done, input, value};
    }

    p.windowKept = reading;
}

bool FlightRun::joystickReads() const
{
    return parts_ != nullptr && parts_->opened && parts_->joystick.selected;
}

bool FlightRun::windowFrame(uint32_t nowMs)
{
    Parts& p = *parts_;

    if (!p.opened || p.failedRun || p.ended || p.run->done >= p.steps)
    {
        return false;
    }

    World& world = *p.world;

    p.run->frameStarts();

    if (p.setup.network != nullptr)
    {
        p.setup.network->frameStarts(nowMs);
    }

    world.beginFrame();

    const int64_t advance = world.frameClock.pace(nowMs);

    if (p.quitFirst())
    {
        return false;
    }

    ++p.pictures;

    const FrameEnd end = world.runSteps(advance, &*p.run);

    p.picture(end);

    if (p.frameEnded(end))
    {
        return false;
    }

    return end == FrameEnd::Going && p.run->done < p.steps;
}

// The trace's head written at the end of a window's flight: its scripted controls the script's and the keys the window
// gave, by step, the script's first within a step (the order the key queue held them in).
static bool writeHead(FlightRun::Parts& p)
{
    FlightHost& host = p.host;
    const std::span<data::ScriptedKey> keys = array<data::ScriptedKey>(host, p.windowKeyCount);

    if (keys.size() != p.windowKeyCount)
    {
        logNoMemory(host);
        return false;
    }

    for (size_t i = 0; i < p.windowKeyCount; ++i)
    {
        const uint8_t code = p.windowKeys[i].code;

        keys[i] = data::ScriptedKey{p.windowKeys[i].step, static_cast<uint8_t>(code & ~kKeyReleased),
                                    (code & kKeyReleased) == 0};
    }

    const std::span<data::TraceControl> windowKeys = keyControls(host, keys);
    const std::span<data::ScriptedJoystick> readings = p.windowReadings.first(p.windowReadingCount);

    // The readings by their step (an input's change is kept at its step, so they come mixed).
    for (size_t i = 1; i < readings.size(); ++i)
    {
        const data::ScriptedJoystick reading = readings[i];
        size_t j = i;

        for (; j > 0 && readings[j - 1].step > reading.step; --j)
        {
            readings[j] = readings[j - 1];
        }

        readings[j] = reading;
    }

    const std::span<data::TraceControl> windowReadings = joystickControls(host, readings);
    const std::span<data::TraceControl> window = mergeControls(host, windowKeys, windowReadings);
    const std::span<data::TraceControl> all = mergeControls(host, p.controls, window);
    Made<TraceRecorder> head;

    if (windowKeys.size() != keys.size() || windowReadings.size() != readings.size() ||
        window.size() != keys.size() + readings.size() || all.size() != p.controls.size() + window.size() ||
        !head.make(host, *p.setup.traceHead))
    {
        logNoMemory(host);
        return false;
    }

    TraceRunInfo info = p.info;

    info.controls = all;

    const data::TraceWriteError error = head->begin(info);

    if (error != data::TraceWriteError::None)
    {
        host.log((Line() << std::string_view("The trace's head: ") << data::traceWriteErrorText(error)).view());
        return false;
    }

    return true;
}

FlightOutcome FlightRun::finish()
{
    if (parts_ == nullptr || !parts_->opened)
    {
        FlightOutcome outcome;

        return failed(outcome);
    }

    Parts& p = *parts_;

    if (p.failedRun)
    {
        return failed(p.outcome);
    }

    World& world = *p.world;
    HeadlessRun& run = *p.run;
    FlightHost& host = host_;
    const FlightSetup& setup = p.setup;
    const bool isTrack = p.isTrack;
    const bool playing = p.playing;
    const std::string_view fileName = baseName(setup.path);

    // At the step limit the next step's keys are still read, in a frame that runs no step (the frame the window
    // would run next): a quit among them ends the flight as the game ends it.
    if (!p.ended && run.done >= p.steps && run.keysDue())
    {
        run.pushKeys(world);

        if (world.runSteps(0, nullptr) == FrameEnd::FlightEnded)
        {
            p.ended = true;
        }
    }

    const bool ended = p.ended;
    const uint32_t done = run.done;

    p.outcome.steps = done;

    // A track's end and its own quit finish it, as the script's last step finishes a mission flown; the game's quit
    // in a mission flown and a step limit before a track's end cut it short.
    const bool trackEnded = ended && world.flightEnd == kFlightTrackEnded;
    const bool trackQuit = ended && isTrack && world.flightEnd == kFlightQuit;
    const bool limited = !ended && isTrack && done >= p.steps;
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
        endText << std::string_view("the game ended the flight (") << world.flightEnd << std::string_view(")");
    }
    else if (isTrack && !limited)
    {
        endText << std::string_view("the window was closed");
    }
    else if (limited)
    {
        endText << std::string_view("a step limit");
    }

    Line played;

    played << (playing ? std::string_view("Played ") : std::string_view("Flew ")) << fileName << std::string_view(": ")
           << p.info.mode << std::string_view(", ") << done << std::string_view(" steps");

    if (!endText.view().empty())
    {
        played << std::string_view(", ended by ") << endText.view();
    }

    host.log(played.view());

    if (setup.irregularPictures >= 0 || !p.stepTimes.empty())
    {
        host.log((Line() << std::string_view("Pictures: ") << p.pictures << std::string_view(", ") << p.emptyPictures
                         << std::string_view(" of them put between without a step"))
                     .view());
    }

    if (isTrack)
    {
        host.log((Line() << std::string_view("The track's records read: ")
                         << static_cast<uint32_t>(world.track.recordsRead()) << std::string_view(" of ")
                         << static_cast<uint32_t>(p.track->recordCount()))
                     .view());
    }

    if (world.aiAircraftNotMade != 0)
    {
        host.log((Line() << std::string_view("Not made: ") << static_cast<uint32_t>(world.aiAircraftNotMade)
                         << std::string_view(" AI aircraft (their store full): the flight is not the original's"))
                     .view());
    }

    if (world.trailsNotMade != 0)
    {
        host.log((Line() << std::string_view("Not made: ") << static_cast<uint32_t>(world.trailsNotMade)
                         << std::string_view(" trails (the trails' store full): the flight is not the original's"))
                     .view());
    }

    if (world.effectsNotMade != 0)
    {
        host.log((Line() << std::string_view("Not made: ") << static_cast<uint32_t>(world.effectsNotMade)
                         << std::string_view(" effects (the effects' store full): the flight is not the original's"))
                     .view());
    }

    if (world.weaponsNotMade != 0)
    {
        host.log((Line() << std::string_view("Not made: ") << static_cast<uint32_t>(world.weaponsNotMade)
                         << std::string_view(" weapons (the weapons' store full): the flight is not the original's"))
                     .view());
    }

    if (const uint32_t lost = world.hitsNotKept + world.destructionsNotMade + world.plumesNotMade + world.seatsNotMade +
                              p.groundStore->passingNotMade + p.groundStore->reloadsNotMade +
                              p.groundStore->claimsNotMade;
        lost != 0)
    {
        host.log((Line() << std::string_view("Not made: ") << lost
                         << std::string_view(" hits, craters, destructions, smoke plumes, ejection seats, passing "
                                             "ground objects, reloads or claims (their stores full): the flight is not "
                                             "the original's"))
                     .view());
    }

    if (p.groundStore->cells.lost() != 0)
    {
        host.log((Line() << std::string_view("The map's cells could not keep ") << p.groundStore->cells.lost()
                         << std::string_view(" objects or blocks: the flight is not the original's"))
                     .view());

        return failed(p.outcome);
    }

    if (p.mapFiles->full())
    {
        host.log((Line() << std::string_view("A map block could not be kept (no memory, or more than ")
                         << static_cast<uint64_t>(KeptMapFiles::kMaxBlocks)
                         << std::string_view(" blocks): the flight is not the original's"))
                     .view());

        return failed(p.outcome);
    }

    if (p.timing && done != 0)
    {
        // In microseconds, written as milliseconds with three places.
        const uint64_t perSecond = host.ticksPerSecond();
        Line timed;

        timed << std::string_view("Steps timed: the slowest ");
        timed.thousandths(p.outcome.slowestTicks * 1000000 / perSecond);
        timed << std::string_view(" ms (step ") << p.outcome.slowestStep << std::string_view("), on average ");
        timed.thousandths(p.outcome.allTicks * 1000000 / perSecond / done);
        timed << std::string_view(" ms, all ");
        timed.thousandths(p.outcome.allTicks * 1000 / perSecond);
        timed << std::string_view(" s");
        host.log(timed.view());
    }

    if (p.tracing)
    {
        // A window's track closed before its end is cut short like a step limit's; a mission flown ends where its
        // pilot ended it.
        const bool cutShort = (ended && !trackEnded && !trackQuit) || (isTrack && !ended);
        const data::TraceWriteError error =
            p.recorder->finish(cutShort ? data::TraceEnd::CutShort : data::TraceEnd::Finished, endText.view());

        if (error != data::TraceWriteError::None)
        {
            host.log((Line() << std::string_view("The trace's end: ") << data::traceWriteErrorText(error)).view());
            return failed(p.outcome);
        }

        p.outcome.traceSteps = p.recorder->stepCount();

        if (setup.traceHead != nullptr && !writeHead(p))
        {
            return failed(p.outcome);
        }
    }

    if (world.recorder != nullptr)
    {
        // The record being written when the flight ended is not: the original's ends so too (its last steps are
        // counted but never closed by a record, and a played track ends at its last record's step).
        if (world.recorder->failed())
        {
            host.log("The track cannot be written");
            return failed(p.outcome);
        }

        host.log((Line() << std::string_view("The track: ") << world.recorder->recordsWritten()
                         << std::string_view(" records over ") << world.recorder->stepsEnded()
                         << std::string_view(" steps"))
                     .view());
    }

    if (world.debriefing != nullptr)
    {
        world.debriefing->flightOver();

        if (world.debriefing->lost() != 0)
        {
            host.log((Line() << std::string_view("The debriefing could not keep ") << world.debriefing->lost()
                             << std::string_view(" events: it is not the original's"))
                         .view());
        }

        if (!world.debriefing->write(*setup.debriefing))
        {
            host.log("The debriefing cannot be written");
            return failed(p.outcome);
        }
    }

    p.outcome.exitCode = 0;

    return p.outcome;
}

FlightOutcome runFlight(GameFiles& files, const FlightSetup& setup, FlightHost& host)
{
    FlightRun run(files, setup, host);

    if (!run.open())
    {
        return run.finish();
    }

    while (run.headlessFrame())
    {
    }

    return run.finish();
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

        if (word == "--small-pictures")
        {
            arguments.smallPictures = true;
            continue;
        }

        if (word == "--rates")
        {
            if (i + 1 >= words.size())
            {
                return {"a value is missing after ", word};
            }

            if (!readRates(words[++i], arguments.rates))
            {
                return {"--rates takes 128+16 (the original's), 128+128 or 256+256: ", words[i]};
            }

            continue;
        }

        if (word == "--object-detail")
        {
            if (i + 1 >= words.size())
            {
                return {"a value is missing after ", word};
            }

            if (!data::readObjectDetail(words[++i], arguments.objectDetail))
            {
                return {"--object-detail takes 0 to 3 or game: ", words[i]};
            }

            continue;
        }

        if (word == "--corrections")
        {
            if (i + 1 >= words.size())
            {
                return {"a value is missing after ", word};
            }

            if (!data::readCorrections(words[++i], arguments.corrections))
            {
                return {"--corrections takes none, all or names with commas between them (corrections.md): ", words[i]};
            }

            continue;
        }

        if (word == "--mirrors")
        {
            if (i + 1 >= words.size())
            {
                return {"a value is missing after ", word};
            }

            if (!mirrorsUseOf(words[++i], arguments.mirrors))
            {
                return {"--mirrors takes off, game or on: ", words[i]};
            }

            continue;
        }

        if (word == "--view")
        {
            if (i + 1 >= words.size())
            {
                return {"a value is missing after ", word};
            }

            arguments.viewKeys = startViewKeys(words[++i]);

            if (arguments.viewKeys.empty())
            {
                return {"--view with a flight takes outside, tower, ground, chase, ship, map or clock: ", words[i]};
            }

            continue;
        }

        const bool text = word == "--game" || word == "--play" || word == "--mission" || word == "--trace" ||
                          word == "--controls-from" || word == "--keys" || word == "--clock-from" ||
                          word == "--pictures" || word == "--picture-steps" || word == "--debriefing" ||
                          word == "--record" || word == "--joystick" || word == "--joystick-calibration";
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

            std::string_view& target = word == "--game"                   ? arguments.game
                                       : word == "--play"                 ? arguments.play
                                       : word == "--mission"              ? arguments.mission
                                       : word == "--trace"                ? arguments.trace
                                       : word == "--keys"                 ? arguments.keys
                                       : word == "--clock-from"           ? arguments.clockFrom
                                       : word == "--pictures"             ? arguments.pictures
                                       : word == "--picture-steps"        ? arguments.pictureSteps
                                       : word == "--debriefing"           ? arguments.debriefing
                                       : word == "--record"               ? arguments.record
                                       : word == "--joystick"             ? arguments.joystick
                                       : word == "--joystick-calibration" ? arguments.joystickCalibration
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

    if (arguments.mission.empty() &&
        (arguments.seed != 0 || arguments.split >= 0 || !arguments.controlsFrom.empty() || !arguments.keys.empty()))
    {
        return {"--seed, --split, --controls-from and --keys need --mission: a track carries its own", {}};
    }

    if (!arguments.keys.empty() && !arguments.controlsFrom.empty())
    {
        return {"--keys and --controls-from: one script at a time", {}};
    }

    if (!arguments.record.empty() && arguments.mission.empty())
    {
        return {"--record needs --mission: a mission flown is written as a track", {}};
    }

    if (!arguments.joystick.empty() && (arguments.mission.empty() || !arguments.controlsFrom.empty()))
    {
        return {"--joystick needs --mission, and not --controls-from (its trace has its own joystick)", {}};
    }

    if (!arguments.joystickCalibration.empty() && arguments.joystick.empty())
    {
        return {"--joystick-calibration goes with --joystick", {}};
    }

    if (arguments.pictures.empty() != arguments.pictureSteps.empty())
    {
        return {"--pictures and --picture-steps go together: the folder and the steps written", {}};
    }

    if (arguments.smallPictures && arguments.pictures.empty())
    {
        return {"--small-pictures goes with --pictures", {}};
    }

    if (!arguments.mission.empty() && arguments.steps < 0 && arguments.controlsFrom.empty())
    {
        return {"--mission needs --steps (or --controls-from, whose trace's steps it runs): a mission flown without a "
                "pilot has no end of its own yet",
                {}};
    }

    return {};
}

bool readRates(std::string_view text, SimRates& rates)
{
    if (text == "128+16")
    {
        rates = SimRates{};
    }
    else if (text == "128+128" || text == "256+256")
    {
        rates = SimRates{static_cast<uint16_t>(text == "128+128" ? 128 : 256), 1};
    }
    else
    {
        return false;
    }

    return true;
}

std::string_view startViewKeys(std::string_view view)
{
    struct StartView
    {
        std::string_view word;
        std::string_view keys;
    };

    static constexpr StartView kViews[] = {{"outside", "F2@0"}, {"tower", "F3@0"}, {"ground", "F4@0"},
                                           {"chase", "F6@0"},   {"ship", "F8@0"},  {"map", "F10@0"},
                                           {"clock", "F11@0"}};

    for (const StartView& known : kViews)
    {
        if (known.word == view)
        {
            return known.keys;
        }
    }

    return {};
}

std::string_view mirrorsUseName(MirrorsUse use)
{
    switch (use)
    {
    case MirrorsUse::Off:
        return "off";
    case MirrorsUse::Game:
        return "game";
    case MirrorsUse::On:
        return "on";
    }

    return "game";
}

bool mirrorsUseOf(std::string_view word, MirrorsUse& use)
{
    for (const MirrorsUse candidate : {MirrorsUse::Off, MirrorsUse::Game, MirrorsUse::On})
    {
        if (word == mirrorsUseName(candidate))
        {
            use = candidate;
            return true;
        }
    }

    return false;
}

std::string_view flightArgumentsUsage()
{
    return "--game <folder> --play <track> [--trace <file>] [--steps <n>] [--clock-from <trace>] [--time]\n"
           "--game <folder> --mission <file> --steps <n> [--seed <n>] [--split <n>]\n"
           "    [--controls-from <trace> | --keys <script>] [--clock-from <trace>] [--irregular-pictures <seed>]\n"
           "    [--trace <file>] [--record <track>] [--time]\n"
           "both also [--pictures <folder> --picture-steps <manifest>] [--view <view>] [--rates <p>+<w>]\n"
           "    [--corrections <which>] [--debriefing <file>] [--joystick <script> [--joystick-calibration <file>]] "
           "[--mirrors <use>]\n"
           "  --game <folder>   the folder of Su-27 Flanker SCE 1.5\n"
           "  --play <track>    a track played (a path, or a name in the game folder or its MISSION folder)\n"
           "  --mission <file>  a mission flown (found as --play's track)\n"
           "  --trace <file>    the flight's state trace, written after every step\n"
           "  --debriefing <file>  the debriefing (the original's debrf.tmp), written at the flight's end\n"
           "  --record <track>  the mission flown written as a track (*.TRK) as the original records one\n"
           "  --steps <n>       at most n steps (a track: up to its last record; with --controls-from: its trace's)\n"
           "  --seed <n>        a mission's seed (the original takes the system's time)\n"
           "  --split <n>       FM15's 1/128 s part of every step, 0..7 (default 0)\n"
           "  --controls-from <trace>  the scripted controls of that trace into this one's head\n"
           "  --keys <script>   scripted keys: Name@step[+held],... (pressed at that step, let go held steps later)\n"
           "  --joystick <script>  a joystick's readings: name=value@step,... (x, y, rudder, throttle 0..32767;\n"
           "                    buttons 0..15), each from that step on; it reads the controls\n"
           "  --joystick-calibration <file>  its calibration (joywin.ini's format); default: the whole ranges\n"
           "  --clock-from <trace>  each step's frame at that trace's time.ms (a mission's split the clock's,\n"
           "                    but one --split forces)\n"
           "  --irregular-pictures <seed>  pictures that move no step put between the frames, by chance\n"
           "  --time            every step timed, the slowest logged (with --pictures their drawing too)\n"
           "  --pictures <folder>  the classic renderer's pictures written there as frames, with their digests\n"
           "  --picture-steps <manifest>  the steps whose pictures are written: a frames' manifest (step <n> lines)\n"
           "  --view <view>     the view from the first step: outside (F2), tower (F3), ground (F4), chase (F6),\n"
           "                    ship (F8), map (F10), clock (F11)\n"
           "  --mirrors <use>   the cockpit's rear-view mirrors: off, game (as su27.ini says, default) or on\n"
           "  --rates <p>+<w>   the player's and the world's steps a second: 128+16 (the original's, default),\n"
           "                    128+128 or 256+256; for measurements: the per-step quantities are not scaled\n"
           "  --corrections <which>  the original's bugs fixed in a mission flown: none (default), all, or\n"
           "                    names with commas between them; a track recorded keeps them\n"
           "  --object-detail <n>  the map's objects the flight keeps, by their detail: 0 to 3, or game (su27.ini's,\n"
           "                    as the original; default); a track recorded with a number keeps it\n"
           "  --headless        taken and ignored, as reborn's command line has it\n";
}

} // namespace reborn::sim
