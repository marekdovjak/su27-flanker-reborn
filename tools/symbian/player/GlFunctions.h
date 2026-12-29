// What the player's own drawing (ScreenGl) tells the driver's functions (GlFunctions.cpp), for the renderers' questions
// they answer themselves: the driver would answer only once the chip has finished (player.md "The modern look").
#pragma once

#include <EGL/egl.h>
#include <GLES2/gl2.h>

namespace reborn::platform
{

// glBindFramebuffer(GL_FRAMEBUFFER, name).
void BindTarget(GLuint name);

// The graphics chip's memory in KB: what every program together uses and all there is. false: the phone does not tell.
bool ChipMemory(EGLDisplay display, unsigned& used, unsigned& all);

} // namespace reborn::platform
