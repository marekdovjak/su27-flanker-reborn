# The M0 window test built with compiler B, symbian-platform (Clang/LLD, libc++), for ARMv5T: build-clang.sh
# configures it with the SDK's toolchain file. A window from the window server (the shared AppWindow), EGL and OpenGL ES
# 2.0.
cmake_minimum_required(VERSION 3.28)
project(reborn_gles LANGUAGES CXX ASM)
include(SymbianApp)

symbian_add_executable(reborn_gles_clang src/gles_symbian.cpp ${CMAKE_CURRENT_SOURCE_DIR}/../shared/AppWindow.cpp)
target_include_directories(reborn_gles_clang PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../shared)
target_compile_definitions(reborn_gles_clang PRIVATE GLES_TAG="clang" GLES_UID3=0xE5270005 GLES_ENTRY_MAIN
  REBORN_ENTRY_MAIN)
target_link_libraries(reborn_gles_clang PRIVATE Symbian::EUser Symbian::CxxAbi Symbian::WindowServer Symbian::Hal
  Symbian::EGL Symbian::GLES2 "${SYMBIAN_SDK_PREFIX}/proxies/efsrv/efsrv.dso"
  "${SYMBIAN_SDK_PREFIX}/proxies/apgrfx/apgrfx.dso")
# apgwgnam.h (the window group's name for the task list) is among the SDK's native headers; searched after the rest.
target_include_directories(reborn_gles_clang AFTER PRIVATE "${SYMBIAN_SDK_PREFIX}/include/native")
symbian_publish_executable(reborn_gles_clang UID3 0xE5270005)
