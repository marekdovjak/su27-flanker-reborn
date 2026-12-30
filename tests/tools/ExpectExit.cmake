# Runs a program and checks its exit code and, if given, that its output (stdout and stderr) matches a regular
# expression; ctest itself only tells 0 from the rest.
#   cmake -DPROGRAM=<file> -DARGS=<a|b|...> -DEXIT=<code> [-DOUTPUT=<regex>] [-DINPUT=<file>] -P ExpectExit.cmake
# With INPUT the file is the program's standard input.
cmake_minimum_required(VERSION 3.28)

string(REPLACE "|" ";" arguments "${ARGS}")
set(input "")
if(DEFINED INPUT)
  set(input INPUT_FILE "${INPUT}")
endif()
execute_process(COMMAND "${PROGRAM}" ${arguments} ${input}
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors)
message("${output}${errors}")
if(NOT result STREQUAL "${EXIT}")
  message(FATAL_ERROR "The exit code is ${result}, expected ${EXIT}")
endif()
if(DEFINED OUTPUT AND NOT "${output}${errors}" MATCHES "${OUTPUT}")
  message(FATAL_ERROR "The output does not match: ${OUTPUT}")
endif()
