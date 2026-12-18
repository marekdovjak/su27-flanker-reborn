# The tests that need no game data (verification.md "CI and local tests"); run with ctest.

# The rules between the libraries: each library's includes (cmake/CheckIncludes.cmake).
add_test(NAME includes
  COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${PROJECT_SOURCE_DIR} -P ${PROJECT_SOURCE_DIR}/cmake/CheckIncludes.cmake)

# The unit tests (doctest), one program for every library.
add_executable(reborn_unit_tests
  unit/Main.cpp
  unit/BuildTests.cpp
)
target_link_libraries(reborn_unit_tests PRIVATE reborn::core reborn::doctest)
reborn_compile_options(reborn_unit_tests)
add_test(NAME unit COMMAND reborn_unit_tests)
