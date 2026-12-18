// The platform: window, GL context, input, time, files, sound output. Knows nothing of the game.
// One backend per platform: sdl/ (SDL3: Windows, macOS, iOS, Android); symbian/ later (M8).
#pragma once

namespace reborn::platform
{

// The backend and its library's version, for the log: "SDL 3.4.22".
const char* backendName();

} // namespace reborn::platform
