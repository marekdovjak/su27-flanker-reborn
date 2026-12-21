// The headless program's portable part (HeadlessRun.cpp), called by its Symbian part (HeadlessSymbian.cpp) through
// the bridge's built-in types (tools/symbian/shared/Bridge.h).
#pragma once

#include "Bridge.h"

namespace reborn::headless
{

// One flight's command line (sim's flightArgumentsUsage, words split at spaces; without --game the game folder of
// Io, a relative --trace, --controls-from, --clock-from, --pictures or --picture-steps in its test folder; with
// --pictures the classic renderer's frames written there); 0 when it ran and its trace was written,
// else 1 (2: a wrong command line).
int runFlightLine(bridge::Io& io, const char* line, unsigned length);

} // namespace reborn::headless
