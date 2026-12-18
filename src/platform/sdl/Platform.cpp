#include "platform/Platform.h"

#include <SDL3/SDL.h>

#include <cstdio>

namespace reborn::platform
{

const char* backendName()
{
    static char name[32];
    if (name[0] == '\0')
    {
        const int version = SDL_GetVersion();
        std::snprintf(name, sizeof name, "SDL %d.%d.%d", SDL_VERSIONNUM_MAJOR(version), SDL_VERSIONNUM_MINOR(version),
                      SDL_VERSIONNUM_MICRO(version));
    }
    return name;
}

} // namespace reborn::platform
