# The classic renderer: the original's software rasteriser and 3D pipeline (camera, clipper, draw list), the world's
# picture (the sky, the sun, the ground) and the primitives recorded, portable
# (every platform, Symbian included, without GL), and beside them with the app the frame presenter, which shows the
# 8-bit frame through GL (build.md "The libraries and their rules").
set(sources
  SpanCopy.h SpanCopy.cpp Rasteriser.h Rasteriser.cpp RasteriserFill.cpp RasteriserBlit.cpp RasteriserMath.h
  Camera.h Camera.cpp
  Clipper.h Clipper.cpp
  DrawList.h DrawList.cpp
  Primitives.h Primitives.cpp
  WorldDraw.h WorldDraw.cpp WorldObjects.cpp WorldTrails.cpp WorldSmoke.cpp Shading.h Shading.cpp
  OverlayDraw.h OverlayDraw.cpp SmallOverlay.h SmallOverlay.cpp
  FlightPictures.h FlightPictures.cpp
  ScreenPicture.h ScreenPicture.cpp PicturePlace.h PicturePlace.cpp
  SmoothPicture.h SmoothPicture.cpp ConvexTiles.h ConvexTiles.cpp
)
set(depends core data sim scene)
if(REBORN_BUILD_APP)
  list(APPEND sources FramePresenter.h FramePresenter.cpp PictureScaler.h PictureScaler.cpp
    SmoothRenderer.h SmoothRenderer.cpp)
  list(APPEND depends render_gl)
endif()
reborn_add_library(render_classic
  DEPENDS ${depends}
  SOURCES ${sources}
)
