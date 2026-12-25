# One reference flight drawn by both renderers and compared (verification.md "The modern picture against classic
# flat"): reborn flies the flight as headless (its arguments those of tests/frames/<flight>.txt) and at the steps of
# the recording's first run writes the classic frames and the modern pictures of the same snapshots (--pictures with
# --renderer modern, drawn in a hidden window at 640 x 480 with the original's look, field of view, reach and
# detail); frame-diff
# --rgb gives the share of the view's pixels whose colours agree (the classic 3D world's picture through its colours
# against the modern picture of the world alone), and with --overlay the share of the overlay's pixels (classic flat's
# final picture where its overlay drew, against the modern picture with its overlay). The test passes while each
# lowest share of the flight's pictures is not below tests/modern/<flight>.txt's and each average not below its own:
#   agree <percent>             the world's lowest share, at most two decimals
#   average <percent>           the world's average share
#   overlay <percent>           the overlay's lowest share (the cockpit, the HUD) in the pictures whose overlay is more
#                               than the status line
#   overlay-average <percent>   their average share
#   status <percent>            the overlay's lowest share in the pictures whose overlay is the status line alone, told
#                               by its number of pixels (640 x 18 = 11520; its traced glyphs are antialiased here)
#   status-average <percent>    their average share
#   until <step>                only the pictures before that step (optional: the shares were measured on them)
# all raised as the renderer comes nearer, never lowered. The file has the two ratchets of a kind of overlay when the
# flight has pictures of it and only then, so no picture goes without a ratchet.
# Without the game, the reference frames or a window with OpenGL the test says so in a line ctest reports as skipped.
#   cmake -DREBORN=<reborn> -DDIFF=<frame-diff> -DGAME=<folder> -DDIR=<references> -DFLIGHT=<name>
#         -DFRAMES=<tests/frames> -DMODERN=<tests/modern> -DOUT=<folder> [-DPACKED_DEPTH=ON] -P ModernAgree.cmake
# PACKED_DEPTH: drawn with the depth packed with the stencil, 24 bits (reborn --packed-depth): the same ratchets.
cmake_minimum_required(VERSION 3.28)
include("${CMAKE_CURRENT_LIST_DIR}/FramesUntil.cmake")

if(NOT GAME OR NOT IS_DIRECTORY "${GAME}")
  message("Modern pictures skipped: no game folder (REBORN_GAME_DIR '${GAME}')")
  return()
endif()
set(run1 "${DIR}/frames/${FLIGHT}/run1/manifest.txt")
if(NOT DIR OR NOT EXISTS "${run1}")
  message("Modern pictures skipped: no reference frames of ${FLIGHT} (REBORN_TRACES_DIR '${DIR}')")
  return()
endif()

# The flight's arguments (tests/frames/<flight>.txt) and the share (tests/modern/<flight>.txt).
file(STRINGS "${FRAMES}/${FLIGHT}.txt" lines REGEX "^args ")
list(GET lines 0 line)
string(REGEX REPLACE "^args " "" line "${line}")
separate_arguments(arguments UNIX_COMMAND "${line}")
set(share_file "${MODERN}/${FLIGHT}.txt")
frames_until("${FRAMES}/${FLIGHT}.txt" "${run1}" "${OUT}-until/${FLIGHT}" run1 "${share_file}")
file(STRINGS "${share_file}" lines)
set(agree "")
set(least_average "")
set(overlay_agree "")
set(overlay_average "")
set(status_agree "")
set(status_average "")
foreach(line IN LISTS lines)
  string(REGEX REPLACE "#.*$" "" line "${line}")
  string(STRIP "${line}" line)
  if(line MATCHES "^agree ([0-9]+(\\.[0-9][0-9]?)?)$")
    set(agree "${CMAKE_MATCH_1}")
  elseif(line MATCHES "^average ([0-9]+(\\.[0-9][0-9]?)?)$")
    set(least_average "${CMAKE_MATCH_1}")
  elseif(line MATCHES "^overlay ([0-9]+(\\.[0-9][0-9]?)?)$")
    set(overlay_agree "${CMAKE_MATCH_1}")
  elseif(line MATCHES "^overlay-average ([0-9]+(\\.[0-9][0-9]?)?)$")
    set(overlay_average "${CMAKE_MATCH_1}")
  elseif(line MATCHES "^status ([0-9]+(\\.[0-9][0-9]?)?)$")
    set(status_agree "${CMAKE_MATCH_1}")
  elseif(line MATCHES "^status-average ([0-9]+(\\.[0-9][0-9]?)?)$")
    set(status_average "${CMAKE_MATCH_1}")
  elseif(NOT line STREQUAL "" AND NOT line MATCHES "^until [0-9]+$")
    message(FATAL_ERROR "${share_file}: '${line}' is not 'until <step>', 'agree', 'average', 'overlay', "
                        "'overlay-average', 'status' or 'status-average <percent>'")
  endif()
endforeach()
if(agree STREQUAL "" OR least_average STREQUAL "")
  message(FATAL_ERROR "${share_file}: needs 'agree' and 'average <percent>'")
endif()
foreach(kind overlay status)
  if("${${kind}_agree}" STREQUAL "" AND NOT "${${kind}_average}" STREQUAL "" OR
      "${${kind}_average}" STREQUAL "" AND NOT "${${kind}_agree}" STREQUAL "")
    message(FATAL_ERROR "${share_file}: '${kind}' and '${kind}-average <percent>' go together")
  endif()
endforeach()

# hundredths(<percent> <variable>): a percentage of at most two decimals in 1/100 percent.
function(hundredths percent variable)
  if(percent MATCHES "^([0-9]+)\\.([0-9])$")
    set(value "${CMAKE_MATCH_1}${CMAKE_MATCH_2}0")
  elseif(percent MATCHES "^([0-9]+)\\.([0-9][0-9])$")
    set(value "${CMAKE_MATCH_1}${CMAKE_MATCH_2}")
  else()
    set(value "${percent}00")
  endif()
  string(REGEX REPLACE "^0+([0-9])" "\\1" value "${value}")
  set(${variable} ${value} PARENT_SCOPE)
endfunction()

set(folder "${OUT}/${FLIGHT}")
file(REMOVE_RECURSE "${folder}" "${OUT}/${FLIGHT}-user")
file(MAKE_DIRECTORY "${folder}")
# The original's reach and detail: the distances' and the detail's multipliers 1, the cells' objects by su27.ini's
# object detail (app.md "The settings"; the file's version current, so nothing in it is upgraded).
file(WRITE "${OUT}/${FLIGHT}-user/reborn.ini"
  "settings-version = 2\nground-distance = 1\nobject-distance = 1\ndetail = 1\nobject-detail = game\n")
set(packed "")
if(PACKED_DEPTH)
  set(packed --packed-depth)
endif()
execute_process(COMMAND "${REBORN}" --game "${GAME}" ${arguments} --pictures "${folder}" --picture-steps "${run1}"
    --renderer modern --look flat --size 640x480 --user "${OUT}/${FLIGHT}-user" ${packed}
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 600)
if(NOT result STREQUAL "0")
  if("${output}${errors}" MATCHES "The video cannot be started|No window with OpenGL")
    message("Modern pictures skipped: no window here (${output}${errors})")
    return()
  endif()
  message("${output}${errors}")
  message(FATAL_ERROR "reborn ended with ${result}")
endif()

# compare(<what> <diff's options> <manifest> <least> <least average> <count>): one comparison and its ratchet; <count>
# is then the number of pictures compared. Empty ratchets are right only with no picture to compare, others only with
# one.
function(compare what options manifest least least_average count_variable)
  set(ratchet TRUE)
  if("${least}" STREQUAL "" OR "${least_average}" STREQUAL "")
    set(ratchet FALSE)
    set(least 0)
    set(least_average 0)
  endif()
  execute_process(COMMAND "${DIFF}" --rgb --manifest ${options} --agree ${least} "${folder}/manifest.txt"
      "${folder}/${manifest}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 600)
  if(result STREQUAL "0" AND "${output}" MATCHES "\n0 pictures compared\\.")
    if(ratchet)
      message(FATAL_ERROR "${share_file}: a ratchet of ${what}, but ${FLIGHT} has no such picture")
    endif()
    set(${count_variable} 0 PARENT_SCOPE)
    return()
  endif()
  if(NOT "${output}" MATCHES "([0-9]+) pictures? compared, the lowest share ([0-9]+\\.[0-9][0-9])% \\((.*)\\), on average ([0-9]+\\.[0-9][0-9])%")
    message("${output}${errors}")
    message(FATAL_ERROR "frame-diff ended with ${result} without its summary")
  endif()
  set(count "${CMAKE_MATCH_1}")
  set(lowest "${CMAKE_MATCH_2}")
  set(where "${CMAKE_MATCH_3}")
  set(average "${CMAKE_MATCH_4}")
  if(NOT ratchet)
    message(FATAL_ERROR "${share_file}: ${count} pictures of ${what}, the lowest share agreeing ${lowest}% (${where}), "
                        "on average ${average}%, without their two ratchets")
  endif()
  message("${FLIGHT} (${what}): ${count} pictures, the lowest share agreeing ${lowest}% (${where}), on average "
          "${average}%; at least ${least}% and on average ${least_average}% wanted")
  if(NOT result STREQUAL "0")
    message("${output}${errors}")
    message(FATAL_ERROR "A modern picture of ${FLIGHT} (${what}) agrees with classic flat in less than ${least}%")
  endif()
  # The shares in 1/100 percent: the average held, whether the ratchet can be raised.
  hundredths(${lowest} lowest_hundredths)
  hundredths(${least} agree_hundredths)
  hundredths(${average} average_hundredths)
  hundredths(${least_average} least_average_hundredths)
  if(average_hundredths LESS least_average_hundredths)
    message(FATAL_ERROR "The modern pictures of ${FLIGHT} (${what}) agree with classic flat in ${average}% on "
                        "average, less than ${least_average}%")
  endif()
  # Raised when a share passes its ratchet by 0.1 or more (the ratchet is kept less than 0.1 below the measured).
  math(EXPR lowest_over "${lowest_hundredths} - ${agree_hundredths}")
  math(EXPR average_over "${average_hundredths} - ${least_average_hundredths}")
  if(lowest_over GREATER_EQUAL 10 OR average_over GREATER_EQUAL 10)
    message("The ratchet of ${FLIGHT} (${what}) can be raised: ${lowest}, average ${average} (${share_file})")
  endif()
  set(${count_variable} ${count} PARENT_SCOPE)
endfunction()

# The status line's pixels: 640 columns of the 18 rows below the outside views' picture.
set(status_pixels 11520)
compare("the world" "--view" "modern.txt" "${agree}" "${least_average}" world_count)
compare("the overlay" "--overlay;--overlay-not;${status_pixels}" "modern-overlay.txt" "${overlay_agree}"
  "${overlay_average}" overlay_count)
compare("the status line" "--overlay;--overlay-is;${status_pixels}" "modern-overlay.txt" "${status_agree}"
  "${status_average}" status_count)
file(STRINGS "${run1}" wanted REGEX "^step ")
list(LENGTH wanted wanted)
math(EXPR overlays "${overlay_count} + ${status_count}")
if(NOT world_count EQUAL wanted OR NOT overlays EQUAL wanted)
  message(FATAL_ERROR "${world_count} pictures of ${FLIGHT} compared, ${overlay_count} with an overlay and "
                      "${status_count} with the status line alone; the recording has ${wanted}")
endif()
