// The program's settings (reborn.ini in the user's folder, data's ProgramSettings) read at the start, made with the
// defaults when missing, and the command line put above them (.claude/docs/app.md "The settings").
#pragma once

#include "app/CommandLine.h"
#include "data/ProgramSettings.h"

#include <initializer_list>
#include <span>
#include <string>
#include <string_view>

namespace reborn::app
{

// The settings a new player of this device has, the only place that knows them: what reborn.ini's comments say, what
// a setting it does not set takes, the menu's "back to the defaults". A tablet and a phone begin at the level Medium:
// High is too much for some of their graphics cards (.claude/docs/app.md "The settings").
data::ProgramSettings deviceDefaults();

// The settings of the user's folder alone, as the file has them: what a page of settings shows and changes. The file
// made, upgraded and its problems logged as below. `defaults`: another device's, for a test.
data::ProgramSettings loadFileSettings(const Options& options,
                                       const data::ProgramSettings& defaults = deviceDefaults());

// The settings of the user's folder with the options above them. A file that cannot be read or written, a line that
// does not read: logged, the defaults kept (the program runs on).
data::ProgramSettings loadSettings(const Options& options);

// The named settings written into the user's folder's file as `settings` has them, its other lines as they are (data's
// setProgramSettingLine). `settings` comes from loadFileSettings, never from loadSettings: an option of one start is
// not the player's choice. False with the reason in error, the file then as it was before the writing.
bool keepSettings(const Options& options, const data::ProgramSettings& settings,
                  std::span<const std::string_view> names, std::string& error,
                  const data::ProgramSettings& defaults = deviceDefaults());

inline bool keepSettings(const Options& options, const data::ProgramSettings& settings,
                         std::initializer_list<std::string_view> names, std::string& error,
                         const data::ProgramSettings& defaults = deviceDefaults())
{
    return keepSettings(options, settings, std::span<const std::string_view>(names.begin(), names.size()), error,
                        defaults);
}

} // namespace reborn::app
