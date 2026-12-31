# The program started in its menu and used by a script (menu.md "A script"): the first flight, the same mission again
# from the list found by the search, a track played, each back in the menu on the line it was started from; their state
# traces the same byte for byte as flown from the command line, over the live background's scene too. The next start offers the mission flown last; one that
# is gone is said, one that goes while the menu is open ends its flight with a message.
#   cmake -DPROGRAM=<reborn> -DCHECK=<reborn_capture_check> -DGAME=<folder> -DMISSION=<name in MISSION> -DOUT=<folder> -P MenuFlights.cmake
cmake_minimum_required(VERSION 3.28)

file(REMOVE_RECURSE "${OUT}")
# A space and a letter outside ASCII in the user's folder.
set(user "${OUT}/hráč 1")
file(MAKE_DIRECTORY "${user}/missions")
set(common --game "${GAME}" --user "${user}" --hidden-window --display-clock 60 --sound off --frames 300)

# start(<exit> <script> [<option>...]): one run of the program; its log in `log`.
function(start expected script)
  file(WRITE "${OUT}/script.txt" "${script}")
  execute_process(COMMAND "${PROGRAM}" ${common} --menu-script "${OUT}/script.txt" ${ARGN}
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors ENCODING UTF-8 TIMEOUT 300)
  message("${output}${errors}")
  if(NOT result STREQUAL "${expected}")
    message(FATAL_ERROR "The exit code is ${result}, expected ${expected}")
  endif()
  set(log "${output}${errors}" PARENT_SCOPE)
endfunction()

function(same a b)
  file(SHA256 "${OUT}/${a}" first)
  file(SHA256 "${OUT}/${b}" second)
  if(NOT first STREQUAL second)
    message(FATAL_ERROR "${a} and ${b} differ: ${first} ${second}")
  endif()
endfunction()

# The aircraft behind the pages has no country's marking.
start(0 "wait
live 14:00
shot 1600 900 1 mouse ${OUT}/unmarked.bmp
quit
")
execute_process(COMMAND "${CHECK}" --unmarked "${OUT}/unmarked.bmp" RESULT_VARIABLE result OUTPUT_VARIABLE output
  ERROR_VARIABLE errors TIMEOUT 60)
message("${output}${errors}")
if(NOT result EQUAL 0)
  message(FATAL_ERROR "The menu's aircraft has a country's marking")
endif()

# It rests while the editor is open: its first 105 pictures, after which the log has their time, are never drawn there.
start(0 "wait
live 14:00
tap editor
wait
pause 8000
quit
")
if(log MATCHES "live background: a picture takes")
  message(FATAL_ERROR "The live background runs on behind the editor")
endif()

# The encyclopedia from the first page and back there: one object found, turned, brought nearer, another group.
start(0 "wait
tap encyclopedia
wait
expect ENCYCLOPEDIA
expect AIR DEFENCE
tap search-objects
type su-27
wait
expect 1 of
expect 100 %
shot 1180 820 1 mouse ${OUT}/first-look.bmp
tap version
tap nearer
tap reset-look
pinch 1.5
pause 200
expect 150 %
tap reset-look
expect 100 %
shot 1180 820 1 mouse ${OUT}/reset.bmp
key pageup
finger model
key enter
key right
key pageup
expect 115 %
shot 1180 820 1 touch ${OUT}/turned.bmp
renew
shot 1180 820 1 touch ${OUT}/renewed.bmp
key escape
tap clear-objects
tap groups
key escape
expect FIRST FLIGHT
lacks 115 %
key enter
wait
expect ENCYCLOPEDIA
key escape
expect FIRST FLIGHT
quit
")
same(turned.bmp renewed.bmp)
file(SHA256 "${OUT}/first-look.bmp" first)
file(SHA256 "${OUT}/turned.bmp" turned)
if(first STREQUAL turned)
  message(FATAL_ERROR "The object of the encyclopedia does not turn")
endif()

# Alone, from the command line. (A mission flown from the menu has the original's bugs fixed unless the player says
# otherwise: the same here by the option; a track has its own.)
foreach(flight "--corrections;all;--mission;${GAME}/MISSION/${MISSION};mission" "--play;${GAME}/MISSION/AIR1.TRK;track")
  list(POP_BACK flight name)
  list(POP_BACK flight file)
  set(option ${flight})
  execute_process(COMMAND "${PROGRAM}" ${common} ${option} "${file}" --trace "${OUT}/${name}.trace"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 300)
  message("${output}${errors}")
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "${file} alone: exit code ${result}")
  endif()
endforeach()

start(0 "wait
live 19:20
renew
expect FIRST FLIGHT
expect Free flight
trace ${OUT}/first.trace
key enter
wait
expect The flight has ended
expect FLY AGAIN
expect DEBRIEFING
lacks WATCH IT
lacks Recorded as
tap debriefing
expect In the air
expect Free flight
expect YOUR WEAPONS
expect None used
expect LOSSES
key escape
expect The flight has ended
trace ${OUT}/second.trace
tap again
wait
expect FLY AGAIN
tap to-missions
wait
expect MISSIONS
expect T_FREEF.MIS
key escape
expect CONTINUE
tap encyclopedia
wait
expect AIR DEFENCE
key escape
tap missions
wait
tap search
type t_freef
wait
trace ${OUT}/again.trace
tap fly
wait
expect FLY AGAIN
key escape
expect MISSIONS
expect t_freef
expect T_FREEF.MIS
lacks Dawn
key escape
finger recordings
finger search
type AIR1.TRK
wait
trace ${OUT}/played.trace
finger play
wait
expect The recording has ended
expect PLAY AGAIN
finger debriefing
expect THE PILOT
expect On the ground
finger back
expect The recording has ended
key escape
expect RECORDINGS
expect AIR1.TRK
key escape
expect CONTINUE
expect Free flight
tap encyclopedia
wait
expect AIR DEFENCE
key escape
tap quit
")
same(first.trace mission.trace)
same(second.trace mission.trace)
same(again.trace mission.trace)
same(played.trace track.trace)

# The next start: the same mission is offered. Then one of the player's own, flown and gone.
file(COPY_FILE "${GAME}/MISSION/T_FTOFF.MIS" "${user}/missions/OWN.MIS")
start(0 "wait
expect CONTINUE
expect Free flight
tap missions
tap search
type own.mis
wait
expect missions/OWN.MIS
tap fly
wait
expect FLY AGAIN
key escape
key escape
expect CONTINUE
expect Free takeoff
")
file(REMOVE "${user}/missions/OWN.MIS")
start(0 "wait
expect no longer there: missions/OWN.MIS
expect FIRST FLIGHT
quit
")

# A mission that goes while the menu is open: the flight fails, the menu says it and goes on.
file(COPY_FILE "${GAME}/MISSION/T_FTOFF.MIS" "${user}/missions/OWN.MIS")
start(0 "wait
expect CONTINUE
remove ${user}/missions/OWN.MIS
tap continue
wait
expect The flight ended with an error
expect OWN.MIS: cannot be read
tap ok
expect no longer there: missions/OWN.MIS
")

# A damaged one cannot be flown; a script that finds something else ends with an error.
file(WRITE "${user}/missions/OWN.MIS" "FM10")
start(0 "wait
expect cannot be flown: missions/OWN.MIS
tap missions
tap search
type own.mis
wait
expect damaged
expect This file cannot be flown
")
start(1 "wait\ntap nosuch\n")
if(NOT log MATCHES "nothing to press named nosuch")
  message(FATAL_ERROR "The script's error is not said")
endif()

# With the setting on each mission flown is recorded: watched from the page after the flight, then deleted, once kept.
# The game's own recordings have no DELETE.
file(READ "${user}/reborn.ini" settings)
string(REPLACE "# record = off" "record = on" settings "${settings}")
file(WRITE "${user}/reborn.ini" "${settings}")
start(0 "wait
expect FIRST FLIGHT
trace ${OUT}/recorded.trace
tap continue
wait
expect The flight has ended
expect Recorded as T_FREEF-1.TRK
tap again
wait
expect Recorded as T_FREEF-2.TRK
trace ${OUT}/watched.trace
tap watch
wait
expect Recorded as T_FREEF-2.TRK
key escape
key escape
tap recordings
wait
expect tracks/T_FREEF-2.TRK
tap search
type AIR1.TRK
wait
lacks DELETE
tap clear-search
tap search
type T_FREEF-1
wait
expect tracks/T_FREEF-1.TRK
tap delete
expect Delete this recording?
key enter
lacks Delete this recording?
expect T_FREEF-1.TRK
tap delete
tap delete-it
wait
lacks T_FREEF-1.TRK
expect Nothing found
")
same(recorded.trace mission.trace)
if(EXISTS "${user}/tracks/T_FREEF-1.TRK" OR NOT EXISTS "${user}/tracks/T_FREEF-2.TRK")
  message(FATAL_ERROR "The wrong recording was deleted")
endif()
# The flight had the corrections, the settings' own, and its track keeps them (corrections.md): their record, all of them.
file(READ "${user}/tracks/T_FREEF-2.TRK" track HEX)
if(NOT log MATCHES "bugs fixed" OR NOT track MATCHES "06005243ffffff00")
  message(FATAL_ERROR "A flight from the menu was not flown with the original's bugs fixed")
endif()

# The settings: each page changes its own lines of reborn.ini, the player's others stay byte for byte; what is changed
# holds in the next flight, and the start after reads it back.
file(READ "${user}/reborn.ini" before)
string(REPLACE "record = on" "# record = off" before "${before}")
file(WRITE "${user}/reborn.ini" "# my own words\n${before}no such setting = 5\noutside-turn = 90 # slower\n")
file(READ "${user}/reborn.ini" before)
start(0 "wait
tap settings
expect F12 changes it in flight too
finger renderer
tap tab-graphics
tap night-lights
tap ground-distance
tap tab-sound
expect 100 %
key tab
tap tab-controls
lacks invert-throttle
device axis1@0=40
wait
tap group-weapons
tap key-ripple
key N
expect N is now Ripple
tap joy-ripple
device button7@0
expect Button 7 is now Ripple
tap group-options
tap outside-mouse
tap tab-game
expect ${GAME}
tap callsign
type Viper
tap record
tap corrections
folder ${OUT}
tap game
expect This is not the game
tap ok
folder ${GAME}
tap game
lacks This is not the game
expect ${GAME}
key escape
expect CONTINUE
tap continue
wait
expect Recorded as T_FREEF-1.TRK
")
if(NOT log MATCHES "The picture: classic flat|The picture: the classic|classic flat")
  message(FATAL_ERROR "The flight after the change is not in the picture chosen")
endif()
# With the corrections turned off the flight is the original's, and its track has no record of them.
file(READ "${user}/tracks/T_FREEF-1.TRK" track HEX)
if(log MATCHES "bugs fixed" OR track MATCHES "06005243")
  message(FATAL_ERROR "The flight after the change was flown with the original's bugs fixed")
endif()
file(READ "${user}/reborn.ini" after)
set(expected "${before}")
foreach(change "# renderer = modern|renderer = classic" "# ground-distance = 64|ground-distance = 16"
    "# night-lights = on|night-lights = off"
    "# outside-mouse = on|outside-mouse = off"
    "# record = off|record = on" "# corrections = on|corrections = off" "# callsign =|callsign = Viper" "# game =|game = ${GAME}")
  string(REPLACE "|" ";" change "${change}")
  list(GET change 0 from)
  list(GET change 1 to)
  string(FIND "${expected}" "${from}" at)
  if(at EQUAL -1)
    message(FATAL_ERROR "reborn.ini has no line \"${from}\"")
  endif()
  string(REPLACE "${from}" "${to}" expected "${expected}")
endforeach()
if(NOT after STREQUAL expected)
  message(FATAL_ERROR "reborn.ini is not as expected:\n${after}\n--- expected:\n${expected}")
endif()
file(READ "${user}/controls.ini" controls)
if(NOT controls MATCHES "ripple = N\n" OR NOT controls MATCHES "ripple = button7\n" OR NOT controls MATCHES "roll = axis1\n")
  message(FATAL_ERROR "controls.ini is not as assigned:\n${controls}")
endif()
start(0 "wait
tap settings
tap defaults
tap tab-graphics
tap defaults
tap tab-game
tap defaults
tap tab-controls
tap defaults
")
file(READ "${user}/reborn.ini" after)
string(REPLACE "# game =" "game = ${GAME}" expected "${before}")
if(NOT after STREQUAL expected)
  message(FATAL_ERROR "The defaults are not back:\n${after}\n--- expected:\n${expected}")
endif()
