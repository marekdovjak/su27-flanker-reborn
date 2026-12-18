#include "render/gl/Gl.h"

#include "platform/Platform.h"

namespace reborn::render::gl
{
namespace
{
template <typename Function>
bool loadOne(Function& function, const char* name, const char** missing)
{
    function = reinterpret_cast<Function>(platform::glProcAddress(name));
    if (function == nullptr && missing != nullptr)
    {
        *missing = name;
    }
    return function != nullptr;
}
} // namespace

bool load(Functions& functions, const char** missing)
{
    return loadOne(functions.clearColor, "glClearColor", missing) && loadOne(functions.clear, "glClear", missing) &&
           loadOne(functions.viewport, "glViewport", missing) && loadOne(functions.getString, "glGetString", missing);
}

const char* contextString(const Functions& functions, GLenum name)
{
    const GLubyte* text = functions.getString != nullptr ? functions.getString(name) : nullptr;
    return text != nullptr ? reinterpret_cast<const char*>(text) : "";
}

} // namespace reborn::render::gl
