# The video app-window-independence-video wrote, encoded by video-encode (.claude/docs/video.md "The encoder"): an MP4
# of as many pictures as the file has, its first box the file's type. Skipped when the flight wrote none (no game, no
# window).
#   cmake -DENCODE=<video-encode> -DVIDEO=<pictures> -DSOUND=<wav> -DOUT=<mp4> -P VideoEncodeTest.cmake
cmake_minimum_required(VERSION 3.28)

if(NOT EXISTS "${VIDEO}" OR NOT EXISTS "${SOUND}")
  message("Video encoding skipped: no video of the window's flight here")
  return()
endif()
file(SIZE "${VIDEO}" size)
file(STRINGS "${VIDEO}" head LIMIT_COUNT 1)
if(NOT head MATCHES "^reborn-video 1 ([0-9]+) ([0-9]+) ")
  message(FATAL_ERROR "${VIDEO}: not a video's head: ${head}")
endif()
string(LENGTH "${head}" head_size)
math(EXPR pictures "(${size} - ${head_size} - 1) / (${CMAKE_MATCH_1} * ${CMAKE_MATCH_2} * 4)")
file(REMOVE "${OUT}")
execute_process(COMMAND "${ENCODE}" "${OUT}" "${VIDEO}" "${SOUND}" 500
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 60)
message("${output}${errors}")
if(NOT result STREQUAL "0")
  message(FATAL_ERROR "video-encode ended with ${result}")
endif()
if(NOT output MATCHES "^${pictures} pictures")
  message(FATAL_ERROR "The file has ${pictures} pictures")
endif()
file(READ "${OUT}" type OFFSET 4 LIMIT 4 HEX)
if(NOT type STREQUAL "66747970") # ftyp
  message(FATAL_ERROR "${OUT} does not start as an MP4")
endif()
