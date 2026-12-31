#include "app/CommandLine.h"

#include "app/Seconds.h"
#include "data/ProgramSettings.h"
#include "data/Settings.h"
#include "sim/HeadlessFlight.h"

#include <array>
#include <charconv>
#include <string_view>

namespace reborn::app
{

bool parseCommandLine(int argc, char** argv, Options& options, std::string& error)
{
    bool framePacingGiven = false;

    for (int i = 1; i < argc; ++i)
    {
        const std::string_view argument = argv[i];

        auto value = [&](std::string_view& out)
        {
            if (i + 1 >= argc)
            {
                error = std::string(argument) + " needs a value";
                return false;
            }

            out = argv[++i];

            return true;
        };

        if (argument == "--help" || argument == "-h")
        {
            options.help = true;
        }
        else if (argument == "--version")
        {
            options.version = true;
        }
        else if (argument == "--game")
        {
            std::string_view folder;

            if (!value(folder))
            {
                return false;
            }

            if (folder.empty())
            {
                error = "--game needs a folder";
                return false;
            }

            options.gameFolder = folder;
        }
        else if (argument == "--packed-depth") // for the tests, not in the usage
        {
            options.packedDepth = true;
        }
        else if (argument == "--small-overlay") // for the tests, not in the usage
        {
            options.smallOverlay = true;
        }
        else if (argument == "--gl")
        {
            std::string_view kind;

            if (!value(kind))
            {
                return false;
            }

            if (kind != "es2" && kind != "core")
            {
                error = "--gl takes es2 or core: " + std::string(kind);
                return false;
            }

            options.glEs2 = kind == "es2";
        }
        else if (argument == "--frames")
        {
            std::string_view text;

            if (!value(text))
            {
                return false;
            }

            int64_t frames = 0;
            const auto [end, result] = std::from_chars(text.data(), text.data() + text.size(), frames);

            if (result != std::errc{} || end != text.data() + text.size() || frames < 0)
            {
                error = "--frames needs a number of pictures, 0 or more: " + std::string(text);
                return false;
            }

            options.frames = frames;
        }
        else if (argument == "--view")
        {
            options.view = true;

            // The file is optional: a next argument that is not an option.
            if (i + 1 < argc && argv[i + 1][0] != '-' && argv[i + 1][0] != '\0')
            {
                options.viewFile = argv[++i];
            }
        }
        else if (argument == "--headless")
        {
            options.headless = true;
        }
        else if (argument == "--fullscreen")
        {
            options.fullscreen = true;
        }
        else if (argument == "--hidden-window")
        {
            options.hiddenWindow = true;
        }
        else if (argument == "--mirrors")
        {
            std::string_view use;

            if (!value(use))
            {
                return false;
            }

            sim::MirrorsUse read = sim::MirrorsUse::Game;

            if (!sim::mirrorsUseOf(use, read))
            {
                error = "--mirrors takes off, game or on: " + std::string(use);
                return false;
            }

            options.mirrors = use;
        }
        else if (argument == "--side-marks")
        {
            std::string_view marks;

            if (!value(marks))
            {
                return false;
            }

            if (marks != "flags" && marks != "colours")
            {
                error = "--side-marks takes flags or colours: " + std::string(marks);
                return false;
            }

            options.sideMarks = marks;
        }
        else if (argument == "--watch-incoming")
        {
            options.watchIncoming = true;
        }
        else if (argument == "--side-names")
        {
            std::string_view names;

            if (!value(names))
            {
                return false;
            }

            if (names != "countries" && names != "plain")
            {
                error = "--side-names takes countries or plain: " + std::string(names);
                return false;
            }

            options.plainSideNames = names == "plain";
        }
        else if (argument == "--look")
        {
            std::string_view look;

            if (!value(look))
            {
                return false;
            }

            if (look != "smooth" && look != "flat")
            {
                error = "--look takes smooth or flat: " + std::string(look);
                return false;
            }

            options.look = look;
        }
        else if (argument == "--gamepad")
        {
            std::string_view gamepad;

            if (!value(gamepad))
            {
                return false;
            }

            if (gamepad != "on" && gamepad != "joystick")
            {
                error = "--gamepad takes on or joystick: " + std::string(gamepad);
                return false;
            }

            options.gamepad = gamepad;
        }
        else if (argument == "--touch")
        {
            std::string_view touch;

            if (!value(touch))
            {
                return false;
            }

            if (touch != "auto" && touch != "on" && touch != "off")
            {
                error = "--touch takes auto, on or off: " + std::string(touch);
                return false;
            }

            options.touch = touch;
        }
        else if (argument == "--classic-size")
        {
            std::string_view size;

            if (!value(size))
            {
                return false;
            }

            if (size != "height" && size != "whole")
            {
                error = "--classic-size takes height or whole: " + std::string(size);
                return false;
            }

            options.classicSize = size;
        }
        else if (argument.starts_with("--outside-") && data::isProgramSetting(argument.substr(2)))
        {
            // A setting of the outside view by the mouse: read as the settings file reads its line.
            std::string_view text;

            if (!value(text))
            {
                return false;
            }

            const std::string line = std::string(argument.substr(2)) + " = " + std::string(text) + "\n";
            data::ProgramSettings probe;
            std::array<data::ProgramSettingsProblem, 1> problems{};

            if (data::readProgramSettings(line, probe, problems) != 0)
            {
                error = std::string(argument) + ": " + std::string(problems[0].reason) + ": " + std::string(text);
                return false;
            }

            options.settingLines += line;
        }
        else if (argument == "--smooth")
        {
            std::string_view way;

            if (!value(way))
            {
                return false;
            }

            if (way != "off" && way != "interpolate" && way != "predict")
            {
                error = "--smooth takes off, interpolate or predict: " + std::string(way);
                return false;
            }

            options.smooth = way;
        }
        else if (argument == "--gathering") // for the tests and measurements, not in the usage
        {
            std::string_view text;

            if (!value(text))
            {
                return false;
            }

            if (text != "on" && text != "off")
            {
                error = "--gathering takes on or off: " + std::string(text);
                return false;
            }

            options.gathering = text;
        }
        else if (argument == "--sound")
        {
            std::string_view style;

            if (!value(style))
            {
                return false;
            }

            if (style != "off" && style != "original" && style != "modern")
            {
                error = "--sound takes off, original or modern: " + std::string(style);
                return false;
            }

            options.sound = style;
        }
        else if (argument == "--sound-volume" || argument == "--sound-latency")
        {
            const bool volume = argument == "--sound-volume";
            std::string_view text;

            if (!value(text))
            {
                return false;
            }

            int32_t number = 0;
            const auto [end, result] = std::from_chars(text.data(), text.data() + text.size(), number);
            const int32_t least = volume ? 0 : static_cast<int32_t>(data::ProgramSettings::kLeastSoundLatency);
            const int32_t most = volume ? 100 : static_cast<int32_t>(data::ProgramSettings::kMostSoundLatency);

            if (result != std::errc{} || end != text.data() + text.size() || number < least || number > most)
            {
                error = volume ? "--sound-volume takes 0 to 100: " + std::string(text)
                               : "--sound-latency takes 10 to 500 ms: " + std::string(text);

                return false;
            }

            (volume ? options.soundVolume : options.soundLatency) = number;
        }
        else if (argument == "--sound-interpolation")
        {
            std::string_view way;

            if (!value(way))
            {
                return false;
            }

            if (way != "nearest" && way != "linear" && way != "cubic")
            {
                error = "--sound-interpolation takes nearest, linear or cubic: " + std::string(way);
                return false;
            }

            options.soundInterpolation = way;
        }
        else if (argument == "--audio-driver")
        {
            std::string_view driver;

            if (!value(driver) || driver.empty())
            {
                if (error.empty())
                {
                    error = "--audio-driver needs a driver's name";
                }

                return false;
            }

            options.audioDriver = driver;
        }
        else if (argument == "--frame-pacing")
        {
            std::string_view pacing;

            if (!value(pacing))
            {
                return false;
            }

            if (pacing != "steps" && pacing != "original")
            {
                error = "--frame-pacing takes steps or original: " + std::string(pacing);
                return false;
            }

            options.alignFrames = pacing == "steps";
            framePacingGiven = true;
        }
        else if (argument == "--rates")
        {
            std::string_view rates;

            if (!value(rates))
            {
                return false;
            }

            if (!sim::readRates(rates, options.rates))
            {
                error = "--rates takes 128+16 (the original's), 128+128 or 256+256: " + std::string(rates);
                return false;
            }
        }
        else if (argument == "--object-detail")
        {
            std::string_view which;

            if (!value(which))
            {
                return false;
            }

            if (!data::readObjectDetail(which, options.objectDetail))
            {
                error = "--object-detail takes 0 to 3 or game: " + std::string(which);
                return false;
            }

            options.objectDetailGiven = true;
        }
        else if (argument == "--corrections")
        {
            std::string_view which;

            if (!value(which))
            {
                return false;
            }

            if (!data::readCorrections(which, options.corrections.emplace()))
            {
                error = "--corrections takes none, all or names with commas between them: " + std::string(which);
                return false;
            }
        }
        else if (argument == "--size")
        {
            std::string_view text;

            if (!value(text))
            {
                return false;
            }

            // <width>x<height>, each 64 to 16384.
            const size_t x = text.find('x');
            int32_t width = 0;
            int32_t height = 0;
            const bool read = x != std::string_view::npos &&
                              std::from_chars(text.data(), text.data() + x, width).ptr == text.data() + x &&
                              std::from_chars(text.data() + x + 1, text.data() + text.size(), height).ptr ==
                                  text.data() + text.size();

            if (!read || x == 0 || x + 1 == text.size() || width < 64 || width > 16384 || height < 64 || height > 16384)
            {
                error = "--size needs <width>x<height>, each from 64 to 16384: " + std::string(text);
                return false;
            }

            options.windowWidth = width;
            options.windowHeight = height;
        }
        else if (argument == "--renderer")
        {
            std::string_view kind;

            if (!value(kind))
            {
                return false;
            }

            if (kind != "modern" && kind != "classic" && kind != "classic-smooth")
            {
                error = "--renderer takes modern, classic or classic-smooth: " + std::string(kind);
                return false;
            }

            options.renderer = kind;
        }
        else if (argument == "--display-clock")
        {
            std::string_view text;

            if (!value(text))
            {
                return false;
            }

            uint32_t hz = 0;
            const auto [end, result] = std::from_chars(text.data(), text.data() + text.size(), hz);

            if (result != std::errc{} || end != text.data() + text.size() || hz < 1 || hz > 1000)
            {
                error = "--display-clock needs a refresh rate from 1 to 1000 Hz: " + std::string(text);
                return false;
            }

            options.displayClock = hz;
        }
        else if (argument == "--play" || argument == "--mission" || argument == "--trace" ||
                 argument == "--controls-from" || argument == "--keys" || argument == "--clock-from" ||
                 argument == "--press" || argument == "--frame-times" || argument == "--mouse" ||
                 argument == "--gamepad-script" || argument == "--device-script" || argument == "--debriefing" ||
                 argument == "--record" || argument == "--joystick" || argument == "--joystick-calibration" ||
                 argument == "--video" || argument == "--video-sound" || argument == "--graphics-script")
        {
            std::string_view text;

            if (!value(text))
            {
                return false;
            }

            if (text.empty())
            {
                error = std::string(argument) + (argument == "--keys" || argument == "--press" ||
                                                         argument == "--mouse" || argument == "--joystick" ||
                                                         argument == "--gamepad-script" || argument == "--device-script"
                                                     ? " needs a script"
                                                     : " needs a file");

                return false;
            }

            std::string& target = argument == "--play"                   ? options.play
                                  : argument == "--mission"              ? options.mission
                                  : argument == "--trace"                ? options.trace
                                  : argument == "--keys"                 ? options.keys
                                  : argument == "--clock-from"           ? options.clockFrom
                                  : argument == "--press"                ? options.press
                                  : argument == "--mouse"                ? options.mouse
                                  : argument == "--gamepad-script"       ? options.gamepadScript
                                  : argument == "--device-script"        ? options.deviceScript
                                  : argument == "--frame-times"          ? options.frameTimes
                                  : argument == "--debriefing"           ? options.debriefing
                                  : argument == "--record"               ? options.record
                                  : argument == "--joystick"             ? options.joystick
                                  : argument == "--joystick-calibration" ? options.joystickCalibration
                                  : argument == "--video"                ? options.video
                                  : argument == "--video-sound"          ? options.videoSound
                                  : argument == "--graphics-script"      ? options.graphicsScript
                                                                         : options.controlsFrom;

            target = text;
        }
        else if (argument == "--host")
        {
            options.hosts = true;
        }
        else if (argument == "--join" || argument == "--callsign" || argument == "--net-address")
        {
            std::string_view text;

            if (!value(text))
            {
                return false;
            }

            const bool name = argument == "--callsign";

            if (name ? !data::isCallsign(text) : text.empty() || text.size() > 255)
            {
                error = std::string(argument) + (name ? " needs a name of 1 to 10 plain letters, digits and signs (no "
                                                        "diacritics, no #, no space at an end)"
                                                      : " needs an address");

                return false;
            }

            (argument == "--join"       ? options.join
             : argument == "--callsign" ? options.callsign
                                        : options.netAddress) = text;
        }
        else if (argument == "--video-from" || argument == "--video-to")
        {
            std::string_view text;

            if (!value(text))
            {
                return false;
            }

            const std::optional<int64_t> ms = secondsToMs(text);

            if (!ms)
            {
                error = std::string(argument) + " needs the seconds of the flight: " + std::string(text);
                return false;
            }

            (argument == "--video-from" ? options.videoFromMs : options.videoToMs) = *ms;
        }
        else if (argument == "--video-every")
        {
            std::string_view text;

            if (!value(text))
            {
                return false;
            }

            const auto [end, result] = std::from_chars(text.data(), text.data() + text.size(), options.videoEvery);

            if (result != std::errc{} || end != text.data() + text.size() || options.videoEvery < 1 ||
                options.videoEvery > 1000)
            {
                error = "--video-every needs a number of refreshes from 1 to 1000: " + std::string(text);
                return false;
            }
        }
        else if (argument == "--steps" || argument == "--seed" || argument == "--split" ||
                 argument == "--irregular-pictures" || argument == "--irregular-refreshes")
        {
            std::string_view text;

            if (!value(text))
            {
                return false;
            }

            uint32_t number = 0;
            const auto [end, result] = std::from_chars(text.data(), text.data() + text.size(), number);
            const bool whole = result == std::errc{} && end == text.data() + text.size();

            if (argument == "--split" && (!whole || number > 7))
            {
                error = "--split needs a number from 0 to 7: " + std::string(text);
                return false;
            }

            if (!whole)
            {
                error = std::string(argument) + " needs a number, 0 or more: " + std::string(text);
                return false;
            }

            if (argument == "--steps")
            {
                options.steps = number;
            }
            else if (argument == "--seed")
            {
                options.seed = number;
                options.seedGiven = true;
            }
            else if (argument == "--irregular-pictures")
            {
                options.irregularPictures = number;
            }
            else if (argument == "--irregular-refreshes")
            {
                options.irregularRefreshes = number;
            }
            else
            {
                options.split = static_cast<int32_t>(number);
            }
        }
        else if (argument == "--pictures" || argument == "--picture-steps")
        {
            std::string_view text;

            if (!value(text))
            {
                return false;
            }

            if (text.empty())
            {
                error = std::string(argument) + (argument == "--pictures" ? " needs a folder" : " needs a file");
                return false;
            }

            (argument == "--pictures" ? options.pictures : options.pictureSteps) = text;
        }
        else if (argument == "--dialog-answers")
        {
            std::string_view file;

            if (!value(file))
            {
                return false;
            }

            options.dialogAnswers = file;
        }
        else if (argument == "--menu-script")
        {
            std::string_view file;

            if (!value(file))
            {
                return false;
            }

            options.menuScript = file;
        }
        else if (argument == "--capture" || argument == "--user")
        {
            std::string_view text;

            if (!value(text))
            {
                return false;
            }

            if (text.empty())
            {
                error = std::string(argument) + (argument == "--user" ? " needs a folder" : " needs a file");
                return false;
            }

            (argument == "--user" ? options.userFolder : options.capture) = text;
        }
        else
        {
            error = "unknown option: " + std::string(argument);
            return false;
        }
    }

    if (options.help || options.version)
    {
        return true;
    }

    // A flight named, or one a person will choose: always in the window (app.md "The start").
    const bool named = !options.play.empty() || !options.mission.empty() || !options.join.empty();
    const bool flight = named || (options.attended && !options.view && !options.headless);

    if (!options.capture.empty() && !options.view && (!flight || options.headless))
    {
        error = "--capture needs --view or a flight in the window: it writes the viewer's page or the flight's last "
                "picture";

        return false;
    }

    if (named && options.view)
    {
        // With a flight --view names the view flown in, chosen at the first step.
        options.viewKeys = std::string(sim::startViewKeys(options.viewFile));

        if (options.viewKeys.empty())
        {
            error = "--view with a flight takes outside, tower, ground, chase, ship, map or clock: --view outside";
            return false;
        }

        options.view = false;
        options.viewFile.clear();
    }

    if (!options.play.empty() && !options.mission.empty())
    {
        error = "--play and --mission: one flight at a time";
        return false;
    }

    if (flight && options.view)
    {
        error = "--view and a flight: one at a time";
        return false;
    }

    // --pictures with --renderer modern or classic-smooth (without --headless): the flight run as headless, its
    // modern or classic smooth pictures drawn in a hidden window's GL beside the classic frames.
    options.glPictures = flight && !options.headless && !options.pictures.empty() &&
                         (options.renderer == "modern" || options.renderer == "classic-smooth");

    if (options.glPictures && (!options.press.empty() || options.displayClock != 0 || !options.frameTimes.empty() ||
                               !options.capture.empty() || options.fullscreen || options.irregularRefreshes >= 0))
    {
        error = "--pictures with --renderer modern or classic-smooth flies as headless: no --press, --display-clock, "
                "--frame-times, "
                "--irregular-refreshes, --capture or --fullscreen";

        return false;
    }

    if (options.packedDepth && !(options.glPictures && options.renderer == "modern"))
    {
        error = "--packed-depth needs the modern pictures: --pictures <folder> --renderer modern";
        return false;
    }

    if (options.smallOverlay && !(options.glPictures && options.renderer == "modern"))
    {
        error = "--small-overlay needs the modern pictures: --pictures <folder> --renderer modern";
        return false;
    }

    if (!options.gathering.empty() && (!flight || options.headless))
    {
        error = "--gathering needs a flight in the window or its modern pictures: --play <track> or --mission <file> "
                "without --headless";

        return false;
    }

    if (!options.look.empty() && (!flight || options.headless))
    {
        error = "--look needs a flight in the window or its modern pictures: --play <track> or --mission <file> "
                "without --headless";

        return false;
    }

    if (!options.deviceScript.empty() && (!flight || options.headless || options.glPictures))
    {
        error = "--device-script needs a flight in the window: --play <track> or --mission <file> without --headless";
        return false;
    }

    if ((!options.gamepad.empty() || !options.gamepadScript.empty()) &&
        (!flight || options.headless || options.glPictures))
    {
        error =
            "--gamepad and --gamepad-script need a flight in the window: --play <track> or --mission <file> without "
            "--headless";

        return false;
    }

    if (!options.graphicsScript.empty() && (!flight || options.headless || options.glPictures))
    {
        error = "--graphics-script needs a flight in the window: --play <track> or --mission <file> without --headless";
        return false;
    }

    if (!options.touch.empty() && (!flight || options.headless || options.glPictures))
    {
        error = "--touch needs a flight in the window: --play <track> or --mission <file> without --headless";
        return false;
    }

    if (!options.classicSize.empty() && (!flight || options.headless || options.glPictures))
    {
        error = "--classic-size needs a flight in the window: --play <track> or --mission <file> without --headless";
        return false;
    }

    if (framePacingGiven && (!flight || options.headless || options.glPictures))
    {
        error = "--frame-pacing needs a flight in the window: --play <track> or --mission <file> without --headless";
        return false;
    }

    if (!options.smooth.empty() && (!flight || options.headless || options.glPictures))
    {
        error = "--smooth needs a flight in the window: --play <track> or --mission <file> without --headless";
        return false;
    }

    if ((!options.sound.empty() || options.soundVolume >= 0 || options.soundLatency >= 0 ||
         !options.soundInterpolation.empty() || !options.audioDriver.empty()) &&
        (!flight || options.headless || options.glPictures))
    {
        error = "--sound, --sound-volume, --sound-latency, --sound-interpolation and --audio-driver need a flight in "
                "the window: --play <track> or --mission <file> without --headless";

        return false;
    }

    if (!flight && (options.headless || !options.trace.empty() || !options.debriefing.empty() || options.steps >= 0 ||
                    !options.press.empty()))
    {
        error =
            "--headless, --trace, --debriefing, --steps and --press need a flight: --play <track> or --mission <file>";

        return false;
    }

    if (options.hosts && (options.mission.empty() || !options.join.empty()))
    {
        error = "--host needs the mission: --mission <file>, and not --join";
        return false;
    }

    if ((options.hosts || !options.join.empty()) &&
        (options.headless || options.glPictures || !options.video.empty() || !options.play.empty() ||
         !options.controlsFrom.empty() || options.displayClock != 0))
    {
        error = "--host and --join fly in the window by its clock: no --headless, --play, --pictures, --video, "
                "--controls-from or --display-clock";

        return false;
    }

    if ((!options.callsign.empty() || !options.netAddress.empty()) && !options.hosts && options.join.empty() &&
        options.menuScript.empty())
    {
        error = "--callsign and --net-address need a network game: --host or --join <address>";
        return false;
    }

    if (!options.record.empty() && options.mission.empty() && options.join.empty())
    {
        error = "--record needs a mission flown: --mission <file> (headless or in the window) or --join";
        return false;
    }

    if (flight && !options.headless && !options.glPictures &&
        (!options.clockFrom.empty() || options.irregularPictures >= 0 || !options.pictures.empty()))
    {
        error = "--clock-from, --irregular-pictures and --pictures need --headless (or --pictures with --renderer "
                "modern or classic-smooth): the window's flight runs by its own clock and shows its pictures";

        return false;
    }

    if (options.headless && !options.press.empty())
    {
        error = "--press needs the window: it gives the window's keys (without --headless)";
        return false;
    }

    if ((!flight || options.headless || options.glPictures) &&
        (!options.mouse.empty() || !options.settingLines.empty()))
    {
        error = "--mouse and --outside-* need a flight in the window: --play <track> or --mission <file> without "
                "--headless";

        return false;
    }

    if ((!flight || options.headless) &&
        (!options.renderer.empty() || options.displayClock != 0 || !options.frameTimes.empty()))
    {
        error = "--renderer, --display-clock and --frame-times need a flight in the window: --play <track> or "
                "--mission <file> without --headless";

        return false;
    }

    if (options.video.empty() &&
        (!options.videoSound.empty() || options.videoFromMs != 0 || options.videoToMs >= 0 || options.videoEvery != 1))
    {
        error = "--video-sound, --video-from, --video-to and --video-every need --video <file>";
        return false;
    }

    if (!options.video.empty())
    {
        if (!flight || options.headless || options.glPictures || options.displayClock == 0 ||
            options.irregularRefreshes >= 0 || options.frames == 0)
        {
            error = "--video needs a flight in the window (--play <track> or --mission <file> without --headless) and "
                    "--display-clock <hz>, its refreshes regular";

            return false;
        }

        if (options.videoToMs <= options.videoFromMs)
        {
            error = "--video needs --video-to <seconds> after --video-from's";
            return false;
        }

        options.hiddenWindow = true;
    }

    if (options.headless && (options.fullscreen || options.hiddenWindow || options.windowWidth != 0))
    {
        error = "--fullscreen, --hidden-window and --size need a window (without --headless)";
        return false;
    }

    if (options.irregularRefreshes >= 0 && options.displayClock == 0)
    {
        error = "--irregular-refreshes needs --display-clock: it makes that clock's refreshes irregular";
        return false;
    }

    if (options.mission.empty() && options.join.empty() && options.menuScript.empty() &&
        (options.seed != 0 || options.split >= 0 || !options.controlsFrom.empty() || !options.keys.empty()))
    {
        error = "--seed, --split, --controls-from and --keys need --mission: a track carries its own";
        return false;
    }

    if (!options.keys.empty() && !options.controlsFrom.empty())
    {
        error = "--keys and --controls-from: one script at a time";
        return false;
    }

    if (!options.joystick.empty() && (options.mission.empty() || !options.controlsFrom.empty()))
    {
        error = "--joystick needs --mission, and not --controls-from (its trace has its own joystick)";
        return false;
    }

    if (!flight && options.irregularPictures >= 0)
    {
        error = "--irregular-pictures needs a flight";
        return false;
    }

    if (options.pictures.empty() != options.pictureSteps.empty())
    {
        error = "--pictures and --picture-steps go together: the folder and the steps written";
        return false;
    }

    if (!flight && !options.pictures.empty())
    {
        error = "--pictures needs a flight";
        return false;
    }

    if (!options.viewKeys.empty() && !options.controlsFrom.empty())
    {
        error = "--view <view> and --controls-from: the view's key and the trace's controls, one script at a time";
        return false;
    }

    if (!options.mission.empty() && (options.headless || options.glPictures) && options.steps < 0 &&
        options.controlsFrom.empty())
    {
        error = "--mission needs --steps (or --controls-from, whose trace's steps it runs) with --headless: a mission "
                "flown without a pilot has no end of its own yet";

        return false;
    }

    return true;
}

const char* usage()
{
    return "Usage: reborn [--game <folder>] [--user <folder>] [--side-names countries|plain]\n"
           "              [a window's options below]\n"
           "              (opens the menu; asks for the game's folder where none is found)\n"
           "       reborn [--game <folder>] --view [<file>] [--capture <file>] [--user <folder>] [--frames <n>]\n"
           "              [--gl es2|core] [--size <w>x<h>]\n"
           "       reborn --game <folder> (--play <track> | --mission <file>) [--trace <file>] [--steps <n>]\n"
           "              [--debriefing <file>] [--record <track>]\n"
           "              [--seed <n>] [--split <n>] [--controls-from <trace> | --keys <script>] [--press <script>]\n"
           "              [--joystick <script>] [--joystick-calibration <file>]\n"
           "              [--view <view>] [--capture <file>] [--frames <n>]\n"
           "              [--renderer modern|classic|classic-smooth] [--classic-size height|whole]\n"
           "              [--fullscreen] [--size <w>x<h>] [--display-clock <hz> [--irregular-refreshes <seed>]]\n"
           "              [--look smooth|flat] [--smooth off|interpolate|predict]\n"
           "              [--frame-pacing steps|original] [--frame-times <file>]\n"
           "              [--mirrors off|game|on] [--side-marks flags|colours] [--watch-incoming]\n"
           "              [--rates <p>+<w>] [--corrections <which>] [--object-detail <n>]\n"
           "              [--video <file> --video-to <s> [--video-from <s>] [--video-every <n>]\n"
           "              [--video-sound <file>]]\n"
           "              [--sound off|original|modern] [--sound-volume <0..100>] [--sound-latency <ms>]\n"
           "              [--sound-interpolation nearest|linear|cubic] [--audio-driver <name>]\n"
           "              [--touch auto|on|off] [--mouse <script>] [--gamepad on|joystick]\n"
           "              [--gamepad-script <script>] [--device-script <script>] [--outside-<setting> <value>]\n"
           "                                                                        (a flight in the window)\n"
           "       reborn --game <folder> (--mission <file> --host | --join <address>[:<port>] [--mission <own "
           "file>])\n"
           "              [--callsign <name>] [--net-address <own address>] [the window's options above]\n"
           "                                                                        (a network game)\n"
           "       reborn --game <folder> --play <track> --headless [--trace <file>] [--steps <n>]\n"
           "              [--clock-from <trace>] [--debriefing <file>]\n"
           "       reborn --game <folder> --mission <file> --headless --steps <n> [--seed <n>] [--split <n>]\n"
           "              [--controls-from <trace> | --keys <script>] [--clock-from <trace>]\n"
           "              [--irregular-pictures <seed>] [--trace <file>] [--record <track>]\n"
           "       (both headless flights also [--pictures <folder> --picture-steps <manifest>] [--view <view>]\n"
           "              [--mirrors off|game|on] [--rates <p>+<w>] [--corrections <which>]\n"
           "              [--object-detail <n>])\n"
           "       reborn --game <folder> (--play <track> | --mission <file>) --pictures <folder> --picture-steps\n"
           "              <manifest> --renderer modern [--size <w>x<h>] [--look smooth|flat] [the headless options]\n"
           "              (the modern pictures beside the classic frames, drawn in a hidden window)\n"
           "       reborn --game <folder> (--play <track> | --mission <file>) --pictures <folder> --picture-steps\n"
           "              <manifest> --renderer classic-smooth [the headless options]\n"
           "              (classic smooth's pictures beside the classic frames, drawn in a hidden window)\n"
           "  In the window's flight: the game's keys; F1 the cockpit, F2 the outside view, the numpad turns the\n"
           "  view (in F2 also a drag of the mouse or a finger, the wheel or a pinch nearer and farther, the middle\n"
           "  button the numpad's view again; without a numpad hold Alt, the Mac's Option: the top row's digits\n"
           "  are the numpad's, = and - its + and -, / its /, P its *); S pauses, Ctrl+A speeds the time up;\n"
           "  Ctrl+S the sound (on with the engine, without it, off), M clears the warnings; F12 the picture\n"
           "  (modern, classic flat, classic smooth); PrtScn or\n"
           "  Shift+F12 a report (the pictures and the frame into the user's folder's Screenshots, the modern\n"
           "  picture to the clipboard); Alt+Enter fullscreen; Escape pauses, with a menu: the picture,\n"
           "  the graphics (U by itself), the sound, the flight's end; Ctrl+Q (or closing the window) ends it at once\n"
           "  --game <folder>   the folder of Su-27 Flanker SCE 1.5 (FSIM.LBB and SU27.EXE are checked); without\n"
           "                    it the settings' game, else the program's own folder or its subfolder game\n"
           "  --view [<file>]   the data viewer: the game's palette, pictures and fonts, from the page of the file\n"
           "                    (sw00.img, SU27.PCX, fint8x16.fnt, palette, ...); keys: Right, Left, Page Down,\n"
           "                    Page Up, Home, End, Escape\n"
           "  --capture <file>  writes the first page shown as a BMP into the user's folder (a relative name) or\n"
           "                    the path given; with --frames 0 without showing it; with a flight in the window\n"
           "                    the last picture shown, at the flight's end\n"
           "  --user <folder>   the user's folder, in place of the system's\n"
           "  --frames <n>      end after n pictures (a flight's: its frames; for tests)\n"
           "  --gl es2|core     the window's OpenGL: es2 an OpenGL ES 2.0 context, core desktop GL 3.3 (default)\n"
           "  --fullscreen      borderless fullscreen at the start (also the settings' fullscreen = on)\n"
           "  --hidden-window   the window drawn but never shown (for tests)\n"
           "  --size <w>x<h>    the window's size at the start, in the desktop's units (default 1280x720)\n"
           "  --play <track>    a track played (a path, or a name in the game folder or its MISSION folder)\n"
           "  --mission <file>  a mission flown (found as --play's track)\n"
           "  --headless        no window: the flight's steps as fast as they run\n"
           "  --press <script>  keys given as the window's: Name@picture[+pictures],... (for tests; prtscn@picture\n"
           "                    the report key)\n"
           "  --mouse <script>  the mouse and fingers given as the window's, before a picture (for tests):\n"
           "                    drag@picture=dx/dy (pixels, the left button), wheel@picture=notches (+ nearer),\n"
           "                    swipe@picture=dx/dy (a finger), pinch@picture=percent (two fingers), reset@picture,\n"
           "                    click@picture=dx/dy (the left button, so many pixels from the window's middle),\n"
           "                    touch@picture=control[/dx/dy][+pictures] (a finger put at a control of --touch on,\n"
           "                    moved by points, let go so many pictures later)\n"
           "  --gamepad-script <script>  a gamepad's state given, from a picture on for so many pictures (for tests):\n"
           "                    a@picture[+pictures] (b, x, y, lb, rb, ls, rs, up, down, left, right, back, start),\n"
           "                    lt@picture=percent[+pictures] (rt), stick@picture=x/y[+pictures] (percent, + right "
           "and\n"
           "                    back), look@picture=x/y[+pictures], away@picture[+pictures] (not connected)\n"
           "  --device-script <script>  a joystick given, its controls as in controls.ini (for tests):\n"
           "                    button1@picture[+pictures], hat1-up@picture[+pictures],\n"
           "                    axis1@picture=percent[+pictures]\n"
           "  --trace <file>    the flight's state trace, written after every step\n"
           "  --debriefing <file>  the flight's debriefing, written at its end as the original writes its debrf.tmp\n"
           "                    (in the window without it: debrf.tmp in the user's folder)\n"
           "  --record <track>  a mission flown written as a track (*.TRK) as the original records one (in the\n"
           "                    window without it: the settings' record = on writes it into the user's tracks)\n"
           "  --steps <n>       at most n steps (a track: up to its last record; with --controls-from: its\n"
           "                    trace's steps; in the window: no limit)\n"
           "  --seed <n>        a mission's seed (default 0; a mission flown from the menu or the editor takes the\n"
           "                    system's time, as the original does, unless this is given)\n"
           "  --split <n>       FM15's 1/128 s part of every step, 0..7 (default 0)\n"
           "  --rates <p>+<w>   the player's and the world's steps a second: 128+16 (the original's, default),\n"
           "                    128+128 or 256+256; a deviation for measurements: the per-step quantities are\n"
           "                    not scaled yet, so the flight is not the original's (sim.md \"The rates\")\n"
           "  --object-detail <n>  the map's objects (houses, trees) the flight keeps, in the simulation and every\n"
           "                    picture alike: 0 to 3, or game (su27.ini's, as the original). Not given: game, but\n"
           "                    for a flight from the menu, which takes the settings' object-detail\n"
           "  --corrections <which>  the original's bugs fixed in a mission flown: none, all, or\n"
           "                    names with commas between them; a track recorded keeps them\n"
           "  --controls-from <trace>  the scripted controls of that trace into this one's head\n"
           "  --keys <script>   scripted keys: Name@step[+held],... (pressed at that step, let go held steps later)\n"
           "  --joystick <script>  a joystick's readings: name=value@step,... (x, y, rudder, throttle 0..32767,\n"
           "                    buttons 0..15), each from that step on; it reads the controls (no device then)\n"
           "  --joystick-calibration <file>  the joystick's calibration (joywin.ini's format, 86 bytes); without\n"
           "                    it the user's folder's joywin.ini in the window, else the whole ranges\n"
           "  --clock-from <trace>  each step's frame at that trace's time.ms (a mission's split the clock's,\n"
           "                    but one --split forces)\n"
           "  --irregular-pictures <seed>  pictures that move no step put between the frames, by chance\n"
           "  --mirrors <use>   the cockpit's rear-view mirrors: off, game (as su27.ini says) or on; default: the\n"
           "                    settings' mirrors in the window, the game's without it\n"
           "  --side-marks <how>  the sides' markings on the aircraft and the units: flags, or colours (the own side\n"
           "                    blue, the others red); default: the settings' in the window, flags without it\n"
           "  --side-names <how>  the sides on the menu's and the editor's pages: countries, or plain (friend, enemy)\n"
           "  --watch-incoming  the views F5 and F7 follow a missile that flies at the player, for a video\n"
           "  --pictures <folder>  the flight's whole pictures, classic flat's, written as frames there (with\n"
           "                    --renderer modern or classic-smooth that picture beside each)\n"
           "  --picture-steps <manifest>  the steps whose pictures are written: a frames' manifest (step <n> lines)\n"
           "  --view <view>     with a flight: the view chosen at the first step: outside (the key F2), tower (F3),\n"
           "                    ground (F4), chase (F6), ship (F8), map (F10), clock (F11)\n"
           "  --renderer modern|classic|classic-smooth  the picture at the start (default: the settings', modern):\n"
           "                    classic is classic flat, classic-smooth the original's OpenGL picture\n"
           "  --classic-size height|whole  the classic pictures' size: the window's whole height, or by a whole\n"
           "                    factor (default: the settings', height)\n"
           "  --gamepad on|joystick  how a gamepad is read (default: the settings', on: its sticks, triggers and\n"
           "                    buttons each have their work; joystick: as a plain joystick)\n"
           "  --touch auto|on|off  the controls for fingers over the picture (default: the settings', auto: on an\n"
           "                    iPad, an iPhone and Android; never by themselves in a scripted flight)\n"
           "  --look smooth|flat  the modern picture's look (default: the settings', smooth; flat the original's)\n"
           "  --smooth off|interpolate|predict  the modern picture's motion between the simulation's steps\n"
           "                    (default: the settings', predict)\n"
           "  --sound off|original|modern  the sound (default: the settings', modern): the original's (11 kHz,\n"
           "                    8 bits, its mixer) or the same sounds smooth at the device's rate\n"
           "  --sound-volume <0..100>  the sound's volume in % (default: the settings', 100)\n"
           "  --sound-latency <ms>  the modern sound's samples made ahead, 10 to 500 (default: the settings', 40)\n"
           "  --sound-interpolation nearest|linear|cubic  how the modern sound reads between samples (default:\n"
           "                    the settings', cubic)\n"
           "  --audio-driver <name>  the system's sound driver (dummy: none heard; the default with\n"
           "                    --hidden-window)\n"
           "  --frame-pacing steps|original  the window's frames moved onto the steps' moments (default) or\n"
           "                    the original's pacing as it is\n"
           "  --display-clock <hz>  the window's loop goes on by a refresh of that rate per picture, without\n"
           "                    waiting (for tests: a flight at 60, 144, 240 Hz, fast and the same each time)\n"
           "  --irregular-refreshes <seed>  with --display-clock: each refresh after a chance interval, a quarter\n"
           "                    to three of the clock's refreshes (for tests)\n"
           "  --frame-times <file>  each refresh's times written there (the renderer's CPU and GPU time, the\n"
           "                    simulation frame's, missed refreshes, F12)\n"
           "  --video <file>    the flight drawn into a file: each refresh's picture (R, G, B, A, after a line that\n"
           "                    gives the size and the rate) at --size (classic: 640 x 480), in a hidden window, as\n"
           "                    long as it takes; with --display-clock and --video-to\n"
           "  --video-from <s>, --video-to <s>  the seconds of the flight written (default: from its start)\n"
           "  --video-every <n> every n-th refresh's picture alone\n"
           "  --video-sound <file>  the sound of the same time, a WAV file\n"
           "  --outside-mouse on|off, --outside-mouse-classic on|off, --outside-turn <degrees>,\n"
           "  --outside-invert none|across|up|both, --outside-wheel <percent>, --outside-nearest <percent>,\n"
           "  --outside-farthest <percent>, --outside-ease <ms>  the outside view by the mouse and touch\n"
           "                    (above the settings' values of the same names)\n"
           "  The settings: reborn.ini in the user's folder (made with its defaults when missing)\n"
           "  --version         the program's version\n"
           "  --help, -h        this text\n";
}

} // namespace reborn::app
