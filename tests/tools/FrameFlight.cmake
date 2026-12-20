# One reference flight's pictures drawn by this program and compared with the original's recorded frames
# (verification.md "The pictures' ratchet"): reborn --headless flies the flight and writes the world's picture at the
# steps of the recording's first run (--pictures, --picture-steps), then frame-diff compares the 3D world's pictures
# inside the view, the second run's disagreements left out as noise. The flight's file in tests/frames/ gives:
#   args <reborn's arguments for the flight>   (the game folder, --headless and the pictures' options are added)
#   allow <n>                                    the most differing pixels a picture may have: lowered as M4's steps
#                                                land, never raised
# Without the game or the reference frames the test says so in a line ctest reports as skipped.
#   cmake -DREBORN=<reborn> -DDIFF=<frame-diff> -DGAME=<folder> -DDIR=<references> -DFLIGHT=<name>
#         -DFRAMES=<tests/frames> -DOUT=<folder> -P FrameFlight.cmake
cmake_minimum_required(VERSION 3.28)

if(NOT GAME OR NOT IS_DIRECTORY "${GAME}")
  message("Pictures skipped: no game folder (REBORN_GAME_DIR '${GAME}')")
  return()
endif()
set(run1 "${DIR}/frames/${FLIGHT}/run1/manifest.txt")
set(run2 "${DIR}/frames/${FLIGHT}/run2/manifest.txt")
if(NOT DIR OR NOT EXISTS "${run1}" OR NOT EXISTS "${run2}")
  message("Pictures skipped: no reference frames of ${FLIGHT} (REBORN_TRACES_DIR '${DIR}')")
  return()
endif()

set(flight_file "${FRAMES}/${FLIGHT}.txt")
file(STRINGS "${flight_file}" lines)
set(arguments "")
set(allow "")
foreach(line IN LISTS lines)
  string(REGEX REPLACE "#.*$" "" line "${line}")
  string(STRIP "${line}" line)
  if(line MATCHES "^args (.*)$")
    separate_arguments(arguments UNIX_COMMAND "${CMAKE_MATCH_1}")
  elseif(line MATCHES "^allow ([0-9]+)$")
    set(allow "${CMAKE_MATCH_1}")
  elseif(NOT line STREQUAL "")
    message(FATAL_ERROR "${flight_file}: '${line}' is not 'args ...' or 'allow <n>'")
  endif()
endforeach()
if(arguments STREQUAL "" OR allow STREQUAL "")
  message(FATAL_ERROR "${flight_file}: needs 'args ...' and 'allow <n>'")
endif()

set(folder "${OUT}/${FLIGHT}")
file(REMOVE_RECURSE "${folder}")
file(MAKE_DIRECTORY "${folder}")
execute_process(COMMAND "${REBORN}" --game "${GAME}" ${arguments} --headless --pictures "${folder}"
    --picture-steps "${run1}"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 600)
if(NOT result STREQUAL "0")
  message("${output}${errors}")
  message(FATAL_ERROR "reborn ended with ${result}")
endif()

execute_process(COMMAND "${DIFF}" --manifest --pair "${run2}" --only world --view --allow ${allow} "${run1}"
    "${folder}/manifest.txt"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 600)
# The most differing pixels of a picture: what the ratchet can be lowered to.
string(REGEX MATCHALL "World: [0-9]+ pixels compared, [0-9]+ differ" worlds "${output}")
set(most 0)
set(pictures 0)
foreach(world IN LISTS worlds)
  string(REGEX REPLACE "^.*compared, ([0-9]+) differ$" "\\1" n "${world}")
  if(n GREATER most)
    set(most ${n})
  endif()
  math(EXPR pictures "${pictures} + 1")
endforeach()
string(REGEX MATCH "[0-9]+ frames? compared, [0-9]+ differs?" summary "${output}")
message("${FLIGHT}: ${summary} beyond ${allow} pixels; ${pictures} pictures, the most differing pixels ${most}")
if(NOT result STREQUAL "0")
  message("${output}${errors}")
  message(FATAL_ERROR "frame-diff ended with ${result}: a picture of ${FLIGHT} differs in more than ${allow} pixels")
endif()
file(STRINGS "${run1}" wanted REGEX "^step ")
list(LENGTH wanted wanted)
if(NOT pictures EQUAL wanted)
  message(FATAL_ERROR "${pictures} pictures of ${FLIGHT} compared, the recording has ${wanted}")
endif()
if(most LESS allow)
  message("The ratchet of ${FLIGHT} can be lowered to ${most} (${flight_file})")
endif()
