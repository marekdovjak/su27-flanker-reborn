reborn_add_library(render_modern
  DEPENDS core data sim scene render_gl
  SOURCES ModernCamera.h ModernCamera.cpp SkyBackdrop.h SkyBackdrop.cpp ModernRenderer.h ModernRenderer.cpp
    SmoothMotion.h SmoothMotion.cpp
    ModelMeshes.h ModelMeshes.cpp ModernObjects.h ModernObjects.cpp ObjectPainter.h ObjectPainter.cpp
)
