# Checks that the parts reborn_unit_tests runs in (tests/CMakeLists.txt "in parts") hold each of its cases once: the
# cases every part's filter lets through (doctest's --count) add up to all of them, and no part is empty.
#
#   cmake -DTESTS=<reborn_unit_tests> "-DPARTS=<filter>|<filter>@<filter>|..." -P UnitParts.cmake
#
# "|" stands between the parts, "@" between the options of one part.
cmake_minimum_required(VERSION 3.25)

function(count_cases out)
  execute_process(COMMAND "${TESTS}" --count ${ARGN} OUTPUT_VARIABLE text ERROR_VARIABLE text RESULT_VARIABLE result
    TIMEOUT 60)
  if(NOT result EQUAL 0 OR NOT text MATCHES "passing the current filters: ([0-9]+)")
    message(FATAL_ERROR "${TESTS} --count ${ARGN} ended with ${result}: ${text}")
  endif()
  set(${out} ${CMAKE_MATCH_1} PARENT_SCOPE)
endfunction()

count_cases(all)
string(REPLACE "|" ";" parts "${PARTS}")
set(sum 0)
foreach(part IN LISTS parts)
  string(REPLACE "@" ";" options "${part}")
  count_cases(cases ${options})
  message(STATUS "${cases} cases: ${part}")
  if(cases EQUAL 0)
    message(FATAL_ERROR "the part ${part} has no case")
  endif()
  math(EXPR sum "${sum} + ${cases}")
endforeach()
if(NOT sum EQUAL all)
  message(FATAL_ERROR "the parts have ${sum} cases, the program ${all}")
endif()
message(STATUS "the parts have all ${all} cases")
