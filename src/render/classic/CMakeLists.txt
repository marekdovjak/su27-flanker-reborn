# The classic renderer: the original's software rasteriser, portable (every platform, Symbian included, without GL),
# and beside it with the app the frame presenter, which shows the 8-bit frame through GL (build.md "The libraries and
# their rules").
set(sources
  Rasteriser.h Rasteriser.cpp RasteriserFill.cpp RasteriserBlit.cpp RasteriserMath.h
)
set(depends core data scene)
if(REBORN_BUILD_APP)
  list(APPEND sources FramePresenter.h FramePresenter.cpp)
  list(APPEND depends render_gl)
endif()
reborn_add_library(render_classic
  DEPENDS ${depends}
  SOURCES ${sources}
)
