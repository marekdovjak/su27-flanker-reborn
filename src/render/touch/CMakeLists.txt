# The touch controls' drawing, over the picture of any renderer (.claude/docs/touch.md).
reborn_add_library(render_touch
  DEPENDS core scene render_gl
  SOURCES TouchPainter.h TouchPainter.cpp
)
