# One reference flight run by this program's simulation and compared with the original's recording (the manifest's
# trace a) up to the step the flight has reached so far (verification.md "The simulation's gate"). The flight's file
# in tests/tracks/ gives its command line and that step:
#   args <reborn's arguments for the flight>   @reference stands for the reference trace's path, @references/<path>
#                                                for a file in the references' folder (a game's file under a name
#                                                the harness can pass)
#   until <step>                                 the steps before it must agree (raised as M3's steps land)
#   reference <path>                             optional: the original's recording, relative to the references'
#                                                folder, in place of the manifest's line (a flight recorded once)
#   skip <a line of a noise list>                optional: what this program does not compute as the original yet, left
#                                                out (or, with `within`, tolerated) beside the original's own noise
#                                                (Marek's yes, decisions.md)
#   record <reborn's arguments of a mission>     optional: that mission flown first and written as a track
#                                                (--record <OUT>/<flight>.TRK, mission.md "Writing a track"), which
#                                                @track stands for in args (a track of this program's the original
#                                                played: verification.md "Record and replay")
# Without the game or the references the test says so in a line ctest reports as skipped.
#   cmake -DREBORN=<reborn> -DDIFF=<trace-diff> -DGAME=<folder> -DDIR=<references> -DFLIGHT=<name>
#         -DTRACKS=<tests/tracks> -DOUT=<folder> -P SimFlight.cmake
# With -DTRACE=<trace> (a trace another machine wrote: a phone, the emulator) that trace is compared instead; REBORN,
# GAME and OUT are then not needed.
# With -DSTREAM=1 (reborn-headless) the trace goes to trace-diff as the flight writes it and no file is made: the traces
# are up to 1 GB each, 45 GB for all flights, and the disk was what the tests waited for. A flight that differs is flown
# again into its file, to be looked at. With -DDROP=1 a trace written into a file is removed once it agrees.
cmake_minimum_required(VERSION 3.28)

if(NOT TRACE AND (NOT GAME OR NOT IS_DIRECTORY "${GAME}"))
  message("Simulation skipped: no game folder (REBORN_GAME_DIR '${GAME}')")
  return()
endif()
if(NOT DIR OR NOT IS_DIRECTORY "${DIR}")
  message("Simulation skipped: no folder of reference traces (REBORN_TRACES_DIR '${DIR}')")
  return()
endif()

# The flight's own file.
set(flight_file "${TRACKS}/${FLIGHT}.txt")
file(STRINGS "${flight_file}" lines)
set(own_reference "")
set(arguments "")
set(until "")
set(skipped "")
set(recorded "")
foreach(line IN LISTS lines)
  string(REGEX REPLACE "#.*$" "" line "${line}")
  string(STRIP "${line}" line)
  if(line MATCHES "^args (.*)$")
    separate_arguments(arguments UNIX_COMMAND "${CMAKE_MATCH_1}")
  elseif(line MATCHES "^until ([0-9]+)$")
    set(until "${CMAKE_MATCH_1}")
  elseif(line MATCHES "^(frames [0-9]+|frames-without [0-9 ]+)$")
    # the unit cases' frames only (tests/unit/FrameFlightLimit.h)
  elseif(line MATCHES "^reference (.+)$")
    set(own_reference "${CMAKE_MATCH_1}")
  elseif(line MATCHES "^skip (.+)$")
    list(APPEND skipped "${CMAKE_MATCH_1}")
  elseif(line MATCHES "^record (.+)$")
    separate_arguments(recorded UNIX_COMMAND "${CMAKE_MATCH_1}")
  elseif(NOT line STREQUAL "")
    message(FATAL_ERROR
      "${flight_file}: '${line}' is not 'args ...', 'until <step>', 'reference <path>', 'skip ...' or 'record ...'")
  endif()
endforeach()
if(arguments STREQUAL "" OR until STREQUAL "")
  message(FATAL_ERROR "${flight_file}: needs 'args ...' and 'until <step>'")
endif()

if(own_reference)
  # A recording of its own beside the references (no second run, no noise list); without it the test is skipped.
  if(NOT EXISTS "${DIR}/${own_reference}")
    message("Simulation skipped: no recording ${DIR}/${own_reference}")
    return()
  endif()
  set(reference "${own_reference}")
  set(noise "-")
else()
  # The flight's line in the manifest: <flight> <trace a> <trace b> <noise list or ->.
  file(STRINGS "${DIR}/manifest.txt" lines)
  set(reference "")
  foreach(line IN LISTS lines)
    string(REGEX REPLACE "#.*$" "" line "${line}")
    string(STRIP "${line}" line)
    if(line STREQUAL "")
      continue()
    endif()
    separate_arguments(words UNIX_COMMAND "${line}")
    list(GET words 0 name)
    if(name STREQUAL FLIGHT)
      list(GET words 1 reference)
      list(GET words 3 noise)
      break()
    endif()
  endforeach()
  if(reference STREQUAL "")
    message(FATAL_ERROR "${DIR}/manifest.txt: no line for the flight ${FLIGHT}")
  endif()
endif()
list(TRANSFORM arguments REPLACE "^@reference$" "${DIR}/${reference}")
list(TRANSFORM arguments REPLACE "^@references/" "${DIR}/")

if(TRACE)
  # A trace another machine wrote (a phone, the emulator, the Mac): only compared.
  set(trace "${TRACE}")
else()
  file(MAKE_DIRECTORY "${OUT}")
  if(recorded)
    # The track of this program's flight the original played, written again (the same file each time).
    set(track "${OUT}/${FLIGHT}.TRK")
    file(REMOVE "${track}")
    execute_process(COMMAND "${REBORN}" --game "${GAME}" --headless ${recorded} --record "${track}"
      RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 600)
    message("${output}${errors}")
    if(NOT result STREQUAL "0")
      message(FATAL_ERROR "reborn ended with ${result}: ${FLIGHT}'s track was not written")
    endif()
    list(TRANSFORM arguments REPLACE "^@track$" "${track}")
  endif()
  set(trace "${OUT}/${FLIGHT}.trace")
endif()

set(noise_arguments "")
if(NOT noise STREQUAL "-")
  set(noise_arguments --noise "${DIR}/${noise}")
endif()
if(skipped)
  # The flight's noise list with the skipped lines after it, beside the trace.
  set(list_text "")
  if(NOT noise STREQUAL "-")
    file(READ "${DIR}/${noise}" list_text)
  endif()
  string(REPLACE ";" "\n" lines "${skipped}")
  file(WRITE "${trace}.noise.txt" "${list_text}\n${lines}\n")
  set(noise_arguments --noise "${trace}.noise.txt")
  message("Open, not compared (tests/tracks/${FLIGHT}.txt):\n${lines}")
endif()

# fly(<trace>): the flight into that file.
function(fly file)
  execute_process(COMMAND "${REBORN}" --game "${GAME}" --headless --trace "${file}" ${arguments}
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 600)
  message("${output}${errors}")
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "reborn ended with ${result}: ${FLIGHT} was not run")
  endif()
endfunction()

set(compare "${DIFF}" ${noise_arguments} --until "${until}" "${DIR}/${reference}")
if(STREAM AND NOT TRACE)
  execute_process(COMMAND "${REBORN}" --game "${GAME}" --headless --trace - ${arguments} COMMAND ${compare} -
    RESULTS_VARIABLE results OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 600)
  list(GET results 0 flown)
  list(GET results -1 result)
else()
  if(NOT TRACE)
    fly("${trace}")
  endif()
  set(flown 0)
  execute_process(COMMAND ${compare} "${trace}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 600)
endif()
string(REGEX REPLACE "Note: [^\n]*\n" "" output "${output}")
message("${output}${errors}")
if(NOT flown STREQUAL "0")
  message(FATAL_ERROR "reborn ended with ${flown}: ${FLIGHT} was not run")
endif()
if(NOT result STREQUAL "0")
  if(STREAM AND NOT TRACE AND result STREQUAL "1")
    fly("${trace}")
    message("This program's trace: ${trace}")
  endif()
  message(FATAL_ERROR "trace-diff ended with ${result}: ${FLIGHT} differs from its reference before step ${until}")
endif()
if((STREAM OR DROP) AND NOT TRACE)
  file(REMOVE "${trace}" "${trace}.noise.txt")
endif()
