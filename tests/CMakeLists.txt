# The tests that need no game data (verification.md "CI and local tests"); run with ctest.

# The rules between the libraries: each library's includes (cmake/CheckIncludes.cmake).
add_test(NAME includes
  COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${PROJECT_SOURCE_DIR} -P ${PROJECT_SOURCE_DIR}/cmake/CheckIncludes.cmake)

# The unit tests (doctest), one program for every library.
add_executable(reborn_unit_tests
  unit/Main.cpp
  unit/BuildTests.cpp
  unit/core/X86Tests.cpp
)
# On Windows x64 with MSVC the x86 layer is also checked against the CPU's own instructions.
if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|x86_64)$")
  enable_language(ASM_MASM)
  target_sources(reborn_unit_tests PRIVATE unit/core/X86CpuTests.cpp unit/core/X86Cpu.asm)
endif()
target_link_libraries(reborn_unit_tests PRIVATE reborn::core reborn::doctest)
reborn_compile_options(reborn_unit_tests)
add_test(NAME unit COMMAND reborn_unit_tests)
