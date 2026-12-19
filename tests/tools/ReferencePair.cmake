# One reference flight's two recordings by the original compared with trace-diff and the flight's noise list
# (verification.md "The reference flights"). The flight's line in the folder's manifest.txt names its files:
#   <flight> <trace a> <trace b> <noise list or ->
# Without the folder the test says so in a line ctest reports as skipped (SKIP_REGULAR_EXPRESSION in
# tests/CMakeLists.txt); a folder without the flight or its files fails.
#   cmake -DPROGRAM=<trace-diff> -DDIR=<the folder> -DFLIGHT=<name> -P ReferencePair.cmake
cmake_minimum_required(VERSION 3.28)

if(NOT DIR OR NOT IS_DIRECTORY "${DIR}")
  message("Reference skipped: no folder of reference traces (REBORN_TRACES_DIR '${DIR}')")
  return()
endif()
set(manifest "${DIR}/manifest.txt")
if(NOT EXISTS "${manifest}")
  message(FATAL_ERROR "${manifest}: not found")
endif()

file(STRINGS "${manifest}" lines)
set(found "")
foreach(line IN LISTS lines)
  string(REGEX REPLACE "#.*$" "" line "${line}")
  string(STRIP "${line}" line)
  if(line STREQUAL "")
    continue()
  endif()
  separate_arguments(words UNIX_COMMAND "${line}")
  list(GET words 0 name)
  if(name STREQUAL FLIGHT)
    list(LENGTH words count)
    if(NOT count EQUAL 4)
      message(FATAL_ERROR "${manifest}: '${line}' is not '<flight> <trace a> <trace b> <noise list or ->'")
    endif()
    set(found "${words}")
    break()
  endif()
endforeach()
if(found STREQUAL "")
  message(FATAL_ERROR "${manifest}: no line for the flight ${FLIGHT}")
endif()

list(GET found 1 a)
list(GET found 2 b)
list(GET found 3 noise)
set(arguments "")
if(NOT noise STREQUAL "-")
  set(arguments --noise "${DIR}/${noise}")
endif()
execute_process(COMMAND "${PROGRAM}" ${arguments} "${DIR}/${a}" "${DIR}/${b}"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors)
message("${output}${errors}")
if(NOT result STREQUAL "0")
  message(FATAL_ERROR "trace-diff ended with ${result}: the two recordings of ${FLIGHT} differ (or cannot be read)")
endif()
