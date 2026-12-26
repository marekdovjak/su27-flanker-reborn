# One object's model to look at (.claude/docs/encyclopedia.md "The picture"): the encyclopedia's.
reborn_add_library(render_model
  DEPENDS core data sim scene render_gl render_modern
  SOURCES ModelPicture.h ModelPicture.cpp
)
