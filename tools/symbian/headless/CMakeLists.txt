# The headless simulation as a Symbian program (HeadlessSymbian.cpp, HeadlessRun.cpp and the bridge's two sides in
# tools/symbian/shared/; build.md "Building for Symbian"), built with compiler B by tests/symbian/build-clang.sh
# through this project's own CMake; compiler A builds the same sources with tests/symbian/build-gcc14.cmd.
# symbian_add_executable also takes every source of this folder (it has symbian.toml with an [application]): only
# this program's own are here.
set(shared ${PROJECT_SOURCE_DIR}/tools/symbian/shared)
symbian_add_executable(reborn_headless_clang
  ${CMAKE_CURRENT_SOURCE_DIR}/HeadlessSymbian.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/HeadlessRun.cpp
  ${shared}/SymbianIo.cpp
  ${shared}/FlightIo.cpp
)
target_include_directories(reborn_headless_clang PRIVATE ${shared})
target_compile_definitions(reborn_headless_clang PRIVATE REBORN_HEADLESS_TAG="clang" REBORN_ENTRY_MAIN
  REBORN_VERSION="${PROJECT_VERSION}")
target_compile_options(reborn_headless_clang PRIVATE -ffp-contract=off)
target_link_libraries(reborn_headless_clang PRIVATE reborn::core reborn::data reborn::sim reborn::scene
  reborn::render_classic
  Symbian::EUser Symbian::CxxAbi Symbian::Hal "${SYMBIAN_SDK_PREFIX}/proxies/efsrv/efsrv.dso")
symbian_publish_executable(reborn_headless_clang UID3 0xE527000D)
