# The M0 budget program built with compiler B, symbian-platform (Clang/LLD, libc++), for ARMv5T: build-clang.sh
# configures it with the SDK's toolchain file. symbian_add_executable takes every source of this folder, so the
# program's own are kept (the host reference stays out).
cmake_minimum_required(VERSION 3.28)
project(reborn_budget LANGUAGES CXX ASM)
include(SymbianApp)

symbian_add_executable(reborn_budget_clang core/budget_core.cpp symbian/budget_symbian.cpp)
get_target_property(budget_sources reborn_budget_clang SOURCES)
list(FILTER budget_sources EXCLUDE REGEX "/host/")
set_property(TARGET reborn_budget_clang PROPERTY SOURCES "${budget_sources}")
target_compile_definitions(reborn_budget_clang PRIVATE BUDGET_TAG="clang" BUDGET_ENTRY_MAIN)
target_link_libraries(reborn_budget_clang PRIVATE Symbian::EUser Symbian::CxxAbi Symbian::Hal
  "${SYMBIAN_SDK_PREFIX}/proxies/efsrv/efsrv.dso")
symbian_publish_executable(reborn_budget_clang UID3 0xE5270007)
