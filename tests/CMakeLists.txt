# The tests that need no game data (verification.md "CI and local tests"); run with ctest. The ones that need the
# game run only where REBORN_GAME_DIR names its folder (local material, never in CI).
set(REBORN_GAME_DIR "" CACHE PATH "The folder of Su-27 Flanker SCE 1.5 for the local tests; empty: they are left out")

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
  unit/data/Sha256Tests.cpp
  unit/data/FsimTablesTests.cpp
  unit/data/LibraryTests.cpp
  unit/data/LibraryGameTests.cpp
  unit/data/PictureTests.cpp
  unit/data/PictureGameTests.cpp
  unit/data/FontTests.cpp
  unit/data/FontGameTests.cpp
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
    unit/fsimcode/FontsOriginalTests.cpp)
  if(REBORN_GAME_DIR)
    set_source_files_properties(unit/fsimcode/OriginalImage.cpp PROPERTIES
      COMPILE_DEFINITIONS "REBORN_GAME_DIR_STRING=\"${REBORN_GAME_DIR}\"")
  endif()
endif()
# The game's own libraries, pictures and fonts, read from the game folder when REBORN_GAME_DIR names it (the cases pass with a
# message without it).
if(REBORN_GAME_DIR)
  set_source_files_properties(unit/data/LibraryGameTests.cpp unit/data/PictureGameTests.cpp unit/data/FontGameTests.cpp
    PROPERTIES
    COMPILE_DEFINITIONS "REBORN_GAME_DIR_STRING=\"${REBORN_GAME_DIR}\"")
endif()
target_link_libraries(reborn_unit_tests PRIVATE reborn::core reborn::data reborn::doctest)
reborn_compile_options(reborn_unit_tests)
add_test(NAME unit COMMAND reborn_unit_tests)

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
