# The classic renderer: the original's 3D pipeline (portable, every platform) and, where the GL layer is built, the
# frame presenter.
set(REBORN_CLASSIC_PIPELINE
  Camera.h Camera.cpp
  Clipper.h Clipper.cpp
  DrawList.h DrawList.cpp
)
if(TARGET reborn_render_gl)
  reborn_add_library(render_classic
    DEPENDS data scene render_gl
    SOURCES FramePresenter.h FramePresenter.cpp ${REBORN_CLASSIC_PIPELINE}
  )
else()
  reborn_add_library(render_classic
    DEPENDS core
    SOURCES ${REBORN_CLASSIC_PIPELINE}
  )
endif()
