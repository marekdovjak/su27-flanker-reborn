# A flight flown by a joystick's script (sim.md "The joystick", "Tests"): T_FREEF.MIS with --joystick (the stick
# rolled and pulled, the rudder, the throttle, a button) and Ctrl+C by --keys, its trace written; flown again from that
# trace's controls (--controls-from: its head's joystick and its joy.* controls), the two traces the same at every
# step; flown with the keys alone, the trace another (the joystick moved the aircraft). Without the game the test says
# so in a line ctest reports as skipped.
#   cmake -DREBORN=<reborn-headless> -DDIFF=<trace-diff> -DGAME=<folder> -DOUT=<folder> -P JoystickFlight.cmake
cmake_minimum_required(VERSION 3.28)

if(NOT GAME OR NOT IS_DIRECTORY "${GAME}")
  message("Joystick flight skipped: no game folder (REBORN_GAME_DIR '${GAME}')")
  return()
endif()
file(MAKE_DIRECTORY "${OUT}")
# The flight's mission, steps and scripts: tests/joystick/T_FREEF.txt (Symbian's run-flights.sh flies the same).
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/../joystick/T_FREEF.txt" lines REGEX "^[a-z]+ ")
foreach(line IN LISTS lines)
  string(REGEX MATCH "^([a-z]+) (.*)$" _ "${line}")
  set(${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
endforeach()
foreach(run joystick replay keys)
  file(REMOVE "${OUT}/${run}.trace")
endforeach()

function(fly name)
  execute_process(COMMAND "${REBORN}" --game "${GAME}" --mission ${mission} ${ARGN} --trace "${OUT}/${name}.trace"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 300)
  message("${name}: ${output}${errors}")
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "reborn-headless ended with ${result}: the flight '${name}' was not run")
  endif()
endfunction()

fly(joystick --steps ${steps} --joystick "${joystick}" --keys "${keys}")
fly(replay --controls-from "${OUT}/joystick.trace")
fly(keys --steps ${steps} --keys "${keys}")

execute_process(COMMAND "${DIFF}" "${OUT}/joystick.trace" "${OUT}/replay.trace"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 60)
message("${output}${errors}")
if(NOT result STREQUAL "0")
  message(FATAL_ERROR "trace-diff ended with ${result}: the replay of the joystick's flight is not the flight")
endif()
execute_process(COMMAND "${DIFF}" "${OUT}/joystick.trace" "${OUT}/keys.trace"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 60)
message("${output}${errors}")
if(NOT result STREQUAL "1")
  message(FATAL_ERROR "trace-diff ended with ${result}: the joystick's flight is not another than the keys' alone")
endif()
# The stick right at step 30: (13000 - 8192) of 8191 above the centre, its share 2404, doubled and squared 1410, the
# roll -1410; the throttle's default table at 4000: 4096 - 4096 * 4000 / 16383 = 3096.
execute_process(COMMAND "${DIFF}" --dump "${OUT}/joystick.trace" --steps 30
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 60)
if(NOT result STREQUAL "0" OR NOT output MATCHES " player\\.input\\.roll=-1410 " OR
   NOT output MATCHES " player\\.input\\.throttle=3096 ")
  message(FATAL_ERROR "the joystick's step 30 is not the roll -1410 and the throttle 3096: ${errors}")
endif()
message("The joystick's flight replays from its controls and differs from the keys' alone")
