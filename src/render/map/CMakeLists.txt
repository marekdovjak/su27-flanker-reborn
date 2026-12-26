# The mission editor's map (.claude/docs/render-map.md): the whole ground from above, the map's objects on it.
reborn_add_library(render_map
  DEPENDS core data sim scene render_gl render_modern
  SOURCES MapGround.h MapGround.cpp MapLight.h MapObjectSet.h MapObjectSet.cpp MapObjects.h MapObjects.cpp
)
