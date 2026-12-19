# tools/trace-diff: the comparison of two state traces (.claude/docs/trace.md "trace-diff"). A desktop program, not a
# library: data's trace code and the whole standard library; built wherever the tests are, not for Symbian.
add_executable(trace-diff TraceDiff.cpp)
target_link_libraries(trace-diff PRIVATE reborn::data)
reborn_compile_options(trace-diff)
