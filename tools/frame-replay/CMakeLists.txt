# tools/frame-replay: a recorded frame's 2D primitives drawn again by this program's rasteriser and compared with the
# original's pictures (.claude/docs/frames.md "frame-replay"). A desktop program, not a library: data's frame code and
# the game's files, render/classic's rasteriser and the whole standard library; built wherever the tests are, not for
# Symbian.
add_executable(frame-replay FrameReplay.cpp)
target_link_libraries(frame-replay PRIVATE reborn::data reborn::render_classic)
reborn_compile_options(frame-replay)
