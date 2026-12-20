// This program's own settings (reborn.ini in the user's folder; the original's su27.ini stays the original's): the
// picture's mode at the start, fullscreen, antialiasing, the swap's wait, the modern picture's distances and detail,
// smooth motion. A text of `name = value` lines, `#` a comment; read leniently (a line that does not read is reported
// and its setting keeps its default) and written with every setting and its comment (.claude/docs/app.md "The
// settings"). Portable.
#pragma once

#include "core/Types.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::data
{

inline constexpr char kProgramSettingsName[] = "reborn.ini";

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
    // The modern picture's (planned: M5 steps 5, 6 and 7; their defaults set by step 11's measurement).
    uint32_t groundDistance = 4; // the ground's reach, times the original's
    uint32_t objectDistance = 4; // the objects' draw distance, times the kind's
    uint32_t detail = 2;         // the models' level of detail by their size on the screen, times
    // The cells' objects the modern picture keeps by their detail level: 0 to 3 (3 all of them), or kObjectDetailGame
    // (the game's su27.ini, as the original and classic flat).
    static constexpr int32_t kObjectDetailGame = -1;
    int32_t objectDetail = 3;
    SmoothSetting smooth = SmoothSetting::Predict;
    LookSetting look = LookSetting::Smooth; // the modern picture's look
    uint32_t fieldOfView = 0;               // the modern picture's vertical field of view in degrees; 0 the original's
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

// The file's text with every setting and a comment each: its length, 0 when it does not fit.
inline constexpr size_t kMaxProgramSettingsText = 4096;
size_t writeProgramSettings(const ProgramSettings& settings, std::span<char> out);

std::string_view rendererSettingName(RendererSetting renderer);
std::string_view smoothSettingName(SmoothSetting smooth);
std::string_view swapSettingName(SwapSetting swap);
std::string_view lookSettingName(LookSetting look);
// A name to its value; false when it is none.
bool rendererSettingOf(std::string_view name, RendererSetting& renderer);
bool smoothSettingOf(std::string_view name, SmoothSetting& smooth);
bool swapSettingOf(std::string_view name, SwapSetting& swap);
bool lookSettingOf(std::string_view name, LookSetting& look);

} // namespace reborn::data
