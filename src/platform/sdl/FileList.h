// A folder's files in a list over the whole screen, one chosen by a touch: the file dialog of the iPad and the iPhone,
// where SDL has none (.claude/docs/platform.md "The dialogs").
#pragma once

#include "platform/Platform.h"

#include <span>
#include <string>

namespace reborn::platform
{

// Waits for the choice, the events pumped meanwhile. The filters that name one extension are the list's parts, each
// with its files by their names; the part and the place last chosen are shown again. false with the reason when the
// folder cannot be read or no window can be had.
bool chooseFromList(const char* title, const std::string& folder, std::span<const FileFilter> filters,
                    std::string& chosen, std::string& error);

} // namespace reborn::platform
