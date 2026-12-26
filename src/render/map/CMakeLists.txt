# The mission editor's map (.claude/docs/render-map.md): the whole ground from above.
reborn_add_library(render_map
  DEPENDS core data sim scene render_gl
  SOURCES MapGround.h MapGround.cpp
)
