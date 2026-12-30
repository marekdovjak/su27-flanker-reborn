# A flight with the original's mistakes put right (corrections.md): a mission flown with --corrections all and written as
# a track; the track played, with no word of them on the command line: the same at every step; the mission flown without
# them: another flight. Without the game the test says so in a line ctest reports as skipped.
#   cmake -DREBORN=<reborn-headless> -DDIFF=<trace-diff> -DGAME=<folder> -DOUT=<folder> -P CorrectedReplay.cmake
cmake_minimum_required(VERSION 3.28)

if(NOT GAME OR NOT IS_DIRECTORY "${GAME}")
  message("Corrected replay skipped: no game folder (REBORN_GAME_DIR '${GAME}')")
  return()
endif()
file(MAKE_DIRECTORY "${OUT}")
foreach(file corrected.trace replay.trace plain.trace corrected.TRK)
  file(REMOVE "${OUT}/${file}")
endforeach()

function(fly name)
  execute_process(COMMAND "${REBORN}" --game "${GAME}" ${ARGN} --trace "${OUT}/${name}.trace"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 120)
  message("${name}: ${output}${errors}")
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "reborn-headless ended with ${result}: the flight '${name}' was not run")
  endif()
endfunction()

# A track ends in its last record's step, which does not run: the key at 3180 is that record.
set(flight --mission T_A2A.MIS --seed 3 --split 0 --steps 3200 --keys H@8,H@3180)
fly(corrected ${flight} --corrections all --record "${OUT}/corrected.TRK")
fly(replay --play "${OUT}/corrected.TRK")
fly(plain ${flight})

# The keyboard's own step is not in a track (verification.md "Our own flights as tracks").
file(WRITE "${OUT}/noise.txt" "field player.input.pitch_step\n")
function(compare name wanted what)
  execute_process(COMMAND "${DIFF}" --noise "${OUT}/noise.txt" --no-heads --until 3180
      "${OUT}/corrected.trace" "${OUT}/${name}.trace"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 60)
  message("${output}${errors}")
  if(NOT result STREQUAL "${wanted}")
    message(FATAL_ERROR "trace-diff ended with ${result}: ${what}")
  endif()
endfunction()
compare(replay 0 "the corrected flight's track does not play as it was flown")
compare(plain 1 "the corrected flight is not another than the original's")
foreach(name corrected replay)
  execute_process(COMMAND "${DIFF}" --dump "${OUT}/${name}.trace" OUTPUT_VARIABLE output TIMEOUT 60)
  if(NOT output MATCHES "corrections = drop-scatter,")
    message(FATAL_ERROR "the head of ${name}.trace does not name the corrections")
  endif()
endforeach()
file(REMOVE "${OUT}/corrected.trace" "${OUT}/replay.trace" "${OUT}/plain.trace")
message("The corrected flight replays from its track and differs from the original's")
