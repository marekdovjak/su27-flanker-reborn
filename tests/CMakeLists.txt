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

  if(REBORN_GAME_DIR)
    # Local: the real game folder is found and a window draws a few pictures.
    add_test(NAME app-game COMMAND reborn --game ${REBORN_GAME_DIR} --frames 30)
    set_tests_properties(app-game PROPERTIES
      PASS_REGULAR_EXPRESSION "Found Su-27 Flanker SCE 1\\.5.*OpenGL [3-9]\\..*Ended after 30 pictures")
  endif()
endif()
