# The player as a Symbian program (PlayerSymbian.cpp, the portable parts beside it, src/app's virtual joystick and the
# shared bridge and window in tools/symbian/shared/; player.md), built with compiler B by tests/symbian/build-clang.sh
# through this project's own CMake; compiler A builds the same sources with tests/symbian/build-gcc14.cmd.
# symbian_add_executable also takes every source of this folder (it has symbian.toml with an [application]): only this
# program's own are here.
set(shared ${PROJECT_SOURCE_DIR}/tools/symbian/shared)
symbian_add_executable(reborn_player_clang
  ${CMAKE_CURRENT_SOURCE_DIR}/PlayerSymbian.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/ScreenGl.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/GlFunctions.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/PlayerRun.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/PlayerMenu.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/ModelBook.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/PagePainter.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/LiveScene.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/ModernFlight.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/Heap.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/PlayerControls.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/PlayerSound.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/SoundStream.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/SoundSpeaker.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/PlayerKeys.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/HandScript.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/TouchLayer.cpp
  ${PROJECT_SOURCE_DIR}/src/app/VirtualJoystick.cpp
  ${shared}/SymbianIo.cpp
  ${shared}/FlightIo.cpp
  ${shared}/AppWindow.cpp
  ${shared}/FloatToLong.cpp
)
target_include_directories(reborn_player_clang PRIVATE ${shared} ${PROJECT_SOURCE_DIR}/src)
target_compile_definitions(reborn_player_clang PRIVATE REBORN_PLAYER_TAG="clang" REBORN_PLAYER_UID3=0xE527000F
  REBORN_ENTRY_MAIN REBORN_VERSION="${PROJECT_VERSION}")
target_compile_options(reborn_player_clang PRIVATE -ffp-contract=off)
target_link_libraries(reborn_player_clang PRIVATE reborn::core reborn::data reborn::sim reborn::scene
  reborn::render_classic reborn::render_modern reborn::menu reborn::ui reborn::render_gl reborn::render_ui
  reborn::render_touch reborn::audio
  Symbian::EUser Symbian::CxxAbi Symbian::Hal Symbian::WindowServer
  Symbian::EGL Symbian::GLES2 Symbian::AudioStream Symbian::RemConCore Symbian::RemConInterfaceBase
  "${SYMBIAN_SDK_PREFIX}/proxies/efsrv/efsrv.dso" "${SYMBIAN_SDK_PREFIX}/proxies/fbscli/fbscli.dso")
# The one source whose calls into the system leave: with tables to unwind it, and every thread begun ready for a leave
# (the SDK's startup does it under this name). Not symbian_enable_native_leaves, whose TRAP needs what the system of the
# E7, the X7, the N8 and the E6 has not (SoundSpeaker.h).
set_property(SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/SoundSpeaker.cpp APPEND PROPERTY COMPILE_OPTIONS -fexceptions)
target_compile_definitions(reborn_player_clang PRIVATE SYMBIAN_NATIVE_LEAVES=1)
# Every `new` and `delete` of the program through Heap.cpp's.
foreach(name _Znwj _Znaj _ZnwjRKSt9nothrow_t _ZnajRKSt9nothrow_t _ZdlPv _ZdaPv _ZdlPvj _ZdaPvj _ZdlPvRKSt9nothrow_t
    _ZdaPvRKSt9nothrow_t)
  target_link_options(reborn_player_clang PRIVATE "--wrap=${name}")
endforeach()
symbian_publish_executable(reborn_player_clang UID3 0xE527000F)
