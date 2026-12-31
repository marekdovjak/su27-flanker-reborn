// The program's command line (.claude/docs/app.md "The command line").
#pragma once

#include "data/Corrections.h"
#include "data/Mission.h"
#include "sim/Rates.h"

#include <cstdint>
#include <optional>
#include <string>

namespace reborn::app
{

struct Options
{
    std::string gameFolder; // --game <folder>; empty: none given
    int64_t frames = -1;    // --frames <n>: ends after n pictures (a flight's frames); -1: until it is closed
    bool help = false;      // --help, -h
    bool version = false;   // --version: one line, nothing else read or opened
    bool view = false;      // --view [<file>]: the data viewer
    std::string viewFile;   // the page it starts at; empty: the first
    std::string capture;    // --capture <file>: the page shown first written as BMP; empty: none
    std::string userFolder; // --user <folder>: in place of the platform's user folder; empty: the platform's
    // --packed-depth (for the tests): the modern pictures drawn with the depth packed with the stencil, 24 bits, as on
    // the drivers that have the two only together, whatever this one has.
    bool packedDepth = false;
    // --small-overlay (for the tests): the modern pictures' 2D overlay drawn as on a phone's small graphics chip
    // (render/modern's kSmallOverlay), for the player on Symbian compared with this program.
    bool smallOverlay = false;
    // --gathering on|off (for the tests and measurements): the modern picture's small draws put together or each by
    // itself, whatever this platform has (platform::drawsAreDear); empty: the platform's.
    std::string gathering;
    bool glEs2 = false; // --gl es2: the window's context OpenGL ES 2.0 (--gl core: desktop GL 3.3, the default)

    // A flight, in the window or without (app.md "A flight in the window", "A flight without a window").
    std::string play;       // --play <track>: a track played
    std::string mission;    // --mission <file>: a mission flown
    bool headless = false;  // --headless: no window, the steps as fast as they run
    std::string trace;      // --trace <file>: the state trace written there; empty: none
    int64_t steps = -1;     // --steps <n>: at most n steps; -1: a track's own
    uint32_t seed = 0;      // --seed <n>: a mission's stamp (the original takes the system's time)
    bool seedGiven = false; // --seed was there: the menu's flights fly with it too (StartPlan.h, menuFlightSeed)
    // --object-detail 0..3|game: the map's objects the flight keeps, the simulation and every picture alike; not
    // given: the game's su27.ini, as the original, but for a flight from the menu (menuFlightObjectDetail).
    int32_t objectDetail = data::kGameObjectDetail;
    bool objectDetailGiven = false;
    int32_t split = -1; // --split <n>: FM15's 1/128 s part of every step, 0..7; -1: 0
    // --rates <player>+<world>: the player's flight model's and the world's steps a second, 128+16 (the original's,
    // the default), 128+128 or 256+256: a deliberate deviation for measurements (sim.md "The rates")
    sim::SimRates rates{};
    // --corrections none|all|<names>: the original's bugs fixed in a mission flown (corrections.md); not given:
    // none, but for a flight from the menu, which takes the settings' (MenuWindow.cpp)
    std::optional<data::Corrections> corrections;
    // --debriefing <file>: the flight's debriefing written there; empty: a window's flight writes debrf.tmp into the
    // user's folder, a headless one none.
    std::string debriefing;
    // --record <track>: the mission flown written there as a track as the original records one (mission.md "Writing a
    // track"); empty: in the window the settings' record says, headless none.
    std::string record;
    // A network game (network.md "The start"): --host: the mission of --mission flown with others, this computer its
    // host; --join <address>[:<port>]: the flight of the host there (--mission: this player's own file of the host's
    // mission, for a host that is the original). --callsign <name>: the player's name at the others; empty: su27.ini's.
    // --net-address <address>: the computer's address the game uses; empty: any.
    bool hosts = false;
    std::string join;
    std::string callsign;
    std::string netAddress;
    std::string controlsFrom; // --controls-from <trace>: the scripted controls of that trace into this one's head
    std::string keys;         // --keys <script>: the scripted keys in the recorder's script (Name@step[+held],...)
    // --joystick <script>: a joystick's readings (name=value@step,...: sim.md "The joystick"), the joystick that reads
    // the controls; --joystick-calibration <file>: its calibration (joywin.ini's format), else the default one.
    std::string joystick;
    std::string joystickCalibration;
    // --mirrors off|game|on: the cockpit's rear-view mirrors (scene.md "The mirrors"); empty: the settings' in the
    // window, the game's su27.ini without it.
    std::string mirrors;
    // --side-marks flags|colours: the sides' markings (scene.md "The sides' markings"); empty: the settings' in the
    // window, flags without it.
    std::string sideMarks;
    bool watchIncoming = false;  // --watch-incoming: F5 and F7 follow a missile that flies at the player, for a video
    bool plainSideNames = false; // --side-names plain: friend and enemy on the pages, no country's name
    std::string clockFrom;       // --clock-from <trace>: each step's frame at the time that trace's time.ms gives
    int64_t irregularPictures = -1; // --irregular-pictures <seed>: pictures that move no step put between, by chance
    std::string pictures;           // --pictures <folder>: the world's pictures written there as frames; empty: none
    std::string pictureSteps; // --picture-steps <manifest>: the steps whose pictures are written (a frames' manifest)
    std::string viewKeys; // --view <view> with a flight: the view's key at the first step ("F2@0"; sim::startViewKeys)
    std::string press;    // --press <script>: the window's keys given (Name@picture[+pictures],...)
    // --mouse <script>: the window's mouse and fingers given (kind@picture[=values],...: drag, wheel, swipe, pinch,
    // reset, touch; app.md "The command line")
    std::string mouse;
    // --gamepad-script <script>: a gamepad's sticks, triggers and buttons given
    // (control@picture[=values][+pictures],...; gamepad.md "A script's pad")
    std::string gamepadScript;
    // --device-script <script>: a joystick's buttons, hat and axes given (control@picture[=percent][+pictures],...;
    // controls.md "A script's joystick")
    std::string deviceScript;
    // --graphics-script <file>: the pages over the flight's picture (the pause's menu, the settings) used by it, from
    // their opening on (for the tests; menu.md "The settings in a flight")
    std::string graphicsScript;

    // The display (app.md "A flight in the window", "The settings"): above the settings file's.
    std::string renderer;      // --renderer modern|classic: the picture at the start; empty: the settings'
    bool fullscreen = false;   // --fullscreen: borderless fullscreen at the start (else the settings')
    uint32_t displayClock = 0; // --display-clock <hz>: the loop's clock on by a refresh of that rate per picture; 0 off
    std::string frameTimes;    // --frame-times <file>: each refresh's times written there; empty: none
    bool hiddenWindow = false; // --hidden-window: the window never shown (tests: drawn, swapped, never on the desktop)
    int32_t windowWidth = 0;   // --size <w>x<h>: the window's size at the start, in the desktop's units; 0: 1280 x 720
    int32_t windowHeight = 0;
    int64_t irregularRefreshes = -1;
    std::string look;        // --look smooth|flat: the modern picture's look; empty: the settings'
    std::string classicSize; // --classic-size height|whole: the classic pictures' size; empty: the settings'
    std::string gamepad;     // --gamepad on|joystick: how a gamepad is read; empty: the settings'
    std::string touch;       // --touch auto|on|off: the controls for fingers; empty: the settings'
    std::string smooth; // --smooth off|interpolate|predict: the modern picture's smooth motion; empty: the settings'
    // The sound (app.md "The sound"): above the settings file's.
    std::string sound;              // --sound off|original|modern; empty: the settings'
    int32_t soundVolume = -1;       // --sound-volume <0..100>; -1: the settings'
    int32_t soundLatency = -1;      // --sound-latency <ms>; -1: the settings'
    std::string soundInterpolation; // --sound-interpolation nearest|linear|cubic; empty: the settings'
    std::string audioDriver;        // --audio-driver <name>: the system's sound driver (dummy: none heard); empty:
                                    // the system's, dummy with --hidden-window
    // --outside-<setting> <value> (the outside view by the mouse's settings): "name = value" lines read over the
    // settings file's
    std::string settingLines;
    // --video <file>: the refreshes' pictures written there one after another, --video-sound <file>: the sound of the
    // same time as WAV, from --video-from to --video-to (seconds of the flight), every --video-every-th refresh (app.md
    // "The flight's video")
    std::string video;
    std::string videoSound;
    int64_t videoFromMs = 0;
    int64_t videoToMs = -1;
    uint32_t videoEvery = 1;
    // --frame-pacing steps|original: the window's frames moved onto the steps' moments (the default) or the
    // original's pacing as it is (app.md "A flight in the window")
    bool alignFrames = true;
    // --pictures with --renderer modern or classic-smooth without --headless: the flight as headless's, the modern
    // pictures (at --size, default 640 x 480) or classic smooth's (640 x 480) drawn in a hidden window beside the
    // classic frames (set by parseCommandLine).
    bool glPictures = false; // --irregular-refreshes <seed>: the display clock's refreshes at chance intervals

    // A person sits at the start, to be asked for what the command line does not name (app.md "The start"): set
    // before parseCommandLine, which then takes the options of a flight in the window without a flight.
    bool attended = false;
    // --dialog-answers <file>: the dialogs answered from it (for the tests, not in --help); empty: the system's.
    std::string dialogAnswers;
    // --menu-script <file>: the menu used by it instead of a person (for the tests, not in --help).
    std::string menuScript;
};

// The options of argv; false with the reason in error when the command line is wrong.
bool parseCommandLine(int argc, char** argv, Options& options, std::string& error);

// What --help prints.
const char* usage();

} // namespace reborn::app
