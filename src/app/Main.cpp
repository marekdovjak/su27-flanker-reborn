// Su-27 Flanker Reborn: the executable. For now it says what it is; the window and the game folder come next
// (the roadmap's M1).
#include "platform/Platform.h"

#include <cstdio>

int main()
{
    std::printf("Su-27 Flanker Reborn %s (%s)\n", REBORN_VERSION, reborn::platform::backendName());
    return 0;
}
