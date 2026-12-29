// A build without the app (its tests) has no window and no graphics driver: the GL layer (render-gl.md) finds no
// function.

#include "platform/Platform.h"

namespace reborn::platform
{
void* glProcAddress(const char*)
{
    return nullptr;
}
} // namespace reborn::platform
