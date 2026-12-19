# The tests that need no game data (verification.md "CI and local tests"); run with ctest. The ones that need the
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
  unit/data/MissionGameTests.cpp
  unit/data/MapTests.cpp
  unit/data/MapGameTests.cpp
  unit/sim/GroundTests.cpp
  unit/sim/GroundGameTests.cpp
  unit/data/SimTablesTests.cpp
  unit/data/ObjectKindsTests.cpp
  unit/sim/WorldTests.cpp
  unit/sim/WorldGameTests.cpp
  unit/sim/KeysTests.cpp
  unit/sim/FlightModelTests.cpp
  unit/data/TraceKeysTests.cpp
  unit/data/ModelTests.cpp
  unit/data/PictureDataTests.cpp
  unit/data/PictureDataGameTests.cpp
)
target_include_directories(reborn_unit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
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
  target_sources(reborn_unit_tests PRIVATE
    unit/fsimcode/OriginalImage.h unit/fsimcode/OriginalImage.cpp unit/fsimcode/OriginalCall.asm
    unit/fsimcode/FixedMathOriginalTests.cpp unit/fsimcode/PicturesOriginalTests.cpp
    unit/fsimcode/FontsOriginalTests.cpp unit/fsimcode/RandomPoseOriginalTests.cpp
    unit/fsimcode/GroundOriginalTests.cpp unit/fsimcode/FlightModelOriginalTests.cpp
    unit/fsimcode/TimeOfDayOriginalTests.cpp)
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
    unit/data/PictureDataGameTests.cpp
    PROPERTIES
    COMPILE_DEFINITIONS "REBORN_GAME_DIR_STRING=\"${REBORN_GAME_DIR}\"")
endif()
# The game's tracks are also compared with the reference traces when REBORN_TRACES_DIR names their folder.
if(REBORN_TRACES_DIR)
  set_property(SOURCE unit/data/MissionGameTests.cpp unit/sim/GroundGameTests.cpp APPEND PROPERTY
    COMPILE_DEFINITIONS "REBORN_TRACES_DIR_STRING=\"${REBORN_TRACES_DIR}\"")
endif()
target_link_libraries(reborn_unit_tests PRIVATE reborn::core reborn::data reborn::sim reborn::doctest)
reborn_compile_options(reborn_unit_tests)
# Without RTTI, as the portable libraries are built: a test class derived from one of theirs (sim's SimObject, Event)
# needs the base's type information, which GCC and Clang give only where the base's own code is built with RTTI.
target_compile_options(reborn_unit_tests PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:$<IF:$<CXX_COMPILER_ID:MSVC>,/GR-,-fno-rtti>>")
add_test(NAME unit COMMAND reborn_unit_tests)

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
  trace_diff_test(noise-bad 3 "noise-bad.txt:1: a word that is not field, where or steps" --noise noise-bad.txt a.trace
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
  # noise list (verification.md "The reference flights"). Local material in REBORN_TRACES_DIR, never committed;
  # without the folder each test is reported as skipped.
  foreach(flight AIR1 SWEEP1 T_FTOFF_CLIMB T_FREEF_TURNS)
    add_test(NAME reference-${flight}
      COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:trace-diff> "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/ReferencePair.cmake)
    set_tests_properties(reference-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Reference skipped:")
  endforeach()
endif()

# M3's gate: each reference flight run by this program's simulation (reborn-headless --trace, also without the app) and
# compared with the original's recording up to the step tests/tracks/<flight>.txt names (verification.md "The
# simulation's gate"); with the app the same flight by reborn --headless too (app-sim-<flight>: the same runner, the
# app's files and log). Without the game or the references each test is reported as skipped.
if(TARGET reborn-headless AND TARGET trace-diff)
  foreach(flight AIR1 SWEEP1 T_FTOFF_CLIMB T_FREEF_TURNS T_FTOFF_CLOCK T_FREEF_CLOCK T_FTOFF_PICTURES)
    add_test(NAME sim-${flight}
      COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn-headless> -DDIFF=$<TARGET_FILE:trace-diff>
        "-DGAME=${REBORN_GAME_DIR}" "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
        -DTRACKS=${CMAKE_CURRENT_SOURCE_DIR}/tracks -DOUT=${CMAKE_CURRENT_BINARY_DIR}/sim
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/SimFlight.cmake)
    set_tests_properties(sim-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Simulation skipped:")
    if(REBORN_BUILD_APP)
      add_test(NAME app-sim-${flight}
        COMMAND ${CMAKE_COMMAND} -DREBORN=$<TARGET_FILE:reborn> -DDIFF=$<TARGET_FILE:trace-diff>
          "-DGAME=${REBORN_GAME_DIR}" "-DDIR=${REBORN_TRACES_DIR}" -DFLIGHT=${flight}
          -DTRACKS=${CMAKE_CURRENT_SOURCE_DIR}/tracks -DOUT=${CMAKE_CURRENT_BINARY_DIR}/app-sim
          -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/SimFlight.cmake)
      set_tests_properties(app-sim-${flight} PROPERTIES SKIP_REGULAR_EXPRESSION "Simulation skipped:")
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
  add_test(NAME headless-missing COMMAND reborn-headless --game ${CMAKE_CURRENT_SOURCE_DIR} --play NO_SUCH.TRK)
  set_tests_properties(headless-missing PROPERTIES
    PASS_REGULAR_EXPRESSION "NO_SUCH.TRK: cannot be read in the current folder")
endif()

# The program's command line and the game check: none of these opens a window.
if(REBORN_BUILD_APP)
  add_test(NAME app-help COMMAND reborn --help)
  set_tests_properties(app-help PROPERTIES PASS_REGULAR_EXPRESSION "Usage: reborn")
  add_test(NAME app-wrong-option COMMAND reborn --no-such-option)
  set_tests_properties(app-wrong-option PROPERTIES WILL_FAIL TRUE)
  # A folder without the game: a clear message, no window, exit 1.
  add_test(NAME app-no-game COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --frames 0)
  set_tests_properties(app-no-game PROPERTIES
    PASS_REGULAR_EXPRESSION "FSIM.LBB: cannot be opened.*SU27.EXE: cannot be opened.*was not found")

  # The data viewer's command line: the game needed, a capture only of the viewer, a capture's file needed.
  add_test(NAME app-view-no-game COMMAND reborn --view)
  set_tests_properties(app-view-no-game PROPERTIES PASS_REGULAR_EXPRESSION "--view needs the game")
  add_test(NAME app-capture-no-view COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --capture page.bmp)
  set_tests_properties(app-capture-no-view PROPERTIES PASS_REGULAR_EXPRESSION "--capture needs --view")
  add_test(NAME app-capture-no-file COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --view --capture)
  set_tests_properties(app-capture-no-file PROPERTIES PASS_REGULAR_EXPRESSION "--capture needs a value")

  # A flight's command line: the game, --headless and a mission's --steps needed; a track's own seed.
  add_test(NAME app-play-no-game COMMAND reborn --play AIR1.TRK --headless)
  set_tests_properties(app-play-no-game PROPERTIES PASS_REGULAR_EXPRESSION "a flight needs the game")
  add_test(NAME app-play-no-headless COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --play AIR1.TRK)
  set_tests_properties(app-play-no-headless PROPERTIES PASS_REGULAR_EXPRESSION "a flight needs --headless")
  add_test(NAME app-trace-no-flight COMMAND reborn --trace a.trace)
  set_tests_properties(app-trace-no-flight PROPERTIES PASS_REGULAR_EXPRESSION "need a flight")
  add_test(NAME app-mission-no-steps COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless)
  set_tests_properties(app-mission-no-steps PROPERTIES PASS_REGULAR_EXPRESSION "--mission needs --steps")
  add_test(NAME app-play-seed
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --play AIR1.TRK --headless --seed 5)
  set_tests_properties(app-play-seed PROPERTIES PASS_REGULAR_EXPRESSION "need --mission: a track carries its own")
  add_test(NAME app-split-range
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --split 8)
  set_tests_properties(app-split-range PROPERTIES PASS_REGULAR_EXPRESSION "--split needs a number from 0 to 7")
  add_test(NAME app-clock-and-split
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --split 0 --clock-from a.trace)
  set_tests_properties(app-clock-and-split PROPERTIES PASS_REGULAR_EXPRESSION "--clock-from and --split: the split is the clock's")
  add_test(NAME app-keys-and-controls
    COMMAND reborn --game ${CMAKE_CURRENT_SOURCE_DIR} --mission A.MIS --headless --steps 1 --keys H@8 --controls-from a.trace)
  set_tests_properties(app-keys-and-controls PROPERTIES PASS_REGULAR_EXPRESSION "--keys and --controls-from: one script at a time")

  # The check of a capture against the picture as data converts it (its own BMP reader).
  add_executable(reborn_capture_check app/CaptureCheck.cpp)
  target_link_libraries(reborn_capture_check PRIVATE reborn::data)
  reborn_compile_options(reborn_capture_check)

  if(REBORN_GAME_DIR)
    # Local: the real game folder is found and a window draws a few pictures.
    add_test(NAME app-game COMMAND reborn --game ${REBORN_GAME_DIR} --frames 30)
    set_tests_properties(app-game PROPERTIES
      PASS_REGULAR_EXPRESSION "Found Su-27 Flanker SCE 1\\.5.*OpenGL [3-9]\\..*Ended after 30 pictures")

    # The viewer pages through its pages in a window; a name that is no page is refused.
    add_test(NAME app-view COMMAND reborn --game ${REBORN_GAME_DIR} --view --frames 30)
    set_tests_properties(app-view PROPERTIES
      PASS_REGULAR_EXPRESSION "Page 1 of [0-9]+: palette.*Ended after 30 pictures")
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
