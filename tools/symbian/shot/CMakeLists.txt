# The picture of the phone's screen (shot_symbian.cpp; player.md) built with compiler B, symbian-platform, for ARMv5T:
# build-clang.sh configures it with the SDK's toolchain file.
cmake_minimum_required(VERSION 3.28)
project(reborn_shot LANGUAGES CXX ASM)
include(SymbianApp)

symbian_add_executable(reborn_shot_clang shot_symbian.cpp)
target_link_libraries(reborn_shot_clang PRIVATE Symbian::EUser Symbian::CxxAbi Symbian::WindowServer
  "${SYMBIAN_SDK_PREFIX}/proxies/efsrv/efsrv.dso" "${SYMBIAN_SDK_PREFIX}/proxies/fbscli/fbscli.dso")
target_include_directories(reborn_shot_clang AFTER PRIVATE "${SYMBIAN_SDK_PREFIX}/include/native")
symbian_publish_executable(reborn_shot_clang UID3 0xE5270011)
