# Two programs fly one mission over this computer's own network (network.md "Tests"): the host at 127.0.0.1, the other
# at 127.0.0.2, both hidden. First the one who joined ends its flight, then the host does while the other flies on: that
# one is told, and ends too. Each program ends with 0.
# The first mission is one player against the other, the second both against the computer's. Both programs record the
# second flight, and each track is played without a window.
#   cmake -DPROGRAM=<reborn> -DGAME=<folder> -DOUT=<folder> -P NetworkFlights.cmake
cmake_minimum_required(VERSION 3.28)

# macOS has 127.0.0.1 alone: there the one who joins finds the game's port taken and takes another.
set(guestAddress 127.0.0.2)
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
  set(guestAddress 127.0.0.1)
endif()

file(REMOVE_RECURSE "${OUT}")
file(MAKE_DIRECTORY "${OUT}/host" "${OUT}/guest")

# fly(<mission> <host's frames> <guest's frames> [RECORD]): both at once (a pipe of two programs runs so); their logs
# together in `log`.
function(fly mission hostFrames guestFrames)
  set(hostRecord "")
  set(guestRecord "")
  if("RECORD" IN_LIST ARGN)
    set(hostRecord --record "${OUT}/host.trk")
    set(guestRecord --record "${OUT}/guest.trk")
  endif()
  execute_process(
    COMMAND "${PROGRAM}" --game "${GAME}" --user "${OUT}/host" --mission "${GAME}/MISSION/${mission}" --host
      --callsign ALPHA --net-address 127.0.0.1 --hidden-window --sound off --view outside --frames ${hostFrames}
      ${hostRecord}
    COMMAND "${PROGRAM}" --game "${GAME}" --user "${OUT}/guest" --join 127.0.0.1
      --callsign BRAVO --net-address ${guestAddress} --hidden-window --sound off --view outside --frames ${guestFrames}
      ${guestRecord}
    RESULTS_VARIABLE results OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 120)
  message("${output}${errors}")
  if(NOT results STREQUAL "0;0")
    message(FATAL_ERROR "The exit codes of the host and of the one who joined: ${results}")
  endif()
  set(log "${output}${errors}" PARENT_SCOPE)
endfunction()

function(expect)
  foreach(text IN LISTS ARGN)
    string(FIND "${log}" "${text}" at)
    if(at EQUAL -1)
      message(FATAL_ERROR "The logs lack: ${text}")
    endif()
  endforeach()
endfunction()

fly(NO_A2A1.MIS 900 200)
expect("this computer is the host" "joining the host at 127.0.0.1" "Flew NO_A2A1.MIS" "Flew the host's mission"
  "Ended after 900 pictures" "Ended after 200 pictures" "The network game: BRAVO joined"
  "The network game: BRAVO left")
if(log MATCHES "has quit the mission|not heard any more")
  message(FATAL_ERROR "The one who joined ended by itself, not with the host")
endif()

fly(NC_A2A1.MIS 500 6000 RECORD)
expect("Flew the host's mission" "Ended after 500 pictures" "The other player has quit the mission.")
if(log MATCHES "Ended after 6000 pictures")
  message(FATAL_ERROR "The one who joined flew on without the host")
endif()

# The same from the two menus: the mission found among those for two, the host's address typed; each back on its page,
# with the debriefing of the game there.
set(debriefing "tap debriefing
expect Gun fight
expect YOUR WEAPONS
key escape
expect JOIN A GAME
")
file(WRITE "${OUT}/host.txt" "wait
tap network
expect NETWORK GAME
tap host
tap search
type NO_A2A1
wait
tap host-it
wait
expect JOIN A GAME
lacks The game is over
${debriefing}")
file(WRITE "${OUT}/guest.txt" "wait
tap network
tap address
type 127.0.0.1
tap join
wait
expect JOIN A GAME
expect 127.0.0.1
lacks The game is over
${debriefing}")
execute_process(
  COMMAND "${PROGRAM}" --game "${GAME}" --user "${OUT}/host" --menu-script "${OUT}/host.txt" --callsign ALPHA
    --net-address 127.0.0.1 --hidden-window --sound off --frames 900
  COMMAND "${PROGRAM}" --game "${GAME}" --user "${OUT}/guest" --menu-script "${OUT}/guest.txt" --callsign BRAVO
    --net-address ${guestAddress} --hidden-window --sound off --frames 200
  RESULTS_VARIABLE results OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 120)
message("${output}${errors}")
if(NOT results STREQUAL "0;0")
  message(FATAL_ERROR "The exit codes of the two menus: ${results}")
endif()
set(log "${output}${errors}")
expect("this computer is the host" "joining the host at 127.0.0.1" "Flew NO_A2A1.MIS" "Flew the host's mission")
file(READ "${OUT}/guest/last-host.txt" kept)
if(NOT kept MATCHES "^127\\.0\\.0\\.1")
  message(FATAL_ERROR "The host's address is not kept: ${kept}")
endif()

# The host leaves first: the other's menu says why its flight ended. This time the game is found on the network and
# joined by a press, by one who never joined anything.
file(REMOVE "${OUT}/guest/last-host.txt")
file(READ "${OUT}/guest.txt" script)
string(REPLACE "wait
expect JOIN A GAME" "wait
expect The game is over
expect The other player has quit the mission.
tap ok
expect JOIN A GAME" script "${script}")
string(REPLACE "tap address
type 127.0.0.1
tap join
" "expect Looking for games
until ALPHA
expect Against each other
expect 1 player
tap game-1
" script "${script}")
file(WRITE "${OUT}/guest.txt" "${script}")
execute_process(
  COMMAND "${PROGRAM}" --game "${GAME}" --user "${OUT}/host" --menu-script "${OUT}/host.txt" --callsign ALPHA
    --net-address 127.0.0.1 --hidden-window --sound off --frames 500
  COMMAND "${PROGRAM}" --game "${GAME}" --user "${OUT}/guest" --menu-script "${OUT}/guest.txt" --callsign BRAVO
    --net-address ${guestAddress} --hidden-window --sound off --frames 6000
  RESULTS_VARIABLE results OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 120)
message("${output}${errors}")
if(NOT results STREQUAL "0;0")
  message(FATAL_ERROR "The exit codes of the two menus, the host leaving first: ${results}")
endif()
file(READ "${OUT}/guest/last-host.txt" kept)
if(NOT kept MATCHES "^127\\.0\\.0\\.1")
  message(FATAL_ERROR "The address of the host found is not kept: ${kept}")
endif()

# A host whose address is none of this computer's: no flight began, and the message says so; no empty recording is left
# though each flight is to be recorded.
file(READ "${OUT}/host/reborn.ini" settings)
string(REPLACE "# record = off" "record = on" settings "${settings}")
file(WRITE "${OUT}/host/reborn.ini" "${settings}")
file(READ "${OUT}/host.txt" script)
string(REPLACE "wait
expect JOIN A GAME" "wait
expect The game was not hosted
lacks The flight ended with an error
tap ok
expect JOIN A GAME" script "${script}")
string(REPLACE "${debriefing}" "" script "${script}")
file(WRITE "${OUT}/host.txt" "${script}")
execute_process(
  COMMAND "${PROGRAM}" --game "${GAME}" --user "${OUT}/host" --menu-script "${OUT}/host.txt"
    --net-address 203.0.113.1 --hidden-window --sound off --frames 100
  OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 120)
message("${output}${errors}")
if(NOT "${output}${errors}" MATCHES "cannot be (used|opened|had)" OR "${output}${errors}" MATCHES "script[^\n]*line [0-9]+:|host.txt: line")
  message(FATAL_ERROR "The host without a network is not told so")
endif()
file(GLOB recordings "${OUT}/host/tracks/*")
if(NOT settings MATCHES "\nrecord = on" OR recordings)
  message(FATAL_ERROR "A game that did not begin left a recording: ${recordings}")
endif()

# Each track played: whose it is, to its last record.
foreach(player IN ITEMS host guest)
  execute_process(COMMAND "${PROGRAM}" --game "${GAME}" --play "${OUT}/${player}.trk" --headless
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 120)
  message("${output}${errors}")
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "The ${player}'s track played: exit code ${result}")
  endif()
  set(log "${output}${errors}")
  if(player STREQUAL "host")
    expect("A recorded network game, of the host")
  else()
    expect("A recorded network game, of player 1, who joined it")
  endif()
  expect("Played ${player}.trk")
endforeach()
