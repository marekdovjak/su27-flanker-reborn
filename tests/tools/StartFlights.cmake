# The start by a person, its dialogs answered from a file (app.md "The start", "--dialog-answers"): a folder without
# the game refused and another chosen, kept in reborn.ini with its other lines as they were; a file that is neither a
# mission nor a track; a mission flown twice in one process and a track played; a cancel, exit 0. The next start finds
# the folder in the settings and asks only for the file. The two flights of the mission, written as tracks, the same
# byte for byte, and the same as one flown in a process of its own; so is the state trace of a mission flown after a
# track.
#   cmake -DPROGRAM=<reborn> -DGAME=<folder> -DOUT=<folder> -P StartFlights.cmake
cmake_minimum_required(VERSION 3.28)

file(REMOVE_RECURSE "${OUT}")
# A space and a letter outside ASCII in the user's folder.
set(user "${OUT}/hráč 1")
file(MAKE_DIRECTORY "${user}" "${OUT}/empty")
string(REPLACE "/" "\\" game "${GAME}")
if(NOT WIN32)
  set(game "${GAME}")
endif()
set(before "# the player's own\nsettings-version = 2\n\nrecord = on # keep\n# game =\nrenderer   =   classic\n")
file(WRITE "${user}/reborn.ini" "${before}")
file(READ "${user}/reborn.ini" before HEX)

# start(<exit> <answers> [<option>...]): one run of the program with the answers; its log in `log`.
function(start expected answers)
  file(WRITE "${OUT}/answers.txt" "${answers}")
  execute_process(COMMAND "${PROGRAM}" --user "${user}" --dialog-answers "${OUT}/answers.txt" --hidden-window
      --frames 40 --display-clock 60 --sound off ${ARGN}
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors ENCODING UTF-8 TIMEOUT 300)
  message("${output}${errors}")
  if(NOT result STREQUAL "${expected}")
    message(FATAL_ERROR "The exit code is ${result}, expected ${expected}")
  endif()
  set(log "${output}${errors}" PARENT_SCOPE)
endfunction()

# expect(<text>...): the log has them, in this order.
function(expect)
  set(rest "${log}")
  foreach(text IN LISTS ARGN)
    string(FIND "${rest}" "${text}" at)
    if(at EQUAL -1)
      message(FATAL_ERROR "The log lacks (or not in this order): ${text}")
    endif()
    string(LENGTH "${text}" length)
    math(EXPR at "${at} + ${length}")
    string(SUBSTRING "${rest}" ${at} -1 rest)
  endforeach()
endfunction()

set(mission "${GAME}/MISSION/${MISSION}")
start(0 "folder ${OUT}/empty\nyes\nfolder ${game}\nfile ${GAME}/su27.ini\nfile ${mission}\nfile ${mission}\nfile ${GAME}/MISSION/AIR1.TRK\nfile ${GAME}/MISSION/NOSUCH.MIS\ncancel\n")
expect("needs your own copy of the game" "was not found in ${OUT}/empty" "Asked: Choose another folder"
  "Found Su-27 Flanker SCE 1.5" "game = ${game}" "neither a mission"
  "Ended after 40 pictures" "Ended after 40 pictures" "Ended after 40 pictures"
  "NOSUCH.MIS: cannot be read" "ended with an error" "to play: cancelled")

# Only the folder's line changed.
file(READ "${user}/reborn.ini" after)
string(FIND "${after}" "game = ${game}" at)
if(at EQUAL -1)
  message(FATAL_ERROR "reborn.ini does not keep the folder:\n${after}")
endif()
string(REPLACE "game = ${game}" "# game =" restored "${after}")
file(WRITE "${OUT}/restored.ini" "${restored}")
file(READ "${OUT}/restored.ini" restored HEX)
if(NOT restored STREQUAL before)
  message(FATAL_ERROR "reborn.ini's other lines changed:\n${after}")
endif()

# The next start: the folder from the settings; nothing chosen.
start(0 "cancel\n")
expect("Found Su-27 Flanker SCE 1.5" "to play: cancelled")
if(log MATCHES "needs your own copy")
  message(FATAL_ERROR "The folder kept is asked for again")
endif()

# A folder kept that is the game's no more: said and left.
file(READ "${user}/reborn.ini" kept)
string(REPLACE "game = ${game}" "game = ${OUT}/empty" moved "${kept}")
file(WRITE "${user}/reborn.ini" "${moved}")
start(0 "no\n")
expect("was not found in ${OUT}/empty" "Asked: Quit")
# The folder's dialog cancelled.
file(WRITE "${user}/reborn.ini" "record = on\n")
start(0 "cancel\n")
expect("needs your own copy of the game" "Flanker SCE 1.5: cancelled")

# The mission alone in a process, the folder from the settings.
file(WRITE "${user}/reborn.ini" "settings-version = 2\nrecord = on\ngame = ${game}\n")
execute_process(COMMAND "${PROGRAM}" --user "${user}" --mission "${mission}" --hidden-window --frames 40
    --display-clock 60 --sound off
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 300)
message("${output}${errors}")
if(NOT result EQUAL 0)
  message(FATAL_ERROR "The mission alone: exit code ${result}")
endif()
get_filename_component(name "${MISSION}" NAME_WE)
foreach(number 1 2 3)
  if(NOT EXISTS "${user}/tracks/${name}-${number}.TRK")
    message(FATAL_ERROR "No track ${name}-${number}.TRK")
  endif()
  file(SHA256 "${user}/tracks/${name}-${number}.TRK" hash${number})
endforeach()
if(NOT hash1 STREQUAL hash2 OR NOT hash1 STREQUAL hash3)
  message(FATAL_ERROR "The flights of one mission differ: ${hash1} ${hash2} ${hash3}")
endif()

# The mission's state at every step after a track in the same process, and alone.
start(0 "file ${GAME}/MISSION/AIR1.TRK\nfile ${mission}\n" --frames 400 --trace "${OUT}/second.trace")
expect("Played AIR1.TRK" "Flew ${MISSION}" "to play: cancelled")
execute_process(COMMAND "${PROGRAM}" --user "${user}" --mission "${mission}" --hidden-window --frames 400
    --display-clock 60 --sound off --trace "${OUT}/alone.trace"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 300)
message("${output}${errors}")
file(SHA256 "${OUT}/second.trace" second)
file(SHA256 "${OUT}/alone.trace" alone)
if(NOT result EQUAL 0 OR NOT second STREQUAL alone)
  message(FATAL_ERROR "The mission after a track differs from the mission alone: ${second} ${alone}")
endif()
