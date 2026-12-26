// The game's folder on a system where a program may not read another's (Android): shown by the player once, copied into
// this program's own folder (.claude/docs/app.md "The start").
#pragma once

#include "app/Start.h"

namespace reborn::app
{

// Asks for the folder, copies it and checks it, until one is the game; options.gameFolder is then the copy. Where the
// platform copies folders (platform::copiesFolders) and no copy is there yet.
Asked copyGame(Options& options, Dialogs& dialogs);

} // namespace reborn::app
