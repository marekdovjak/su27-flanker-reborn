# The fingers' and keys' test (touch_symbian.cpp; player.md) built with compiler B, symbian-platform, for ARMv5T:
# build-clang.sh configures it with the SDK's toolchain file.
cmake_minimum_required(VERSION 3.28)
project(reborn_touch LANGUAGES CXX ASM)
include(SymbianApp)

# The shared window code lies outside this project's folder, which symbian_add_executable refuses: a library of its own.
add_library(reborn_touch_window STATIC ${CMAKE_CURRENT_SOURCE_DIR}/../shared/AppWindow.cpp)
target_compile_definitions(reborn_touch_window PRIVATE REBORN_ENTRY_MAIN)
target_link_libraries(reborn_touch_window PRIVATE Symbian::EUser Symbian::WindowServer)
target_include_directories(reborn_touch_window AFTER PRIVATE "${SYMBIAN_SDK_PREFIX}/include/native")

symbian_add_executable(reborn_touch_clang touch_symbian.cpp)
target_include_directories(reborn_touch_clang PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../shared)
target_compile_definitions(reborn_touch_clang PRIVATE REBORN_TOUCH_TAG="clang" REBORN_TOUCH_UID3=0xE5270010
  REBORN_ENTRY_MAIN)
target_link_libraries(reborn_touch_clang PRIVATE Symbian::EUser Symbian::CxxAbi Symbian::WindowServer Symbian::Hal
  reborn_touch_window "${SYMBIAN_SDK_PREFIX}/proxies/efsrv/efsrv.dso")
target_include_directories(reborn_touch_clang AFTER PRIVATE "${SYMBIAN_SDK_PREFIX}/include/native")
symbian_publish_executable(reborn_touch_clang UID3 0xE5270010)
