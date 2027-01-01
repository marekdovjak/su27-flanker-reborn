cmake_minimum_required(VERSION 3.28)

project(Su27FlankerReborn VERSION 0.6.2 DESCRIPTION "Su-27 Flanker Reborn" LANGUAGES C CXX)

option(REBORN_BUILD_APP "The executable and its platform backend (SDL3)" ON)
option(REBORN_BUILD_TESTS "The unit tests (doctest) and the checks of the rules" ON)
option(REBORN_WARNINGS_AS_ERRORS "Warnings of this project's code are errors" OFF)
option(REBORN_BUILD_TOOLS "The desktop tools (tools/trace-diff, tools/frame-diff, tools/frame-replay, tools/headless)" ON)

# Symbian: symbian-platform's toolchain file (tests/symbian/build-clang.sh) sets SYMBIAN_TARGET_ARCH. Only the portable
# libraries and their tests as a Symbian program; the game there is tools/symbian/player, without src/platform and src/app.
if(DEFINED SYMBIAN_TARGET_ARCH)
  set(REBORN_SYMBIAN ON)
  enable_language(ASM) # the startup code of symbian-platform's executables
  set(REBORN_BUILD_APP OFF CACHE BOOL "" FORCE)
  set(REBORN_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
  include(SymbianApp)
else()
  set(REBORN_SYMBIAN OFF)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# One executable with everything in it: the C and C++ run-time libraries too.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MSVC)
  # Exceptions are set per target (reborn_compile_options): none in the portable libraries.
  string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
  string(REPLACE "/GR" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")
include(RebornLibraries)

if(APPLE AND REBORN_BUILD_APP)
  enable_language(OBJCXX) # the Mac's Touch Bar, the iPad's list of files (platform.md)
endif()

if(REBORN_BUILD_TESTS)
  enable_testing()
endif()

add_subdirectory(third_party)

add_subdirectory(src/core)
add_subdirectory(src/data)
add_subdirectory(src/sim)
add_subdirectory(src/net)
add_subdirectory(src/scene)
add_subdirectory(src/audio)
add_subdirectory(src/ui)
add_subdirectory(src/menu)
add_subdirectory(src/editor)
# What draws through GL: with the app, on Symbian for its player, and with the tests, which hold the player's portable
# part (no context there: nothing is drawn).
if(REBORN_BUILD_APP OR REBORN_SYMBIAN OR REBORN_BUILD_TESTS)
  set(REBORN_GL_PARTS ON)
else()
  set(REBORN_GL_PARTS OFF)
endif()
if(REBORN_GL_PARTS)
  # The GL layer needs the platform for its context's functions; on Symbian the program gives them itself (the player:
  # tools/symbian/player/GlFunctions.cpp), without the app elsewhere there are none (src/platform/none/).
  add_subdirectory(src/platform)
  add_subdirectory(src/render/gl)
  add_subdirectory(src/render/ui)
  add_subdirectory(src/render/touch)
endif()
if(REBORN_BUILD_APP)
  add_subdirectory(src/render/map)
  add_subdirectory(src/render/model)
endif()
# The classic renderer's rasteriser and 3D pipeline and the modern renderer's parts without GL are portable (every
# platform, Symbian included); what draws through GL (the frame presenter, the modern renderer's drawing) only with
# the app.
add_subdirectory(src/render/classic)
add_subdirectory(src/render/modern)
if(REBORN_BUILD_APP)
  add_subdirectory(src/app)
endif()

# The desktop tools: programs of their own on the portable libraries, with the whole standard library (build.md).
if(REBORN_BUILD_TOOLS)
  add_subdirectory(tools/trace-diff)
  add_subdirectory(tools/frame-diff)
  add_subdirectory(tools/frame-replay)
  add_subdirectory(tools/headless)
  add_subdirectory(tools/smooth-measure)
  if(WIN32)
    add_subdirectory(tools/video)
  endif()
endif()
# On Symbian the headless simulation and the demo-track player are Symbian programs of their own (build.md "Building
# for Symbian").
if(REBORN_SYMBIAN)
  add_subdirectory(tools/symbian/headless)
  add_subdirectory(tools/symbian/player)
endif()

if(REBORN_BUILD_TESTS)
  add_subdirectory(tests)
endif()
# The tests' programs built for Android run in the emulator from this PC's ctest (build.md "Building for Android").
if(ANDROID AND REBORN_BUILD_TESTS)
  add_subdirectory(tools/android)
endif()
