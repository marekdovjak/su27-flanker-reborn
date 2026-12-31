// The program's entry point on the SDL platforms: SDL's main (on Windows the command line in UTF-8, on the phones
// the system's own start) calls the program's programMain.
#include "platform/Platform.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstdlib>

namespace reborn::platform
{
// Platform.cpp
void startLog();
void stopLog();
} // namespace reborn::platform

int main(int argc, char* argv[])
{
    reborn::platform::startLog();

    const int result = reborn::platform::programMain(argc, argv);

    SDL_Quit();
    reborn::platform::stopLog();

#if defined(SDL_PLATFORM_IOS)
    // SDL's application there runs on after main, its screen black: a run that ends (a script's) ends the process.
    std::exit(result);
#endif

    return result;
}
