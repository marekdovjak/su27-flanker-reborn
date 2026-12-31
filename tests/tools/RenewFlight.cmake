# A flight in a hidden window twice, once with everything of GL made anew in it (`--press renew@picture`; platform.md
# "Android": the system may take the window's context): the reports' classic pictures and frames and the state trace
# are the same byte for byte, the first modern picture but for the rounding at its glyphs' edges.
#   cmake -DPROGRAM=<reborn> -DCHECK=<reborn_capture_check> -DGAME=<folder> -DMISSION=<name in MISSION> -DOUT=<folder> -P RenewFlight.cmake
cmake_minimum_required(VERSION 3.28)

file(REMOVE_RECURSE "${OUT}")
set(keys prtscn@60,f12@62,prtscn@70,f12@72,prtscn@80)
set(renewals renew@20,renew@66,renew@76)
foreach(run plain renewed)
  file(MAKE_DIRECTORY "${OUT}/${run}")
  set(press "${keys}")
  if(run STREQUAL "renewed")
    set(press "${renewals},${keys}")
  endif()
  execute_process(COMMAND "${PROGRAM}" --game "${GAME}" --mission "${GAME}/MISSION/${MISSION}" --user "${OUT}/${run}"
      --hidden-window --display-clock 60 --sound off --seed 1234 --touch on --frames 90 --press "${press}"
      --trace "${OUT}/${run}/flight.trace"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 90)
  message("${output}${errors}")
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "The ${run} flight: exit code ${result}")
  endif()
  string(REGEX MATCHALL "The graphics were made anew" made "${output}${errors}")
  list(LENGTH made ${run})
endforeach()
if(NOT plain EQUAL 0 OR NOT renewed EQUAL 3)
  message(FATAL_ERROR "The graphics made anew ${plain} and ${renewed} times, expected 0 and 3")
endif()

file(GLOB pictures RELATIVE "${OUT}/plain" "${OUT}/plain/Screenshots/*")
list(LENGTH pictures count)
if(count LESS 9)
  message(FATAL_ERROR "${count} pictures, expected 9")
endif()
# The modern picture is compared where it is shown: at the first report; later ones hold the ground being made.
list(FILTER pictures EXCLUDE REGEX "-modern\\.png$")
file(GLOB modern RELATIVE "${OUT}/plain" "${OUT}/plain/Screenshots/*-modern.png")
list(SORT modern COMPARE NATURAL)
list(GET modern 0 first)
execute_process(COMMAND "${CHECK}" --near "${OUT}/plain/${first}" "${OUT}/renewed/${first}" RESULT_VARIABLE result)
if(NOT result EQUAL 0)
  message(FATAL_ERROR "${first} differs after the graphics were made anew")
endif()
foreach(file ${pictures} flight.trace)
  file(SHA256 "${OUT}/plain/${file}" a)
  file(SHA256 "${OUT}/renewed/${file}" b)
  if(NOT a STREQUAL b)
    message(FATAL_ERROR "${file} differs after the graphics were made anew")
  endif()
endforeach()

# The same in a flight begun from the menu: the page after the flight is drawn by the menu's own painter, made in the
# context the flight no longer has. Its picture is the same with the graphics made anew in the flight and without.
foreach(run plain renewed)
  set(user "${OUT}/menu-${run}")
  file(MAKE_DIRECTORY "${user}")
  file(WRITE "${user}/script.txt" "wait
expect FIRST FLIGHT
key enter
wait
expect The flight has ended
expect FLY AGAIN
shot 1280 720 1 mouse ${OUT}/after-${run}.bmp
quit
")
  set(press)
  if(run STREQUAL "renewed")
    set(press --press renew@20)
  endif()
  execute_process(COMMAND "${PROGRAM}" --game "${GAME}" --user "${user}" --hidden-window --display-clock 60 --sound off
      --frames 60 --menu-script "${user}/script.txt" ${press}
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT 120)
  message("${output}${errors}")
  if(NOT result EQUAL 0)
    message(FATAL_ERROR "The ${run} flight from the menu: exit code ${result}")
  endif()
  string(REGEX MATCHALL "The graphics were made anew" made "${output}${errors}")
  list(LENGTH made menu_${run})
endforeach()
if(NOT menu_plain EQUAL 0 OR NOT menu_renewed EQUAL 1)
  message(FATAL_ERROR "From the menu the graphics made anew ${menu_plain} and ${menu_renewed} times, expected 0 and 1")
endif()
file(SHA256 "${OUT}/after-plain.bmp" a)
file(SHA256 "${OUT}/after-renewed.bmp" b)
if(NOT a STREQUAL b)
  message(FATAL_ERROR "The page after a flight differs when the graphics were made anew in the flight")
endif()
