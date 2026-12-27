# Files the system gives the program in its menu (sharing.md "Received as a file"): dropped onto the window and opened
# with the program, a script giving them the way the system does; hidden.
# PART kept: a mission and a recording made here, dropped, kept, shown, flown and played; one given before the list of
# missions is read, those given in a flight and in the editor, one that is there already.
# PART refused: no, and everything that is no mission and no recording: nothing is written.
#   cmake -DPROGRAM=<reborn> -DGAME=<folder> -DMISSION=<name in MISSION> -DOUT=<folder> -DPART=<part>
#     -P ReceivedFlights.cmake
cmake_minimum_required(VERSION 3.28)

file(REMOVE_RECURSE "${OUT}")
set(user "${OUT}/user")
set(from "${OUT}/from") # where the files lie before
file(MAKE_DIRECTORY "${user}/missions" "${from}/A folder")
cmake_path(GET MISSION STEM name)

# run(<folder of the player> <script>); the log holds what a file is called, never where it lay.
function(run folder script)
  file(WRITE "${OUT}/script.txt" "${script}")
  execute_process(COMMAND "${PROGRAM}" --game "${GAME}" --hidden-window --sound off --frames 40 --user "${folder}"
      --menu-script "${OUT}/script.txt"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 150)
  message("${output}${errors}")
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "The exit code is ${result}")
  endif()
  if("${output}${errors}" MATCHES "received-[a-z]+[/\\\\]from")
    message(FATAL_ERROR "A path of a file given is in the log")
  endif()
endfunction()

function(same a b)
  file(SHA256 "${a}" first)
  file(SHA256 "${b}" second)
  if(NOT first STREQUAL second)
    message(FATAL_ERROR "${a} and ${b} differ")
  endif()
endfunction()

# holds(<folder> <name>...): these files and no other, a half written one neither.
function(holds folder)
  file(GLOB found RELATIVE "${folder}" "${folder}/*")
  list(SORT found)
  set(wanted ${ARGN})
  list(SORT wanted)
  if(NOT "${found}" STREQUAL "${wanted}")
    message(FATAL_ERROR "${folder} holds \"${found}\", not \"${wanted}\"")
  endif()
endfunction()

# Somebody's own mission and its recording, made by the program: one of the game's with a waypoint moved.
run("${OUT}/maker" "wait
tap missions
tap search
type MISSION/${name}
wait
tap edit-copy
wait
editor press flight 1
tap point-after
tap point-after
editor drag flight 1.1 -30 -15
tap save
tap save-it
quit
")
file(RENAME "${OUT}/maker/missions/${MISSION}" "${from}/My dawn.mis")
execute_process(COMMAND "${PROGRAM}" --game "${GAME}" --mission "${from}/My dawn.mis" --headless --steps 200
    --record "${from}/Flown.trk"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 100)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "${output}${errors}")
endif()

if(PART STREQUAL "kept")
  # The first one is given before the list is read: it waits for that.
  run("${user}" "drop ${from}/My dawn.mis
until Keep this mission?
expect Dropped onto this window
expect My dawn.MIS
pause 900
tap keep-shared
until It is yours
expect Among your missions as My dawn.MIS
pause 900
tap show-shared
wait
expect missions/My dawn.MIS
tap fly
wait
expect FLY AGAIN
key escape
open ${from}/Flown.trk
until Keep this recording?
expect From another app on this
pause 900
tap keep-shared
until It is yours
pause 900
tap show-shared
wait
tap play
wait
expect PLAY AGAIN
key escape
quit
")
  same("${from}/My dawn.mis" "${user}/missions/My dawn.MIS")
  same("${from}/Flown.trk" "${user}/tracks/Flown.TRK")

  # In a flight and in the editor a drop is nothing; a file opened with the program waits for the menu.
  run("${user}" "wait
tap missions
tap search
type MISSION/${name}
wait
drop-in-flight ${from}/Flown.trk
open-in-flight ${from}/My dawn.mis
tap fly
until You have this mission already
expect missions/My dawn.MIS
pause 900
tap close-shared
wait
lacks recording
key escape
wait
tap edit-copy
wait
drop ${from}/Flown.trk
open ${from}/Flown.trk
wait
lacks You have
key escape
until You have this recording already
expect tracks/Flown.TRK
pause 900
tap show-shared
wait
expect tracks/Flown.TRK
quit
")
  holds("${user}/missions" "My dawn.MIS")
  holds("${user}/tracks" "Flown.TRK")
  return()
endif()

file(WRITE "${from}/notes.txt" "no mission")
file(WRITE "${from}/damaged.mis" "no mission")
file(COPY_FILE "${GAME}/MISSION/${MISSION}" "${from}/copy.mis")
run("${user}" "wait
drop ${from}/My dawn.mis
until Keep this mission?
pause 900
tap refuse
wait
lacks Keep this mission?
drop ${from}/notes.txt
until This cannot be kept
expect notes.txt: it is no mission and no recording of this game.
expect Nothing was written.
tap ok
drop ${from}/damaged.mis
until This cannot be kept
expect damaged.mis: this mission cannot be flown
tap ok
drop ${from}/A folder
until This cannot be kept
expect A folder: it is a folder
tap ok
open ${from}/nothing.mis
until This cannot be kept
expect nothing.mis: it cannot be read
tap ok
drop ${from}/notes.txt|${from}/damaged.mis|${from}/A folder
until None of these can be kept
tap ok
drop ${from}/copy.mis
until You have this mission already
expect MISSION/${MISSION}
pause 900
tap close-shared
drop ${from}/My dawn.mis|${from}/notes.txt|${from}/Flown.trk|${from}/A folder
until Keep these 2 files?
expect 1 mission and 1 recording
expect 2 more are left out. notes.txt: it is no mission
pause 900
key escape
quit
")
holds("${user}/missions")
if(EXISTS "${user}/tracks")
  holds("${user}/tracks")
endif()
# Many at once are one question and one yes.
run("${user}" "wait
drop ${from}/My dawn.mis|${from}/notes.txt|${from}/Flown.trk
until Keep these 2 files?
pause 900
tap keep-shared
until They are yours
pause 900
tap show-shared
wait
expect missions/My dawn.MIS
quit
")
holds("${user}/missions" "My dawn.MIS")
holds("${user}/tracks" "Flown.TRK")
