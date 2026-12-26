// The Touch Bar of a MacBook that has one, which has no F keys of its own (.claude/docs/platform.md "The Touch Bar").
#pragma once

#include <array>

struct SDL_Window;

namespace reborn::platform
{

// F1 to F12, each with its name under it, shown there while the window is the one in front; a touch comes as the key
// pressed and let go. No names: nothing of the program there. Nothing on a Mac without a Touch Bar.
void showFunctionKeys(SDL_Window* window, const std::array<const char*, 12>& names);

} // namespace reborn::platform
