// The program's entry point on the SDL platforms: SDL's main (on Windows the command line in UTF-8, on the phones
// the system's own start) calls the program's programMain.
#include "platform/Platform.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

int main(int argc, char* argv[])
{
    const int result = reborn::platform::programMain(argc, argv);
    SDL_Quit();
    return result;
}
