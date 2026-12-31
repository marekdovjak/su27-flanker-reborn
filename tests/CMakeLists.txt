# The tests that need no game data (verification.md "Unit tests"); run with ctest. The ones that need the
# game run only where REBORN_GAME_DIR names its folder (local material, never in CI).
set(REBORN_GAME_DIR "" CACHE PATH "The folder of Su-27 Flanker SCE 1.5 for the local tests; empty: they are left out")
set(REBORN_TRACES_DIR "" CACHE PATH
  "The folder of the reference traces (the original's recordings, local material); empty: the reference tests are skipped")

# On Symbian the portable unit tests are a Symbian program of their own (tests/symbian/), run on the phone or in
# the emulator, not by ctest.
if(REBORN_SYMBIAN)
  add_subdirectory(symbian)
  return()
endif()

# The rules between the libraries: each library's includes (cmake/CheckIncludes.cmake).
add_test(NAME includes
  COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${PROJECT_SOURCE_DIR} -P ${PROJECT_SOURCE_DIR}/cmake/CheckIncludes.cmake)

# The unit tests (doctest), one program for every library. Those of the portable libraries use tests/unit/Test.h and
# also run on Symbian (tests/symbian/).
add_executable(reborn_unit_tests
  unit/Main.cpp
  unit/BuildTests.cpp
  unit/core/X86Tests.cpp
  unit/core/FixedMathTests.cpp
  unit/core/RandomTests.cpp
  unit/core/PoseTests.cpp
  unit/data/Sha256Tests.cpp
  unit/data/FsimTablesTests.cpp
  unit/data/LibraryTests.cpp
  unit/data/LibraryGameTests.cpp
  unit/data/PictureTests.cpp
  unit/data/PictureGameTests.cpp
  unit/data/FontTests.cpp
  unit/data/FontGameTests.cpp
  unit/data/TraceTests.cpp
  unit/data/TraceCompareTests.cpp
  unit/data/MissionTests.cpp
  unit/data/MissionWriterTests.cpp
  unit/data/TrackWriterTests.cpp
  unit/data/MissionSummaryTests.cpp
  unit/data/SharedFileTests.cpp
  unit/data/DebriefingSummaryTests.cpp
  unit/data/DebriefingSummaryGameTests.cpp
  unit/data/MissionGameTests.cpp
  unit/menu/MissionListTests.cpp
  unit/menu/MenuTests.cpp
  unit/menu/EncyclopediaTests.cpp
  unit/menu/SettingsPagesTests.cpp
  unit/menu/ControlsPageTests.cpp
  unit/editor/MissionDocumentTests.cpp
  unit/editor/EditorPageTests.cpp
  unit/editor/MissionRulesTests.cpp
  unit/editor/FlightRulesTests.cpp
  unit/data/EditorTablesTests.cpp
  unit/data/TechTextsTests.cpp
  unit/ui/FontTests.cpp
  unit/ui/UiTests.cpp
  unit/data/MapTests.cpp
  unit/data/MapGameTests.cpp
  unit/sim/GroundTests.cpp
  unit/sim/GroundGameTests.cpp
  unit/data/SimTablesTests.cpp
  unit/data/GroundUnitTypesTests.cpp
  unit/data/GroundUnitTypesGameTests.cpp
  unit/data/WeaponTablesTests.cpp
  unit/data/WeaponTablesGameTests.cpp
  unit/data/ObjectKindsTests.cpp
  unit/sim/WorldTests.cpp
  unit/sim/AiAircraftTests.cpp
  unit/sim/GroundObjectsTests.cpp
  unit/sim/SensorsTests.cpp
  unit/sim/AiCombatTests.cpp
  unit/sim/UnitFireTests.cpp
  unit/sim/NavigationTests.cpp unit/sim/FireControlTests.cpp
  unit/sim/WorldGameTests.cpp
  unit/sim/KeysTests.cpp
  unit/sim/JoystickTests.cpp
  unit/sim/JoystickGameTests.cpp
  unit/sim/TrailTests.cpp
  unit/sim/EffectTests.cpp
  unit/sim/WeaponsTests.cpp
  unit/sim/EjectionSeatTests.cpp
  unit/sim/HitsTests.cpp
  unit/sim/DebriefingTests.cpp
  unit/sim/HitsGameTests.cpp
  unit/sim/FlightModelTests.cpp
  unit/data/TraceKeysTests.cpp
  unit/data/ProgramFilesTests.cpp unit/data/ControlsTests.cpp
  unit/data/FrameTests.cpp
  unit/data/FrameCompareTests.cpp
  unit/data/ModelTests.cpp
  unit/data/PictureDataTests.cpp
  unit/data/InstrumentTablesTests.cpp
  unit/data/MapTablesTests.cpp
  unit/data/PictureDataGameTests.cpp
  unit/render/RasteriserTests.cpp
  unit/render/CameraTests.cpp
  unit/render/ClipperTests.cpp
  unit/render/DrawListTests.cpp
  unit/render/ScreenPictureTests.cpp
  unit/render/SmallOverlayTests.cpp
  unit/render/PicturePlaceTests.cpp
  unit/render/SmoothPictureTests.cpp
  unit/render/ConvexTilesTests.cpp
  unit/render/WorldDrawTests.cpp
  unit/render/WorldObjectsTests.cpp
  unit/render/WorldDrawGameTests.cpp
  unit/scene/ViewsTests.cpp
  unit/scene/OverlayTests.cpp
  unit/scene/PictureDataTests.cpp
  unit/scene/GlyphTraceTests.cpp
  unit/scene/GlyphTraceGameTests.cpp
  unit/scene/HudWorldTests.cpp
  unit/scene/HudModesTests.cpp
  unit/scene/InstrumentsTests.cpp
  unit/scene/PadlockTests.cpp
  unit/scene/WeaponViewsTests.cpp
  unit/scene/OtherViewsTests.cpp
  unit/scene/MapViewTests.cpp
  unit/scene/SmoothingTests.cpp
  unit/scene/ReferenceFramesGameTests.cpp
  unit/scene/OverlayFramesGameTests.cpp
  unit/scene/GroundMeshesTests.cpp
  unit/scene/CockpitSidesTests.cpp
  unit/scene/OutsideLookTests.cpp
  unit/scene/MenuSceneTests.cpp
  unit/scene/TouchControlsTests.cpp
  unit/scene/LateFlightTests.cpp
  unit/scene/GamepadControlsTests.cpp
  unit/scene/OutsideLookGameTests.cpp
  unit/scene/GroundMeshesGameTests.cpp
  unit/net/TransportTests.cpp
  unit/net/GameSearchTests.cpp
  unit/net/SharingTests.cpp
  unit/net/SessionGameTests.cpp
  unit/net/NonsenseGameTests.cpp
  unit/audio/AudioTests.cpp
  unit/audio/SoundGameTests.cpp
  # The program's start and its keys: their decisions alone, without the platform.
  ${PROJECT_SOURCE_DIR}/src/app/StartPlan.h ${PROJECT_SOURCE_DIR}/src/app/StartPlan.cpp
  ${PROJECT_SOURCE_DIR}/src/app/NumpadByAlt.h ${PROJECT_SOURCE_DIR}/src/app/NumpadByAlt.cpp
  ${PROJECT_SOURCE_DIR}/src/app/ControlKeys.h ${PROJECT_SOURCE_DIR}/src/app/ControlKeys.cpp
  ${PROJECT_SOURCE_DIR}/src/app/FlightControls.h ${PROJECT_SOURCE_DIR}/src/app/FlightControls.cpp
  ${PROJECT_SOURCE_DIR}/src/app/Seconds.h ${PROJECT_SOURCE_DIR}/src/app/Seconds.cpp
  ${PROJECT_SOURCE_DIR}/src/app/PicturePace.h ${PROJECT_SOURCE_DIR}/src/app/PicturePace.cpp
  ${PROJECT_SOURCE_DIR}/src/app/LoopClock.h
  ${PROJECT_SOURCE_DIR}/src/app/PageInput.h ${PROJECT_SOURCE_DIR}/src/app/PageInput.cpp
  unit/app/StartPlanTests.cpp unit/app/NumpadByAltTests.cpp unit/app/FlightControlsTests.cpp unit/app/SecondsTests.cpp unit/app/PicturePaceTests.cpp
  unit/app/LoopClockTests.cpp unit/app/PageInputTests.cpp
  # A joystick's axes read from its own report: the reading alone, without SDL.
  ${PROJECT_SOURCE_DIR}/src/platform/sdl/HidAxes.h ${PROJECT_SOURCE_DIR}/src/platform/sdl/HidAxes.cpp
  unit/platform/HidAxesTests.cpp
)
target_include_directories(reborn_unit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/src)
# On Windows x64 with MSVC the x86 layer is also checked against the CPU's own instructions.
if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|x86_64)$")
  enable_language(ASM_MASM)
  target_sources(reborn_unit_tests PRIVATE unit/core/X86CpuTests.cpp unit/core/X86Cpu.asm)
endif()
# On Windows x86 with MSVC core's fixed-point math is also checked against the original's own routines, run from the
# player's FSIM.LBB (with REBORN_GAME_DIR; the cases pass with a message without it).
if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 4)
  enable_language(ASM_MASM)
  set_source_files_properties(unit/fsimcode/OriginalCall.asm PROPERTIES COMPILE_OPTIONS /safeseh)
  # Its cases run in parts, a ctest each (below), so that they share the time: the original keeps its state at fixed
  # addresses, one program can run one case at a time only. A new file goes into a part here, or it is not built;
  # the parts take about the same time (100 to 130 s on a loaded notebook), the longest file alone.
  set(fsimcode_parts ai ai-combat fire-control pipeline math rest)
  set(fsimcode_ai Ai AiOrders Joystick)
  set(fsimcode_ai-combat AiCombat AiAttack RadarScreen)
  set(fsimcode_fire-control FireControl Navigation FlightModel Padlock CockpitView Sensors)
  set(fsimcode_pipeline Pipeline Shading Fonts Hud TimeOfDay Mirror)
  set(fsimcode_math FixedMath RandomPose Ground Trail Smooth Convex)
  set(fsimcode_rest Rasteriser Instruments Sun Pictures HudDraw UnitFire Hits Weapons Effect Sound Network)
  target_sources(reborn_unit_tests PRIVATE
    unit/fsimcode/OriginalImage.h unit/fsimcode/OriginalImage.cpp unit/fsimcode/OriginalCall.asm
    unit/fsimcode/AiOriginalAircraft.h unit/fsimcode/AiOriginalSky.h)
  foreach(part IN LISTS fsimcode_parts)
    foreach(file IN LISTS fsimcode_${part})
      target_sources(reborn_unit_tests PRIVATE unit/fsimcode/${file}OriginalTests.cpp)
    endforeach()
  endforeach()
  if(REBORN_GAME_DIR)
    set_source_files_properties(unit/fsimcode/OriginalImage.cpp PROPERTIES
      COMPILE_DEFINITIONS "REBORN_GAME_DIR_STRING=\"${REBORN_GAME_DIR}\"")
  endif()
endif()
# The game's own libraries, pictures and fonts, read from the game folder when REBORN_GAME_DIR names it (the cases pass with a
# message without it).
if(REBORN_GAME_DIR)
  set_source_files_properties(unit/data/LibraryGameTests.cpp unit/data/PictureGameTests.cpp unit/data/FontGameTests.cpp
    unit/data/MissionGameTests.cpp unit/data/MapGameTests.cpp unit/sim/GroundGameTests.cpp unit/sim/WorldGameTests.cpp
    unit/editor/MissionDocumentTests.cpp unit/editor/FlightRulesTests.cpp unit/data/EditorTablesTests.cpp
    unit/data/TechTextsTests.cpp unit/menu/EncyclopediaTests.cpp unit/editor/MissionRulesTests.cpp
    unit/sim/HitsGameTests.cpp unit/sim/JoystickGameTests.cpp
    unit/data/PictureDataGameTests.cpp unit/data/GroundUnitTypesGameTests.cpp unit/data/WeaponTablesGameTests.cpp
    unit/scene/ReferenceFramesGameTests.cpp
    unit/scene/OverlayFramesGameTests.cpp unit/render/WorldDrawGameTests.cpp unit/scene/GlyphTraceGameTests.cpp
    unit/scene/GroundMeshesGameTests.cpp unit/scene/OutsideLookGameTests.cpp unit/audio/SoundGameTests.cpp
    unit/net/SessionGameTests.cpp unit/net/NonsenseGameTests.cpp
    PROPERTIES
    COMPILE_DEFINITIONS "REBORN_GAME_DIR_STRING=\"${REBORN_GAME_DIR}\"")
endif()
# The game's tracks are also compared with the reference traces when REBORN_TRACES_DIR names their folder.
if(REBORN_TRACES_DIR)
  set_property(SOURCE unit/data/MissionGameTests.cpp unit/data/DebriefingSummaryGameTests.cpp unit/sim/GroundGameTests.cpp unit/sim/HitsGameTests.cpp
    unit/scene/ReferenceFramesGameTests.cpp unit/scene/OverlayFramesGameTests.cpp unit/render/WorldDrawGameTests.cpp unit/scene/GroundMeshesGameTests.cpp
    APPEND PROPERTY
    COMPILE_DEFINITIONS "REBORN_TRACES_DIR_STRING=\"${REBORN_TRACES_DIR}\"")
endif()
target_link_libraries(reborn_unit_tests PRIVATE reborn::core reborn::data reborn::sim reborn::net reborn::scene reborn::audio reborn::menu reborn::ui reborn::editor reborn::render_classic reborn::doctest)
# The modern renderer's parts without GL (its camera, the bands' slices, the smooth motion, the overlay's layout, its
# meshes, its objects' poses; with the game every model built and the levels of detail against classic flat's at the
# reference frames), on every platform.
target_sources(reborn_unit_tests PRIVATE unit/render/ModernCameraTests.cpp unit/render/SmoothMotionTests.cpp
  unit/render/OverlayLayoutTests.cpp unit/render/ModernObjectsTests.cpp unit/render/ModernObjectsGameTests.cpp
  unit/render/StarsTests.cpp unit/render/PictureFadeTests.cpp unit/render/GroundCellsTests.cpp
  unit/render/PackedCornersTests.cpp unit/render/HillReliefTests.cpp unit/render/SeaLookTests.cpp
  unit/render/SmokeLookTests.cpp unit/render/FlameLookTests.cpp unit/render/CloudLookTests.cpp
  unit/render/ShadowGroundTests.cpp unit/render/PictureTilesTests.cpp)
target_link_libraries(reborn_unit_tests PRIVATE reborn::render_modern)
if(REBORN_GAME_DIR)
  set_property(SOURCE unit/render/ModernObjectsGameTests.cpp APPEND PROPERTY
    COMPILE_DEFINITIONS "REBORN_GAME_DIR_STRING=\"${REBORN_GAME_DIR}\"")
endif()
if(REBORN_TRACES_DIR)
  set_property(SOURCE unit/render/ModernObjectsGameTests.cpp APPEND PROPERTY
    COMPILE_DEFINITIONS "REBORN_TRACES_DIR_STRING=\"${REBORN_TRACES_DIR}\"")
endif()
# The Symbian player's portable part (tools/symbian/player/, player.md): its keyboard, its controls' picture and whole
# flights flown by a script of the phone's fingers and keys.
set(player ${PROJECT_SOURCE_DIR}/tools/symbian/player)
target_sources(reborn_unit_tests PRIVATE unit/player/PlayerKeysTests.cpp unit/player/HandScriptTests.cpp unit/player/TouchLayerTests.cpp
  unit/player/PlayerFlightGameTests.cpp unit/player/PlayerMenuGameTests.cpp unit/player/Phone.h
  ${player}/PlayerRun.cpp ${player}/PlayerMenu.cpp ${player}/ModelBook.cpp ${player}/PlayerControls.cpp
  ${player}/PlayerKeys.cpp ${player}/HandScript.cpp ${player}/TouchLayer.cpp ${player}/LiveScene.cpp
  ${player}/ModernFlight.cpp ${player}/PlayerSound.cpp
  ${PROJECT_SOURCE_DIR}/tools/symbian/shared/FlightIo.cpp ${PROJECT_SOURCE_DIR}/src/app/VirtualJoystick.cpp)
target_include_directories(reborn_unit_tests PRIVATE ${player} ${PROJECT_SOURCE_DIR}/tools/symbian/shared)
target_link_libraries(reborn_unit_tests PRIVATE reborn::render_touch reborn::audio)
set_property(SOURCE ${player}/PlayerRun.cpp ${player}/PlayerMenu.cpp APPEND PROPERTY COMPILE_DEFINITIONS "REBORN_VERSION=\"${PROJECT_VERSION}\"")
if(REBORN_GAME_DIR)
  set_property(SOURCE unit/player/PlayerFlightGameTests.cpp unit/player/PlayerMenuGameTests.cpp APPEND PROPERTY
    COMPILE_DEFINITIONS "REBORN_GAME_DIR_STRING=\"${REBORN_GAME_DIR}\"")
endif()
reborn_compile_options(reborn_unit_tests)
# Without RTTI, as the portable libraries are built: a test class derived from one of theirs (sim's SimObject, Event)
# needs the base's type information, which GCC and Clang give only where the base's own code is built with RTTI.
target_compile_options(reborn_unit_tests PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:$<IF:$<CXX_COMPILER_ID:MSVC>,/GR-,-fno-rtti>>")
# In parts at the same time, a ctest each, started before the short tests (COST): `unit-tracks-<n>`, the game's tracks
# played to their end, a quarter each; on Windows x86 `unit-original-<part>`, the original's routines (the files' lists
# above); `unit` all the rest. `unit-parts` checks that no case is left out.
set(unit_track_parts 4) # unit/sim/WorldGameTests.cpp kTrackParts
set(unit_rest "--test-case-exclude=*tracks played to their end*")
if(fsimcode_parts)
  list(APPEND unit_rest "--source-file-exclude=*fsimcode*")
endif()
add_test(NAME unit COMMAND reborn_unit_tests ${unit_rest})
set(unit_parts unit)
list(JOIN unit_rest "@" unit_filters)
foreach(part RANGE 1 ${unit_track_parts})
  set(filter "--test-case=*tracks played to their end*part ${part} of ${unit_track_parts}")
  add_test(NAME unit-tracks-${part} COMMAND reborn_unit_tests ${filter})
  list(APPEND unit_parts unit-tracks-${part})
  string(APPEND unit_filters "|${filter}")
endforeach()
foreach(part IN LISTS fsimcode_parts)
  list(TRANSFORM fsimcode_${part} REPLACE "^(.+)$" "*fsimcode?\\1OriginalTests.cpp" OUTPUT_VARIABLE files)
  list(JOIN files "," files)
  add_test(NAME unit-original-${part} COMMAND reborn_unit_tests "--source-file=${files}")
  list(APPEND unit_parts unit-original-${part})
  string(APPEND unit_filters "|--source-file=${files}")
endforeach()
set_tests_properties(${unit_parts} PROPERTIES COST 1000 TIMEOUT 900)
add_test(NAME unit-parts COMMAND ${CMAKE_COMMAND} "-DTESTS=$<TARGET_FILE:reborn_unit_tests>"
  "-DPARTS=${unit_filters}" -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/UnitParts.cmake)

# The platform's UDP socket with the network game's transport over it, on this computer alone.
if(REBORN_BUILD_APP)
  add_executable(reborn_net_tests unit/Main.cpp net/SocketTests.cpp
    # The menu's search for games, by the application's own sources (network.md "Finding a game").
    net/GameFinderTests.cpp ${PROJECT_SOURCE_DIR}/src/app/GameFinder.cpp ${PROJECT_SOURCE_DIR}/src/app/NetSocket.cpp)
  target_include_directories(reborn_net_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/src)
  target_link_libraries(reborn_net_tests PRIVATE reborn::menu reborn::net reborn::platform reborn::doctest)
  reborn_compile_options(reborn_net_tests)
  add_test(NAME net-socket COMMAND reborn_net_tests)
  set_tests_properties(net-socket PROPERTIES TIMEOUT 60)
endif()

# tools/trace-diff on traces and noise lists written by reborn_trace_samples (the fixture), each case with its exit code
# and the line it must print (tools/ExpectExit.cmake; .claude/docs/trace.md "trace-diff").
if(TARGET trace-diff)
  add_executable(reborn_trace_samples tools/TraceSamples.cpp)
  target_include_directories(reborn_trace_samples PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(reborn_trace_samples PRIVATE reborn::data)
  reborn_compile_options(reborn_trace_samples)
  set(traces ${CMAKE_CURRENT_BINARY_DIR}/traces)
  add_test(NAME trace-samples COMMAND reborn_trace_samples ${traces})
  set_tests_properties(trace-samples PROPERTIES FIXTURES_SETUP trace-samples)

  # trace_diff_test(<name> <exit code> <regex of the output> <argument>...): the arguments' files in the samples' folder.
  function(trace_diff_test name exit output)
    list(JOIN ARGN "|" arguments)
    add_test(NAME trace-diff-${name}
      COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:trace-diff> "-DARGS=${arguments}" -DEXIT=${exit}
        "-DOUTPUT=${output}" -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/ExpectExit.cmake
      WORKING_DIRECTORY ${traces})
    set_tests_properties(trace-diff-${name} PROPERTIES FIXTURES_REQUIRED trace-samples)
  endfunction()

  # The same with a trace from the standard input, as a flight's comes through a pipe: trace_diff_input_test(<name>
  # <the input's file> <exit code> <regex> <argument>...). Not on Android: device-run gives its programs no input.
  function(trace_diff_input_test name input exit output)
    if(ANDROID)
      return()
    endif()
    list(JOIN ARGN "|" arguments)
    add_test(NAME trace-diff-${name}
      COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:trace-diff> "-DARGS=${arguments}" -DEXIT=${exit}
        "-DOUTPUT=${output}" -DINPUT=${traces}/${input} -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/ExpectExit.cmake
      WORKING_DIRECTORY ${traces})
    set_tests_properties(trace-diff-${name} PROPERTIES FIXTURES_REQUIRED trace-samples)
  endfunction()

  trace_diff_input_test(input-same same.trace 0 "B: -: the recorder.* 10 steps.*The same: 10 steps, 520 values compared"
    a.trace -)
  trace_diff_input_test(input-first a.trace 1 "A: -: .*First difference: step 6, object 1" - field.trace)
  trace_diff_input_test(input-shorter short.trace 1 "A has 10 steps .finished., B 7 steps .finished." a.trace -)
  trace_diff_input_test(input-damaged damaged.trace 3 "-: a block is cut short .at byte [0-9]+." a.trace -)
  trace_diff_input_test(input-damaged-late damaged.trace 3 "-: a block is cut short" --until 2 a.trace -)
  trace_diff_test(input-twice 2 "one trace only from the standard input" - -)
  trace_diff_test(help 0 "Usage: trace-diff" --help)
  trace_diff_test(wrong-option 2 "unknown option --frobnicate" --frobnicate a.trace same.trace)
  trace_diff_test(one-trace 2 "two traces needed" a.trace)
  trace_diff_test(steps-without-dump 2 "--steps needs --dump" --steps 3 a.trace same.trace)
  trace_diff_test(no-file 3 "nosuch.trace: cannot be read" a.trace nosuch.trace)
  trace_diff_test(same 0 "The same: 10 steps, 520 values compared" a.trace same.trace)
  trace_diff_test(field 1
    "First difference: step 6, object 1 .id 11., field position.x: A 1060 .0x00000424., B 1061 .0x00000425."
    a.trace field.trace)
  trace_diff_test(order 1
    "First difference: step 4, A's object 1 .id 11., B's object 1 .id 12., field id: A 11 .0x0000000B., B 12 .*order or members differ"
    a.trace order.trace)
  trace_diff_test(shorter 1 "step 7 .record 7.: only in A. A has 10 steps .finished., B 7 steps .finished." a.trace
    short.trace)
  trace_diff_test(cut-short 1 "only in A. A has 10 steps .finished., B 7 steps .cut short: the game ended the flight."
    a.trace cut.trace)
  trace_diff_test(extra-object 1 "step 8, the object lists: A 3 objects, B 4 objects. only in B: object 3 .id 99."
    a.trace extra.trace)
  trace_diff_test(head 1
    "property mode: A 'FM15', B 'FM11'.*scripted control 1: A step 16: stick.x = -200, B step 16: stick.x = -201.*field damage of another type: A i8 .1 bytes., B i16 .2 bytes.*3 differences"
    --max 5 a.trace head.trace)
  trace_diff_test(no-heads 1 "First difference: .*field damage of another type: A i8.*They differ .1 difference named"
    --max 5 --no-heads a.trace head.trace)
  trace_diff_test(no-heads-same 0 "The same: 10 steps.*the heads' properties and controls not compared" --no-heads
    a.trace same.trace)
  trace_diff_test(max 1 "They differ .3 differences" --max 3 a.trace order.trace)
  trace_diff_test(until 0 "The same: 6 steps.*the steps from 6 on not compared" --until 6 a.trace field.trace)
  trace_diff_test(until-not-enough 1 "First difference: step 6" --until 7 a.trace field.trace)
  trace_diff_test(until-shorter 0 "The same: 7 steps.*from 7 on not compared" --until 7 a.trace short.trace)
  trace_diff_test(until-bad 2 "--until needs a step number" --until x a.trace field.trace)
  trace_diff_test(newer 0 "Note: the step field wind only in B.*Note: the object field ammo only in B.*The same: 10 steps"
    a.trace newer.trace)
  trace_diff_test(version 3 "version.trace: a trace of version 2. this program reads version 1" a.trace version.trace)
  trace_diff_test(damaged 3 "damaged.trace: a block is cut short .at byte [0-9]+." damaged.trace a.trace)
  trace_diff_test(noise-field 0 "The same: 10 steps.*the noise left out 30 values" --noise noise-field.txt a.trace
    field.trace)
  trace_diff_test(noise-order 0 "The same: 10 steps.*12 objects" --noise noise-order.txt a.trace order.trace)
  trace_diff_test(noise-not-enough 1 "First difference: step 4" --noise noise-field.txt a.trace order.trace)
  trace_diff_test(noise-bad 3 "noise-bad.txt:1: a word that is not field, where, steps or within" --noise noise-bad.txt a.trace
    field.trace)
  trace_diff_test(noise-unknown 3 "noise-unknown.txt:2: no field positon.y in either trace" --noise noise-unknown.txt
    a.trace field.trace)
  trace_diff_test(dump-head 0 "note.newer = a later writer.*Object fields: id u32, kind u16, side u8, ammo u16.*extra.blob .3.*Steps: .*10 steps .0..9., finished"
    --dump newer.trace)
  trace_diff_test(dump-step 0
    "step 6: split=0 random.sim=86415 clock=3749 ticks=17293822569102704646.*object 0: id=10.*  object 1: id=11 kind=101 side=1 flags=2147483649 position.x=1060 .* fuel=999 mass=18001.125"
    --dump a.trace --steps 6)
  trace_diff_test(dump-cut 0 "Steps: .*7 steps .0..6., cut short: the game ended the flight" --dump cut.trace)

  # M2's gate: the reference flights, each recorded twice by the original, the same under trace-diff and the flight's
  # noise list (verification.md "The reference flights"); M6a's, M6c's and M6b's references the same way ("M6a's
  # references", "M6c's references", "M6b's references"). Local material in REBORN_TRACES_DIR, never committed; without
  # the folder each test is reported as skipped.
  foreach(flight AIR1 SWEEP1 T_FTOFF_CLIMB T_FREEF_TURNS
      AIR6 KVOTCHUR AEROS_D SHOW_96 SHIP1 GATTACK4 AIR6_ROUTE KVOTCHUR_TURNS
      AIR6_LANDING SHIP1_LIVE
      CAS_1 CAS_2 CAS_3 GATTACK1 GATTACK2 GATTACK3 PINPOINT AIR6_NAV CAS_1_LIVE PINPOINT_LIVE
      ROCKETS ROCKETS_LIVE T_S300 SWEEP3 OUCH T_DSHIP PGM_1 T_A2A SWEEP1_LIVE
      S_LEAD_LIVE SWEEP4_LIVE)
    add_test(NAME reference-${flight}
      COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:trace-diff> "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/ReferencePair.cmake)
    set_tests_properties(reference-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Reference skipped:")
  endforeach()
endif()

# tools/frame-diff on frames, masks and manifests written by reborn_frame_samples (the fixture), each case with its exit
# code and the line it must print (tools/ExpectExit.cmake; .claude/docs/frames.md "frame-diff").
if(TARGET frame-diff)
  add_executable(reborn_frame_samples tools/FrameSamples.cpp)
  target_include_directories(reborn_frame_samples PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_link_libraries(reborn_frame_samples PRIVATE reborn::data)
  reborn_compile_options(reborn_frame_samples)
  set(frames ${CMAKE_CURRENT_BINARY_DIR}/frames)
  add_test(NAME frame-samples COMMAND reborn_frame_samples ${frames})
  set_tests_properties(frame-samples PROPERTIES FIXTURES_SETUP frame-samples)

  # frame_diff_test(<name> <exit code> <regex of the output> <argument>...): the arguments' files in the samples' folder.
  function(frame_diff_test name exit output)
    list(JOIN ARGN "|" arguments)
    add_test(NAME frame-diff-${name}
      COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:frame-diff> "-DARGS=${arguments}" -DEXIT=${exit}
        "-DOUTPUT=${output}" -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/ExpectExit.cmake
      WORKING_DIRECTORY ${frames})
    set_tests_properties(frame-diff-${name} PROPERTIES FIXTURES_REQUIRED frame-samples TIMEOUT 60)
  endfunction()

  frame_diff_test(help 0 "Usage: frame-diff" --help)
  frame_diff_test(wrong-option 2 "unknown option --frobnicate" --frobnicate a.bmp same.bmp)
  frame_diff_test(one-frame 2 "two frames needed" a.bmp)
  frame_diff_test(items-without-dump 2 "--items and --export-world need --dump" --items 3 a.bmp same.bmp)
  frame_diff_test(bad-rect 2 "--rect needs <left>,<top>,<right>,<bottom>" --rect 1,2,3 a.bmp same.bmp)
  frame_diff_test(bad-only 2 "--only needs frame, world, palette, inputs or items" --only pixels a.bmp same.bmp)
  frame_diff_test(picture-manifest 2 "--picture needs two frames" --manifest --picture d.bmp a.txt b-same.txt)
  frame_diff_test(no-file 3 "nosuch.bmp: cannot be read" a.bmp nosuch.bmp)
  frame_diff_test(same 0 "Frame: 3072 pixels compared, 0 differ.*World: 3072 pixels compared, 0 differ.*The same: 256 colours, 14 inputs, 6 primitives"
    a.bmp same.bmp)
  frame_diff_test(pixel 1 "Frame: 3072 pixels compared, 1 differ .the first at 20,7: A 131, B 132.*They differ" a.bmp
    pixel.bmp)
  frame_diff_test(allow 0 "1 differ .the first at 20,7: A 131, B 132., 1 allowed.*The same" --allow 1 a.bmp pixel.bmp)
  frame_diff_test(world 1 "World: 3072 pixels compared, 1 differ .the first at 3,3: A 34, B 35." a.bmp world.bmp)
  frame_diff_test(only-world 0 "World: 3072 pixels compared, 0 differ.*The same" --only world a.bmp pixel.bmp)
  frame_diff_test(noise 0
    "Frame: 3071 pixels compared, 0 differ.*1 the pair's noise.*The same.*the pair's noise left out 1 colours, 1 inputs, 0 primitives and 1 values"
    --pair pair.bmp a.bmp noisy.bmp)
  frame_diff_test(noise-not-enough 1 "Frame: 3071 pixels compared, 1 differ .the first at 20,7" --pair pair.bmp a.bmp
    pixel.bmp)
  frame_diff_test(pair-size 3 "size.bmp: 32 x 48, A 64 x 48: not A's pair" --pair size.bmp a.bmp same.bmp)
  frame_diff_test(overlay 1 "Frame: 3072 pixels compared, 512 differ" a.bmp overlay.bmp)
  frame_diff_test(view 0 "Frame: 2560 pixels compared, 0 differ. 512 left out by the mask.*The same" --view a.bmp
    overlay.bmp)
  frame_diff_test(rect 0 "Frame: 2560 pixels compared, 0 differ.*The same" --rect 0,0,63,39 a.bmp overlay.bmp)
  frame_diff_test(exclude 0 "Frame: 3024 pixels compared, 0 differ. 48 left out by the mask.*The same"
    --exclude 16,4,23,9 a.bmp pixel.bmp)
  frame_diff_test(mask 0 "Frame: 3024 pixels compared, 0 differ. 48 left out by the mask.*The same" --mask mask.bmp
    a.bmp pixel.bmp)
  frame_diff_test(mask-size 3 "mask.bmp: a mask of 64 x 48 for a frame of 32 x 48" --mask mask.bmp size.bmp a.bmp)
  frame_diff_test(mask-not-bmp 3 "a.txt: not a BMP" --mask a.txt a.bmp same.bmp)
  frame_diff_test(corner 1
    "First difference: item 4 .polygon., point 1, field x: A i16 13 .0x000D., B i16 11 .0x000B.*A's item 4: polygon colour=24 fill=1 .*4 points: .x=12 y=-4. .x=13 y=1.*B's item 4: polygon .*.x=11 y=1."
    a.bmp corner.bmp)
  frame_diff_test(missing 1 "First difference: item 2: A line, B pixel.*A's item 2: line colour=22.*B's item 2: pixel colour=23"
    a.bmp missing.bmp)
  frame_diff_test(missing-max 1 "First difference: item 2: A line, B pixel.*the primitives: A 6 items, B 5 items. item 5 only in A.*4 differences" --max 10 a.bmp
    missing.bmp)
  frame_diff_test(colour 1 "First difference: colour 77: A 77, 178, 231, B 77, 242, 231" a.bmp colour.bmp)
  frame_diff_test(input 1 "First difference: input camera.position.x: A -123456 .0xFFFE1DC0., B -123457 .0xFFFE1DBF."
    a.bmp input.bmp)
  frame_diff_test(size 1 "First difference: the size: A 64 x 48, B 32 x 48" a.bmp size.bmp)
  frame_diff_test(newer 0
    "Note: the input extra.blob only in B.*Note: the field shade of polygon only in B.*Note: the point field z of polygon only in B.*The same"
    a.bmp newer.bmp)
  frame_diff_test(version 3 "version.bmp: a frame of version 2. this program reads version 1" a.bmp version.bmp)
  frame_diff_test(damaged 3 "damaged.bmp: a block is cut short .at byte [0-9]+." damaged.bmp a.bmp)
  frame_diff_test(plain 3 "plain.bmp: a plain BMP, not a frame" a.bmp plain.bmp)
  frame_diff_test(picture 1 "Wrote difference.bmp.*They differ" --picture difference.bmp a.bmp pixel.bmp)
  frame_diff_test(dump 0
    "format version 1, 64 x 48.*flight.file = AIR1.TRK.*step u32 = 80.*The world's frame: yes.*Primitives: 6, of 3 kinds.*polygon: colour u8, fill u8, pattern u32.*points: x i16, y i16"
    --dump a.bmp)
  frame_diff_test(dump-items 0 "item 2: line colour=22. 2 points: .x=6 y=-2. .x=7 y=3..item 3: pixel colour=23 x=3 y=6"
    --dump a.bmp --items 2-3)
  frame_diff_test(dump-export 0 "Wrote world-out.bmp" --dump a.bmp --export-world world-out.bmp)
  frame_diff_test(manifest-same 0 "Frame step 80:.*Frame step 80 .outside.:.*2 frames compared, 0 differ" --manifest
    a.txt b-same.txt)
  frame_diff_test(manifest-differ 1
    "Frame step 80:.*1 differ .the first at 20,7.*Frame step 80 .outside.:.*The same.*frame step 160 only in B.*2 frames compared, 1 differs"
    --manifest a.txt b-differ.txt)
  frame_diff_test(manifest-missing 1 "Only in A: .*a-outside.bmp.*1 frame compared, 1 differs" --manifest a.txt
    b-missing.txt)
  frame_diff_test(manifest-noise 0 "Note: not in A's pair.*2 frames compared, 0 differ" --manifest --pair pair.txt a.txt
    b-noisy.txt)
  frame_diff_test(manifest-bad 3 "bad.txt:1: a word that is not step, view, file, random, refreshed, pictures or time" --manifest bad.txt a.txt)
  # --rgb: a frame against an RGB picture (the modern renderer's), the share of the pixels whose colours agree.
  frame_diff_test(rgb-same 0 "Colours .world.: 3072 pixels compared, 3072 agree .100.00%.; 0 left out.*The same: 100.00% agree, at least 100.00% wanted"
    --rgb a.bmp rgb-same.bmp)
  frame_diff_test(rgb-pixels 1 "3072 pixels compared, 3070 agree .99.93%., the first that does not at 20,7: A .*They differ: 99.93% agree"
    --rgb a.bmp rgb-pixels.bmp)
  frame_diff_test(rgb-view 1 "2560 pixels compared, 2559 agree .99.96%., the first that does not at 20,7.*512 left out by the mask"
    --rgb --view a.bmp rgb-pixels.bmp)
  frame_diff_test(rgb-agree 0 "The same: 99.93% agree, at least 99.90% wanted" --rgb --agree 99.9 a.bmp rgb-pixels.bmp)
  frame_diff_test(rgb-frame 0 "Colours .frame.: 3072 pixels compared, 3072 agree" --rgb --only frame a.bmp rgb-frame.bmp)
  frame_diff_test(rgb-picture 1 "Wrote rgb-difference.bmp.*They differ" --rgb --picture rgb-difference.bmp a.bmp
    rgb-pixels.bmp)
  frame_diff_test(rgb-not-rgb 3 "same.bmp: not an uncompressed BMP of 24 or 32 bits" --rgb a.bmp same.bmp)
  frame_diff_test(rgb-pair 2 "--rgb compares colours: no --pair, --allow or --max" --rgb --pair pair.bmp a.bmp
    rgb-same.bmp)
  frame_diff_test(rgb-only 2 "--rgb takes --only frame or --only world" --rgb --only frame,world a.bmp rgb-same.bmp)
  frame_diff_test(agree-without-rgb 2 "--agree needs --rgb" --agree 50 a.bmp same.bmp)
  frame_diff_test(rgb-overlay 0 "Colours .overlay.: [0-9]+ pixels compared, [0-9]+ agree .100.00%." --rgb --overlay
    a.bmp rgb-frame.bmp)
  frame_diff_test(rgb-overlay-world 1 "Colours .overlay.: .*They differ" --rgb --overlay a.bmp rgb-same.bmp)
  frame_diff_test(rgb-overlay-only 2 "--overlay needs --rgb and takes no --only" --rgb --overlay --only frame a.bmp
    rgb-frame.bmp)
  frame_diff_test(rgb-bad-agree 2 "--agree needs a share from 0 to 100" --rgb --agree 100.5 a.bmp rgb-same.bmp)
  frame_diff_test(rgb-manifest 0
    "Frame step 80:.*100.00%.*Frame step 80 .outside.:.*99.96%.*picture step 160 only in B.*2 pictures compared, the lowest share 99.96% .step 80 .outside.., on average 99.98%; 0 below 99.95%"
    --rgb --manifest --view --agree 99.95 a.txt rgb.txt)
  frame_diff_test(rgb-manifest-below 1 "2 pictures compared, the lowest share 99.96%.*1 below 99.97%" --rgb --manifest --view
    --agree 99.97 a.txt rgb.txt)
  # --overlay-is, --overlay-not: only the pictures whose overlay has that number of pixels, or another.
  frame_diff_test(rgb-overlay-is 0
    "Left out: its overlay has 513 pixels.*1 picture left out by the overlay's pixels.*1 picture compared, the lowest share 100.00% .step 80."
    --rgb --manifest --overlay --overlay-is 512 overlays.txt rgb-overlays.txt)
  frame_diff_test(rgb-overlay-not 1
    "Left out: its overlay has 512 pixels.*1 picture left out by the overlay's pixels.*1 picture compared, the lowest share 99.80% .step 160."
    --rgb --manifest --overlay --overlay-not 512 overlays.txt rgb-overlays.txt)
  frame_diff_test(rgb-overlay-none 0 "2 pictures left out by the overlay's pixels.*0 pictures compared" --rgb --manifest
    --overlay --overlay-is 7 overlays.txt rgb-overlays.txt)
  frame_diff_test(rgb-overlay-is-options 2 "--overlay-is and --overlay-not need --overlay and --manifest, one of the two"
    --rgb --manifest --overlay-is 512 overlays.txt rgb-overlays.txt)
  frame_diff_test(rgb-overlay-is-number 2 "--overlay-not needs a number of pixels" --rgb --manifest --overlay
    --overlay-not some overlays.txt rgb-overlays.txt)
  # --rgb-both: two RGB pictures (the modern renderer's of two contexts), every pixel, colours within --within.
  frame_diff_test(rgb-both-same 0 "3072 pixels compared, 3072 agree .100.00%., the largest difference 0.*The same"
    --rgb-both rgb-same.bmp rgb-same.bmp)
  frame_diff_test(rgb-both-pixels 1 "3072 pixels compared, 3070 agree .99.93%., the largest difference 64, the first beyond at 20,7.*They differ"
    --rgb-both rgb-same.bmp rgb-pixels.bmp)
  frame_diff_test(rgb-both-within 0 "Colours .within 64.: 3072 pixels compared, 3072 agree" --rgb-both --within 64
    rgb-same.bmp rgb-pixels.bmp)
  frame_diff_test(rgb-both-agree 0 "The same: 99.93% agree, at least 99.90% wanted" --rgb-both --agree 99.9
    rgb-same.bmp rgb-pixels.bmp)
  frame_diff_test(rgb-both-manifest 1 "3 pictures compared, the lowest share 99.93% .step 80 .outside.., on average 99.97%; 1 below 100.00%"
    --rgb-both --manifest rgb.txt rgb-both.txt)
  frame_diff_test(rgb-both-frame 3 "a.bmp: not an uncompressed BMP of 24 or 32 bits" --rgb-both a.bmp rgb-same.bmp)
  frame_diff_test(rgb-both-options 2 "--rgb-both compares every pixel: only --manifest, --agree and --within"
    --rgb-both --view rgb-same.bmp rgb-same.bmp)
  frame_diff_test(within-without-rgb-both 2 "--within needs --rgb-both" --rgb --within 2 a.bmp rgb-same.bmp)

  # M4's reference frames, each flight recorded twice by the original: the two runs the same in what they agree on
  # (REBORN_TRACES_DIR's frames/manifest.txt, verification.md "The reference frames"); M6a's, M6c's, M6e's and M6b's
  # the same way.
  # Local material, never committed; without it each test is reported as skipped.
  foreach(flight AIR1 AIR1-outside T_FTOFF_CLIMB T_FTOFF_CLIMB-outside T_FREEF_TURNS T_FREEF_TURNS-outside
      AIR6 AIR6-outside AIR6_ROUTE AIR6_ROUTE-outside KVOTCHUR_TURNS KVOTCHUR_TURNS-outside
      CAS_1 CAS_1-outside GATTACK1 GATTACK1-outside PINPOINT PINPOINT-outside GATTACK4 SHIP1_LIVE-ship
      SHIP1_LIVE-map SHIP1_LIVE-clock S_LEAD_LIVE-outside T_FREEF_TURNS-mirrors T_FTOFF_CLIMB-mirrors
      T_FREEF_TURNS-mirrors-straight AIR1-mirrors-straight CAS_1-mirrors-straight)
    add_test(NAME reference-frames-${flight}
      COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:frame-diff> "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/ReferenceFrames.cmake)
    set_tests_properties(reference-frames-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Reference skipped:"
      TIMEOUT 300)
  endforeach()
endif()

# tools/frame-replay: on the samples' frames whose pictures are what their primitives draw (each case with its exit
# code and the line it must print), then M4 step 3's last check: every reference frame of each flight, both runs,
# drawn again by this program's rasteriser, the same as the original's 3D world inside the view and its final picture
# (frames.md "frame-replay"). Without the game or the reference frames frame-replay-<flight> is reported as skipped.
if(TARGET frame-replay AND TARGET reborn_frame_samples)
  # frame_replay_test(<name> <exit code> <regex of the output> <argument>...): the arguments' files in the samples' folder.
  function(frame_replay_test name exit output)
    list(JOIN ARGN "|" arguments)
    add_test(NAME frame-replay-sample-${name}
      COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:frame-replay> "-DARGS=${arguments}" -DEXIT=${exit}
        "-DOUTPUT=${output}" -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/ExpectExit.cmake
      WORKING_DIRECTORY ${frames})
    set_tests_properties(frame-replay-sample-${name} PROPERTIES FIXTURES_REQUIRED frame-samples TIMEOUT 60)
  endfunction()

  frame_replay_test(help 0 "Usage: frame-replay" --help)
  frame_replay_test(no-frame 2 "a frame or a manifest needed" --world)
  frame_replay_test(wrong-option 2 "unknown option --frobnicate" --frobnicate replay-same.bmp)
  frame_replay_test(no-file 3 "nosuch.bmp: cannot be read" nosuch.bmp)
  frame_replay_test(no-world-items 3 "a.bmp: no 3D world's picture, primitives, world.items" a.bmp)
  frame_replay_test(same 0
    "World .the view 0,0,63,39.: 2560 pixels compared, 0 differ, 0 not drawn.*Final .the whole frame.: 3072 pixels compared, 0 differ, 0 not drawn.*The same.*1 frames replayed, 0 differ"
    replay-same.bmp)
  frame_replay_test(world-only 0 "World .the view 0,0,63,39.: 2560 pixels compared, 0 differ, 0 not drawn.*The same" --world
    replay-overlay.bmp)
  frame_replay_test(pixel 1 "World .the view 0,0,63,39.: 2560 pixels compared, 1 differ .the first at 5,5: the original 61, the replay 60."
    replay-pixel.bmp)
  frame_replay_test(gap 1 "World .the view 0,0,63,39.: 2560 pixels compared, 0 differ, 64 not drawn .the first at 0,39." replay-gap.bmp)
  frame_replay_test(overlay 1 "World .*0 differ, 0 not drawn.*Final .the whole frame.: 3072 pixels compared, 512 differ .the first at 0,40: the original 71, the replay 70."
    replay-overlay.bmp)
  frame_replay_test(unknown-kind 1 "Not drawn: 1 items .the first item 3: frame.clear, which this replay does not draw." replay-unknown.bmp)
  frame_replay_test(pixel-trace 0 "pixel 5,5: item 0 .polygon. 0 -> 50.*pixel 5,5: item 1 .pixel. 50 -> 60" --pixel 5,5 replay-same.bmp)
  frame_replay_test(picture 1 "Wrote replay-difference.bmp" --picture replay-difference.bmp replay-pixel.bmp)
  frame_replay_test(manifest 1 "2 frames replayed, 1 differs" --manifest replay.txt)

  # M6a's frames too, but AIR6's cockpit view: three of its frames have pixels that no replay of one frame's primitives
  # gives (verification.md "M6a's references"); M6c's but CAS_1's and PINPOINT's cockpit views (verification.md "M6c's
  # references").
  foreach(flight AIR1 AIR1-outside T_FTOFF_CLIMB T_FTOFF_CLIMB-outside T_FREEF_TURNS T_FREEF_TURNS-outside
      AIR6-outside AIR6_ROUTE AIR6_ROUTE-outside KVOTCHUR_TURNS KVOTCHUR_TURNS-outside
      CAS_1-outside GATTACK1 GATTACK1-outside PINPOINT-outside)
    add_test(NAME frame-replay-${flight}
      COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:frame-replay> "-DGAME=${REBORN_GAME_DIR}"
        "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight} -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/FrameReplay.cmake)
    set_tests_properties(frame-replay-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Replay skipped:" TIMEOUT 300)
  endforeach()
endif()

# M3's gate: each reference flight run by this program's simulation (reborn-headless --trace, also without the app) and
# compared with the original's recording up to the step tests/tracks/<flight>.txt names (verification.md "The
# simulation's gate"); with the app the same flight by reborn --headless too (app-sim-<flight>: the same runner, the
# app's files and log). Without the game or the references each test is reported as skipped.
# reborn-headless gives its trace to trace-diff through a pipe (no file of up to 1 GB a flight); on Android both run on
# the device by a program of this PC's, which brings files.
set(reborn_sim_trace -DSTREAM=1)
if(ANDROID)
  set(reborn_sim_trace -DDROP=1)
endif()
if(TARGET reborn-headless AND TARGET trace-diff)
  foreach(flight AIR1 SWEEP1 T_FTOFF_CLIMB T_FREEF_TURNS T_FTOFF_CLOCK T_FREEF_CLOCK T_FTOFF_PICTURES
      AIR6 KVOTCHUR AEROS_D SHOW_96 SHIP1 GATTACK4 AIR6_ROUTE KVOTCHUR_TURNS
      AIR6_LANDING SHIP1_LIVE
      CAS_1 CAS_2 CAS_3 GATTACK1 GATTACK2 GATTACK3 PINPOINT AIR6_NAV CAS_1_LIVE PINPOINT_LIVE
      ROCKETS ROCKETS_LIVE T_S300 SWEEP3 OUCH T_DSHIP PGM_1 T_A2A SWEEP1_LIVE
      S_LEAD_LIVE SWEEP4_LIVE)
    add_test(NAME sim-${flight}
      COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn-headless> -DDIFF=$<TARGET_FILE:trace-diff>
        "-DGAME=${REBORN_GAME_DIR}" "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
        -DTRACKS=${CMAKE_CURRENT_SOURCE_DIR}/tracks -DOUT=${CMAKE_CURRENT_BINARY_DIR}/sim ${reborn_sim_trace}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/SimFlight.cmake)
    set_tests_properties(sim-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Simulation skipped:")
    if(REBORN_BUILD_APP)
      add_test(NAME app-sim-${flight}
        COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn> -DDIFF=$<TARGET_FILE:trace-diff>
          "-DGAME=${REBORN_GAME_DIR}" "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
          -DTRACKS=${CMAKE_CURRENT_SOURCE_DIR}/tracks -DOUT=${CMAKE_CURRENT_BINARY_DIR}/app-sim -DDROP=1
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/SimFlight.cmake)
      set_tests_properties(app-sim-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Simulation skipped:")
    endif()
  endforeach()
endif()

# M6g's survey: the game's other tracks (tests/tracks/survey/<flight>.txt, verification.md "M6g's survey"), each run by
# reborn-headless and compared with the original's recording up to the step its file names, as the gate's flights;
# sim- alone (no app-sim-, and not on Symbian: run-flights.sh flies tests/tracks/*.txt, these traces are large).
if(TARGET reborn-headless AND TARGET trace-diff)
  file(GLOB game_tracks CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tracks/survey/*.txt)
  foreach(file IN LISTS game_tracks)
    get_filename_component(flight "${file}" NAME_WE)
    add_test(NAME sim-${flight}
      COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn-headless> -DDIFF=$<TARGET_FILE:trace-diff>
        "-DGAME=${REBORN_GAME_DIR}" "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
        -DTRACKS=${CMAKE_CURRENT_SOURCE_DIR}/tracks/survey -DOUT=${CMAKE_CURRENT_BINARY_DIR}/sim
        ${reborn_sim_trace}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/SimFlight.cmake)
    set_tests_properties(sim-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Simulation skipped:" LABELS survey)
  endforeach()
  # M6g step 9's missions flown live by the original (tests/tracks/live/<flight>.txt, verification.md "M6g's live
  # missions"), the same way, label live.
  file(GLOB live_flights CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tracks/live/*.txt)
  foreach(file IN LISTS live_flights)
    get_filename_component(flight "${file}" NAME_WE)
    add_test(NAME sim-${flight}
      COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn-headless> -DDIFF=$<TARGET_FILE:trace-diff>
        "-DGAME=${REBORN_GAME_DIR}" "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
        -DTRACKS=${CMAKE_CURRENT_SOURCE_DIR}/tracks/live -DOUT=${CMAKE_CURRENT_BINARY_DIR}/sim
        ${reborn_sim_trace}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/SimFlight.cmake)
    set_tests_properties(sim-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Simulation skipped:" LABELS live)
  endforeach()
endif()

# M6g step 10: this program's own flights written as tracks (tests/tracks/own/<flight>.txt: the mission flown with
# --record, its track played) and compared with the original's recording of the same track (verification.md "Record
# and replay"); sim- alone, not on Symbian.
if(TARGET reborn-headless AND TARGET trace-diff)
  file(GLOB own_tracks CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tracks/own/*.txt)
  foreach(file IN LISTS own_tracks)
    get_filename_component(flight "${file}" NAME_WE)
    add_test(NAME sim-${flight}
      COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn-headless> -DDIFF=$<TARGET_FILE:trace-diff>
        "-DGAME=${REBORN_GAME_DIR}" "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
        -DTRACKS=${CMAKE_CURRENT_SOURCE_DIR}/tracks/own -DOUT=${CMAKE_CURRENT_BINARY_DIR}/sim
        ${reborn_sim_trace}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/SimFlight.cmake)
    set_tests_properties(sim-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Simulation skipped:")
  endforeach()
endif()

# A flight flown by a joystick's script, replayed from its trace (sim.md "The joystick", "Tests").
if(TARGET reborn-headless AND TARGET trace-diff)
  add_test(NAME joystick-flight
    COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn-headless> -DDIFF=$<TARGET_FILE:trace-diff>
      "-DGAME=${REBORN_GAME_DIR}" -DOUT=${CMAKE_CURRENT_BINARY_DIR}/joystick
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/JoystickFlight.cmake)
  set_tests_properties(joystick-flight PROPERTIES SKIP_REGULAR_EXPRESSION "Joystick flight skipped:" TIMEOUT 900)
  # A flight with the original's bugs fixed, recorded and played (corrections.md).
  add_test(NAME corrections-replay
    COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn-headless> -DDIFF=$<TARGET_FILE:trace-diff>
      "-DGAME=${REBORN_GAME_DIR}" -DOUT=${CMAKE_CURRENT_BINARY_DIR}/corrections
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/CorrectedReplay.cmake)
  set_tests_properties(corrections-replay PROPERTIES SKIP_REGULAR_EXPRESSION "Corrected replay skipped:" TIMEOUT 300)
endif()

# The debriefing (debrf.tmp): the same flights with --debriefing against the original's own file, byte for byte
# (debriefing.md "Tests"; a flight the gate did not hold to its end would take -DPART=1: the events before its step).
# Skipped without the files.
if(TARGET reborn-headless)
  add_executable(reborn_debriefing_check tools/DebriefingCheck.cpp)
  target_link_libraries(reborn_debriefing_check PRIVATE reborn::data)
  reborn_compile_options(reborn_debriefing_check)
  foreach(flight AIR1 AIR6 KVOTCHUR AEROS_D SHOW_96 CAS_1 CAS_2 CAS_3 GATTACK1 GATTACK2 GATTACK3 PINPOINT
      T_FTOFF_CLIMB T_FREEF_TURNS T_FREEF_CLOCK T_FTOFF_CLOCK AIR6_ROUTE KVOTCHUR_TURNS AIR6_LANDING AIR6_NAV
      CAS_1_LIVE PINPOINT_LIVE SWEEP1 SHIP1 GATTACK4 SHIP1_LIVE T_A2A)
    add_test(NAME debriefing-${flight}
      COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn-headless> -DCHECK=$<TARGET_FILE:reborn_debriefing_check>
        "-DGAME=${REBORN_GAME_DIR}" "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
        -DTRACKS=${CMAKE_CURRENT_SOURCE_DIR}/tracks -DOUT=${CMAKE_CURRENT_BINARY_DIR}/debriefing
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/DebriefingFlight.cmake)
    set_tests_properties(debriefing-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Debriefing skipped:")
  endforeach()
  # M6g's: the survey's tracks recorded to their end (m6g/debriefings) and the missions flown live (m6g-live/debriefings),
  # each held whole by its sim- test; the others are reported as skipped (no file).
  foreach(set survey live)
    set(folder m6g/debriefings)
    if(set STREQUAL "live")
      set(folder m6g-live/debriefings)
    endif()
    file(GLOB set_flights CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tracks/${set}/*.txt)
    foreach(file IN LISTS set_flights)
      get_filename_component(flight "${file}" NAME_WE)
      add_test(NAME debriefing-${flight}
        COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn-headless> -DCHECK=$<TARGET_FILE:reborn_debriefing_check>
          "-DGAME=${REBORN_GAME_DIR}" "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight} -DDEBRIEFINGS=${folder}
          -DTRACKS=${CMAKE_CURRENT_SOURCE_DIR}/tracks/${set} -DOUT=${CMAKE_CURRENT_BINARY_DIR}/debriefing
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/DebriefingFlight.cmake)
      set_tests_properties(debriefing-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Debriefing skipped:" LABELS ${set})
    endforeach()
  endforeach()
endif()

# M4's pictures: each reference flight flown by reborn-headless (also without the app), the classic renderer's
# pictures written at the recorded frames' steps (--pictures) and compared with the original's by frame-diff, at most
# tests/frames/<flight>.txt's pixels differing beyond the two recordings' noise (verification.md "The pictures'
# ratchet"); with the app the same by reborn --headless (app-frame-<flight>). Each build's frames go to
# frames/<config>/<flight>, compared across builds by tools/compare-pictures.sh (verification.md "Determinism across
# builds"). Without the game or the reference frames each test is reported as skipped. M6a's live flights' frames
# (AIR6_ROUTE, KVOTCHUR_TURNS and their outside views) have frame-* and app-frame-* from M6a step 1, their modern-* with
# M6a step 9; AIR6's and its outside view's from M6c step 3, its player's navigation (verification.md "M6a's
# references"). M6c's (CAS_1, GATTACK1, PINPOINT and their outside views) from M6c step 9 (what their files
# say, tools/FramesUntil.cmake; verification.md "M6c's references"). M6e step 7's views (GATTACK4 in its own views,
# SHIP1_LIVE-ship in F8) from their recording, step 8's (SHIP1_LIVE-map in the map F10, SHIP1_LIVE-clock in the clock
# F11) from theirs; M6b step 10's (S_LEAD_LIVE-outside, the wingmen's radio) from its; M6e step 11's (the rear-view
# mirrors on: T_FREEF_TURNS-mirrors and T_FTOFF_CLIMB-mirrors panned to them, the -straight ones looking ahead) from
# theirs.
if(TARGET frame-diff)
  foreach(flight AIR1 AIR1-outside T_FTOFF_CLIMB T_FTOFF_CLIMB-outside T_FREEF_TURNS T_FREEF_TURNS-outside
      AIR6_ROUTE AIR6_ROUTE-outside KVOTCHUR_TURNS KVOTCHUR_TURNS-outside AIR6 AIR6-outside
      CAS_1 CAS_1-outside GATTACK1 GATTACK1-outside PINPOINT PINPOINT-outside GATTACK4 SHIP1_LIVE-ship
      SHIP1_LIVE-map SHIP1_LIVE-clock S_LEAD_LIVE-outside T_FREEF_TURNS-mirrors T_FTOFF_CLIMB-mirrors
      T_FREEF_TURNS-mirrors-straight AIR1-mirrors-straight CAS_1-mirrors-straight)
    if(TARGET reborn-headless)
      add_test(NAME frame-${flight}
        COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn-headless> -DDIFF=$<TARGET_FILE:frame-diff>
          "-DGAME=${REBORN_GAME_DIR}" "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
          -DFRAMES=${CMAKE_CURRENT_SOURCE_DIR}/frames -DOUT=${CMAKE_CURRENT_BINARY_DIR}/frames/$<CONFIG>
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/FrameFlight.cmake)
      set_tests_properties(frame-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Pictures skipped:" TIMEOUT 600)
    endif()
    if(REBORN_BUILD_APP)
      add_test(NAME app-frame-${flight}
        COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn> -DDIFF=$<TARGET_FILE:frame-diff>
          "-DGAME=${REBORN_GAME_DIR}" "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
          -DFRAMES=${CMAKE_CURRENT_SOURCE_DIR}/frames -DOUT=${CMAKE_CURRENT_BINARY_DIR}/app-frames/$<CONFIG>
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/FrameFlight.cmake)
      set_tests_properties(app-frame-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Pictures skipped:" TIMEOUT 600)
    endif()
    if(REBORN_BUILD_APP AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/modern/${flight}.txt)
      # M5's modern picture against classic flat at the same steps (verification.md "The modern picture against
      # classic flat"): the lowest share of the view's pixels agreeing not below tests/modern/<flight>.txt's.
      add_test(NAME modern-agree-${flight}
        COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn> -DDIFF=$<TARGET_FILE:frame-diff>
          "-DGAME=${REBORN_GAME_DIR}" "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
          -DFRAMES=${CMAKE_CURRENT_SOURCE_DIR}/frames -DMODERN=${CMAKE_CURRENT_SOURCE_DIR}/modern
          -DOUT=${CMAKE_CURRENT_BINARY_DIR}/modern-pictures/$<CONFIG>
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/ModernAgree.cmake)
      set_tests_properties(modern-agree-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Modern pictures skipped:"
        TIMEOUT 600)
      # The same with the depth packed with the stencil, 24 bits, as the drivers that have the two only together draw
      # it (and nearer to the player's window): no picture may depend on the depth's bits.
      add_test(NAME modern-agree-depth24-${flight}
        COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn> -DDIFF=$<TARGET_FILE:frame-diff>
          "-DGAME=${REBORN_GAME_DIR}" "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
          -DFRAMES=${CMAKE_CURRENT_SOURCE_DIR}/frames -DMODERN=${CMAKE_CURRENT_SOURCE_DIR}/modern
          -DOUT=${CMAKE_CURRENT_BINARY_DIR}/modern-pictures-depth24/$<CONFIG> -DPACKED_DEPTH=ON
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/ModernAgree.cmake)
      set_tests_properties(modern-agree-depth24-${flight} PROPERTIES
        SKIP_REGULAR_EXPRESSION "Modern pictures skipped:" TIMEOUT 600)
      # The same steps' modern pictures in OpenGL ES 2.0 against desktop GL 3.3 core (verification.md "The modern
      # picture in OpenGL ES 2.0"): the feature set kept.
      add_test(NAME modern-es2-${flight}
        COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn> -DDIFF=$<TARGET_FILE:frame-diff>
          "-DGAME=${REBORN_GAME_DIR}" "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
          -DFRAMES=${CMAKE_CURRENT_SOURCE_DIR}/frames -DOUT=${CMAKE_CURRENT_BINARY_DIR}/modern-es2/$<CONFIG>
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/ModernEs2.cmake)
      set_tests_properties(modern-es2-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Modern ES 2.0 pictures skipped:"
        TIMEOUT 600)
    endif()
    if(REBORN_BUILD_APP AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/smooth/${flight}.txt)
      # M6f's classic smooth pictures at the same steps (render-classic.md "Tests"): the same in two runs, in OpenGL
      # ES 2.0 as in GL 3.3 within tests/smooth/<flight>.txt's bounds, none empty, the 8-bit frames shown as they are,
      # the classic frames beside them unchanged.
      add_test(NAME smooth-${flight}
        COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn> -DDIFF=$<TARGET_FILE:frame-diff>
          "-DGAME=${REBORN_GAME_DIR}" "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
          -DFRAMES=${CMAKE_CURRENT_SOURCE_DIR}/frames -DSMOOTH=${CMAKE_CURRENT_SOURCE_DIR}/smooth
          -DOUT=${CMAKE_CURRENT_BINARY_DIR}/smooth-pictures/$<CONFIG>
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/SmoothPictures.cmake)
      set_tests_properties(smooth-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Smooth pictures skipped:"
        TIMEOUT 600)
    endif()
  endforeach()
endif()

# reborn-headless's command line: its usage, a wrong option, the game and one flight needed, a file not found.
if(TARGET reborn-headless)
  add_test(NAME headless-help COMMAND reborn-headless --help)
  set_tests_properties(headless-help PROPERTIES PASS_REGULAR_EXPRESSION "Usage: reborn-headless")
  add_test(NAME headless-wrong-option COMMAND reborn-headless --no-such-option)
  set_tests_properties(headless-wrong-option PROPERTIES PASS_REGULAR_EXPRESSION "unknown option: --no-such-option")
  add_test(NAME headless-no-game COMMAND reborn-headless --play AIR1.TRK)
  set_tests_properties(headless-no-game PROPERTIES PASS_REGULAR_EXPRESSION "a flight needs the game")
  add_test(NAME headless-mission-no-steps COMMAND reborn-headless --game . --mission A.MIS)
  set_tests_properties(headless-mission-no-steps PROPERTIES PASS_REGULAR_EXPRESSION "--mission needs --steps")
  add_test(NAME headless-rates-wrong COMMAND reborn-headless --game . --mission A.MIS --steps 1 --rates 128+64)
  set_tests_properties(headless-rates-wrong PROPERTIES PASS_REGULAR_EXPRESSION "--rates takes 128\\+16")
  add_test(NAME headless-mirrors-wrong COMMAND reborn-headless --game . --mission A.MIS --steps 1 --mirrors sometimes)
  set_tests_properties(headless-mirrors-wrong PROPERTIES PASS_REGULAR_EXPRESSION "--mirrors takes off, game or on")
  add_test(NAME headless-small-pictures-alone COMMAND reborn-headless --game . --mission A.MIS --steps 1 --small-pictures)
  set_tests_properties(headless-small-pictures-alone PROPERTIES PASS_REGULAR_EXPRESSION "--small-pictures goes with --pictures")
  add_test(NAME headless-missing COMMAND reborn-headless --game ${CMAKE_CURRENT_SOURCE_DIR} --play NO_SUCH.TRK)
  set_tests_properties(headless-missing PROPERTIES
    PASS_REGULAR_EXPRESSION "NO_SUCH.TRK: cannot be read in the current folder")
endif()

# The program's command line and the game check: none of these opens a window.
if(REBORN_BUILD_APP)
  add_test(NAME app-help COMMAND reborn --help)
  set_tests_properties(app-help PROPERTIES PASS_REGULAR_EXPRESSION "Usage: reborn")
  add_test(NAME app-version COMMAND reborn --version)
  set_tests_properties(app-version PROPERTIES PASS_REGULAR_EXPRESSION "^Su-27 Flanker Reborn ${PROJECT_VERSION}[\r\n]+$")
  add_test(NAME app-wrong-option COMMAND reborn --no-such-option)
  set_tests_properties(app-wrong-option PROPERTIES WILL_FAIL TRUE)
  # A folder without the game: a clear message, no window, exit 1.
  add_test(NAME app-no-game COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --frames 0)
  set_tests_properties(app-no-game PROPERTIES
    PASS_REGULAR_EXPRESSION "FSIM.LBB: cannot be opened.*SU27.EXE: cannot be opened.*was not found")

  # Nothing to run and, with the dialogs off, nobody to ask; the wrong command line in a run a person sits at.
  add_test(NAME app-nothing COMMAND reborn)
  set_tests_properties(app-nothing PROPERTIES PASS_REGULAR_EXPRESSION "Nothing to run")

  # The data viewer's command line: the game needed, a capture only of the viewer, a capture's file needed.
  # (A user's folder of the tests': the developer's own reborn.ini may name the game.)
  set(no_game_user ${CMAKE_CURRENT_BINARY_DIR}/no-game)
  add_test(NAME app-view-no-game COMMAND reborn --view --user ${no_game_user})
  set_tests_properties(app-view-no-game PROPERTIES PASS_REGULAR_EXPRESSION "--view needs the game")
  add_test(NAME app-capture-no-view COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --capture page.bmp)
  set_tests_properties(app-capture-no-view PROPERTIES PASS_REGULAR_EXPRESSION "--capture needs --view")
  add_test(NAME app-capture-no-file COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --view --capture)
  set_tests_properties(app-capture-no-file PROPERTIES PASS_REGULAR_EXPRESSION "--capture needs a value")

  # A flight's command line: the game and a headless mission's --steps needed; a track's own seed; what only a
  # headless flight takes, what only the window's.
  add_test(NAME app-play-no-game COMMAND reborn --play AIR1.TRK --headless --user ${no_game_user})
  set_tests_properties(app-play-no-game PROPERTIES PASS_REGULAR_EXPRESSION "a flight needs the game")
  add_test(NAME app-window-clock COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --clock-from a.trace)
  set_tests_properties(app-window-clock PROPERTIES PASS_REGULAR_EXPRESSION
    "--clock-from, --irregular-pictures and --pictures need --headless")
  add_test(NAME app-press-headless
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --press H@1)
  set_tests_properties(app-press-headless PROPERTIES PASS_REGULAR_EXPRESSION "--press needs the window")
  add_test(NAME app-press-no-flight COMMAND reborn --press H@1)
  set_tests_properties(app-press-no-flight PROPERTIES PASS_REGULAR_EXPRESSION "need a flight")
  add_test(NAME app-trace-no-flight COMMAND reborn --trace a.trace)
  set_tests_properties(app-trace-no-flight PROPERTIES PASS_REGULAR_EXPRESSION "need a flight")
  add_test(NAME app-debriefing-no-flight COMMAND reborn --debriefing a.tmp)
  set_tests_properties(app-debriefing-no-flight PROPERTIES PASS_REGULAR_EXPRESSION "need a flight")
  # A name the settings would not take either (data::isCallsign).
  add_test(NAME app-callsign-wrong COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --host --callsign A\#B
    --user ${no_game_user})
  set_tests_properties(app-callsign-wrong PROPERTIES PASS_REGULAR_EXPRESSION "--callsign needs a name of 1 to 10")
  add_test(NAME app-mission-no-steps COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless)
  set_tests_properties(app-mission-no-steps PROPERTIES PASS_REGULAR_EXPRESSION "--mission needs --steps")
  add_test(NAME app-play-seed
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --play AIR1.TRK --headless --seed 5)
  set_tests_properties(app-play-seed PROPERTIES PASS_REGULAR_EXPRESSION "need --mission: a track carries its own")
  # A track takes the clock's trace (M6g step 7): the command line passes, and the folder's check refuses the game.
  add_test(NAME app-play-clock
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --play AIR1.TRK --headless --clock-from a.trace)
  set_tests_properties(app-play-clock PROPERTIES PASS_REGULAR_EXPRESSION "was not found in")
  add_test(NAME app-split-range
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --split 8)
  set_tests_properties(app-split-range PROPERTIES PASS_REGULAR_EXPRESSION "--split needs a number from 0 to 7")
  add_test(NAME app-rates-wrong
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --rates 64+64)
  set_tests_properties(app-rates-wrong PROPERTIES PASS_REGULAR_EXPRESSION "--rates takes 128\\+16")
  add_test(NAME app-mirrors-wrong
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --mirrors sometimes)
  set_tests_properties(app-mirrors-wrong PROPERTIES PASS_REGULAR_EXPRESSION "--mirrors takes off, game or on")
  add_test(NAME app-pacing-headless
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --frame-pacing original)
  set_tests_properties(app-pacing-headless PROPERTIES PASS_REGULAR_EXPRESSION "--frame-pacing needs a flight in the window")
  add_test(NAME app-clock-and-split
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --split 0 --clock-from a.trace)
  # Since M6g step 9 the two go together (a live reference's pictures' moments with its forced split): past the line.
  set_tests_properties(app-clock-and-split PROPERTIES PASS_REGULAR_EXPRESSION "was not found in")
  add_test(NAME app-keys-and-controls
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --keys H@8 --controls-from a.trace)
  set_tests_properties(app-keys-and-controls PROPERTIES PASS_REGULAR_EXPRESSION "--keys and --controls-from: one script at a time")
  add_test(NAME app-pictures-no-steps
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --play AIR1.TRK --headless --pictures out)
  set_tests_properties(app-pictures-no-steps PROPERTIES PASS_REGULAR_EXPRESSION "--pictures and --picture-steps go together")
  add_test(NAME app-pictures-no-flight COMMAND reborn --pictures out --picture-steps manifest.txt)
  set_tests_properties(app-pictures-no-flight PROPERTIES PASS_REGULAR_EXPRESSION "--pictures needs a flight")
  add_test(NAME app-view-flight
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --play AIR1.TRK --headless --view cockpit)
  set_tests_properties(app-view-flight PROPERTIES PASS_REGULAR_EXPRESSION "--view with a flight takes outside")

  # The GL layer drawn in a hidden window and read back (render-gl.md "Tests"): desktop GL 3.3, OpenGL ES 2.0 (the
  # driver's ES profile; Mesa's on Linux), and the path without the optional features. Skipped (77) where no window
  # with that context opens (no display, no driver).
  # With the modern renderer's own cases (gl/ModernTests.cpp: its camera, the depth's passes, the bands' slices
  # without a context; the backdrop and the sun drawn and read back with one; the smooth motion on
  # snapshots the tests write is in unit/render/SmoothMotionTests.cpp; gl/ModernOverlayTests.cpp: the 2D overlay;
  # render-modern.md "Tests").
  # gl/SmoothTests.cpp: classic smooth's picture drawn and read back; gl/PictureScaleTests.cpp: the classic pictures
  # scaled into a window (render-classic.md "Tests").
  add_executable(reborn_gl_tests gl/GlTests.cpp gl/GlTestContext.h gl/ModernTests.cpp gl/ModernOverlayTests.cpp
    gl/SmoothTests.cpp gl/PictureScaleTests.cpp gl/EventTests.cpp gl/AudioTests.cpp gl/FileTests.cpp
    gl/TouchPainterTests.cpp gl/UiPainterTests.cpp gl/MapGroundTests.cpp
    # The map's own objects, against the flight's with the game's files (render-map.md "The objects").
    gl/MapObjectsTests.cpp
    # Every object's model as the encyclopedia shows it (encyclopedia.md "The picture").
    gl/ModelPictureTests.cpp ${PROJECT_SOURCE_DIR}/src/app/NoonLight.cpp ${PROJECT_SOURCE_DIR}/src/app/GameModels.cpp
    gl/GamepadTests.cpp
    # The settings written into the user's folder, by the application's own sources (app.md "The settings").
    gl/SettingsTests.cpp ${PROJECT_SOURCE_DIR}/src/app/Settings.cpp ${PROJECT_SOURCE_DIR}/src/app/Files.cpp
    ${PROJECT_SOURCE_DIR}/src/app/Callsign.cpp
    # The missions' folders found and read for the menu's list (menu.md).
    gl/MissionFoldersTests.cpp ${PROJECT_SOURCE_DIR}/src/app/MissionFolders.cpp
    # A file that came from another device kept among the player's (sharing.md "What is kept").
    gl/KeptFilesTests.cpp ${PROJECT_SOURCE_DIR}/src/app/KeptFiles.cpp
    # A file the system gave, and the menu's question about it (sharing.md "Received as a file").
    gl/GivenFilesTests.cpp ${PROJECT_SOURCE_DIR}/src/app/ReceivedFiles.cpp)
  if(REBORN_GAME_DIR)
    set_source_files_properties(gl/MissionFoldersTests.cpp gl/MapObjectsTests.cpp gl/ModelPictureTests.cpp PROPERTIES
      COMPILE_DEFINITIONS "REBORN_GAME_DIR_STRING=\"${REBORN_GAME_DIR}\"")
  endif()
  if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    target_sources(reborn_gl_tests PRIVATE gl/TouchBarTests.mm)
    set_source_files_properties(gl/TouchBarTests.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc;-Wall;-Wextra")
  endif()
  target_include_directories(reborn_gl_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/src)
  target_link_libraries(reborn_gl_tests PRIVATE reborn::render_modern reborn::render_classic reborn::render_touch
    reborn::render_ui reborn::render_map reborn::render_model
    reborn::render_gl
    reborn::menu reborn::editor
    reborn::ui
    reborn::platform
    SDL3::SDL3-static # EventTests hands SDL events, GamepadTests a virtual gamepad
    reborn::doctest)
  reborn_compile_options(reborn_gl_tests)
  # Each in a folder of its own: they write files (the given files' tests) and may run at the same time.
  foreach(way gl gl-es2 gl-no-optional)
    file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/gl-files/${way})
  endforeach()
  add_test(NAME gl COMMAND reborn_gl_tests --gl core
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/gl-files/gl)
  add_test(NAME gl-es2 COMMAND reborn_gl_tests --gl es2
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/gl-files/gl-es2)
  add_test(NAME gl-no-optional COMMAND reborn_gl_tests --gl core --no-optional
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/gl-files/gl-no-optional)
  set_tests_properties(gl gl-es2 gl-no-optional PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
  # The command line's --gl.
  add_test(NAME app-gl-wrong COMMAND reborn --gl es3)
  set_tests_properties(app-gl-wrong PROPERTIES PASS_REGULAR_EXPRESSION "--gl takes es2 or core: es3")
  # The display's options: --renderer's names, --display-clock's range, all three only with a flight in the window.
  add_test(NAME app-renderer-wrong COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --renderer smooth)
  set_tests_properties(app-renderer-wrong PROPERTIES PASS_REGULAR_EXPRESSION "--renderer takes modern, classic or classic-smooth: smooth")
  add_test(NAME app-touch-wrong COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --touch yes)
  set_tests_properties(app-touch-wrong PROPERTIES PASS_REGULAR_EXPRESSION "--touch takes auto, on or off: yes")
  add_test(NAME app-touch-headless
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --touch on)
  set_tests_properties(app-touch-headless PROPERTIES PASS_REGULAR_EXPRESSION "--touch needs a flight in the window")
  add_test(NAME app-gamepad-wrong COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --gamepad off)
  set_tests_properties(app-gamepad-wrong PROPERTIES PASS_REGULAR_EXPRESSION "--gamepad takes on or joystick: off")
  add_test(NAME app-gamepad-headless
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --gamepad-script a@1)
  set_tests_properties(app-gamepad-headless PROPERTIES
    PASS_REGULAR_EXPRESSION "--gamepad and --gamepad-script need a flight in the window")
  add_test(NAME app-classic-size-wrong
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --classic-size 1080)
  set_tests_properties(app-classic-size-wrong PROPERTIES
    PASS_REGULAR_EXPRESSION "--classic-size takes height or whole: 1080")
  add_test(NAME app-display-clock-range
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --display-clock 0)
  set_tests_properties(app-display-clock-range PROPERTIES
    PASS_REGULAR_EXPRESSION "--display-clock needs a refresh rate from 1 to 1000 Hz: 0")
  add_test(NAME app-renderer-headless
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --frame-times t.txt)
  set_tests_properties(app-renderer-headless PROPERTIES
    PASS_REGULAR_EXPRESSION "--renderer, --display-clock and --frame-times need a flight in the window")
  # The window's size: <width>x<height> in range, only with a window; irregular refreshes only of the display clock.
  add_test(NAME app-size-wrong COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --size 1280x32)
  set_tests_properties(app-size-wrong PROPERTIES
    PASS_REGULAR_EXPRESSION "--size needs <width>x<height>, each from 64 to 16384: 1280x32")
  add_test(NAME app-size-headless
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --size 640x480)
  set_tests_properties(app-size-headless PROPERTIES
    PASS_REGULAR_EXPRESSION "--fullscreen, --hidden-window and --size need a window")
  add_test(NAME app-irregular-refreshes-no-clock
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --irregular-refreshes 7)
  set_tests_properties(app-irregular-refreshes-no-clock PROPERTIES
    PASS_REGULAR_EXPRESSION "--irregular-refreshes needs --display-clock")
  # The flight's video: only of a flight in the window by the display clock, from a time to a later one.
  add_test(NAME app-video-no-clock
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --video v.raw --video-to 2)
  set_tests_properties(app-video-no-clock PROPERTIES
    PASS_REGULAR_EXPRESSION "--video needs a flight in the window .* and --display-clock")
  add_test(NAME app-video-no-end
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --display-clock 60 --video v.raw --video-from 2
      --video-to 2)
  set_tests_properties(app-video-no-end PROPERTIES
    PASS_REGULAR_EXPRESSION "--video needs --video-to <seconds> after --video-from's")
  add_test(NAME app-video-sound-alone
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --display-clock 60 --video-sound v.wav)
  set_tests_properties(app-video-sound-alone PROPERTIES
    PASS_REGULAR_EXPRESSION "--video-sound, --video-from, --video-to and --video-every need --video <file>")
  # The outside view by the mouse: its settings on the command line read as the settings file reads them; the mouse's
  # script and the settings only with a flight in the window.
  add_test(NAME app-outside-wrong COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --outside-turn 5)
  set_tests_properties(app-outside-wrong PROPERTIES
    PASS_REGULAR_EXPRESSION "--outside-turn: outside-turn takes 10 to 1440 degrees: 5")
  add_test(NAME app-mouse-headless
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --mouse drag@1=10/0)
  set_tests_properties(app-mouse-headless PROPERTIES
    PASS_REGULAR_EXPRESSION "--mouse and --outside-\\* need a flight in the window")
  # The modern picture's look; the modern pictures beside the classic frames (--pictures with --renderer modern) fly
  # as headless in a hidden window: none of the window's own options.
  add_test(NAME app-packed-depth-window
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --packed-depth)
  set_tests_properties(app-packed-depth-window PROPERTIES
    PASS_REGULAR_EXPRESSION "--packed-depth needs the modern pictures")
  add_test(NAME app-small-overlay-window
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --small-overlay)
  set_tests_properties(app-small-overlay-window PROPERTIES
    PASS_REGULAR_EXPRESSION "--small-overlay needs the modern pictures")
  add_test(NAME app-gathering-wrong
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --gathering some)
  set_tests_properties(app-gathering-wrong PROPERTIES
    PASS_REGULAR_EXPRESSION "--gathering takes on or off: some")
  add_test(NAME app-gathering-headless
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --gathering on)
  set_tests_properties(app-gathering-headless PROPERTIES
    PASS_REGULAR_EXPRESSION "--gathering needs a flight in the window or its modern pictures")
  add_test(NAME app-look-wrong COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --look shaded)
  set_tests_properties(app-look-wrong PROPERTIES PASS_REGULAR_EXPRESSION "--look takes smooth or flat: shaded")
  add_test(NAME app-look-headless
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --look flat)
  set_tests_properties(app-look-headless PROPERTIES
    PASS_REGULAR_EXPRESSION "--look needs a flight in the window or its modern pictures")
  add_test(NAME app-modern-pictures-window-options
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --steps 1 --pictures p --picture-steps m.txt
      --renderer modern --display-clock 60)
  set_tests_properties(app-modern-pictures-window-options PROPERTIES
    PASS_REGULAR_EXPRESSION "--pictures with --renderer modern or classic-smooth flies as headless: no --press, --display-clock")
  add_test(NAME app-pictures-classic-window
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --pictures p --renderer classic)
  set_tests_properties(app-pictures-classic-window PROPERTIES
    PASS_REGULAR_EXPRESSION "--pictures need --headless .or --pictures with --renderer modern.")
  # The sound's options (a flight in the window only).
  add_test(NAME app-sound-wrong COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --sound loud)
  set_tests_properties(app-sound-wrong PROPERTIES PASS_REGULAR_EXPRESSION "--sound takes off, original or modern: loud")
  add_test(NAME app-sound-volume-range
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --sound-volume 101)
  set_tests_properties(app-sound-volume-range PROPERTIES PASS_REGULAR_EXPRESSION "--sound-volume takes 0 to 100: 101")
  add_test(NAME app-sound-latency-range
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --sound-latency 5)
  set_tests_properties(app-sound-latency-range PROPERTIES PASS_REGULAR_EXPRESSION "--sound-latency takes 10 to 500 ms: 5")
  add_test(NAME app-sound-interpolation-wrong
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --sound-interpolation sinc)
  set_tests_properties(app-sound-interpolation-wrong PROPERTIES
    PASS_REGULAR_EXPRESSION "--sound-interpolation takes nearest, linear or cubic: sinc")
  add_test(NAME app-sound-headless
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --sound original)
  set_tests_properties(app-sound-headless PROPERTIES PASS_REGULAR_EXPRESSION "--audio-driver need a flight in")
  add_test(NAME app-renderer-no-flight COMMAND reborn --renderer classic)
  set_tests_properties(app-renderer-no-flight PROPERTIES
    PASS_REGULAR_EXPRESSION "--renderer, --display-clock and --frame-times need a flight in the window")

  # The check of a capture against the picture as data converts it (its own BMP reader).
  add_executable(reborn_capture_check app/CaptureCheck.cpp)
  target_link_libraries(reborn_capture_check PRIVATE reborn::data reborn::sim)
  reborn_compile_options(reborn_capture_check)
  # The check of a --frame-times file read back through data's reader.
  add_executable(reborn_frame_times_check app/FrameTimesCheck.cpp)
  target_link_libraries(reborn_frame_times_check PRIVATE reborn::data)
  reborn_compile_options(reborn_frame_times_check)

  if(REBORN_GAME_DIR)
    # Local: the real game folder is found and a window draws a few pictures.
    add_test(NAME app-game COMMAND reborn --game ${REBORN_GAME_DIR} --frames 30 --hidden-window)
    set_tests_properties(app-game PROPERTIES
      PASS_REGULAR_EXPRESSION "Found Su-27 Flanker SCE 1\\.5.*OpenGL [3-9]\\..*Ended after 30 pictures")

    # The viewer pages through its pages in a window; a name that is no page is refused.
    add_test(NAME app-view COMMAND reborn --game ${REBORN_GAME_DIR} --view --frames 30 --hidden-window)
    set_tests_properties(app-view PROPERTIES
      PASS_REGULAR_EXPRESSION "Page 1 of [0-9]+: palette.*Ended after 30 pictures")
    # A mission of the game whose player comes a minute after its beginning: the black picture says when.
    add_test(NAME app-window-late COMMAND reborn --game ${REBORN_GAME_DIR} --mission PILOT_4.MIS --steps 30
      --hidden-window --sound off --user ${CMAKE_CURRENT_BINARY_DIR}/late
      --capture ${CMAKE_CURRENT_BINARY_DIR}/late.bmp)
    set_tests_properties(app-window-late PROPERTIES
      PASS_REGULAR_EXPRESSION "Your flight comes at [0-9:]+.*the window's picture of step [0-9]+ with the notice")
    # Flown on until he is there: the notice gone, his own view.
    add_test(NAME app-window-late-there COMMAND reborn --game ${REBORN_GAME_DIR} --mission PILOT_4.MIS --steps 1000
      --hidden-window --display-clock 60 --sound off --user ${CMAKE_CURRENT_BINARY_DIR}/late-there
      --capture ${CMAKE_CURRENT_BINARY_DIR}/late-there.bmp)
    set_tests_properties(app-window-late-there PROPERTIES
      PASS_REGULAR_EXPRESSION "Your flight comes at [0-9:]+.*the modern picture of step [0-9]+, ")
    # The start by a person, the dialogs answered from a file.
    add_test(NAME app-window-start COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:reborn>
      "-DGAME=${REBORN_GAME_DIR}" -DOUT=${CMAKE_CURRENT_BINARY_DIR}/start -DMISSION=T_FREEF.MIS
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/StartFlights.cmake)
    set_tests_properties(app-window-start PROPERTIES TIMEOUT 600)
    # The program in its menu, used by a script: flights and back, the mission flown last, one that is gone.
    add_test(NAME app-window-menu COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:reborn>
      -DCHECK=$<TARGET_FILE:reborn_capture_check>
      "-DGAME=${REBORN_GAME_DIR}" -DOUT=${CMAKE_CURRENT_BINARY_DIR}/menu -DMISSION=T_FREEF.MIS
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/MenuFlights.cmake)
    set_tests_properties(app-window-menu PROPERTIES TIMEOUT 600)
    # The editor in that window: a copy saved and flown, a waypoint moved, work that was not saved.
    add_test(NAME app-window-editor COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:reborn>
      "-DGAME=${REBORN_GAME_DIR}" -DOUT=${CMAKE_CURRENT_BINARY_DIR}/editor -DMISSION=T_FREEF.MIS
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/EditorFlights.cmake)
    set_tests_properties(app-window-editor PROPERTIES TIMEOUT 600)
    # Everything of GL made anew in a flight, as after Android took the context: the same pictures and trace as without.
    add_test(NAME app-window-renew COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:reborn>
      -DCHECK=$<TARGET_FILE:reborn_capture_check>
      "-DGAME=${REBORN_GAME_DIR}" -DOUT=${CMAKE_CURRENT_BINARY_DIR}/renew -DMISSION=T_FTOFF.MIS
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/RenewFlight.cmake)
    set_tests_properties(app-window-renew PROPERTIES TIMEOUT 200)
    # A network game of two programs on this computer: the one who joined leaves first, then the host.
    add_test(NAME app-window-network COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:reborn>
      "-DGAME=${REBORN_GAME_DIR}" -DOUT=${CMAKE_CURRENT_BINARY_DIR}/network
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/NetworkFlights.cmake)
    set_tests_properties(app-window-network PROPERTIES TIMEOUT 400)
    # Two menus on this computer's own network give each other a mission and a recording, refuse, stop, end meanwhile. The
    # Mac has one address of its own alone, and two programs there would need the same port of it.
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin")
      foreach(part IN ITEMS kept refused)
        add_test(NAME app-window-share-${part} COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:reborn>
          "-DGAME=${REBORN_GAME_DIR}" -DOUT=${CMAKE_CURRENT_BINARY_DIR}/share-${part} -DMISSION=T_FREEF.MIS -DPART=${part}
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/ShareFlights.cmake)
        set_tests_properties(app-window-share-${part} PROPERTIES TIMEOUT 200)
      endforeach()
    endif()
    # Files dropped onto the menu's window and opened with the program: kept, flown and played; what is not kept.
    foreach(part IN ITEMS kept refused)
      add_test(NAME app-window-received-${part} COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:reborn>
        "-DGAME=${REBORN_GAME_DIR}" -DOUT=${CMAKE_CURRENT_BINARY_DIR}/received-${part} -DMISSION=T_FREEF.MIS
        -DPART=${part} -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/ReceivedFlights.cmake)
      set_tests_properties(app-window-received-${part} PROPERTIES TIMEOUT 200)
    endforeach()
    add_test(NAME app-view-unknown COMMAND reborn --game ${REBORN_GAME_DIR} --view nosuch.img --frames 0)
    set_tests_properties(app-view-unknown PROPERTIES
      PASS_REGULAR_EXPRESSION "nosuch\\.img: not a page of the viewer")

    # A track played without a window, its steps and trace; a flight's file that is not there.
    add_test(NAME app-play
      COMMAND reborn --game ${REBORN_GAME_DIR} --play AIR1.TRK --headless --steps 16
        --trace ${CMAKE_CURRENT_BINARY_DIR}/air1-16.trace)
    set_tests_properties(app-play PROPERTIES
      PASS_REGULAR_EXPRESSION "Played AIR1\\.TRK: FM10, 16 steps, ended by a step limit.*Wrote .*air1-16\\.trace: 16 steps")
    add_test(NAME app-play-missing COMMAND reborn --game ${REBORN_GAME_DIR} --play NOSUCH.TRK --headless)
    set_tests_properties(app-play-missing PROPERTIES
      PASS_REGULAR_EXPRESSION "NOSUCH\\.TRK: cannot be read")

    # A flight in the window (app.md "A flight in the window"; each shows a window for a few seconds, skipped where
    # none can open): T_FREEF.MIS given a key script, faster by Ctrl+A, F2 and F1 on the way, the same trace as
    # headless; T_FTOFF.MIS flown by keys given as the window's (a take-off: the throttle, the stick, the gear, a
    # Shift, the flaps, the autopilot, the views, Ctrl+Q at the end), the same trace again from its own controls
    # headless; T_FREEF.MIS's last picture in the window, read back through the frame presenter, the same as headless;
    # T_FREEF.MIS as app-window-keys flies it at a display clock of 144 Hz with F12 pressed five times (--press), the
    # same trace as headless, its --frame-times read back (five switches, each to the next of F12's cycle: modern,
    # classic flat, classic smooth; a refresh of 144 Hz per line).
    if(TARGET trace-diff)
      set(window_test ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn> -DDIFF=$<TARGET_FILE:trace-diff>
        -DCHECK=$<TARGET_FILE:reborn_capture_check> -DTIMES_CHECK=$<TARGET_FILE:reborn_frame_times_check>
        "-DGAME=${REBORN_GAME_DIR}" -DOUT=${CMAKE_CURRENT_BINARY_DIR}/window)
      if(TARGET frame-replay)
        list(APPEND window_test -DREPLAY=$<TARGET_FILE:frame-replay>)
      endif()
      add_test(NAME app-window-keys
        COMMAND ${window_test} -DMODE=keys -DMISSION=T_FREEF.MIS -DNAME=app-window-keys -DFRAMES=400
          "-DARGS=--seed 1234 --steps 1200 --keys ctrl@0+5,a@0,a@1,a@2,a@3,a@4,H@8,Left@300+10,F2@400,Right@700+10,F1@800,Right@1100+10"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
      # The same with a joystick's script (sim.md "The joystick"): its readings in the window's trace, as headless.
      add_test(NAME app-window-joystick
        COMMAND ${window_test} -DMODE=keys -DMISSION=T_FREEF.MIS -DNAME=app-window-joystick -DFRAMES=400
          "-DARGS=--seed 1234 --steps 600 --keys ctrl@0+5,a@0,a@1,a@2,a@3,a@4,F2@100,ctrl@450+3,c@451 --joystick x=8192@0,y=8192@0,throttle=3000@0,x=12000@40,x=8192@90,y=11000@150,y=8192@200,rudder=1000@250,rudder=8192@280,buttons=8@300,buttons=0@310,x=7000@460"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
      add_test(NAME app-window-press
        COMMAND ${window_test} -DMODE=press -DMISSION=T_FTOFF.MIS -DNAME=app-window-press -DFRAMES=300
          "-DARGS=--seed 1234 --press ctrl@1+4,a@1,a@2,a@3,pageup@5,pageup@7,down@47+4,up@58+3,g@67,leftshift@70+3,f@71,h@80,f2@85,num4@88+2,f1@95,ctrl@100,q@100"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
      # The same flight written as a track by the setting record (mission.md "Writing a track"): the window's track
      # and the headless replay's the same file, the track played headless the window's trace to its last record,
      # played in the window the same as headless (verification.md "Record and replay").
      add_test(NAME app-window-record
        COMMAND ${window_test} -DMODE=record -DMISSION=T_FTOFF.MIS -DNAME=app-window-record -DFRAMES=300
          "-DARGS=--seed 1234 --press ctrl@1+4,a@1,a@2,a@3,pageup@5,pageup@7,down@47+4,up@58+3,g@67,leftshift@70+3,f@71,h@80,f2@85,num4@88+2,f1@95,ctrl@100,q@100"
          "-DSETTINGS=record = on"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
      add_test(NAME app-window-capture
        COMMAND ${window_test} -DMODE=capture -DMISSION=T_FREEF.MIS -DNAME=app-window-capture -DFRAMES=60
          "-DARGS=--seed 1234 --renderer classic --keys H@8,Left@30+10"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
      # The classic pictures filling the height (classic-size = height, the default) in windows whose height is and is
      # not a whole multiple of 480, both classic modes, the map clicked in each: the captures (640 x 480) and the
      # traces as ever.
      set(classic_sizes 1920x1080 2560x1440)
      set(classic_size_tests "")
      foreach(size IN LISTS classic_sizes)
        add_test(NAME app-window-classic-${size}
          COMMAND ${window_test} -DMODE=capture -DMISSION=T_FREEF.MIS -DNAME=app-window-classic-${size} -DFRAMES=60
            "-DARGS=--seed 1234 --renderer classic --size ${size} --keys H@8,Left@30+10"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
        add_test(NAME app-window-classic-smooth-${size}
          COMMAND ${window_test} -DMODE=keys -DMISSION=T_FREEF.MIS -DNAME=app-window-classic-smooth-${size}
            -DFRAMES=2000
            "-DARGS=--seed 1234 --steps 400 --renderer classic-smooth --size ${size} --display-clock 60 --keys H@8,F2@60,F10@200 --mouse click@450=0/0,click@500=40/-20"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
        list(APPEND classic_size_tests app-window-classic-${size} app-window-classic-smooth-${size})
      endforeach()
      add_test(NAME app-window-classic-whole
        COMMAND ${window_test} -DMODE=keys -DMISSION=T_FREEF.MIS -DNAME=app-window-classic-whole -DFRAMES=2000
          "-DARGS=--seed 1234 --steps 400 --renderer classic --size 1920x1080 --display-clock 60 --keys H@8,F2@60,F10@200 --mouse click@450=0/0 --press f12@100"
          "-DSETTINGS=classic-size=whole"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
      set_tests_properties(${classic_size_tests} app-window-classic-whole PROPERTIES
        SKIP_REGULAR_EXPRESSION "Window flight skipped:" TIMEOUT 200 RUN_SERIAL TRUE)
      add_test(NAME app-window-f12
        COMMAND ${window_test} -DMODE=keys -DMISSION=T_FREEF.MIS -DNAME=app-window-f12 -DFRAMES=400
          "-DARGS=--seed 1234 --steps 1200 --keys ctrl@0+5,a@0,a@1,a@2,a@3,a@4,H@8,Left@300+10,F2@400,Right@700+10,F1@800,Right@1100+10 --press f12@10,f12@30,f12@32,f12@50,f12@70 --display-clock 144"
          "-DTIMES=--switches 5 --clock 144 --start modern --cycle"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
      # Each smooth way given on the command line (--smooth): the same flight at 144 Hz in the modern picture with
      # F2 and F1 on the way and F12 twice, the same trace as headless; its --frame-times read back (every modern
      # refresh drawn by the way, the drawn state's delay measured, the corrections summed up; the first picture with its
      # whole ground).
      foreach(way IN ITEMS off interpolate predict)
        add_test(NAME app-window-smooth-${way}
          COMMAND ${window_test} -DMODE=keys -DMISSION=T_FREEF.MIS -DNAME=app-window-smooth-${way} -DFRAMES=400
            "-DARGS=--seed 1234 --steps 1200 --keys ctrl@0+5,a@0,a@1,a@2,a@3,a@4,H@8,Left@300+10,F2@400,Right@700+10,F1@800,Right@1100+10 --press f12@20,f12@40 --display-clock 144 --smooth ${way}"
            "-DTIMES=--switches 2 --clock 144 --start modern --smooth ${way} --whole-ground"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
        set_tests_properties(app-window-smooth-${way} PROPERTIES
          SKIP_REGULAR_EXPRESSION "Window flight skipped:" TIMEOUT 200 RUN_SERIAL TRUE)
      endforeach()
      # The report key (PrtScn, Shift+F12; app.md "The report key") four times on T_FTOFF.MIS in both pictures,
      # F2 between: each report's modern and classic PNGs and its frame read back, the frame drawn again the same,
      # and the same trace again headless (the key reached no game).
      add_test(NAME app-window-report
        COMMAND ${window_test} -DMODE=report -DMISSION=T_FTOFF.MIS -DNAME=app-window-report -DFRAMES=40 -DREPORTS=4
          "-DARGS=--seed 1234 --press prtscn@5,f12@8,prtscn@12,f2@14,leftshift@20+3,f12@21,prtscn@30"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
      # The map F10 and the clock F11 in the window (scene.md "The map and the clock"): T_FREEF.MIS in the map from
      # step 100 with two clicks of the mouse on it, the clock's fast time from 300, the map again, the outside view;
      # the same trace as headless.
      add_test(NAME app-window-map
        COMMAND ${window_test} -DMODE=keys -DMISSION=T_FREEF.MIS -DNAME=app-window-map -DFRAMES=2000
          "-DARGS=--seed 1234 --steps 600 --keys H@8,F10@100,F11@300,F10@400,F2@500 --mouse click@150=0/0,click@200=40/-20"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
      # T_FTOFF.MIS flown by fingers put at the touch controls (touch.md): the throttle pushed past its stop, the stick
      # pulled for the take-off, the gear, the head turned, the views, the picture's modes, the menu; the trace replayed
      # headless the same from its own controls (the virtual joystick's readings and the keys).
      add_test(NAME app-window-touch
        COMMAND ${window_test} -DMODE=press -DMISSION=T_FTOFF.MIS -DNAME=app-window-touch -DFRAMES=420
          "-DARGS=--seed 1234 --display-clock 60 --touch on --mouse touch@2=throttle/0/-450+6,touch@10=menu,touch@13=time,touch@16=time,touch@19=menu,touch@110=stick/0/88+60,touch@180=gear,touch@200=head/150/0+4,touch@210=view,touch@225=view,touch@240=menu,touch@244=picture,touch@250=picture,touch@256=picture,touch@330=stick/59/29+40,touch@340=fire+3,touch@350=rudder/60/0+10"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
      # T_FTOFF.MIS flown by a gamepad's script (gamepad.md), the time made faster by the keyboard (Ctrl+A twice): the
      # throttle held past its stop, the stick pulled for the take-off, the views, the head and the outside camera, the modes and the weapons' buttons, the rudder;
      # the pad taken away and back; replayed headless the same.
      add_test(NAME app-window-gamepad
        COMMAND ${window_test} -DMODE=press -DMISSION=T_FTOFF.MIS -DNAME=app-window-gamepad -DFRAMES=420
          "-DARGS=--seed 1234 --display-clock 60 --press ctrl@4+8,a@6,a@8 --gamepad-script rt@2=100+60,stick@110=0/70+60,b@180,look@190=80/-80+8,rs@202,back@205,look@210=100/30+20,back@235,up@250,right@254,left@256,x@258,y@260,a@262+4,ls@270,down@275,stick@280=80/60+40,rb@330+20,away@360+8,lt@375=60+20"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
      # T_FREEF.MIS begun by the keyboard, a gamepad connected in the flight: it flies by the keyboard's keys.
      add_test(NAME app-window-gamepad-later
        COMMAND ${window_test} -DMODE=press -DMISSION=T_FREEF.MIS -DNAME=app-window-gamepad-later -DFRAMES=260
          "-DARGS=--seed 1234 --display-clock 60 --gamepad-script away@0+20,rt@30=100+40,stick@40=0/60+30,stick@80=-90/0+30,rb@120+10,a@135+3,lt@150=80+20,stick@180=0/-50+20,away@195+10"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
      # The keys and a joystick assigned (controls.md): the launch of time and views by other keys, the stick, the hat
      # and the buttons of a script's joystick with its axes tuned; replayed headless the same.
      add_test(NAME app-window-controls
        COMMAND ${window_test} -DMODE=press -DMISSION=T_FREEF.MIS -DNAME=app-window-controls -DFRAMES=300
          "-DARGS=--seed 1234 --display-clock 60 --press n@20+3,x@30,x@40,tab@60+3 --device-script axis1@30=80+60,axis2@100=-60+40,axis4@10=-100+120,axis3@150=50+20,button1@180+5,button6@190,button7@200+30,hat1-up@240+20"
          "-DCONTROLS=[keyboard]|faster-time = X|view-outside = N|gear = Tab|[joystick 0000:0000 The script's joystick]|roll = axis1 dead-zone 5 curve 40|pitch = axis2 reverse|throttle = axis4 range 90|rudder = axis3 linear output 60|fire = button1|eos = button6|trim-forward = button7|look-up = hat1-up"
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
      # The page of the graphics opened twice in a flight (menu.md "The settings in a flight"), by U and by a finger in
      # the touch controls' menu, then in the menu of their pause, a key and the throttle held over it; its settings
      # changed, seen in the picture behind
      # it at once (the relief off again: the picture of before) and written; the trace and the track the same as of the
      # flight without it. The sea by itself where it is seen beside the page: another at once, off again the same.
      # By Escape the pause's menu (menu.md "The pause's menu"): each of its pages by the mouse and by the keys, the
      # sound begun anew, the picture chosen, the way back; the third time the flight's end by it, the same as by Ctrl+Q
      # at that picture.
      set(graphics_ways keys touch sea pause controls)
      # The table of the controls by the pause's menu (controls.md "Over a flight"): a panel waits for a key and gets
      # U, F12 and Escape, for a control and gets the script's joystick's; the assignments written. The second opening
      # has them; the flight goes on the same as without.
      set(graphics_flight_controls "--seed 1234 --display-clock 60 --press pageup@5,pageup@7")
      set(graphics_open_controls ",escape@40,escape@80")
      set(graphics_mission_controls T_FREEF.MIS)
      set(graphics_mode_controls record)
      set(graphics_settings_controls "record=on")
      set(graphics_script_controls "expect PAUSED|tap pause-controls|lacks PAUSED|expect CONTROLS|expect Holds at once|shot 1280 720 1 mouse @OUT@-table.bmp|tap group-program|tap key-smoke|expect Press a key|key u|expect U is now Smoke trails|tap key-smoke|key f12|expect F12 is now Smoke trails|tap key-smoke|key escape|lacks Press a key|expect CONTROLS|tap key-sound|key n|expect N is now Sound|device axis1@0=0|tap joy-smoke|expect Press a button|device button7@0|until Button 7 is now Smoke trails|device axis1@0=0|tap group-axes|tap tune-roll|tap tune-reversed|shot 1280 720 1 mouse @OUT@-tune.bmp|key escape|expect AS THE FLIGHT|tap group-options|expect Gamepad and joystick|tap outside-mouse|key escape|expect PAUSED|key enter|expect CONTROLS|tap close|tap resume|expect PAUSED|tap pause-controls|tap group-program|expect F12|expect Button 7|key u|expect Button 7|key escape|expect PAUSED|tap resume")
      set(graphics_kept_controls "record=on,outside-mouse=off")
      set(graphics_controls_controls "smoke = F12|sound = N|smoke = button7|roll = axis1 reverse")
      set(graphics_same_controls "")
      set(graphics_other_controls "table.bmp tune.bmp")
      set(graphics_beside_controls 100)
      set(graphics_flight_pause "--seed 1234 --display-clock 60 --press pageup@5,pageup@7,g@67")
      set(graphics_open_pause ",escape@40,escape@70,escape@90")
      set(graphics_end_pause ",ctrl@90,q@90") # of the flight without the menu
      set(graphics_mission_pause T_FREEF.MIS)
      set(graphics_mode_pause record)
      set(graphics_settings_pause "record=on,sound=modern,hill-relief=off")
      set(graphics_script_pause "expect PAUSED|expect The flight waits|expect RESUME|shot 1280 720 1 mouse @OUT@-menu.bmp|tap pause-sound|lacks PAUSED|shot 1280 720 1 mouse @OUT@-sound.bmp|tap sound|tap sound-volume|expect 50 %|key escape|expect PAUSED|key enter|expect Volume|tap close|tap pause-graphics|expect Relief of the hills|tap hill-relief|key escape|tap pause-picture|expect Field of view|shot 1280 720 1 mouse @OUT@-picture.bmp|tap renderer|until CLASSIC|pause 50|key escape|shot 914 411 1 touch @OUT@-phone.bmp|key escape|expect PAUSED|key up|key f12|tap resume|expect PAUSED|tap end-flight")
      set(graphics_kept_pause "record=on,sound=original,sound-volume=50,renderer=classic")
      set(graphics_same_pause "")
      set(graphics_other_pause "menu.bmp picture.bmp")
      set(graphics_beside_pause 430)
      set(graphics_keys "ctrl@1+4,a@1,a@2,a@3,pageup@5,pageup@7,down@47+4,up@58+3,g@67,leftshift@70+3,f@71,h@80,f2@85,num4@88+2,f1@95,ctrl@100,q@100")
      set(graphics_flight_keys "--seed 1234 --display-clock 60 --press ${graphics_keys}")
      set(graphics_open_keys ",u@49,u@86")
      set(graphics_mission_keys T_FTOFF.MIS)
      set(graphics_mode_keys record)
      set(graphics_settings_keys "record=on,hill-relief=off,ground-distance=4")
      set(graphics_script_keys "expect The flight waits|shot 1280 720 1 mouse @OUT@-off.bmp|tap hill-relief|shot 1280 720 1 mouse @OUT@-fine.bmp|key left|key left|shot 1280 720 1 mouse @OUT@-again.bmp|tap ground-distance|key left|key left|tap antialiasing|key f12|until the modern picture's|shot 1280 720 1 mouse @OUT@-classic.bmp|tap show-modern|pause 50|lacks the modern picture's|shot 1280 720 1 mouse @OUT@-far.bmp|key down|key u|expect GRAPHICS|tap hill-relief|key right|tap close")
      set(graphics_kept_keys "hill-relief=strong,ground-distance=1,record=on")
      set(graphics_flight_touch "--seed 1234 --display-clock 60 --touch on --mouse touch@2=throttle/0/-450+6,touch@110=stick/0/88+60,touch@180=gear")
      set(graphics_open_touch ",touch@60=menu,touch@64=graphics,touch@200=pause")
      set(graphics_mission_touch T_FTOFF.MIS)
      set(graphics_mode_touch press)
      set(graphics_settings_touch "hill-relief=off,ground-distance=4")
      set(graphics_script_touch "expect The flight waits|shot 2360 1640 2 touch @OUT@-off.bmp|finger ground-distance|finger hill-relief|shot 2360 1640 2 touch @OUT@-fine.bmp|shot 2442 1227 3 touch @OUT@-phone.bmp|key escape|expect PAUSED|lacks Ctrl+Q|shot 2360 1640 2 touch @OUT@-menu.bmp|finger pause-graphics|expect BACK|finger hill-relief|key right|finger close|expect PAUSED|finger resume")
      set(graphics_kept_touch "hill-relief=strong,ground-distance=16")
      set(graphics_flight_sea "--seed 1234 --display-clock 60 --press ctrl@200+4")
      set(graphics_open_sea ",u@40")
      set(graphics_mission_sea T_FREEF.MIS)
      set(graphics_mode_sea press)
      set(graphics_settings_sea "sea=off")
      set(graphics_script_sea "expect The flight waits|shot 1280 720 1 mouse @OUT@-off.bmp|tap sea|shot 1280 720 1 mouse @OUT@-waves.bmp|key left|shot 1280 720 1 mouse @OUT@-soft.bmp|key left|shot 1280 720 1 mouse @OUT@-again.bmp|key right|key right|key right|tap close")
      set(graphics_kept_sea "sea=strong")
      set(graphics_same_sea "off.bmp again.bmp")
      set(graphics_other_sea "off.bmp waves.bmp|off.bmp soft.bmp|soft.bmp waves.bmp")
      set(graphics_beside_sea 430)
      set(graphics_same_keys "off.bmp again.bmp")
      set(graphics_same_touch "")
      set(graphics_other_keys "off.bmp fine.bmp")
      set(graphics_other_touch "off.bmp fine.bmp")
      set(graphics_beside_keys 430)
      set(graphics_beside_touch 840)
      foreach(way IN LISTS graphics_ways)
        add_test(NAME app-window-graphics-${way}
          COMMAND ${window_test} -DMODE=${graphics_mode_${way}} -DMISSION=${graphics_mission_${way}}
            -DNAME=app-window-graphics-${way} -DFRAMES=300
            "-DARGS=${graphics_flight_${way}}${graphics_open_${way}}" "-DWITHOUT=${graphics_flight_${way}}${graphics_end_${way}}"
            "-DSETTINGS=${graphics_settings_${way}}" "-DGRAPHICS=${graphics_script_${way}}"
            "-DKEPT=${graphics_kept_${way}}" "-DCONTROLS_KEPT=${graphics_controls_${way}}" "-DSAME=${graphics_same_${way}}" "-DOTHER=${graphics_other_${way}}"
            -DBESIDE=${graphics_beside_${way}}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
        set_tests_properties(app-window-graphics-${way} PROPERTIES
          SKIP_REGULAR_EXPRESSION "Window flight skipped:" TIMEOUT 200 RUN_SERIAL TRUE)
      endforeach()
      set_tests_properties(app-window-keys app-window-joystick app-window-press app-window-record app-window-capture
        app-window-f12 app-window-report app-window-map app-window-touch
        app-window-gamepad app-window-gamepad-later app-window-controls
        PROPERTIES
        SKIP_REGULAR_EXPRESSION "Window flight skipped:" TIMEOUT 200 RUN_SERIAL TRUE)
      # The independence tests, app-window-independence-<way>: the table of ways in app/IndependenceTests.cmake.
      include(${CMAKE_CURRENT_SOURCE_DIR}/app/IndependenceTests.cmake)
      # The video its way "video" wrote, encoded (video.md "The encoder").
      if(TARGET video-encode)
        set(video ${CMAKE_CURRENT_BINARY_DIR}/window/independence)
        add_test(NAME video-encode-flight COMMAND ${CMAKE_COMMAND} -DENCODE=$<TARGET_FILE:video-encode>
          -DVIDEO=${video}.video -DSOUND=${video}.wav -DOUT=${video}.mp4
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/VideoEncodeTest.cmake)
        set_tests_properties(app-window-independence-video PROPERTIES FIXTURES_SETUP flight-video)
        set_tests_properties(video-encode-flight PROPERTIES FIXTURES_REQUIRED flight-video TIMEOUT 120
          SKIP_REGULAR_EXPRESSION "Video encoding skipped:")
      endif()
    endif()

    # A capture of a cockpit picture (a relative name: into the user's folder given) and of the start picture (a
    # path), drawn in a hidden window, each equal to the converted picture.
    set(user ${CMAKE_CURRENT_BINARY_DIR}/user)
    add_test(NAME app-capture-cockpit
      COMMAND reborn --game ${REBORN_GAME_DIR} --view sw00.img --capture sw00.bmp --user ${user} --frames 0)
    set_tests_properties(app-capture-cockpit PROPERTIES
      PASS_REGULAR_EXPRESSION "Wrote .*sw00\\.bmp: SW00\\.IMG, 640 x 775" FIXTURES_SETUP capture-cockpit)
    add_test(NAME app-capture-cockpit-equal
      COMMAND reborn_capture_check ${REBORN_GAME_DIR} SW00.IMG ${user}/sw00.bmp)
    set_tests_properties(app-capture-cockpit-equal PROPERTIES FIXTURES_REQUIRED capture-cockpit)
    add_test(NAME app-capture-pcx
      COMMAND reborn --game ${REBORN_GAME_DIR} --view SU27.PCX --capture ${user}/su27.bmp --frames 0)
    set_tests_properties(app-capture-pcx PROPERTIES
      PASS_REGULAR_EXPRESSION "Wrote .*su27\\.bmp: SU27\\.PCX, 640 x 480" FIXTURES_SETUP capture-pcx)
    add_test(NAME app-capture-pcx-equal
      COMMAND reborn_capture_check ${REBORN_GAME_DIR} SU27.PCX ${user}/su27.bmp)
    set_tests_properties(app-capture-pcx-equal PROPERTIES FIXTURES_REQUIRED capture-pcx)
  endif()
endif()

# The tests that open a GL context run one at a time on each graphics card: several contexts at once, each with
# multisampling, a stencil and capture targets, crashed the graphics driver of the developer's notebook (Intel Iris Xe:
# a bug check 0x10E in Windows' video memory manager) twice (build.md "Traps"). On Windows with NVIDIA's Optimus (an
# integrated and an NVIDIA card, nvidia-smi found) they alternate between the two cards, chosen by SHIM_MCCOMPAT, each
# card with its own lock; elsewhere one lock.
set(reborn_test_gpus_default 1)
if(WIN32)
  find_program(REBORN_NVIDIA_SMI nvidia-smi)
  if(REBORN_NVIDIA_SMI)
    set(reborn_test_gpus_default 2)
  endif()
endif()
set(REBORN_TEST_GPUS ${reborn_test_gpus_default} CACHE STRING
    "Graphics cards the GL tests share: 2 alternates them between the integrated and the NVIDIA card (Windows), 0: the processor draws, any number at once")
get_property(reborn_tests DIRECTORY PROPERTY TESTS)
set(reborn_gpu 0)
foreach(test IN LISTS reborn_tests)
  if(test MATCHES "^(gl|modern-agree-|modern-es2-|smooth-|app-window-|app-game$|app-view$|app-play|app-capture-)")
    set_property(TEST ${test} APPEND PROPERTY LABELS window) # tools/check-mac.sh leaves them out with REBORN_MAC_WINDOWS=0
    if(REBORN_TEST_GPUS EQUAL 2 AND test MATCHES "^(modern-agree-|smooth-)")
      # The modern pictures' ratchets (tests/modern/) were measured on the integrated card, and the cards' drivers
      # draw a few of the ground's polygons near the camera apart (KVOTCHUR_TURNS-outside: 95.61 % on average there,
      # 95.48 % on the NVIDIA card): always on the integrated card, whatever tests come before. So are classic smooth's
      # pictures' bounds (tests/smooth/, M6f step 7).
      set_property(TEST ${test} APPEND PROPERTY RESOURCE_LOCK gpu-0)
      set_property(TEST ${test} APPEND PROPERTY ENVIRONMENT SHIM_MCCOMPAT=0x800000000)
    elseif(REBORN_TEST_GPUS EQUAL 2)
      set_property(TEST ${test} APPEND PROPERTY RESOURCE_LOCK gpu-${reborn_gpu})
      set_property(TEST ${test} APPEND PROPERTY ENVIRONMENT SHIM_MCCOMPAT=0x80000000${reborn_gpu})
      math(EXPR reborn_gpu "1 - ${reborn_gpu}")
    elseif(NOT REBORN_TEST_GPUS EQUAL 0)
      set_property(TEST ${test} APPEND PROPERTY RESOURCE_LOCK gpu)
    else()
      # The processor draws: a test takes about three threads of ctest's -j (Mesa's two and the program's own) and none
      # needs the computer for itself, the flights' clock is a script's (--display-clock). It takes longer, and its rounding
      # is another: the scripts of tests/tools/ see it by the environment.
      set_property(TEST ${test} PROPERTY RUN_SERIAL FALSE)
      set_property(TEST ${test} PROPERTY PROCESSORS 3)
      set_property(TEST ${test} APPEND PROPERTY ENVIRONMENT REBORN_BY_PROCESSOR=1)
      get_property(reborn_limit TEST ${test} PROPERTY TIMEOUT)
      if(reborn_limit)
        math(EXPR reborn_limit "3 * ${reborn_limit}")
        set_property(TEST ${test} PROPERTY TIMEOUT ${reborn_limit})
      endif()
      if(test MATCHES "^app-window-(network|share|menu)")
        # Side by side they would find each other's games and menus on this computer's network.
        set_property(TEST ${test} APPEND PROPERTY RESOURCE_LOCK network)
      endif()
      if(test MATCHES "^app-window-graphics-(keys|touch|sea)$")
        # They fly on with the strong sea or relief: seconds a picture for the processor, minutes a flight.
        set_property(TEST ${test} PROPERTY DISABLED TRUE)
      endif()
    endif()
  endif()
endforeach()
# No test ever waits for a person: the dialogs and the message boxes off (app.md "The start").
foreach(test IN LISTS reborn_tests)
  set_property(TEST ${test} APPEND PROPERTY ENVIRONMENT REBORN_NO_DIALOGS=1)
endforeach()
