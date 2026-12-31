# The modern renderer: its portable parts (the camera, the backdrop's geometry, the smooth motion, the overlay's
# layout, the models' meshes and the objects chosen and posed) on every platform, without GL; beside them with the app,
# and on Symbian for its menu's live scene and its flights, the parts that draw through GL (the ground's cache, the
# objects' painter, the overlay, the renderer) (build.md "The libraries and their rules").
set(sources
  ModernCamera.h ModernCamera.cpp SkyBackdrop.h SkyBackdrop.cpp Stars.h Stars.cpp LampGlow.h PictureFade.h
  HillRelief.h HillRelief.cpp SeaLook.h SeaLook.cpp SmokeLook.h SmokeLook.cpp FlameLook.h FlameLook.cpp
  CloudLook.h CloudLook.cpp
  TileNoise.h ShadowGround.h ShadowGround.cpp
  PictureFade.cpp GroundCells.h GroundCells.cpp PackedCorners.h PackedCorners.cpp
  SmoothMotion.h SmoothMotion.cpp OverlayLayout.h OverlayLayout.cpp PictureTiles.h PictureTiles.cpp
  ModelMeshes.h ModelMeshes.cpp ModernObjects.h ModernObjects.cpp GatheredObjects.h
  GatheredObjects.cpp
)
set(depends core data sim scene)
if(REBORN_GL_PARTS)
  list(APPEND sources ModernRenderer.h ModernRenderer.cpp ModernOverlay.h ModernOverlay.cpp
    ModernGround.h ModernGround.cpp ObjectPainter.h ObjectPainter.cpp SmokePainter.h SmokePainter.cpp)
  list(APPEND depends render_gl)
endif()
reborn_add_library(render_modern PICTURE_FLOATS
  DEPENDS ${depends}
  SOURCES ${sources}
)
