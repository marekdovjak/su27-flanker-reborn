# tools/frame-diff: the comparison of two recorded frames or two flights' frames (.claude/docs/frames.md
# "frame-diff"). A desktop program, not a library: data's frame code and the whole standard library; built wherever
# the tests are, not for Symbian.
add_executable(frame-diff FrameDiff.cpp)
target_link_libraries(frame-diff PRIVATE reborn::data)
reborn_compile_options(frame-diff)
