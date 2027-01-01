// The player's portable part (.claude/docs/player.md): the flight of the player's file or the menu's loaded, a mission
// flown by hand (PlayerControls) or a flight only shown, its frames run at the original's pace by the wall clock (sim's
// FlightRun::windowFrame and FrameClock, as reborn's window runs them), every picture drawn in the modern look by the
// graphics chip (ModernFlight) or as classic flat by render/classic's FlightPictures, and handed to the Symbian part,
// the pace logged. Built as the portable libraries are (allow-list headers).
#include "PlayerBridge.h"

#include "FlightIo.h"
#include "ModernFlight.h"
#include "PlayerControls.h"
#include "PlayerFlight.h"
#include "PlayerSound.h"
#include "TouchLayer.h"
#include "render/classic/FlightPictures.h"
#include "render/classic/ScreenPicture.h"
#include "render/classic/SmallOverlay.h"
#include "scene/FrameSnapshot.h"
#include "sim/HeadlessFlight.h"
#include "sim/World.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <new>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::player
{

namespace
{
using bridge::FolderFiles;
using bridge::Host;
using bridge::Io;
using bridge::log;
using bridge::Path;

constexpr uint32_t kPaceLogMs = 5000; // a pace line every 5 s of the wall clock
constexpr uint32_t kMakeMs = 6000;    // the most the first picture waits for its models and ground

// The words of the player's own, taken out of the line before the flight's arguments are read.
struct PlayerWords
{
    bool stepsPacing = false; // --pacing steps
    bool hold = false;        // --hold <step>
    uint32_t holdStep = 0;
    bool modern = true; // --renderer classic: not
    // --sound off|original|modern and --sound-volume <percent>, over the settings'
    std::optional<data::SoundSetting> sound;
    std::optional<uint32_t> volume;
};

bool readNumber(std::string_view text, uint32_t& value)
{
    if (text.empty() || text.size() > 9)
    {
        return false;
    }

    value = 0;

    for (const char c : text)
    {
        if (c < '0' || c > '9')
        {
            return false;
        }

        value = value * 10 + static_cast<uint32_t>(c - '0');
    }

    return true;
}

// The pace so far: the wall clock's ms since the flight began, its steps and pictures (the steps a second in
// hundredths).
void logPace(Io& io, std::string_view what, uint32_t ms, uint32_t steps, uint32_t pictures)
{
    Path line;

    line.add(what).number(ms).add(" ms, ").number(steps).add(" steps, ").number(pictures).add(" pictures, ");

    const uint64_t hundredths = ms == 0 ? 0 : uint64_t{steps} * 100000u / ms;

    line.number(static_cast<uint32_t>(hundredths / 100)).add(".");

    if (hundredths % 100 < 10)
    {
        line.add("0");
    }

    line.number(static_cast<uint32_t>(hundredths % 100)).add(" steps a second");
    log(io, line.view());
}

// How long the flight's thread worked on a picture on average (the step, the drawing, the picture handed over), in
// tenths of a ms.
void logWork(Io& io, uint32_t ms, uint32_t pictures)
{
    if (pictures == 0)
    {
        return;
    }

    const uint32_t tenths = (ms * 10u + pictures / 2) / pictures;
    Path line;

    line.add("player.work=").number(tenths / 10).add(".").number(tenths % 10).add(" ms a picture");
    log(io, line.view());
}

// A time a picture in tenths of a ms, `us` over so many.
void addTenths(Path& line, std::string_view what, uint64_t us, uint32_t pictures)
{
    const uint32_t tenths = pictures == 0 ? 0 : static_cast<uint32_t>((us / 100 + pictures / 2) / pictures);

    line.add(what).number(tenths / 10).add(".").number(tenths % 10);
}

// The modern pictures' times since the last line, in ms a picture: the processor giving the chip its orders and where
// that goes, the picture shown, and the chip's own work.
void logModern(Io& io, ModernFlight& flight)
{
    const ModernFlight::Times t = flight.takeTimes();

    if (t.pictures == 0)
    {
        return;
    }

    Path line;

    addTenths(line, "player.orders=", t.orders, t.pictures);
    addTenths(line, " ms a picture (the longest ", t.longest, 1);
    addTenths(line, "): the ground ", t.ground, t.pictures);
    addTenths(line, ", the objects ", t.objects, t.pictures);
    addTenths(line, ", the passes ", t.passes, t.pictures);
    addTenths(line, ", the 2D ", t.overlay, t.pictures);
    addTenths(line, ", the controls ", t.controls, t.pictures);
    log(io, line.view());

    Path chip;

    addTenths(chip, "player.chip=", t.chip, t.waited);
    addTenths(chip, " ms a picture, shown in ", t.shown, t.pictures);

    if (t.memoryAll != 0)
    {
        chip.add(", its memory ").number(t.memoryUsed).add(" of ").number(t.memoryAll).add(" KB");
    }

    log(io, chip.view());

    Path holds;

    holds.add("player.picture=");
    flight.describe(holds);
    log(io, holds.view());
}

// The player's settings of the modern picture: the phone's own, over them those of the player's file.
data::ProgramSettings modernSettings(Io& io, const Screen& screen)
{
    data::ProgramSettings settings = phoneSettings();
    Path path;

    path.add(screen.userFolder != nullptr ? screen.userFolder : "").add(data::kProgramSettingsName);

    const unsigned char* bytes = nullptr;
    unsigned size = 0;

    if (io.readFile(io.context, path.text.data(), static_cast<unsigned>(path.length), &bytes, &size))
    {
        std::array<data::ProgramSettingsProblem, 1> problems{};

        data::readProgramSettings(std::string_view(reinterpret_cast<const char*>(bytes), size), settings, problems);
    }

    return settings;
}

class Player
{
public:
    // `modern`: what draws the pictures, null for classic flat's.
    Player(Io& io, Screen& screen, render::classic::FlightPictures& pictures, ModernFlight* modern)
        : io_(io), screen_(screen), pictures_(pictures), modern_(modern)
    {
    }

    // The controls of the flight: the fingers and keys are theirs.
    void setHands(PlayerControls& controls)
    {
        hands_ = &controls;
    }

    // The fingers and keys that came: before each frame, and between two of them before each picture, so that the
    // outside view follows the fingers at every picture.
    void takeInputs()
    {
        if (hands_ == nullptr)
        {
            return;
        }

        for (Input input{}; screen_.input(screen_.context, &input);)
        {
            left_ = left_ || input.kind == Input::Kind::Leave;
            hands_->take(input);
        }
    }

    // A key asked to leave the flight.
    bool left() const
    {
        return left_;
    }

    // The controls drawn over the pictures from now on: by the graphics chip, or into the screen's layer.
    bool drawControls(PlayerControls& controls, TouchLayer& layer)
    {
        if (modern_ != nullptr)
        {
            controls_ = &controls;
            return true;
        }

        if (screen_.layer == nullptr)
        {
            return false;
        }

        controls_ = &controls;
        layer_ = &layer;
        layer.start(std::span<uint32_t>(reinterpret_cast<uint32_t*>(screen_.layer), kLayerPixels));

        return true;
    }

    // The latest picture to the screen when it was drawn; in the modern look `lateMs` after its step's moment, at the
    // clock's `at`. False: it cannot be drawn.
    bool show(uint32_t lateMs, uint32_t at)
    {
        if (modern_ != nullptr)
        {
            // The controls at every other frame, as below.
            if (controls_ != nullptr && frames_ % 2 == 0)
            {
                modern_->setControls(controls_->shapes());
            }

            ++frames_;
            modern_->take(static_cast<int64_t>(lateMs) * 1000, static_cast<uint64_t>(at) * 1000);
            ++shown_;

            return screen_.flight(screen_.context, modern_);
        }

        if (!pictures_.latestDrawn())
        {
            return true;
        }

        const data::FramePalette& palette = pictures_.palette();
        std::array<unsigned char, 768> colours{};

        for (size_t i = 0; i < palette.size(); ++i)
        {
            colours[i * 3] = palette[i].r;
            colours[i * 3 + 1] = palette[i].g;
            colours[i * 3 + 2] = palette[i].b;
        }

        // The controls at every other picture: their shapes are worked out in floating point, slow on these phones.
        if (layer_ != nullptr && shown_ % 2 == 0)
        {
            const std::span<const scene::TouchShape> shapes = controls_->shapes();

            screen_.lock(screen_.context);
            layer_->update(shapes);
            screen_.unlock(screen_.context);
        }

        std::array<uint16_t, TouchLayer::kDown> drawn{};

        if (layer_ != nullptr)
        {
            drawn = layer_->takeDrawn();
        }

        screen_.show(screen_.context, pictures_.frame().data(), colours.data(), pictures_.step(),
                     layer_ != nullptr ? layer_->used().data() : nullptr, layer_ != nullptr ? drawn.data() : nullptr);
        ++shown_;

        return true;
    }

    // Pictures between two frames of the simulation, each at its own moment (the smooth motion): as many as the chip
    // draws until the next frame is `due`. The latest frame was `lateMs` after its step's moment at the clock's `at`.
    // False as show.
    bool between(uint32_t due, uint32_t lateMs, uint32_t at)
    {
        if (modern_ == nullptr || !modern_->moves())
        {
            return true;
        }

        for (uint32_t moment = now(); static_cast<int32_t>(due - moment) > 0; moment = now())
        {
            if (screen_.stopping(screen_.context) || screen_.away(screen_.context))
            {
                return true;
            }

            takeInputs();
            modern_->again(static_cast<int64_t>(lateMs + (moment - at)) * 1000, static_cast<uint64_t>(moment) * 1000);
            ++shown_;

            if (!screen_.flight(screen_.context, modern_))
            {
                return false;
            }
        }

        return true;
    }

    // The modern picture drawn again, the flight standing, until its models and the ground near the camera are made: a
    // part of them a picture, so that nothing of it is missing when the flight goes on. False as show.
    bool make(uint32_t from)
    {
        while (modern_ != nullptr && !modern_->whole() && now() - from < kMakeMs)
        {
            if (!screen_.flight(screen_.context, modern_))
            {
                return false;
            }

            ++made_;
        }

        return true;
    }

    uint32_t made() const
    {
        return made_;
    }

    uint32_t now()
    {
        return screen_.milliseconds(screen_.context) - stood_;
    }

    // The flight stood for so long: its clock did not go on.
    void stood(uint32_t ms)
    {
        stood_ += ms;
    }

    // Another program in front: the flight stands, silent, until this one is there again. Its clock does not go on
    // meanwhile, so it goes on as if it had never been left (the fingers and the keys were let go).
    void waitWhileAway(PlayerSound* sound, uint32_t step)
    {
        if (!screen_.away(screen_.context))
        {
            return;
        }

        const uint32_t from = now();
        Path left;

        log(io_, left.add("player.away=at step ").number(step).view());

        if (sound != nullptr)
        {
            sound->pause();
        }

        screen_.rest(screen_.context);

        if (sound != nullptr && !screen_.stopping(screen_.context))
        {
            sound->resume();
        }

        const uint32_t ms = now() - from;
        Path back;

        stood(ms);
        log(io_, back.add("player.back=after ").number(ms).add(" ms").view());
    }

    // The pace logged every kPaceLogMs.
    void pace(uint32_t start, uint32_t steps)
    {
        const uint32_t ms = now() - start;

        if (ms >= nextLog_)
        {
            logPace(io_, "player.pace=", ms, steps, shown_);
            logWork(io_, work_, shown_ - workFrom_);

            if (modern_ != nullptr)
            {
                logModern(io_, *modern_);
            }

            nextLog_ = ms + kPaceLogMs;
        }
    }

    // What the flight's thread worked since `from` (the clock's ms) on the picture now shown.
    void worked(uint32_t from)
    {
        work_ += now() - from;
    }

    // The pictures' work counts from here.
    void workFromHere()
    {
        work_ = 0;
        workFrom_ = shown_;
    }

    uint32_t shown() const
    {
        return shown_;
    }

private:
    Io& io_;
    Screen& screen_;
    render::classic::FlightPictures& pictures_;
    ModernFlight* modern_ = nullptr;
    PlayerControls* hands_ = nullptr;    // taken from the fingers and keys
    PlayerControls* controls_ = nullptr; // drawn: the same
    TouchLayer* layer_ = nullptr;
    bool left_ = false;
    uint32_t shown_ = 0;
    uint32_t frames_ = 0; // the simulation's, of the modern look
    uint32_t stood_ = 0;  // ms
    uint32_t made_ = 0;   // the pictures drawn only to make their models and ground
    uint32_t work_ = 0;   // ms
    uint32_t workFrom_ = 0;
    uint32_t nextLog_ = kPaceLogMs;
};

// The trace's steps, or the recording, into the Symbian part's file as they come.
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

// Bytes of a length not known before (the debriefing's file), in the flight's memory: a larger block takes the place of
// one that is full.
class GrowingFile final : public data::TraceSink
{
public:
    explicit GrowingFile(Host& host) : host_(host) {}
    bool write(std::span<const uint8_t> bytes) override
    {
        if (bytes.size() > memory_.size() - length_)
        {
            size_t size = memory_.empty() ? size_t{16384} : memory_.size() * 2;

            while (size < length_ + bytes.size())
            {
                size *= 2;
            }

            const std::span<uint8_t> larger = host_.memory(size);

            if (larger.empty())
            {
                return false;
            }

            for (size_t i = 0; i < length_; ++i)
            {
                larger[i] = memory_[i];
            }

            memory_ = larger;
        }

        for (const uint8_t byte : bytes)
        {
            memory_[length_++] = byte;
        }

        return true;
    }

    std::span<const uint8_t> bytes() const
    {
        return memory_.first(length_);
    }

private:
    Host& host_;
    std::span<uint8_t> memory_;
    size_t length_ = 0;
};

// The trace's head, known only at the flight's end (the controls given are in it), kept in one block.
class TraceHead final : public data::TraceSink
{
public:
    static constexpr size_t kMost = size_t{1} << 20;

    explicit TraceHead(std::span<uint8_t> memory) : memory_(memory) {}
    bool write(std::span<const uint8_t> bytes) override
    {
        if (bytes.size() > memory_.size() - length_)
        {
            return false;
        }

        for (const uint8_t byte : bytes)
        {
            memory_[length_++] = byte;
        }

        return true;
    }

    std::span<const uint8_t> bytes() const
    {
        return memory_.first(length_);
    }

private:
    std::span<uint8_t> memory_;
    size_t length_ = 0;
};

// An object in the host's memory, which is freed whole after the flight (nothing here has a destructor to run).
template <typename T>
T* made(Host& host)
{
    const std::span<uint8_t> memory = host.memory(sizeof(T));

    return memory.empty() ? nullptr : new (memory.data()) T();
}

// What is flown, whoever asks for it.
struct Asked
{
    PlayerWords words;
    sim::FlightArguments arguments;
    bool flown = false;                 // by hand, else only shown
    const FlightOrder* order = nullptr; // the menu's: its flight can be left, and its news are wanted
    FlightNews* news = nullptr;
};

Ending run(Io& io, Screen& screen, const Asked& asked);
} // namespace

Ending playFlight(bridge::Io& io, Screen& screen, const char* text, unsigned length)
{
    // Only a file's name first: a track played (the line's other words after it).
    std::string_view whole(text, length);

    while (!whole.empty() && (whole.front() == ' ' || whole.front() == '\t'))
    {
        whole.remove_prefix(1);
    }

    Path played;

    if (!whole.empty() && whole.front() != '-')
    {
        played.add("--play ").add(whole);

        if (played.full())
        {
            log(io, "The player's line is too long");
            return Ending::Failed;
        }

        whole = played.view();
    }

    bridge::FlightLine line;

    if (!line.split(io, whole))
    {
        return Ending::Failed;
    }

    Asked asked;
    PlayerWords& words = asked.words;
    std::string_view value;

    if (line.take("--pacing", value))
    {
        if (value != "steps" && value != "original")
        {
            log(io, "--pacing takes steps or original");
            return Ending::Failed;
        }

        words.stepsPacing = value == "steps";
    }

    if (line.take("--hold", value))
    {
        words.hold = true;

        if (!readNumber(value, words.holdStep))
        {
            log(io, "--hold takes a step");
            return Ending::Failed;
        }
    }

    if (line.take("--renderer", value))
    {
        if (value != "modern" && value != "classic")
        {
            log(io, "--renderer takes modern or classic");
            return Ending::Failed;
        }

        words.modern = value == "modern";
    }

    if (line.take("--sound", value))
    {
        data::SoundSetting style{};

        if (!data::soundSettingOf(value, style))
        {
            log(io, "--sound takes off, original or modern");
            return Ending::Failed;
        }

        words.sound = style;
    }

    if (line.take("--sound-volume", value))
    {
        uint32_t percent = 0;

        if (!readNumber(value, percent) || percent > 100)
        {
            log(io, "--sound-volume takes 0 to 100");
            return Ending::Failed;
        }

        words.volume = percent;
    }

    // A mission without a script is flown by hand; a track, a scripted flight and the steps' pacing are only shown.
    asked.flown = line.has("--mission") && !line.has("--controls-from") && !line.has("--keys") &&
                  !line.has("--joystick") && !words.stepsPacing;

    // The pilot ends it, so it needs no --steps, which the command line asks of every mission without a script.
    const bool endless = asked.flown && !line.has("--steps");

    if (endless && !line.add(io, "--steps", "1"))
    {
        return Ending::Failed;
    }

    sim::FlightArguments& arguments = asked.arguments;

    if (!line.arguments(io, arguments))
    {
        return Ending::Failed;
    }

    if (endless)
    {
        arguments.steps = -1; // no limit
    }

    if (!arguments.pictures.empty())
    {
        log(io, "The player writes no pictures' files");
        return Ending::Failed;
    }

    return run(io, screen, asked);
}

Ending flyOrder(bridge::Io& io, Screen& screen, const FlightOrder& order, FlightNews& news)
{
    Asked asked;

    asked.arguments.game = io.gameFolder;
    (order.plays ? asked.arguments.play : asked.arguments.mission) = order.file;
    asked.arguments.trace = order.trace;
    asked.arguments.record = !order.plays && order.trace.empty() ? order.record : std::string_view();
    asked.arguments.mirrors = order.mirrors;

    if (!order.plays)
    {
        asked.arguments.seed = order.seed;
        asked.arguments.corrections = order.corrections;
        asked.arguments.objectDetail = order.objectDetail;
    }

    asked.words.modern = order.modern != nullptr;
    asked.flown = !order.plays;
    asked.order = &order;
    asked.news = &news;

    return run(io, screen, asked);
}

namespace
{
Ending run(Io& io, Screen& screen, const Asked& asked)
{
    const PlayerWords& words = asked.words;
    const sim::FlightArguments& arguments = asked.arguments;
    const bool flown = asked.flown;
    const bool touched = flown || asked.order != nullptr; // a recording of the menu's is watched by its own buttons

    screen.hands(screen.context, flown ? Hands::Flight : touched ? Hands::Watch : Hands::None);

    std::span<const uint8_t> file;
    Path found;

    if (!bridge::findFlightFile(io, arguments, file, found))
    {
        return Ending::Failed;
    }

    std::span<const uint8_t> controls;

    if (!arguments.controlsFrom.empty() && !bridge::readFile(io, arguments.controlsFrom, controls))
    {
        Path message;

        message.add(arguments.controlsFrom).add(": cannot be read");
        log(io, message.view());

        return Ending::Failed;
    }

    FolderFiles files(io, arguments.game);
    Host host(io);
    sim::FlightSetup setup;

    setup.play = !arguments.play.empty();
    setup.path = found.view();
    setup.file = file;
    setup.controlsPath = arguments.controlsFrom;
    setup.controls = controls;
    setup.keys = arguments.keys;
    setup.steps = arguments.steps;
    setup.seed = arguments.seed;
    setup.split = arguments.split;
    setup.rates = arguments.rates;
    setup.corrections = arguments.corrections;
    setup.objectDetail = arguments.objectDetail;
    setup.mirrors = arguments.mirrors;
    setup.sideColours = asked.order != nullptr && asked.order->sideColours;
    setup.writer = "reborn-player " REBORN_VERSION;

    // --pacing steps: a picture after each step as the headless runs and the reference frames draw them (the drawn
    // poses not predicted), so a picture is the PC's of the same step.
    setup.drawnPrediction = !words.stepsPacing;

    // The modern look takes the 2D list in the original's 640 x 480 and draws it itself; classic flat's picture is
    // then made only of the map and the clock.
    const bool modern = words.modern && screen.flight != nullptr;
    PlayerControls* hands = nullptr;
    TouchLayer* layer = nullptr;

    if (touched)
    {
        hands = made<PlayerControls>(host);
        layer = made<TouchLayer>(host);

        if (hands == nullptr || layer == nullptr)
        {
            log(io, "No memory for the controls");
            return Ending::Failed;
        }

        hands->start(startsInAir(file), flown, modern ? screenHeight() : TouchLayer::kHeight);

        if (flown)
        {
            hands->setUp(setup);
        }
    }

    // The trace: its steps into the file named, its head (the controls given are known at the end) into the same name
    // with ".head"; the head before the steps is the whole trace.
    const bool tracing = !arguments.trace.empty();
    TraceFile trace(io);
    TraceHead head(tracing ? host.memory(TraceHead::kMost) : std::span<uint8_t>());

    if (tracing)
    {
        if (!io.openTrace(io.context, arguments.trace.data(), static_cast<unsigned>(arguments.trace.size())))
        {
            Path message;

            message.add(arguments.trace).add(": cannot be written");
            log(io, message.view());

            return Ending::Failed;
        }

        setup.trace = &trace;
        setup.traceHead = &head;
    }

    const bool recording = asked.order != nullptr && !arguments.record.empty();

    if (recording)
    {
        if (!io.openTrace(io.context, arguments.record.data(), static_cast<unsigned>(arguments.record.size())))
        {
            Path message;

            message.add(arguments.record).add(": cannot be written");
            log(io, message.view());

            return Ending::Failed;
        }

        setup.track = &trace;
    }

    GrowingFile debriefing(host);

    if (asked.news != nullptr)
    {
        setup.debriefing = &debriefing;
        setup.notes = asked.order->notes;
    }

    log(io,
        modern ? "player.look=modern, drawn by the graphics chip" : "player.look=classic flat, drawn by the processor");

    using Pictures = render::classic::FlightPictures;
    Pictures pictures(files, host, modern ? Pictures::PictureSize::Full : Pictures::PictureSize::Small);

    pictures.drawEveryPicture(!modern);
    pictures.keepForFrames(false);
    setup.pictures = &pictures;

    sim::FlightRun run(files, setup, host);

    if (!run.open() || !pictures.error().empty())
    {
        if (!pictures.error().empty())
        {
            log(io, pictures.error());
        }

        run.finish();

        return Ending::Failed;
    }

    {
        const sim::World& world = run.world();
        Path rules;

        rules.add("player.rules=seed ").number(world.head.stamp);
        rules.add(", object detail ").signedNumber(world.objectDetail);
        rules.add(world.corrections == data::kAllCorrections ? ", the original's bugs fixed"
                  : world.corrections.any()                  ? ", some of the original's bugs fixed"
                                                             : ", the original's bugs left");
        log(io, rules.view());
    }

    data::ProgramSettings own;

    if (asked.order == nullptr)
    {
        own = modernSettings(io, screen);
        own.sound = words.sound ? *words.sound : words.stepsPacing ? data::SoundSetting::Off : own.sound;
        own.soundVolume = words.volume ? *words.volume : own.soundVolume;
    }

    // The sound's thread and memory go before the flight's memory does, however it ends.
    struct Heard
    {
        PlayerSound* sound = nullptr;

        ~Heard()
        {
            if (sound != nullptr)
            {
                sound->~PlayerSound();
            }
        }
    } heard;

    if (const data::ProgramSettings* const settings = asked.order != nullptr ? asked.order->sound : &own;
        settings != nullptr)
    {
        if (const std::span<uint8_t> memory = host.memory(sizeof(PlayerSound)); !memory.empty())
        {
            heard.sound = new (memory.data()) PlayerSound(io, screen);
            heard.sound->start(*settings, files, run.world());
        }
    }

    ModernFlight* drawing = nullptr;

    if (modern)
    {
        const data::ProgramSettings& settings = asked.order != nullptr ? *asked.order->modern : own;
        const std::span<uint8_t> memory = host.memory(sizeof(ModernFlight));

        if (memory.empty())
        {
            log(io, "No memory for the modern look");
            run.finish();

            return Ending::Failed;
        }

        drawing = new (memory.data()) ModernFlight(pictures, host, settings, words.stepsPacing);

        if (touched)
        {
            hands->setLook(scene::outsideLookSettings(settings), !words.stepsPacing);
            drawing->setLook(&hands->look());
        }
    }

    Player player(io, screen, pictures, drawing);

    if (touched)
    {
        player.setHands(*hands);
        log(io, !player.drawControls(*hands, *layer) ? "player.controls=not drawn"
                : !flown                             ? "player.controls=to watch"
                : run.joystickReads()                ? "player.controls=yes"
                                                     : "player.controls=not read");
    }

    sim::FrameClock& clock = run.world().frameClock;
    const uint32_t opened = player.now();
    uint32_t start = opened;        // the steps' moments of --pacing steps count from here
    uint32_t measuredFrom = opened; // the pace is measured from here, and from these steps
    uint32_t stepsBefore = 0;
    uint32_t lastFrameAt = opened;
    Ending ending = flown ? Ending::Ended : Ending::Again;
    uint32_t inputAt = opened;

    for (uint32_t frame = 0;; ++frame)
    {
        player.waitWhileAway(heard.sound, run.stepsDone());

        if (screen.stopping(screen.context))
        {
            ending = Ending::Stopped;
            break;
        }

        if (touched)
        {
            player.takeInputs();

            if (player.left())
            {
                log(io, "player.left=yes");
                ending = Ending::Ended;

                break;
            }

            const uint32_t at = player.now();
            const scene::FrameSnapshot& latest = pictures.snapshot();

            hands->frame(run, latest.view, latest.camera.outside.placed, pictures.overlay(), at - inputAt);
            inputAt = at;
            pictures.setOutsideLook(hands->look().target()); // read back below as the views limited it
        }

        bool flying = false;
        uint32_t wait = 0;
        const uint32_t workFrom = player.now();

        // How long after its moment the frame begins (a moment long past is no moment of this frame's).
        const uint32_t late = workFrom - clock.nextDueMs;
        const uint32_t lateMs = clock.nextDueMs == 0 || late > 1000 ? 0 : late;

        if (words.stepsPacing)
        {
            flying = run.headlessFrame();

            // The next step's moment, 1/16 s after this one's.
            const uint32_t due = start + (frame + 1) * 125u / 2u;
            const int32_t left = static_cast<int32_t>(due - player.now());

            wait = left > 0 ? static_cast<uint32_t>(left) : 0u;
        }
        else
        {
            // Always at the original's quickest level (31 ms a picture): its slower ones, taken after a late picture
            // and left only after many early ones, let the phones sleep half of their time (player.md "The pace").
            clock.setLevel(0);
            flying = run.windowFrame(player.now());
            wait = modern ? 0 : clock.present(player.now());
        }

        if (heard.sound != nullptr)
        {
            heard.sound->frame(run.world());
        }

        if (touched)
        {
            hands->look().limitTo(pictures.outsideLook());
        }

        bool drawn = player.show(lateMs, workFrom);

        if (modern && !words.stepsPacing)
        {
            wait = clock.present(player.now()); // the picture given, as the window's loop does
        }

        player.worked(workFrom);

        if (frame == 0 && drawn)
        {
            const uint32_t from = player.now();

            drawn = player.make(from);

            const uint32_t took = player.now() - from;

            player.stood(took);

            if (player.made() > 0)
            {
                Path made;

                made.add("player.made=").number(took).add(" ms, ").number(player.made()).add(" pictures: ");
                drawing->describe(made);
                log(io, made.view());
            }
        }

        if (!drawn)
        {
            if (!screen.stopping(screen.context))
            {
                Path why;

                why.add("The flight cannot be drawn: ");
                why.add(drawing->error().empty() ? std::string_view("the graphics chip failed") : drawing->error());
                log(io, why.view());
                ending = Ending::Failed;

                break;
            }

            ending = Ending::Stopped;

            break;
        }

        if (frame == 0)
        {
            if (asked.news != nullptr)
            {
                asked.news->began = true;
            }

            // The first frame reads the picture's data (the models, the map's blocks): the pace counts from its end,
            // the frames of --pacing steps fall due from there.
            start = player.now();

            Path first;

            first.add("player.first_picture=").number(start - opened).add(" ms");
            log(io, first.view());

            if (touched)
            {
                log(io, "player.flying=yes");
            }

            if (words.stepsPacing)
            {
                const int32_t left = static_cast<int32_t>(start + 125u / 2u - player.now());

                wait = left > 0 ? static_cast<uint32_t>(left) : 0u;
            }
        }

        if (frame <= 1)
        {
            // The pace from the second frame's end on: the original's pacing makes up for a late picture (the first,
            // at most a second) in the next one.
            measuredFrom = player.now();
            stepsBefore = run.stepsDone();
            player.workFromHere();
        }

        if (!pictures.error().empty())
        {
            log(io, pictures.error());
            ending = Ending::Failed;

            break;
        }

        // (The first picture comes before the first step: it has no step's number.)
        const uint32_t step = modern ? pictures.snapshot().step : pictures.step();

        if (words.hold && run.stepsDone() > 0 && (modern || pictures.latestDrawn()) && step >= words.holdStep)
        {
            Path held;

            held.add("player.held_step=").number(step);
            log(io, held.view());
            ending = Ending::Held;

            break;
        }

        player.pace(measuredFrom, run.stepsDone() - stepsBefore);

        {
            const uint32_t at = player.now();

            if (frame < 8 || at - lastFrameAt > 1000)
            {
                Path slow;

                slow.add("player.frame=")
                    .number(frame)
                    .add(" at ")
                    .number(at - opened)
                    .add(" ms, step ")
                    .number(run.stepsDone())
                    .add(", wait ")
                    .number(wait);
                log(io, slow.view());
            }

            lastFrameAt = at;
        }

        if (!flying)
        {
            break;
        }

        if (!words.stepsPacing && clock.speed != 0)
        {
            const uint32_t due = clock.nextDueMs;

            if (!player.between(due, lateMs, workFrom))
            {
                continue; // the next frame says why
            }

            const int32_t left = static_cast<int32_t>(due - player.now());

            wait = left > 0 ? static_cast<uint32_t>(left) : 0u;
        }

        if (wait > 0)
        {
            screen.sleep(screen.context, wait);
        }
    }

    if (heard.sound != nullptr)
    {
        heard.sound->end();

        if (asked.news != nullptr)
        {
            asked.news->soundVolume = heard.sound->volumeSet();
        }
    }

    logPace(io, "player.played=", player.now() - measuredFrom, run.stepsDone() - stepsBefore, player.shown());

    if (drawing != nullptr)
    {
        logModern(io, *drawing);
        screen.flightDrawn(screen.context, drawing);
    }

    if (touched)
    {
        Path input;

        input.add("player.input=")
            .number(hands->fingers())
            .add(" fingers, at most ")
            .number(hands->fingersAtOnce())
            .add(" at once, ")
            .number(hands->keysPressed())
            .add(" keys of the keyboard, ")
            .number(hands->keysGiven())
            .add(" keys given");
        log(io, input.view());

        const scene::OutsideLook& turned = hands->look().target();

        if (!turned.none())
        {
            Path look;

            look.add("player.outside=turned ")
                .signedNumber(static_cast<int32_t>(turned.heading * 360.0 / scene::kAngleTurn))
                .add(" degrees, up ")
                .signedNumber(static_cast<int32_t>(turned.pitch * 360.0 / scene::kAngleTurn))
                .add(", at ")
                .number(static_cast<uint32_t>(turned.zoom * 100.0 + 0.5))
                .add(" % of its distance");
            log(io, look.view());
        }
    }

    const sim::FlightOutcome outcome = run.finish();

    if (tracing)
    {
        const bool closed = io.closeTrace(io.context);
        Path name;

        name.add(arguments.trace).add(".head");

        const bool written = io.writeFile(io.context, name.view().data(), static_cast<unsigned>(name.length),
                                          head.bytes().data(), static_cast<unsigned>(head.bytes().size()));
        Path message;

        message.add("player.trace=");

        if (closed && written && outcome.exitCode == 0)
        {
            message.number(outcome.traceSteps).add(" steps");
        }
        else
        {
            message.add("failed");
            ending = ending == Ending::Stopped ? ending : Ending::Failed;
        }

        log(io, message.view());
    }

    if (recording)
    {
        const bool closed = io.closeTrace(io.context);
        Path message;

        message.add("player.recorded=").add(closed ? arguments.record : "failed");
        log(io, message.view());

        if (!closed && ending != Ending::Stopped)
        {
            ending = Ending::Failed;
        }
    }

    if (outcome.exitCode != 0 && ending != Ending::Stopped)
    {
        ending = Ending::Failed;
    }

    if (asked.news != nullptr)
    {
        asked.news->debriefing = debriefing.bytes();
    }

    return ending;
}
} // namespace

namespace
{
int screenRows = 360;
} // namespace

int screenHeight()
{
    return screenRows;
}

void setScreenHeight(int height)
{
    screenRows = height;
}

static_assert(kPictureWidth == render::classic::kSmallWidth && kPictureHeight == render::classic::kSmallHeight &&
              kPictureWidth == render::classic::kScreenPictureWidth &&
              kPictureHeight == render::classic::kScreenPictureHeight);

bool showOnScreen(const unsigned char* picture, const unsigned char* palette, unsigned* pixels, unsigned words,
                  int width, int height, int stride, Turn turn)
{
    data::FramePalette colours{};

    for (size_t i = 0; i < colours.size(); ++i)
    {
        colours[i] = data::Rgb{palette[i * 3], palette[i * 3 + 1], palette[i * 3 + 2]};
    }

    render::classic::ScreenTarget target;

    target.pixels = std::span<uint32_t>(reinterpret_cast<uint32_t*>(pixels), words);
    target.width = width;
    target.height = height;
    target.stride = stride;
    target.turn = turn == Turn::Clockwise       ? render::classic::ScreenTurn::Clockwise
                  : turn == Turn::Anticlockwise ? render::classic::ScreenTurn::Anticlockwise
                                                : render::classic::ScreenTurn::None;

    return render::classic::showOnScreen(std::span<const uint8_t>(picture, render::classic::kScreenPictureBytes),
                                         colours, target);
}

bool showControls(const unsigned* layer, const unsigned char* used, unsigned* pixels, unsigned words, int width,
                  int height, int stride, Turn turn)
{
    static_assert(TouchLayer::kTiles == kLayerTiles && TouchLayer::kPixels == kLayerPixels &&
                  TouchLayer::kDown == kLayerTileRows);

    return layOver(std::span<const uint32_t>(reinterpret_cast<const uint32_t*>(layer), kLayerPixels),
                   std::span<const uint8_t, TouchLayer::kTiles>(used, kLayerTiles),
                   std::span<uint32_t>(reinterpret_cast<uint32_t*>(pixels), words), width, height, stride,
                   turn == Turn::Clockwise       ? LayerTurn::Clockwise
                   : turn == Turn::Anticlockwise ? LayerTurn::Anticlockwise
                                                 : LayerTurn::None);
}

} // namespace reborn::player
