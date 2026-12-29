reborn_add_library(scene PICTURE_FLOATS
  DEPENDS sim
  SOURCES Views.h Views.cpp Mirrors.h Mirrors.cpp ChaseView.cpp TowerView.cpp MapView.cpp Padlock.cpp FlightViews.h FlightViews.cpp ScreenPalette.h ScreenPalette.cpp FrameSnapshot.h FrameSnapshot.cpp Scene.h Scene.cpp
    TextFormat.h TextFormat.cpp Overlay.h Overlay.cpp OverlayData.h OverlayData.cpp HudInputs.h Hud.h HudDraw.h Hud.cpp HudModes.cpp Overlay2D.h Overlay2D.cpp
    InstrumentInputs.h Instruments.h Instruments.cpp RadarScreenInputs.h RadarScreen.h RadarScreen.cpp
    ObjectModels.h ObjectModels.cpp TerrainBlocks.h TerrainBlocks.cpp ModelColours.h ModelColours.cpp ModelParts.h
    ModelParts.cpp PictureLooks.h PictureLooks.cpp PoseSmoothing.h PoseSmoothing.cpp GlyphTrace.h GlyphTrace.cpp
    GroundMeshes.h GroundMeshes.cpp CockpitSides.h CockpitSides.cpp OutsideLook.h OutsideLook.cpp MenuScene.h MenuScene.cpp
    VirtualStick.h VirtualStick.cpp GamepadControls.h GamepadControls.cpp
    TouchControls.h TouchControls.cpp TouchLayout.cpp TouchPicture.cpp TouchLettering.h TouchLettering.cpp TouchShapes.h
    Notice.h Notice.cpp LateFlight.h LateFlight.cpp
)
