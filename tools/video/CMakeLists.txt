# tools/video: the video of a flight (.claude/docs/video.md "The encoder"). Windows alone: its H.264 and AAC encoders
# are the system's (Media Foundation), nothing else is needed.
add_executable(video-encode VideoEncode.cpp)
target_link_libraries(video-encode PRIVATE mfplat mfreadwrite mfuuid ole32)
reborn_compile_options(video-encode)
