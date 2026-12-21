// This program's own settings (reborn.ini in the user's folder; the original's su27.ini stays the original's): the
// picture's mode at the start, fullscreen, antialiasing, the swap's wait, the modern picture's distances and detail,
// smooth motion. A text of `name = value` lines, `#` a comment; read leniently (a line that does not read is reported
// and its setting keeps its default) and written with every setting and its comment, a setting at its default as a
// comment (`# smooth = predict`) so a later default reaches it, the player's own as a value; a file of an earlier
// version upgraded once (.claude/docs/app.md "The settings"). Portable.
#pragma once

#include "core/Types.h"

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
    Classic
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
    // The modern picture's; the defaults the highest that hold 144 Hz with room (M5 step 11's measurement,
    // .claude/docs/verification.md "Performance").
    uint32_t groundDistance = 64; // the ground's reach, times the original's
    uint32_t objectDistance = 8;  // the objects' draw distance, times the kind's
    uint32_t detail = 8;          // the models' level of detail by their size on the screen, times
    // The cells' objects the modern picture keeps by their detail level: 0 to 3 (3 all of them), or kObjectDetailGame
    // (the game's su27.ini, as the original and classic flat).
    static constexpr int32_t kObjectDetailGame = -1;
    int32_t objectDetail = 3;
    SmoothSetting smooth = SmoothSetting::Predict;
    LookSetting look = LookSetting::Smooth; // the modern picture's look
    uint32_t fieldOfView = 0;               // the modern picture's vertical field of view in degrees; 0 the original's
    // The sound (the modern style the default: decisions.md 2026-12-20, "Two styles").
    static constexpr uint32_t kLeastSoundLatency = 10;
    static constexpr uint32_t kMostSoundLatency = 500;
    SoundSetting sound = SoundSetting::Modern;
    uint32_t soundVolume = 100; // %
    uint32_t soundLatency = 40; // ms the modern sound is made ahead
    SoundInterpolation soundInterpolation = SoundInterpolation::Cubic;

    bool operator==(const ProgramSettings&) const = default;
};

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

// The file's text with its version and every setting with a comment each: a setting at its default as a comment
// (`# name = default`), another as its value. Its length, 0 when it does not fit.
inline constexpr size_t kMaxProgramSettingsText = 4096;
size_t writeProgramSettings(const ProgramSettings& settings, std::span<char> out);

// The version a file's text says (its `settings-version` line), 1 without one.
uint32_t programSettingsVersion(std::string_view text);

// A text of an earlier version made the current one: the version's line and a note of the comments first, then every
// line as it is but a setting's value that was a default of version 1 (the defaults then: today's, and smooth's `off`
// before `predict`), which becomes the comment of today's default (`# smooth = predict`): the player's own values,
// comments and lines that do not read stay. Its length (0 when it does not fit) and in `changed` the values made
// comments.
size_t upgradeProgramSettings(std::string_view text, std::span<char> out, size_t& changed);

std::string_view rendererSettingName(RendererSetting renderer);
std::string_view smoothSettingName(SmoothSetting smooth);
std::string_view swapSettingName(SwapSetting swap);
std::string_view lookSettingName(LookSetting look);
// A name to its value; false when it is none.
bool rendererSettingOf(std::string_view name, RendererSetting& renderer);
bool smoothSettingOf(std::string_view name, SmoothSetting& smooth);
bool swapSettingOf(std::string_view name, SwapSetting& swap);
bool lookSettingOf(std::string_view name, LookSetting& look);
std::string_view soundSettingName(SoundSetting sound);
std::string_view soundInterpolationName(SoundInterpolation interpolation);
bool soundSettingOf(std::string_view name, SoundSetting& sound);
bool soundInterpolationOf(std::string_view name, SoundInterpolation& interpolation);

} // namespace reborn::data
