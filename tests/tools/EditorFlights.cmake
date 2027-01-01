# The editor in the program's window used by a script (mission-editor.md, menu.md "A script"): a game's mission saved as
# the player's own is the game's file; flown from the editor its state trace is the mission's own; a waypoint moved by
# the pointer changes the file, taken back it is the same again; work left when the program ends waits in the next
# start; the game's folder stays as it was.
#   cmake -DPROGRAM=<reborn> -DGAME=<folder> -DMISSION=<name in MISSION> -DOUT=<folder> -P EditorFlights.cmake
cmake_minimum_required(VERSION 3.28)

file(REMOVE_RECURSE "${OUT}")
set(user "${OUT}/hráč 1")
file(MAKE_DIRECTORY "${user}/missions")
set(common --game "${GAME}" --user "${user}" --hidden-window --display-clock 60 --sound off --frames 200)
string(TOLOWER "${MISSION}" search)

function(start expected script)
  file(WRITE "${OUT}/script.txt" "${script}")
  execute_process(COMMAND "${PROGRAM}" ${common} --menu-script "${OUT}/script.txt" ${ARGN}
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors ENCODING UTF-8 TIMEOUT 200)
  message("${output}${errors}")
  if(NOT result STREQUAL "${expected}")
    message(FATAL_ERROR "The exit code is ${result}, expected ${expected}")
  endif()
endfunction()

function(compare a b wanted)
  file(SHA256 "${a}" first)
  file(SHA256 "${b}" second)
  if(first STREQUAL second)
    set(found same)
  else()
    set(found different)
  endif()
  if(NOT found STREQUAL wanted)
    message(FATAL_ERROR "${a} and ${b} are ${found}, not ${wanted}")
  endif()
endfunction()

set(game "${GAME}/MISSION/${MISSION}")
file(SHA256 "${game}" gameBefore)
# (A flight from the menu has the original's bugs fixed unless the player says otherwise: the same from the command line.)
execute_process(COMMAND "${PROGRAM}" ${common} --corrections all --mission "${game}" --trace "${OUT}/alone.trace"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 200)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "${game} alone: exit code ${result}\n${output}${errors}")
endif()

# Two fingers zoom the map: another picture than after two that only touched it.
start(0 "wait
tap editor
wait
pinch 1
pause 200
wait
shot 1180 820 1 touch ${OUT}/before.bmp
pinch 2
pause 200
wait
shot 1180 820 1 touch ${OUT}/zoomed.bmp
quit
")
compare("${OUT}/before.bmp" "${OUT}/zoomed.bmp" different)

# A copy saved as it is, flown, back in the editor; then its second waypoint moved and saved over it.
start(0 "wait
tap missions
tap search
type ${search}
wait
tap edit-copy
wait
expect The mission
expect a copy of ${MISSION}
tap save
expect Save the mission as
tap save-it
expect ${MISSION}
trace ${OUT}/edited.trace
tap fly
wait
expect FLY AGAIN
expect BACK TO THE EDITOR
tap to-editor
wait
expect The mission
editor press flight 1
tap point-after
tap point-after
expect Point 1 of
tap menu
wait
expect ${MISSION}
quit
")
compare("${user}/missions/${MISSION}" "${game}" same)
compare("${OUT}/edited.trace" "${OUT}/alone.trace" same)

# The player's own edited itself, with perspective and without; the program ends with the work not saved.
file(COPY_FILE "${user}/missions/${MISSION}" "${user}/missions/OTHER.MIS")
start(0 "wait
tap missions
tap search
type missions/${search}
wait
tap edit
wait
editor press flight 1
tap point-after
tap point-after
editor drag flight 1.1 -30 -15
tap undo
tap redo
wait
quit
")
compare("${user}/missions/${MISSION}" "${game}" same)
if(NOT EXISTS "${user}/editor/unsaved.mis")
  message(FATAL_ERROR "The work that was not saved is not kept")
endif()
compare("${user}/editor/unsaved.mis" "${game}" different)
file(COPY_FILE "${user}/editor/unsaved.mis" "${OUT}/moved.mis")

# One in a folder of the player's missions is saved there; its namesake beside the folder stays as it is.
file(COPY_FILE "${user}/editor/unsaved.mis" "${OUT}/kept.mis")
file(COPY_FILE "${user}/editor/unsaved.txt" "${OUT}/kept.txt")
file(REMOVE "${user}/editor/unsaved.mis" "${user}/editor/unsaved.txt")
file(MAKE_DIRECTORY "${user}/missions/Folder")
file(COPY_FILE "${game}" "${user}/missions/Folder/OTHER.MIS")
start(0 "wait
tap missions
tap search
type folder/other
wait
tap edit
wait
expect Folder/OTHER.MIS
editor press flight 1
tap point-after
tap point-after
editor drag flight 1.1 -30 -15
tap save
tap fly
wait
tap to-editor
wait
quit
")
compare("${user}/missions/Folder/OTHER.MIS" "${game}" different)
compare("${user}/missions/OTHER.MIS" "${game}" same)
file(REMOVE_RECURSE "${user}/missions/Folder")
file(COPY_FILE "${OUT}/kept.mis" "${user}/editor/unsaved.mis")
file(COPY_FILE "${OUT}/kept.txt" "${user}/editor/unsaved.txt")

# It waits in the next start, also when another mission is opened; saved, it is gone from there.
start(0 "wait
tap missions
tap search
type other.mis
wait
tap edit
wait
expect There is work you did not save
tap ok
tap save
tap menu
wait
expect OTHER.MIS
quit
")
compare("${user}/missions/${MISSION}" "${OUT}/moved.mis" same)
compare("${user}/missions/OTHER.MIS" "${game}" same)
if(EXISTS "${user}/editor/unsaved.mis")
  message(FATAL_ERROR "The saved work is still kept as not saved")
endif()

# From the start page: a new mission, nobody flies it; thrown away; the map's view kept as a setting.
start(0 "wait
tap editor
wait
expect not saved yet
tap fly
expect cannot be flown yet
tap ok
tap more
tap map-view
key right
key escape
tap menu
wait
expect MISSION EDITOR
key enter
wait
expect not saved yet
tap menu
wait
quit
")

# A mission made of nothing: your flight from an airfield and its route, an enemy's; saved, flown from the editor and
# by itself the same.
start(0 "wait
tap editor
wait
tap add-flight
editor look 10 20 250
editor put -1.2 -1.2
expect Tap the map to add points
editor put 20 10
editor put 40 40
tap mode-done
expect Point 2 of 2
expect about
tap aircraft
editor put 30 60
editor put 10 30
tap mode-done
tap save
type made
tap save-it
trace ${OUT}/made.trace
tap fly
wait
tap to-editor
wait
expect Flight 2
editor look 10 20 250
tap box
expect Drag a box
editor box 60 75 -20 -20
expect 2 things selected
lacks Drag a box
tap menu
wait
quit
")
set(made "${user}/missions/made.MIS")
execute_process(COMMAND "${PROGRAM}" ${common} --corrections all --mission "${made}" --trace "${OUT}/made-alone.trace"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 200)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "${made} alone: exit code ${result}\n${output}${errors}")
endif()
compare("${OUT}/made.trace" "${OUT}/made-alone.trace" same)

# Everything else a mission has, each kind once: air defence, a ship, a radar, a standing object, a target; the time,
# the rules, a failure, the weather, the briefing; flown from the editor and by itself the same.
start(0 "wait
tap missions
tap search
type missions/made
wait
tap edit
wait
editor look 10 20 250
tap defence
expect Tap the map where it stands
editor put 25 12
tap ship
editor put -40 0
tap radar
editor put 30 20
tap object
editor put -3 -3
tap target
expect Tap the map at the target
editor put -3 -3.2
tap mode-done
expect To attack
tap time
tap low-skill
tap pick-2
tap toughness
tap pick-3
tap failures
tap fail-5
tap pick-1
tap weather
tap own-weather
tap clouds
tap sheet-done
tap briefing
tap title
type The bridge
tap briefing-text
type Fly low.
tap briefing-done
expect The bridge
expect 4
tap save
trace ${OUT}/full.trace
tap fly
wait
tap to-editor
wait
tap menu
wait
quit
")
execute_process(COMMAND "${PROGRAM}" ${common} --corrections all --mission "${made}" --trace "${OUT}/full-alone.trace"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 200)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "${made} with everything: exit code ${result}\n${output}${errors}")
endif()
compare("${OUT}/full.trace" "${OUT}/full-alone.trace" same)
compare("${OUT}/full.trace" "${OUT}/made.trace" different)

# From a flight and from a unit to their pages in the encyclopedia and back: the same thing in hand, the same picture
# (with the pointer where it was), the mission's bytes as they were; then the work goes on.
file(COPY_FILE "${made}" "${OUT}/made-before.mis")
start(0 "wait
tap missions
tap search
type missions/made
wait
tap edit
wait
editor look 10 20 250
lacks Course
editor press unit 1
expect Course
shot 1180 820 1 touch ${OUT}/before-info.bmp
pause 1000
shot 1180 820 1 touch ${OUT}/before-info.bmp
tap info
wait
expect ENCYCLOPEDIA
expect EDITOR
expect 100 %
tap back
wait
lacks ENCYCLOPEDIA
expect Course
expect DELETE
editor press unit 1
shot 1180 820 1 touch ${OUT}/after-info.bmp
pause 1000
shot 1180 820 1 touch ${OUT}/after-info.bmp
editor press flight 2
tap info
wait
expect ENCYCLOPEDIA
expect 100 %
key escape
wait
expect Flight 2
tap copy
tap paste
tap undo
tap menu
wait
expect The bridge
quit
")
compare("${OUT}/before-info.bmp" "${OUT}/after-info.bmp" same)
compare("${made}" "${OUT}/made-before.mis" same)

# A thing copied in one mission is there to be pasted into the next one opened.
start(0 "wait
tap missions
tap search
type missions/made
wait
tap edit
wait
editor look 10 20 250
editor press flight 2
tap copy
tap menu
wait
tap edit-copy
wait
lacks Flight 3
tap paste
expect Flight 3
tap menu
tap throw-away
wait
quit
")
compare("${made}" "${OUT}/made-before.mis" same)

# A flight from the editor that ends with an error (its trace has no folder) is told there, and only there.
start(0 "wait
tap missions
tap search
type missions/made
wait
tap edit
wait
trace ${OUT}/no such folder/at.trace
tap fly
wait
expect The flight ended with an error
expect not all written
lacks Wrote
tap ok
lacks The flight ended with an error
tap menu
wait
expect The bridge
lacks The flight ended with an error
quit
")

# Given to others from the editor: at once when it is saved, after a question when it is not; back to it as it was. A
# copy of the game's is saved first, and with nothing changed it is still the game's. Then the player's own deleted in
# the menu, once kept.
start(0 "wait
tap missions
tap search
type missions/made
wait
tap edit
wait
tap share
wait
expect made.MIS
expect The bridge
key escape
wait
expect Flights
editor press unit 1
tap delete
tap share
expect The mission is not saved
tap not-shared
tap share
tap share-saved
wait
expect made.MIS
tap back
wait
quit
")
compare("${made}" "${OUT}/made-before.mis" same)
if(NOT EXISTS "${user}/editor/unsaved.mis")
  message(FATAL_ERROR "The work under the page SHARE is not kept")
endif()
start(0 "wait
tap editor
wait
tap share
tap save-share
wait
expect made.MIS
key escape
wait
tap menu
wait
tap missions
tap search
type MISSION/${search}
wait
lacks DELETE
tap edit-copy
wait
tap share
expect Save the mission, then share it
type shared
tap save-it
wait
expect This one is the game
tap ok
tap menu
wait
tap clear-search
tap search
type missions/made
wait
tap delete
expect Delete this mission?
key enter
expect missions/made.MIS
tap delete
tap delete-it
wait
expect Nothing found
quit
")
if(EXISTS "${made}" OR EXISTS "${user}/editor/unsaved.mis")
  message(FATAL_ERROR "${made} was to be deleted, and no work left")
endif()

file(READ "${user}/reborn.ini" settings)
if(NOT settings MATCHES "editor-map *= *flat")
  message(FATAL_ERROR "The map's view is not kept in the settings")
endif()
file(SHA256 "${game}" gameAfter)
if(NOT gameBefore STREQUAL gameAfter)
  message(FATAL_ERROR "The game's own mission has changed")
endif()
