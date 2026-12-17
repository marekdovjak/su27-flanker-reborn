# The M0 window test built with compiler B, symbian-platform (Clang/LLD, libc++), for ARMv5T: build-clang.sh
# configures it with the SDK's toolchain file. A window from the window server, EGL and OpenGL ES 2.0.
cmake_minimum_required(VERSION 3.28)
project(reborn_gles LANGUAGES CXX ASM)
include(SymbianApp)

symbian_add_executable(reborn_gles_clang src/gles_symbian.cpp)
target_compile_definitions(reborn_gles_clang PRIVATE GLES_TAG="clang" GLES_ENTRY_MAIN)
target_link_libraries(reborn_gles_clang PRIVATE Symbian::EUser Symbian::CxxAbi Symbian::WindowServer Symbian::Hal
  Symbian::EGL Symbian::GLES2 "${SYMBIAN_SDK_PREFIX}/proxies/efsrv/efsrv.dso")
symbian_publish_executable(reborn_gles_clang UID3 0xE5270005)
