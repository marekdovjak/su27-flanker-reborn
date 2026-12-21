# tools/smooth-measure: the modern picture's smooth motion measured on a recorded flight's steps
# (.claude/docs/verification.md "Performance"). A desktop program on the portable libraries and render/modern's
# SmoothMotion (no window, no GL); built with the desktop tools (Linux and the Mac too), not for Symbian.
add_executable(smooth-measure SmoothMeasure.cpp)
target_link_libraries(smooth-measure PRIVATE reborn::data reborn::sim reborn::scene reborn::render_modern)
reborn_compile_options(smooth-measure)
