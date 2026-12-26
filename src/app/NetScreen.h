// The start's screen shown (NetMenu; .claude/docs/app.md "The start"): its window, the game's font, the keys, the mouse
// and the fingers, the address joined last kept in the user's folder.
#pragma once

#include "app/CommandLine.h"
#include "app/NetMenu.h"

#include <string>

namespace reborn::app
{

// The screen until something is chosen (the window closed: Quit). `address`: the host's, to join. False when it cannot
// be shown (logged).
bool showNetScreen(const Options& options, NetChoice& choice, std::string& address);

} // namespace reborn::app
