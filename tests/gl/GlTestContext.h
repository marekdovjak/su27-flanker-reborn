// The GL tests' hidden window, for the cases of every file of reborn_gl_tests (GlTests.cpp opens it).
#pragma once

#include "render/gl/Gl.h"

// The hidden window's GL functions; null in a case run without a context.
reborn::render::gl::Functions* glTestContext();
