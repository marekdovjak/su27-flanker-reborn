# tools/headless: reborn-headless, the headless simulation as a program of its own (.claude/docs/sim.md "A flight run
# headless"): no window, no SDL, no platform; sim's runner with the standard library's files. Built wherever the tests
# are (Linux and the Mac without the app too); on Symbian the same runner is tests/symbian/headless/.
add_executable(reborn-headless HeadlessMain.cpp)
target_link_libraries(reborn-headless PRIVATE reborn::sim reborn::net reborn::render_classic)
target_compile_definitions(reborn-headless PRIVATE REBORN_VERSION="${PROJECT_VERSION}")
reborn_compile_options(reborn-headless)
if(MSVC)
  target_compile_definitions(reborn-headless PRIVATE _CRT_SECURE_NO_WARNINGS) # fopen is the portable call
endif()
