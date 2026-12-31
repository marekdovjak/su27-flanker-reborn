# One reference flight's modern pictures drawn in an OpenGL ES 2.0 context and in desktop GL 3.3 core, and compared
# (verification.md "The modern picture in OpenGL ES 2.0"): reborn flies the flight as headless (its arguments those of
# tests/frames/<flight>.txt) and at the steps of the recording's first run writes the modern pictures, the world alone
# and with the overlay, as modern-agree-<flight> does (a hidden window, 640 x 480, the original's look, field of view,
# reach and detail, no antialiasing: the pictures are drawn into a target of one sample in both), once with --gl core
# and once with --gl es2. frame-diff --rgb-both compares each pair of pictures: the test passes while in every picture
# at least 99% of the pixels have the same colour and every pixel's colour is within 3 of the other's in each
# channel (the drivers' rounding of the shaders' precision), so what the ES 2.0 path draws is GL 3.3's picture.
# Without the game, the reference frames or a window with either context the test says so in a line ctest reports as
# skipped.
#   cmake -DREBORN=<reborn> -DDIFF=<frame-diff> -DGAME=<folder> -DDIR=<references> -DFLIGHT=<name>
#         -DFRAMES=<tests/frames> -DOUT=<folder> -P ModernEs2.cmake
cmake_minimum_required(VERSION 3.28)
include("${CMAKE_CURRENT_LIST_DIR}/FramesUntil.cmake")

set(least_same 99)   # the share of the pixels of the same colour, in percent
set(within 3)        # the largest difference of a channel anywhere
if("$ENV{REBORN_BY_PROCESSOR}")
  # Mesa's drawing by the processor puts a few pixels of an edge (3 of a picture's 307200) on its other side in one of the
  # two contexts: whatever their colour, but of far fewer pixels.
  set(least_same 99.9)
  set(within 255)
endif()

if(NOT GAME OR NOT IS_DIRECTORY "${GAME}")
  message("Modern ES 2.0 pictures skipped: no game folder (REBORN_GAME_DIR '${GAME}')")
  return()
endif()
set(run1 "${DIR}/frames/${FLIGHT}/run1/manifest.txt")
if(NOT DIR OR NOT EXISTS "${run1}")
  message("Modern ES 2.0 pictures skipped: no reference frames of ${FLIGHT} (REBORN_TRACES_DIR '${DIR}')")
  return()
endif()

frames_until("${FRAMES}/${FLIGHT}.txt" "${run1}" "${OUT}-until/${FLIGHT}" run1)
file(STRINGS "${FRAMES}/${FLIGHT}.txt" lines REGEX "^args ")
list(GET lines 0 line)
string(REGEX REPLACE "^args " "" line "${line}")
separate_arguments(arguments UNIX_COMMAND "${line}")

# The original's reach and detail, as modern-agree's (app.md "The settings").
set(user "${OUT}/${FLIGHT}-user")
file(REMOVE_RECURSE "${user}")
file(WRITE "${user}/reborn.ini" "ground-distance = 1\nobject-distance = 1\ndetail = 1\nobject-detail = game\n")
foreach(context core es2)
  set(folder "${OUT}/${FLIGHT}-${context}")
  file(REMOVE_RECURSE "${folder}")
  file(MAKE_DIRECTORY "${folder}")
  execute_process(COMMAND "${REBORN}" --game "${GAME}" ${arguments} --pictures "${folder}" --picture-steps "${run1}"
      --renderer modern --look flat --size 640x480 --user "${user}" --gl ${context}
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 600)
  if(NOT result STREQUAL "0")
    if("${output}${errors}" MATCHES "The video cannot be started|No window with OpenGL")
      message("Modern ES 2.0 pictures skipped: no window with --gl ${context} here (${output}${errors})")
      return()
    endif()
    message("${output}${errors}")
    message(FATAL_ERROR "reborn --gl ${context} ended with ${result}")
  endif()
  if(context STREQUAL "es2" AND NOT "${output}${errors}" MATCHES "OpenGL OpenGL ES")
    message("${output}${errors}")
    message(FATAL_ERROR "reborn --gl es2 drew in no OpenGL ES context")
  endif()
endforeach()

# compare(<what> <manifest> <diff's options>): every picture of the flight against its pair.
function(compare what manifest)
  execute_process(COMMAND "${DIFF}" --rgb-both --manifest ${ARGN} "${OUT}/${FLIGHT}-core/${manifest}"
      "${OUT}/${FLIGHT}-es2/${manifest}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 600)
  if(NOT "${output}" MATCHES "([0-9]+) pictures? compared, the lowest share ([0-9]+\\.[0-9][0-9])% \\((.*)\\), on average ([0-9]+\\.[0-9][0-9])%")
    message("${output}${errors}")
    message(FATAL_ERROR "frame-diff ended with ${result} without its summary")
  endif()
  set(count "${CMAKE_MATCH_1}")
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
  message("${FLIGHT} (${what}): ${count} pictures, the lowest share of the same colour ${lowest}% (${where}), the "
          "largest difference ${most}; at least ${least_same}% and at most ${within} wanted")
  if(NOT result STREQUAL "0")
    message("${output}${errors}")
    message(FATAL_ERROR "A modern picture of ${FLIGHT} (${what}) in OpenGL ES 2.0 has the colour of GL 3.3's in "
                        "less than ${least_same}% of its pixels")
  endif()
  if(most GREATER within)
    message("${output}${errors}")
    message(FATAL_ERROR "A modern picture of ${FLIGHT} (${what}) in OpenGL ES 2.0 differs from GL 3.3's by ${most} "
                        "in a channel, more than ${within}")
  endif()
  file(STRINGS "${run1}" wanted REGEX "^step ")
  list(LENGTH wanted wanted)
  if(NOT count EQUAL wanted)
    message(FATAL_ERROR "${count} pictures of ${FLIGHT} compared, the recording has ${wanted}")
  endif()
endfunction()

compare("the world" "modern.txt" --agree ${least_same})
compare("the overlay" "modern-overlay.txt" --agree ${least_same})
