// The player's portable part (.claude/docs/player.md): the flight of the player's file loaded, its frames run at the
// original's pace by the wall clock (sim's FlightRun::windowFrame and FrameClock, as reborn's window runs them), every
// picture drawn by render/classic's FlightPictures and handed to the Symbian part, the pace logged. Built as the
// portable libraries are (allow-list headers).
#include "PlayerBridge.h"

#include "FlightIo.h"
#include "render/classic/FlightPictures.h"
#include "render/classic/ScreenPicture.h"
#include "sim/HeadlessFlight.h"
#include "sim/World.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::player
{

namespace
{
using bridge::FolderFiles;
using bridge::Host;
using bridge::Io;
using bridge::Path;
using bridge::log;

constexpr uint32_t kPaceLogMs = 5000; // a pace line every 5 s of the wall clock

// The words of the player's own, taken out of the line before the flight's arguments are read.
struct PlayerWords
{
    bool stepsPacing = false; // --pacing steps
    bool hold = false;        // --hold <step>
    uint32_t holdStep = 0;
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

class Player
{
public:
    Player(Io& io, Screen& screen, render::classic::FlightPictures& pictures)
        : io_(io), screen_(screen), pictures_(pictures)
    {
    }

    // The latest picture to the screen when it was drawn.
    void show()
    {
        if (!pictures_.latestDrawn())
        {
            return;
        }
        const data::FramePalette& palette = pictures_.palette();
        std::array<unsigned char, 768> colours{};
        for (size_t i = 0; i < palette.size(); ++i)
        {
            colours[i * 3] = palette[i].r;
            colours[i * 3 + 1] = palette[i].g;
            colours[i * 3 + 2] = palette[i].b;
        }
        screen_.show(screen_.context, pictures_.frame().data(), colours.data(), pictures_.step());
        ++shown_;
    }

    uint32_t now()
    {
        return screen_.milliseconds(screen_.context);
    }

    // The pace logged every kPaceLogMs.
    void pace(uint32_t start, uint32_t steps)
    {
        const uint32_t ms = now() - start;
        if (ms >= nextLog_)
        {
            logPace(io_, "player.pace=", ms, steps, shown_);
            nextLog_ = ms + kPaceLogMs;
        }
    }

    uint32_t shown() const
    {
        return shown_;
    }

private:
    Io& io_;
    Screen& screen_;
    render::classic::FlightPictures& pictures_;
    uint32_t shown_ = 0;
    uint32_t nextLog_ = kPaceLogMs;
};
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
    PlayerWords words;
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
    sim::FlightArguments arguments;
    if (!line.arguments(io, arguments))
    {
        return Ending::Failed;
    }
    if (!arguments.trace.empty() || !arguments.pictures.empty())
    {
        log(io, "The player writes no trace and no pictures' files");
        return Ending::Failed;
    }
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
    setup.writer = "reborn-player " REBORN_VERSION;
    // --pacing steps: a picture after each step as the headless runs and the reference frames draw them (the drawn
    // poses not predicted), so a picture is the PC's of the same step.
    setup.drawnPrediction = !words.stepsPacing;

    render::classic::FlightPictures pictures(files, host);
    pictures.drawEveryPicture(true);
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
    Player player(io, screen, pictures);
    sim::FrameClock& clock = run.world().frameClock;
    const uint32_t opened = player.now();
    uint32_t start = opened;        // the steps' moments of --pacing steps count from here
    uint32_t measuredFrom = opened; // the pace is measured from here, and from these steps
    uint32_t stepsBefore = 0;
    uint32_t lastFrameAt = opened;
    Ending ending = Ending::Again;
    for (uint32_t frame = 0;; ++frame)
    {
        if (screen.stopping(screen.context))
        {
            ending = Ending::Stopped;
            break;
        }
        bool flying = false;
        uint32_t wait = 0;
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
            flying = run.windowFrame(player.now());
            wait = clock.present(player.now());
        }
        player.show();
        if (frame == 0)
        {
            // The first frame reads the picture's data (the models, the map's blocks): the pace counts from its end,
            // the frames of --pacing steps fall due from there.
            start = player.now();
            Path first;
            first.add("player.first_picture=").number(start - opened).add(" ms");
            log(io, first.view());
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
        }
        if (!pictures.error().empty())
        {
            log(io, pictures.error());
            ending = Ending::Failed;
            break;
        }
        if (words.hold && pictures.latestDrawn() && pictures.step() >= words.holdStep)
        {
            Path held;
            held.add("player.held_step=").number(pictures.step());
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
                slow.add("player.frame=").number(frame).add(" at ").number(at - opened).add(" ms, step ").number(
                    run.stepsDone()).add(", wait ").number(wait);
                log(io, slow.view());
            }
            lastFrameAt = at;
        }
        if (!flying)
        {
            break;
        }
        if (wait > 0)
        {
            screen.sleep(screen.context, wait);
        }
    }
    logPace(io, "player.played=", player.now() - measuredFrom, run.stepsDone() - stepsBefore, player.shown());
    const sim::FlightOutcome outcome = run.finish();
    if (outcome.exitCode != 0 && ending != Ending::Stopped)
    {
        ending = Ending::Failed;
    }
    return ending;
}

bool showOnScreen(const unsigned char* frame, const unsigned char* palette, unsigned* pixels, unsigned words,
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
    return render::classic::showOnScreen(std::span<const uint8_t>(frame, 640u * 480u), colours, target);
}

} // namespace reborn::player
