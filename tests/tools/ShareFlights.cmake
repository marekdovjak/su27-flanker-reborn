# Two programs in their menus give each other files over this computer's own network (sharing.md "Tests"): ALPHA and
# BRAVO, both hidden, each used by its script.
# PART kept: a mission made here in the editor and a recording flown here go to BRAVO and the recording back; both are
# the same byte for byte, in the list, flown and played.
# PART refused: what is refused, cancelled, stopped, left in the middle, and what is not shared at all.
#   cmake -DPROGRAM=<reborn> -DGAME=<folder> -DMISSION=<name in MISSION> -DOUT=<folder> -DPART=<part> -P ShareFlights.cmake
cmake_minimum_required(VERSION 3.28)

file(REMOVE_RECURSE "${OUT}")
set(alpha "${OUT}/alpha")
set(bravo "${OUT}/bravo")
file(MAKE_DIRECTORY "${alpha}/missions" "${alpha}/tracks" "${bravo}/missions")
# Who is given a file has to let others find it. In `refused` ALPHA only gives, with the setting as it is by default: off.
file(WRITE "${bravo}/reborn.ini" "sharing = on\n")
if(PART STREQUAL "kept")
  file(WRITE "${alpha}/reborn.ini" "sharing = on\n")
endif()
set(common --game "${GAME}" --hidden-window --sound off --frames 40)
cmake_path(GET MISSION STEM name)
# Each part in a network of its own, so that both can run at once.
set(network 127.0.1)
if(PART STREQUAL "refused")
  set(network 127.0.2)
endif()

# check(<exit codes> <expected> <output>)
function(check results expected log)
  message("${log}")
  if(NOT results STREQUAL "${expected}")
    message(FATAL_ERROR "The exit codes are ${results}, expected ${expected}")
  endif()
endfunction()

# both(<ALPHA's script> <BRAVO's script>): the two programs at once.
function(both first second)
  file(WRITE "${OUT}/alpha.txt" "wait\n${first}")
  file(WRITE "${OUT}/bravo.txt" "wait\n${second}")
  execute_process(
    COMMAND "${PROGRAM}" ${common} --user "${alpha}" --callsign ALPHA --net-address ${network}.1
      --menu-script "${OUT}/alpha.txt"
    COMMAND "${PROGRAM}" ${common} --user "${bravo}" --callsign BRAVO --net-address ${network}.2
      --menu-script "${OUT}/bravo.txt"
    RESULTS_VARIABLE results OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 150)
  check("${results}" "0;0" "${output}${errors}")
endfunction()

function(alone script)
  file(WRITE "${OUT}/alpha.txt" "wait\n${script}")
  execute_process(COMMAND "${PROGRAM}" ${common} --user "${alpha}" --menu-script "${OUT}/alpha.txt"
    RESULTS_VARIABLE results OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 150)
  check("${results}" "0" "${output}${errors}")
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

# ALPHA's own files: a mission of the game's with a waypoint moved, and that mission's flight.
alone("tap missions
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
expect Save the mission as
tap save-it
quit
")
set(mission "${alpha}/missions/${MISSION}")
set(track "${alpha}/tracks/${name}-1.TRK")
execute_process(COMMAND "${PROGRAM}" --game "${GAME}" --mission "${mission}" --headless --steps 200 --record "${track}"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 100)
check("${result}" 0 "${output}${errors}")

# What a script presses to share its own file of the list, to the one device found.
set(share "wait
tap share
")
set(ownMission "tap search
type missions/${name}
${share}")
set(ownTrack "tap search
type tracks/${name}
${share}")
set(keep "pause 900
tap keep-shared
until It is yours
pause 900
tap show-shared
wait
")

if(PART STREQUAL "kept")
  # Both to BRAVO, who has a mission of that name already; the recording back to ALPHA, who has it.
  file(WRITE "${bravo}/missions/${MISSION}" "another one")
  both("tap missions
${ownMission}until BRAVO
tap device-1
until BRAVO kept it.
key escape
expect ${MISSION}
tap back
tap recordings
${ownTrack}until BRAVO
tap device-1
until BRAVO kept it.
tap back
until Keep this recording?
expect BRAVO
expect ${name}-1.TRK
${keep}expect tracks/${name}-1-2.TRK
quit
" "until Keep this mission?
expect ALPHA
expect ${MISSION}
${keep}expect missions/${name}-2.MIS
until Keep this recording?
${keep}expect tracks/${name}-1.TRK
tap share
until ALPHA
tap device-1
until ALPHA kept it.
key escape
tap play
wait
expect PLAY AGAIN
key escape
tap back
tap missions
tap fly
wait
expect FLY AGAIN
quit
")
  same("${mission}" "${bravo}/missions/${name}-2.MIS")
  same("${track}" "${bravo}/tracks/${name}-1.TRK")
  same("${track}" "${alpha}/tracks/${name}-1-2.TRK")
  holds("${alpha}/missions" ${MISSION})
  holds("${alpha}/tracks" ${name}-1.TRK ${name}-1-2.TRK)
  holds("${bravo}/missions" ${MISSION} ${name}-2.MIS)
  holds("${bravo}/tracks" ${name}-1.TRK)
  file(READ "${bravo}/missions/${MISSION}" other)
  if(NOT other STREQUAL "another one")
    message(FATAL_ERROR "A file of the same name was written over")
  endif()
  return()
endif()

# No; then asked again and cancelled; then the one who gives it ends while the other thinks.
set(mine "tap missions
${ownMission}until BRAVO
tap device-1
")
both("${mine}until Waiting for a yes
until BRAVO said no.
tap device-1
until Waiting for a yes
tap cancel
expect Cancelled.
pause 1500
tap device-1
until Waiting for a yes
quit
" "until Keep this mission?
pause 900
tap refuse
lacks Keep this mission?
until Keep this mission?
until ALPHA cancelled it.
expect Nothing was written.
pause 900
tap close-shared
until Keep this mission?
until ALPHA cancelled it.
pause 900
key escape
quit
")
holds("${bravo}/missions")

# A large one (words after its last record, which nothing reads) stopped on its way; then each of the two ends in the middle.
string(REPEAT "Words after the last record. " 500000 more)
file(COPY_FILE "${mission}" "${alpha}/missions/LARGE.MIS")
file(APPEND "${alpha}/missions/LARGE.MIS" "${more}")
string(REPLACE "missions/${name}" "missions/LARGE" large "${mine}")
set(begun "until Keep this mission?
expect LARGE.MIS
pause 900
tap keep-shared
until % of 14.5 MB
pause 800
")
both("${large}until Sending to BRAVO
until BRAVO stopped it.
tap device-1
until Sending to BRAVO
pause 800
quit
" "${begun}tap stop-shared
${begun}until ALPHA cancelled it.
expect Nothing was written.
quit
")
both("${large}until Sending to BRAVO
until BRAVO stopped it.
quit
" "${begun}quit
")
holds("${bravo}/missions")

# Not shared: a copy of the game's own mission, and one that cannot be flown; the game's own have no such button.
file(COPY_FILE "${GAME}/MISSION/${MISSION}" "${alpha}/missions/COPY.MIS")
file(WRITE "${alpha}/missions/BROKEN.MIS" "no mission")
alone("tap missions
tap search
type missions/COPY
${share}expect This one is the game
expect MISSION/${MISSION}
tap ok
tap clear-search
tap search
type missions/BROKEN
wait
expect cannot be flown
quit
")
