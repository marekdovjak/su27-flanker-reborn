# The portable unit tests as a Symbian program, built with compiler B (symbian-platform) through this project's own
# CMake: tests/symbian/build-clang.sh configures the whole project with the SDK's toolchain. Compiler A builds the
# same sources in the VM (build-gcc14.cmd). symbian_add_executable also takes every source of this folder (it has
# symbian.toml with an [application]): only this program's own are here.
symbian_add_executable(reborn_unit_clang
  ${CMAKE_CURRENT_SOURCE_DIR}/UnitTestsSymbian.cpp
  ${PROJECT_SOURCE_DIR}/tools/symbian/player/Heap.cpp
  ${PROJECT_SOURCE_DIR}/tools/symbian/shared/FloatToLong.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/TestRunner.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/BuildTests.cpp
  # First of the cases with large objects: before Heap.cpp the runtime had room for its blocks only here.
  ${PROJECT_SOURCE_DIR}/tests/unit/render/ModernObjectsTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/core/X86Tests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/core/FixedMathTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/core/RandomTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/core/PoseTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/Sha256Tests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/FsimTablesTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/LibraryTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/PictureTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/FontTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/TraceTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/TraceCompareTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/MissionTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/MissionSummaryTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/DebriefingSummaryTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/TechTextsTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/menu/MissionListTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/TrackWriterTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/MapTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/GroundTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/SimTablesTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/GroundUnitTypesTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/WeaponTablesTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/ObjectKindsTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/WorldTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/AiAircraftTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/AiCombatTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/GroundObjectsTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/SensorsTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/UnitFireTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/NavigationTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/FireControlTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/KeysTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/TrailTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/EffectTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/WeaponsTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/EjectionSeatTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/HitsTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/DebriefingTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/FlightModelTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/sim/JoystickTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/TraceKeysTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/ProgramFilesTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/FrameTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/FrameCompareTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/ModelTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/PictureDataTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/data/InstrumentTablesTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/render/RasteriserTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/render/CameraTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/render/ClipperTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/render/DrawListTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/render/ScreenPictureTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/render/SmallOverlayTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/render/PicturePlaceTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/render/SmoothPictureTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/render/ConvexTilesTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/render/WorldDrawTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/render/WorldObjectsTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/ViewsTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/OverlayTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/PictureDataTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/GroundMeshesTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/CockpitSidesTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/OutsideLookTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/MenuSceneTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/TouchControlsTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/GamepadControlsTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/GlyphTraceTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/HudWorldTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/HudModesTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/InstrumentsTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/PadlockTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/WeaponViewsTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/OtherViewsTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/MapViewTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/scene/SmoothingTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/render/ModernCameraTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/render/SmoothMotionTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/render/OverlayLayoutTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/audio/AudioTests.cpp
  # Last: before Heap.cpp their pages' blocks left no room for the worlds of the simulation's cases.
  ${PROJECT_SOURCE_DIR}/tests/unit/ui/FontTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/ui/UiTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/menu/MenuTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/menu/EncyclopediaTests.cpp
  ${PROJECT_SOURCE_DIR}/tests/unit/menu/SettingsPagesTests.cpp
)
target_include_directories(reborn_unit_clang PRIVATE ${PROJECT_SOURCE_DIR}/tests)
target_compile_definitions(reborn_unit_clang PRIVATE REBORN_TEST_MINIMAL REBORN_UNIT_TAG="clang" REBORN_ENTRY_MAIN)
target_compile_options(reborn_unit_clang PRIVATE -ffp-contract=off)
target_link_libraries(reborn_unit_clang PRIVATE reborn::core reborn::data reborn::sim reborn::scene reborn::render_classic reborn::render_modern
  reborn::audio reborn::menu reborn::ui Symbian::EUser Symbian::CxxAbi "${SYMBIAN_SDK_PREFIX}/proxies/efsrv/efsrv.dso")
# Every `new` and `delete` through the player's Heap.cpp, so that the cases have the whole heap of their thread and not the
# runtime's 16 MB (build.md "Traps").
foreach(name _Znwj _Znaj _ZnwjRKSt9nothrow_t _ZnajRKSt9nothrow_t _ZdlPv _ZdaPv _ZdlPvj _ZdaPvj _ZdlPvRKSt9nothrow_t
    _ZdaPvRKSt9nothrow_t)
  target_link_options(reborn_unit_clang PRIVATE "--wrap=${name}")
endforeach()
symbian_publish_executable(reborn_unit_clang UID3 0xE527000B)
