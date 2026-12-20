# One reference flight's frames, both runs of the original, replayed by this program's rasteriser with frame-replay
# (frames.md "frame-replay", verification.md "The reference frames"): every frame's primitives drawn again must give
# the original's 3D world inside the view and its final picture, pixel for pixel. Without the game or the reference
# frames the test says so in a line ctest reports as skipped (SKIP_REGULAR_EXPRESSION in tests/CMakeLists.txt).
#   cmake -DPROGRAM=<frame-replay> -DGAME=<game folder> -DDIR=<the references' folder> -DFLIGHT=<name> -P FrameReplay.cmake
cmake_minimum_required(VERSION 3.28)

if(NOT GAME OR NOT EXISTS "${GAME}/FSIM.LBB")
  message("Replay skipped: no game folder (REBORN_GAME_DIR '${GAME}')")
  return()
endif()
if(NOT DIR OR NOT EXISTS "${DIR}/frames/manifest.txt")
  message("Replay skipped: no reference frames (REBORN_TRACES_DIR '${DIR}')")
  return()
endif()
set(manifests "")
foreach(run run1 run2)
  set(manifest "${DIR}/frames/${FLIGHT}/${run}/manifest.txt")
  if(NOT EXISTS "${manifest}")
    message(FATAL_ERROR "${manifest}: missing")
  endif()
  list(APPEND manifests "${manifest}")
endforeach()

execute_process(COMMAND "${PROGRAM}" --game "${GAME}" --manifest ${manifests}
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors)
string(REGEX MATCH "[0-9]+ frames replayed, [0-9]+ differs?" summary "${output}")
message("frame-replay ${FLIGHT} run1 and run2: ${summary}")
if(NOT result STREQUAL "0")
  message("${output}${errors}")
  message(FATAL_ERROR "frame-replay ended with ${result}: a frame of ${FLIGHT} replays otherwise (or cannot be read)")
endif()
