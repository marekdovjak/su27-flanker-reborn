# The debriefing of one reference flight (.claude/docs/debriefing.md "Tests"): flown by reborn-headless with
# --debriefing and compared with the original's debrf.tmp of the same flight, whole, or with PART the events before the
# step tests/tracks/<flight>.txt's gate has reached (until). The flight's arguments are that file's; the original's
# file is <references>/debriefings/<flight>.tmp (with -DDEBRIEFINGS=<folder> in that folder of the references, M6g's
# m6g/debriefings and m6g-live/debriefings). Without the game or that file the test is reported as skipped.
#   cmake -DREBORN=<reborn-headless> -DCHECK=<reborn_debriefing_check> -DGAME=<folder> -DDIR=<references>
#         -DFLIGHT=<name> -DTRACKS=<tests/tracks> -DOUT=<folder> [-DPART=1] [-DDEBRIEFINGS=<folder>]
#         -P DebriefingFlight.cmake
cmake_minimum_required(VERSION 3.28)

if(NOT GAME OR NOT IS_DIRECTORY "${GAME}")
  message("Debriefing skipped: no game folder (REBORN_GAME_DIR '${GAME}')")
  return()
endif()
if(NOT DEBRIEFINGS)
  set(DEBRIEFINGS debriefings)
endif()
set(original "${DIR}/${DEBRIEFINGS}/${FLIGHT}.tmp")
if(NOT DIR OR NOT EXISTS "${original}")
  message("Debriefing skipped: no recording ${original} (REBORN_TRACES_DIR '${DIR}')")
  return()
endif()

set(flight_file "${TRACKS}/${FLIGHT}.txt")
file(STRINGS "${flight_file}" lines REGEX "^(args|until|reference) ")
set(arguments "")
set(until "")
set(reference "")
foreach(line IN LISTS lines)
  if(line MATCHES "^args (.*)$")
    separate_arguments(arguments UNIX_COMMAND "${CMAKE_MATCH_1}")
  elseif(line MATCHES "^until ([0-9]+)")
    set(until "${CMAKE_MATCH_1}")
  elseif(line MATCHES "^reference (.+)$")
    set(reference "${CMAKE_MATCH_1}")
  endif()
endforeach()
if(arguments STREQUAL "" OR until STREQUAL "")
  message(FATAL_ERROR "${flight_file}: needs 'args ...' and 'until <step>'")
endif()
# @reference: the flight's own recording (its reference line), else the manifest's trace a (the scripted controls only
# go into a trace's head; its clock drives the split).
if("@reference" IN_LIST arguments)
  if(reference STREQUAL "")
    file(STRINGS "${DIR}/manifest.txt" lines REGEX "^${FLIGHT}[ \t]")
    list(LENGTH lines count)
    if(NOT count EQUAL 1)
      message(FATAL_ERROR "${DIR}/manifest.txt: no line for the flight ${FLIGHT}")
    endif()
    separate_arguments(words UNIX_COMMAND "${lines}")
    list(GET words 1 reference)
  elseif(NOT EXISTS "${DIR}/${reference}")
    message("Debriefing skipped: no recording ${DIR}/${reference}")
    return()
  endif()
  list(TRANSFORM arguments REPLACE "^@reference$" "${DIR}/${reference}")
endif()
list(TRANSFORM arguments REPLACE "^@references/" "${DIR}/")

file(MAKE_DIRECTORY "${OUT}")
set(own "${OUT}/${FLIGHT}.tmp")
file(REMOVE "${own}")
execute_process(COMMAND "${REBORN}" --game "${GAME}" --headless --debriefing "${own}" ${arguments}
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 600)
message("${output}${errors}")
if(NOT result STREQUAL "0")
  message(FATAL_ERROR "reborn ended with ${result}: ${FLIGHT} was not run")
endif()
set(step "")
if(PART)
  set(step "${until}")
endif()
execute_process(COMMAND "${CHECK}" "${original}" "${own}" ${step}
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 60)
message("${output}${errors}")
if(NOT result STREQUAL "0")
  message(FATAL_ERROR "reborn_debriefing_check ended with ${result}: the debriefing of ${FLIGHT} is not the original's")
endif()
