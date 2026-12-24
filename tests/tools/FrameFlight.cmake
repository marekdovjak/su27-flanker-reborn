# One reference flight's pictures drawn by this program and compared with the original's recorded frames
# (verification.md "The pictures' ratchet"): reborn --headless flies the flight and writes its pictures at the steps
# of the recording's first run (--pictures, --picture-steps), then frame-diff compares the 3D world's pictures inside
# the view and the final pictures whole, the second run's disagreements left out as noise. The flight's file in
# tests/frames/ gives:
#   args <reborn's arguments for the flight>   (the game folder, --headless and the pictures' options are added)
#   until <step>                                 only the frames before that step (optional: FramesUntil.cmake)
#   without <step> ...                           not the frames of these steps, which show a view this program does not
#                                                have yet (optional: FramesUntil.cmake)
#   random <step> <count>                        the drawing's random numbers drawn before that step's picture in the
#                                                recording's run 1 (optional, a line a step: FramesUntil.cmake)
#   refreshed <step> <time>                      the steps' time of the time of day's last refresh before that step's
#                                                picture in run 1 (optional, the same)
#   craters <heading>,...                        the craters' headings in the recording's run 1 (optional, the same)
#   pictures recorded                            the slip balls moved by the pictures run 1 drew (optional, the same)
#   time recorded                                the time each frame of run 1 showed (optional, the same)
#   alone world                                  the world's pictures compared with run 1 alone, no pair's noise left
#                                                out (optional: a flight whose random shapes the lines above give)
#   allow <n>                                    the most differing pixels a world's picture may have inside the view
#   allow-final <n>                              the most differing pixels a final picture may have
# Both are lowered as M4's steps land, never raised.
# Without the game or the reference frames the test says so in a line ctest reports as skipped.
#   cmake -DREBORN=<reborn> -DDIFF=<frame-diff> -DGAME=<folder> -DDIR=<references> -DFLIGHT=<name>
#         -DFRAMES=<tests/frames> -DOUT=<folder> -P FrameFlight.cmake
cmake_minimum_required(VERSION 3.28)
include("${CMAKE_CURRENT_LIST_DIR}/FramesUntil.cmake")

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
set(allow_final "")
set(alone_world FALSE)
foreach(line IN LISTS lines)
  string(REGEX REPLACE "#.*$" "" line "${line}")
  string(STRIP "${line}" line)
  if(line MATCHES "^args (.*)$")
    separate_arguments(arguments UNIX_COMMAND "${CMAKE_MATCH_1}")
  elseif(line MATCHES "^allow ([0-9]+)$")
    set(allow "${CMAKE_MATCH_1}")
  elseif(line MATCHES "^allow-final ([0-9]+)$")
    set(allow_final "${CMAKE_MATCH_1}")
  elseif(line STREQUAL "alone world")
    set(alone_world TRUE)
  elseif(NOT line STREQUAL "" AND NOT line MATCHES "^(until [0-9]+|random [0-9]+ [0-9]+|refreshed [0-9]+ [0-9]+|without [0-9 ]+|craters [0-9,]+|pictures recorded|time recorded)$")
    message(FATAL_ERROR "${flight_file}: '${line}' is not 'args ...', 'until <step>', 'without <step> ...', 'random <step> <count>', 'refreshed <step> <time>', 'craters <heading>,...', 'pictures recorded', 'time recorded', 'alone world', 'allow <n>' or 'allow-final <n>'")
  endif()
endforeach()
if(arguments STREQUAL "" OR allow STREQUAL "" OR allow_final STREQUAL "")
  message(FATAL_ERROR "${flight_file}: needs 'args ...', 'allow <n>' and 'allow-final <n>'")
endif()

set(folder "${OUT}/${FLIGHT}")
file(REMOVE_RECURSE "${folder}")
file(MAKE_DIRECTORY "${folder}")
frames_until("${flight_file}" "${run1}" "${OUT}-until/${FLIGHT}/run1" run1)
frames_until("${flight_file}" "${run2}" "${OUT}-until/${FLIGHT}/run2" run2)
execute_process(COMMAND "${REBORN}" --game "${GAME}" ${arguments} --headless --pictures "${folder}"
    --picture-steps "${run1}"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 600)
if(NOT result STREQUAL "0")
  message("${output}${errors}")
  message(FATAL_ERROR "reborn ended with ${result}")
endif()

file(STRINGS "${run1}" wanted REGEX "^step ")
list(LENGTH wanted wanted)

# compare(<frame-diff's parts> <the line's name> <allowed> <the output's picture word>): one comparison of the flight.
function(compare parts name allowed word)
  set(extra --pair "${run2}")
  if(parts STREQUAL "world" AND alone_world)
    set(extra "")
  endif()
  if(parts STREQUAL "world")
    list(APPEND extra --view)
  endif()
  execute_process(COMMAND "${DIFF}" --manifest --only ${parts} ${extra} --allow ${allowed} "${run1}"
      "${folder}/manifest.txt"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 600)
  # The most differing pixels of a picture: what the ratchet can be lowered to.
  # A frame without the 3D world (the map's kept picture, the clock) counts as a world's picture with none differing.
  string(REGEX MATCHALL "${word}: ([0-9]+ pixels compared, [0-9]+ differ|none in A)" pictures "${output}")
  set(most 0)
  set(count 0)
  foreach(picture IN LISTS pictures)
    set(n 0)
    if(picture MATCHES "differ$")
      string(REGEX REPLACE "^.*compared, ([0-9]+) differ$" "\\1" n "${picture}")
    endif()
    if(n GREATER most)
      set(most ${n})
    endif()
    math(EXPR count "${count} + 1")
  endforeach()
  string(REGEX MATCH "[0-9]+ frames? compared, [0-9]+ differs?" summary "${output}")
  message("${FLIGHT} ${parts}: ${summary} beyond ${allowed} pixels; ${count} pictures, the most differing pixels ${most}")
  if(NOT result STREQUAL "0")
    message("${output}${errors}")
    message(FATAL_ERROR "frame-diff ended with ${result}: a picture of ${FLIGHT} (${parts}) differs in more than ${allowed} pixels")
  endif()
  if(NOT count EQUAL wanted)
    message(FATAL_ERROR "${count} pictures of ${FLIGHT} (${parts}) compared, the recording has ${wanted}")
  endif()
  if(most LESS allowed)
    message("The ratchet of ${FLIGHT} can be lowered: ${name} ${most} (${flight_file})")
  endif()
endfunction()

compare(world allow ${allow} World)
compare(frame allow-final ${allow_final} Frame)
