# The M0 debugging test built with compiler B, symbian-platform (Clang/LLD, libc++), for ARMv5T: build-clang.sh
# configures it with the SDK's toolchain file.
cmake_minimum_required(VERSION 3.28)
project(reborn_crash LANGUAGES CXX ASM)
include(SymbianApp)

symbian_add_executable(reborn_crash_clang symbian/crash_symbian.cpp)
target_compile_definitions(reborn_crash_clang PRIVATE CRASH_TAG="clang" CRASH_ENTRY_MAIN)
target_link_libraries(reborn_crash_clang PRIVATE Symbian::EUser Symbian::CxxAbi)
symbian_publish_executable(reborn_crash_clang UID3 0xE5270009)
