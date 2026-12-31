// This program's own settings (reborn.ini in the user's folder; the original's su27.ini stays the original's): the
// picture's mode at the start, fullscreen, antialiasing, the swap's wait, the modern picture's distances and detail,
// smooth motion, the outside view turned and zoomed by the mouse and by touch. A text of `name = value` lines, `#` a
// comment; read leniently (a line that does not read is reported and its setting keeps its default) and written with
// every setting and its comment, a setting at its default as a comment (`# smooth = predict`) so a later default
// reaches it, the player's own as a value; a file of an earlier version upgraded once (.claude/docs/app.md "The
// settings"). Portable.
#pragma once

#include "core/Types.h"
#include "data/Settings.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::data
{

inline constexpr char kProgramSettingsName[] = "reborn.ini";
// The file's version (its line `settings-version = 2`): 2 writes the defaults as comments; a file without the line is
// version 1, written with every value (its values that were the defaults then pinned them).
inline constexpr uint32_t kProgramSettingsVersion = 2;

enum class RendererSetting : uint8_t
{
    Modern,
    Classic,       // classic flat
    ClassicSmooth, // the original's OpenGL driver's picture
};

enum class SwapSetting : uint8_t
{
    Off,
    Vsync,
    Adaptive
};

enum class LookSetting : uint8_t
{
    Smooth, // the original's OpenGL driver's look (decided 2026-12-20)
    Flat    // the original's flat colours and patterns
};

enum class SmoothSetting : uint8_t
{
    Off,
    Interpolate,
    Predict
};

enum class SoundSetting : uint8_t
{
    Off,
    Original, // the original's stream (11 kHz, 8 bits, its mixer)
    Modern,   // the same sounds smooth at the device's rate
};

enum class SoundInterpolation : uint8_t
{
    Nearest,
    Linear,
    Cubic
};

// Whether a joystick reads the flight's controls (sim.md "The joystick"): never, as the game's su27.ini says (the
// original's option), or whenever one is connected.
enum class JoystickSetting : uint8_t
{
    Off,
    Game,
    On
};

// How a gamepad is read (gamepad.md): as a gamepad, its sticks and buttons by their places, or as the plain joystick
// it is too.
enum class GamepadSetting : uint8_t
{
    On,
    Joystick
};

// The controls for fingers over the picture (touch.md): where the platform's own device is flown by touch, always,
// never.
enum class TouchSetting : uint8_t
{
    Auto,
    On,
    Off
};

// How large the classic pictures (640 x 480) are drawn in the window: the whole height, or by a whole factor.
enum class ClassicSizeSetting : uint8_t
{
    Height,
    Whole
};

// Whether the cockpit shows the original's rear-view mirrors (scene.md "The mirrors"): never, as the game's su27.ini
// says (the original's option), or always.
enum class MirrorsSetting : uint8_t
{
    Off,
    Game,
    On
};

// The sides' markings on the aircraft and the units (scene.md "The sides' markings"): the original's flags and
// emblems, or one colour a side.
enum class SideMarksSetting : uint8_t
{
    Flags,
    Colours
};

// How the modern picture's hills are lit in the smooth look (render-modern.md "The hills' relief"): each piece of the
// map by itself, smoothly over the pieces' borders, with a fine relief on the slopes besides, or with a strong one.
enum class HillReliefSetting : uint8_t
{
    Off,
    Smooth,
    Fine,
    Strong
};

// The modern picture's sea in the smooth look (render-modern.md "The sea"): one colour, as the original's; the sky in
// it and the sun's glint; small waves besides; patches of wind and a little foam besides.
enum class SeaSetting : uint8_t
{
    Off,
    Soft,
    Waves,
    Strong
};

// The modern picture's smoke, trails, explosions, flames and clouds in the smooth look (render-modern.md "The soft
// smoke", "The soft clouds"): discs, ribbons and flat faces; soft billows; deeper and denser ones, with the fires'
// light in the air.
enum class SmokeSetting : uint8_t
{
    Off,
    Soft,
    Strong
};

// The modern picture's shadows in the smooth look (render-modern.md "The shadows on the ground's shape"): flat at the
// height of what throws them, as the original's; laid on the ground and its slopes; the same, darker.
enum class GroundShadowsSetting : uint8_t
{
    Off,
    Soft,
    Strong
};

// Which ways of a drag of the outside view are turned round.
enum class InvertSetting : uint8_t
{
    None,
    Across,
    Up,
    Both
};

// The settings of a computer's new player; a weaker device's defaults differ (weakerDeviceSettings). What this file's
// functions call the defaults is given to them: only the application knows its device.
struct ProgramSettings
{
    // The multipliers' range (1: the original's reach and choice).
    static constexpr uint32_t kMaxMultiplier = 64;
    static constexpr uint32_t kMaxSamples = 16;
    // The vertical field of view's range in degrees (0: the original's, about 47).
    static constexpr uint32_t kMinFieldOfView = 20;
    static constexpr uint32_t kMaxFieldOfView = 120;

    RendererSetting renderer = RendererSetting::Modern;
    bool fullscreen = false;
    uint32_t antialiasing = 4; // the window's samples: 0 (none), 2, 4, 8 or 16
    SwapSetting swap = SwapSetting::Adaptive;
    // The most pictures a second (app.md "The pictures' pace"); 0: no limit. 60 for the battery's sake.
    static constexpr uint32_t kMinFrameLimit = 20;
    static constexpr uint32_t kMaxFrameLimit = 1000;
    uint32_t frameLimit = 60;
    // The modern picture's; these and the antialiasing are the highest that hold 144 Hz with room
    // on a PC (M5 step 11's measurement, .claude/docs/performance.md).
    uint32_t groundDistance = 64; // the ground's reach, times the original's
    uint32_t objectDistance = 8;  // the objects' draw distance, times the kind's
    uint32_t detail = 8;          // the models' level of detail by their size on the screen, times
    // The cells' objects a flight from the menu keeps by their detail level, the simulation and every picture alike:
    // 0 to 3 (3 all of them), or kObjectDetailGame (the game's su27.ini, as the original).
    static constexpr int32_t kObjectDetailGame = -1;
    int32_t objectDetail = 3;
    SmoothSetting smooth = SmoothSetting::Predict;
    LookSetting look = LookSetting::Smooth; // the modern picture's look
    bool nightLights = true;                // its small round lamps and its stars at night (the smooth look)
    bool detailFade = true;                 // its detail comes and goes softly, not at once (the smooth look)
    HillReliefSetting hillRelief = HillReliefSetting::Smooth;        // the light on its hills (the smooth look)
    SeaSetting sea = SeaSetting::Soft;                               // the look of its sea (the smooth look)
    SmokeSetting smoke = SmokeSetting::Soft;                         // its smoke and explosions (the smooth look)
    GroundShadowsSetting groundShadows = GroundShadowsSetting::Soft; // its shadows on the ground (the smooth look)
    static constexpr uint32_t kLeastRenderScale = 25;
    uint32_t renderScale = 100; // its world drawn at so many percent of the window's width and height
    uint32_t fieldOfView = 0;   // the modern picture's vertical field of view in degrees; 0 the original's
    ClassicSizeSetting classicSize = ClassicSizeSetting::Height; // classic flat's and classic smooth's size
    MirrorsSetting mirrors = MirrorsSetting::Game;               // the cockpit's rear-view mirrors, in every picture
    SideMarksSetting sideMarks = SideMarksSetting::Flags;        // the sides' markings, in every picture
    // The sound (the modern style the default: decisions.md 2026-12-20, "Two styles").
    static constexpr uint32_t kLeastSoundLatency = 10;
    static constexpr uint32_t kMostSoundLatency = 500;
    SoundSetting sound = SoundSetting::Modern;
    uint32_t soundVolume = 100; // %
    uint32_t soundLatency = 40; // ms the modern sound is made ahead
    SoundInterpolation soundInterpolation = SoundInterpolation::Cubic;

    // The outside view by the mouse and touch (scene.md "The outside view by the mouse and touch"): on in the modern
    // picture, off in the classic ones, flat and smooth (the original's style; decided 2026-12-21), each the player's
    // choice.
    static constexpr uint32_t kMinTurn = 10;
    static constexpr uint32_t kMaxTurn = 1440;
    static constexpr uint32_t kMaxWheel = 100;
    static constexpr uint32_t kMaxNearest = 100;
    static constexpr uint32_t kMinFarthest = 100;
    static constexpr uint32_t kMaxFarthest = 10000;
    static constexpr uint32_t kMaxEase = 1000;
    bool outsideMouse = true;         // in the modern picture
    bool outsideMouseClassic = false; // in classic flat and classic smooth
    uint32_t outsideTurn = 180;       // degrees a drag across the window's height turns
    InvertSetting outsideInvert = InvertSetting::None;
    uint32_t outsideWheel = 15;      // percent nearer or farther a notch of the wheel
    uint32_t outsideNearest = 10;    // percent of the numpad's distance the mouse brings it nearest
    uint32_t outsideFarthest = 1000; // and farthest
    uint32_t outsideEase = 60;       // ms: the modern picture follows the mouse by this time constant (0: at once)

    // The joystick (sim.md "The joystick", platform.md "The joystick"): whether it reads the controls, the device's
    // axes that are the original's stick x and y, throttle and rudder (kNoAxis: none; at most kMaxAxis), and which of
    // those four are turned round (in the same order: x, y, throttle, rudder).
    static constexpr int8_t kNoAxis = -1;
    static constexpr int8_t kMaxAxis = 7;
    JoystickSetting joystick = JoystickSetting::On;
    std::array<int8_t, 4> joystickAxes{0, 1, 2, 3};
    std::array<bool, 4> joystickInvert{};
    GamepadSetting gamepad = GamepadSetting::On;
    bool mapPerspective = true; // the editor's map seen with perspective, else without
    bool menuLive = true;       // the menu's background: the scene drawn by the engine, else the calm sky and ground
    TouchSetting touch = TouchSetting::Auto; // the controls for fingers

    // Each mission flown in the window written as a track into the user's folder's tracks (app.md "The settings";
    // the original records a track only when its editor starts the flight so).
    bool record = false;

    // Other devices of the home network find this one while its menu is open, and may ask to give it a mission or a
    // recording (sharing.md); giving one to them works without it. Off: with it a system's firewall asks about the
    // program at its first menu.
    bool sharing = false;

    // The original's bugs fixed in each mission flown from the menu or the editor, all of them (corrections.md); a
    // track has its own. Off: the game is the original's. On unless the player says otherwise (decisions.md
    // 2026-12-31); a flight named on the command line, one without a window and a network game have none unless
    // --corrections names them: what is compared or shared with the original flies as it does.
    bool corrections = true;

    // The player's callsign (app.md "The callsign"), its bytes after it 0; empty: the game's su27.ini's.
    std::array<char, kCallsignSize> callsign{};
    std::string_view callsignName() const;
    // False (and nothing set) for a name that is none (isCallsign).
    bool setCallsign(std::string_view name);

    // The player's game folder (app.md "The start"): a path in UTF-8 that ends with a 0, the bytes after it 0; empty:
    // none set.
    static constexpr size_t kMaxGameFolder = 1024;
    std::array<char, kMaxGameFolder> game{};
    std::string_view gameFolder() const;
    // False (and nothing set) for a path that does not fit.
    bool setGameFolder(std::string_view folder);

    bool operator==(const ProgramSettings&) const = default;
};

// The defaults of a tablet and a phone, whose graphics card is weaker (.claude/docs/performance.md).
ProgramSettings weakerDeviceSettings();

// A line that did not read: its number (from 1) and why.
struct ProgramSettingsProblem
{
    uint32_t line = 0;
    std::string_view reason;
};

// The settings of a file's text over `settings` (each line read sets its value; the others keep theirs). The
// problems (up to problems.size()) are written there: their count, all of them counted.
size_t readProgramSettings(std::string_view text, ProgramSettings& settings,
                           std::span<ProgramSettingsProblem> problems);

// The file's text with its version and every setting with a comment each: a setting at its default in `defaults` as a
// comment (`# name = default`), another as its value. Its length, 0 when it does not fit.
inline constexpr size_t kMaxProgramSettingsText = 8192;
size_t writeProgramSettings(const ProgramSettings& settings, const ProgramSettings& defaults, std::span<char> out);

// The version a file's text says (its `settings-version` line), 1 without one.
uint32_t programSettingsVersion(std::string_view text);

// A text of an earlier version made the current one: the version's line and a note of the comments first, then every
// line as it is but a setting's value that was a default of version 1 (the defaults then: today's, and smooth's `off`
// before `predict`), which becomes the comment of today's in `defaults` (`# smooth = predict`): the player's own
// values, comments and lines that do not read stay. Its length (0 when it does not fit) and in `changed` the values
// made comments.
size_t upgradeProgramSettings(std::string_view text, const ProgramSettings& defaults, std::span<char> out,
                              size_t& changed);

// A file's text with one setting as `settings` has it, every line of another setting and every comment byte for byte:
// `name = value` in place of the line in force (the last that sets it), else of the first comment of its default
// (`# name = default`), else as a line at the end; the line's end as the file's, a comment after the value kept. A
// value that is the default in `defaults`: every line that sets it made the comment of the default, so that a later
// default reaches the player; no such line, the text as it is. Its length; 0 for a name that is no setting, an empty
// text left empty and what does not fit (four times the text and kMaxSettingLine bytes always do).
inline constexpr size_t kMaxSettingLine = ProgramSettings::kMaxGameFolder + 64;
size_t setProgramSettingLine(std::string_view text, const ProgramSettings& settings, const ProgramSettings& defaults,
                             std::string_view name, std::span<char> out);

// The same for the game folder (`game = <folder>`, or the comment without a value for an empty one).
size_t setGameFolderLine(std::string_view text, std::string_view folder, std::span<char> out);

// One setting by its name taken from other settings; nothing for a name that is none.
void takeProgramSetting(ProgramSettings& settings, const ProgramSettings& from, std::string_view name);

std::string_view rendererSettingName(RendererSetting renderer);
std::string_view smoothSettingName(SmoothSetting smooth);
std::string_view swapSettingName(SwapSetting swap);
std::string_view lookSettingName(LookSetting look);
std::string_view invertSettingName(InvertSetting invert);
// A name to its value; false when it is none.
bool rendererSettingOf(std::string_view name, RendererSetting& renderer);
bool smoothSettingOf(std::string_view name, SmoothSetting& smooth);
bool swapSettingOf(std::string_view name, SwapSetting& swap);
bool lookSettingOf(std::string_view name, LookSetting& look);
std::string_view soundSettingName(SoundSetting sound);
std::string_view soundInterpolationName(SoundInterpolation interpolation);
bool soundSettingOf(std::string_view name, SoundSetting& sound);
bool soundInterpolationOf(std::string_view name, SoundInterpolation& interpolation);
bool invertSettingOf(std::string_view name, InvertSetting& invert);
std::string_view joystickSettingName(JoystickSetting joystick);
bool joystickSettingOf(std::string_view name, JoystickSetting& joystick);
std::string_view gamepadSettingName(GamepadSetting gamepad);
bool gamepadSettingOf(std::string_view name, GamepadSetting& gamepad);
std::string_view touchSettingName(TouchSetting touch);
bool touchSettingOf(std::string_view name, TouchSetting& touch);
std::string_view classicSizeSettingName(ClassicSizeSetting size);
bool classicSizeSettingOf(std::string_view name, ClassicSizeSetting& size);
std::string_view mirrorsSettingName(MirrorsSetting mirrors);
bool mirrorsSettingOf(std::string_view name, MirrorsSetting& mirrors);
std::string_view sideMarksSettingName(SideMarksSetting marks);
bool sideMarksSettingOf(std::string_view name, SideMarksSetting& marks);
std::string_view hillReliefSettingName(HillReliefSetting relief);
bool hillReliefSettingOf(std::string_view name, HillReliefSetting& relief);
std::string_view seaSettingName(SeaSetting sea);
bool seaSettingOf(std::string_view name, SeaSetting& sea);
std::string_view smokeSettingName(SmokeSetting smoke);
bool smokeSettingOf(std::string_view name, SmokeSetting& smoke);
std::string_view groundShadowsSettingName(GroundShadowsSetting shadows);
bool groundShadowsSettingOf(std::string_view name, GroundShadowsSetting& shadows);

// A setting's name the file knows (the command line takes `--<name> <value>` of the `outside-*` settings).
bool isProgramSetting(std::string_view name);

} // namespace reborn::data
