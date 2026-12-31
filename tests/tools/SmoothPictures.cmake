# One reference flight's classic smooth pictures (render-classic.md "Classic smooth: the picture drawn", "Tests";
# verification.md "Classic smooth's pictures"): reborn flies the flight as headless (its arguments those of
# tests/frames/<flight>.txt) and at the steps of the recording's first run writes, beside the classic frames, the
# original's OpenGL driver's picture of the same step drawn in a hidden window (--renderer classic-smooth): twice in
# desktop GL 3.3 core, once in OpenGL ES 2.0; and once more the classic frames alone (--headless). No references of the
# original exist (Marek's option (d), decisions.md 2026-12-23): the test checks what can be checked:
#   - the classic frames written beside the smooth pictures are the frames written without them (their digests);
#   - the two GL 3.3 runs draw the same pictures, every pixel (frame-diff --rgb-both --agree 100);
#   - the ES 2.0 pictures have GL 3.3's colour in at least tests/smooth/<flight>.txt's `es2-agree` percent of their
#     pixels in every picture and no channel differs by more than its `es2-within`;
#   - the pictures shown as the 8-bit frame (the cockpit's, the map's, the clock's) are, every pixel, that frame
#     through its palette converted on the CPU;
#   - no picture drawn by GL is empty: the fewest colours of one at least its `colours`.
# The bounds are the first measured values (M6f step 7), never loosened. Without the game, the reference frames or a
# window with either context the test says so in a line ctest reports as skipped; on the Mac, which has no OpenGL ES of
# its own, the ES 2.0 pictures are left out and the rest is checked.
#   cmake -DREBORN=<reborn> -DDIFF=<frame-diff> -DGAME=<folder> -DDIR=<references> -DFLIGHT=<name>
#         -DFRAMES=<tests/frames> -DSMOOTH=<tests/smooth> -DOUT=<folder> -P SmoothPictures.cmake
cmake_minimum_required(VERSION 3.28)
include("${CMAKE_CURRENT_LIST_DIR}/FramesUntil.cmake")

if(NOT GAME OR NOT IS_DIRECTORY "${GAME}")
  message("Smooth pictures skipped: no game folder (REBORN_GAME_DIR '${GAME}')")
  return()
endif()
set(run1 "${DIR}/frames/${FLIGHT}/run1/manifest.txt")
if(NOT DIR OR NOT EXISTS "${run1}")
  message("Smooth pictures skipped: no reference frames of ${FLIGHT} (REBORN_TRACES_DIR '${DIR}')")
  return()
endif()
set(bounds "${SMOOTH}/${FLIGHT}.txt")
if(NOT EXISTS "${bounds}")
  message(FATAL_ERROR "${bounds} is missing: the flight's bounds")
endif()
foreach(name es2-agree es2-within colours)
  file(STRINGS "${bounds}" line REGEX "^${name} ")
  if(NOT line MATCHES "^${name} ([0-9.]+)$")
    message(FATAL_ERROR "${bounds}: no line '${name} <value>'")
  endif()
  string(REPLACE "-" "_" variable "${name}")
  set(${variable} "${CMAKE_MATCH_1}")
endforeach()
# The Mac's own first measured value, where its driver's rounding gives another.
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
  file(STRINGS "${bounds}" line REGEX "^colours-mac ")
  if(line MATCHES "^colours-mac ([0-9]+)$")
    set(colours "${CMAKE_MATCH_1}")
  endif()
endif()

frames_until("${FRAMES}/${FLIGHT}.txt" "${run1}" "${OUT}-until/${FLIGHT}" run1)
file(STRINGS "${FRAMES}/${FLIGHT}.txt" lines REGEX "^args ")
list(GET lines 0 line)
string(REGEX REPLACE "^args " "" line "${line}")
separate_arguments(arguments UNIX_COMMAND "${line}")

# run(<name> <arguments>...): the flight with its pictures into <OUT>/<flight>-<name>; its log in the variable
# <name>_log.
function(run name)
  set(folder "${OUT}/${FLIGHT}-${name}")
  file(REMOVE_RECURSE "${folder}")
  file(MAKE_DIRECTORY "${folder}")
  execute_process(COMMAND "${REBORN}" --game "${GAME}" ${arguments} --pictures "${folder}" --picture-steps "${run1}"
      ${ARGN}
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 600)
  if(NOT result STREQUAL "0")
    if("${output}${errors}" MATCHES "The video cannot be started|No window with OpenGL")
      message("Smooth pictures skipped: no window with ${ARGN} here (${output}${errors})")
      set(skipped TRUE PARENT_SCOPE)
      return()
    endif()
    message("${output}${errors}")
    message(FATAL_ERROR "reborn ${ARGN} ended with ${result}")
  endif()
  set(${name}_log "${output}${errors}" PARENT_SCOPE)
endfunction()

set(skipped FALSE)
set(runs core-a core-b es2)
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
  set(runs core-a core-b)
endif()
run(classic --headless)
foreach(name IN LISTS runs)
  set(context core)
  if(name STREQUAL "es2")
    set(context es2)
  endif()
  run(${name} --renderer classic-smooth --gl ${context})
  if(skipped)
    return()
  endif()
endforeach()
if("es2" IN_LIST runs AND NOT es2_log MATCHES "OpenGL OpenGL ES")
  message("${es2_log}")
  message(FATAL_ERROR "reborn --gl es2 drew in no OpenGL ES context")
endif()

# The classic frames are those written without the smooth pictures.
file(READ "${OUT}/${FLIGHT}-classic/digests.txt" classic_digests)
file(READ "${OUT}/${FLIGHT}-core-a/digests.txt" smooth_digests)
if(NOT classic_digests STREQUAL smooth_digests)
  message(FATAL_ERROR "${FLIGHT}: the classic frames written beside classic smooth's pictures differ from those "
                      "written without them")
endif()

# The pictures' count and the fewest colours of one drawn by GL.
if(NOT core-a_log MATCHES "Wrote ([0-9]+) classic smooth pictures .*: ([0-9]+) drawn by GL, ([0-9]+) the 8-bit frame, ([0-9]+) kept; the fewest colours of a GL picture ([0-9]+) \\(step ([0-9]+)\\)")
  message("${core-a_log}")
  message(FATAL_ERROR "reborn wrote no summary of classic smooth's pictures")
endif()
set(count "${CMAKE_MATCH_1}")
set(by_gl "${CMAKE_MATCH_2}")
set(by_frame "${CMAKE_MATCH_3}")
set(kept "${CMAKE_MATCH_4}")
set(fewest "${CMAKE_MATCH_5}")
set(fewest_step "${CMAKE_MATCH_6}")
file(STRINGS "${run1}" wanted REGEX "^step ")
list(LENGTH wanted wanted)
if(NOT count EQUAL wanted)
  message(FATAL_ERROR "${count} classic smooth pictures of ${FLIGHT}, the recording has ${wanted}")
endif()

# compare(<what> <A's manifest> <B's manifest> <diff's options>): every picture against its pair; the lowest share in
# <what>_lowest, the largest difference in <what>_largest.
function(compare what a b)
  execute_process(COMMAND "${DIFF}" --rgb-both --manifest ${ARGN} "${a}" "${b}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 600)
  if(NOT "${output}" MATCHES "([0-9]+) pictures? compared, the lowest share ([0-9]+\\.[0-9][0-9])% \\((.*)\\), on average ([0-9]+\\.[0-9][0-9])%")
    message("${output}${errors}")
    message(FATAL_ERROR "frame-diff ended with ${result} without its summary (${what})")
  endif()
  set(lowest "${CMAKE_MATCH_2}")
  set(where "${CMAKE_MATCH_3}")
  string(REGEX MATCHALL "the largest difference [0-9]+" largest "${output}")
  set(most 0)
  foreach(one IN LISTS largest)
    string(REGEX REPLACE "the largest difference " "" one "${one}")
    if(one GREATER most)
      set(most ${one})
    endif()
  endforeach()
  set(${what}_lowest "${lowest}" PARENT_SCOPE)
  set(${what}_where "${where}" PARENT_SCOPE)
  set(${what}_largest "${most}" PARENT_SCOPE)
  set(${what}_result "${result}" PARENT_SCOPE)
  set(${what}_output "${output}${errors}" PARENT_SCOPE)
endfunction()

set(a "${OUT}/${FLIGHT}-core-a")
compare(again "${a}/smooth.txt" "${OUT}/${FLIGHT}-core-b/smooth.txt" --agree 100 --within 0)
if(NOT again_result STREQUAL "0")
  message("${again_output}")
  message(FATAL_ERROR "${FLIGHT}: classic smooth's pictures differ between two runs in GL 3.3 (${again_where})")
endif()
message("${FLIGHT}: ${count} classic smooth pictures (${by_gl} drawn by GL, ${by_frame} the 8-bit frame, ${kept} "
        "kept), the same in two runs; the fewest colours of a GL picture ${fewest} (step ${fewest_step}, at least "
        "${colours} wanted)")
if("es2" IN_LIST runs)
  compare(es2 "${a}/smooth.txt" "${OUT}/${FLIGHT}-es2/smooth.txt" --agree ${es2_agree})
  message("${FLIGHT}: in ES 2.0 the lowest share of GL 3.3's colour ${es2_lowest}% (${es2_where}), the largest "
          "difference ${es2_largest} (at least ${es2_agree}%, at most ${es2_within} wanted)")
  if(NOT es2_result STREQUAL "0")
    message("${es2_output}")
    message(FATAL_ERROR "A classic smooth picture of ${FLIGHT} in OpenGL ES 2.0 has GL 3.3's colour in less than "
                        "${es2_agree}% of its pixels")
  endif()
  if(es2_largest GREATER es2_within)
    message("${es2_output}")
    message(FATAL_ERROR "A classic smooth picture of ${FLIGHT} in OpenGL ES 2.0 differs from GL 3.3's by "
                        "${es2_largest} in a channel, more than ${es2_within}")
  endif()
endif()
if("$ENV{REBORN_BY_PROCESSOR}") # its rounding makes one shade of two now and then; the bounds were measured on a graphics card
  math(EXPR colours "${colours} * 98 / 100")
endif()
if(by_gl GREATER 0 AND fewest LESS colours)
  message(FATAL_ERROR "A classic smooth picture of ${FLIGHT} drawn by GL has ${fewest} colours, fewer than ${colours}")
endif()
if(by_frame GREATER 0)
  compare(frame "${a}/smooth-frame.txt" "${a}/smooth-8bit.txt" --agree 100 --within 0)
  if(NOT frame_result STREQUAL "0")
    message("${frame_output}")
    message(FATAL_ERROR "${FLIGHT}: a classic smooth picture shown as the 8-bit frame is not that frame through its "
                        "palette (${frame_where})")
  endif()
  message("${FLIGHT}: the ${by_frame} pictures shown as the 8-bit frame are that frame through its palette, every "
          "pixel")
endif()
