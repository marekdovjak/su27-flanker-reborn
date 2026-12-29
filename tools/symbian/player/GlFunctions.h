// What the player's own drawing (ScreenGl) tells the driver's functions (GlFunctions.cpp), for the renderers' questions
// they answer themselves: the driver would answer only once the chip has finished (player.md "The modern look").
#pragma once

#include <GLES2/gl2.h>

namespace reborn::platform
{

// glBindFramebuffer(GL_FRAMEBUFFER, name).
void BindTarget(GLuint name);

} // namespace reborn::platform
