# The M0 probe built with compiler B, symbian-platform (Clang/LLD, libc++), for ARMv5T: build-clang.sh configures it
# with the SDK's toolchain file. The probe program, and one program per standard header of headers/headers.txt (built
# one by one by the script, so a header that fails does not stop the others).
cmake_minimum_required(VERSION 3.28)
project(reborn_probe LANGUAGES CXX ASM)
include(SymbianApp)

set(PROBE_OPTIONS -ffp-contract=off)

# symbian_add_executable adds every source of this folder to a program; keep only the program's own (the SDK's
# startup sources, outside this folder, stay).
function(probe_keep_sources target)
  get_target_property(sources ${target} SOURCES)
  foreach(source IN LISTS sources)
    cmake_path(ABSOLUTE_PATH source BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" OUTPUT_VARIABLE absolute)
    cmake_path(IS_PREFIX CMAKE_CURRENT_SOURCE_DIR "${absolute}" NORMALIZE inside)
    set(wanted FALSE)
    foreach(own IN LISTS ARGN)
      if(absolute STREQUAL "${CMAKE_CURRENT_SOURCE_DIR}/${own}")
        set(wanted TRUE)
      endif()
    endforeach()
    if(inside AND NOT wanted)
      list(REMOVE_ITEM sources "${source}")
    endif()
  endforeach()
  set_property(TARGET ${target} PROPERTY SOURCES "${sources}")
endfunction()

symbian_add_executable(reborn_probe_clang core/probe_core.cpp symbian/probe_symbian.cpp)
probe_keep_sources(reborn_probe_clang core/probe_core.cpp symbian/probe_symbian.cpp)
target_compile_definitions(reborn_probe_clang PRIVATE PROBE_TAG="clang" PROBE_ENTRY_MAIN)
target_compile_options(reborn_probe_clang PRIVATE ${PROBE_OPTIONS})
target_link_libraries(reborn_probe_clang PRIVATE Symbian::EUser Symbian::CxxAbi "${SYMBIAN_SDK_PREFIX}/proxies/efsrv/efsrv.dso")
symbian_publish_executable(reborn_probe_clang UID3 0xE5270003)

file(STRINGS headers/headers.txt probe_headers REGEX "^[a-z_]+$")
foreach(header IN LISTS probe_headers)
  symbian_add_executable(probe_h_${header} headers/header_probe.cpp)
  probe_keep_sources(probe_h_${header} headers/header_probe.cpp)
  set_target_properties(probe_h_${header} PROPERTIES EXCLUDE_FROM_ALL ON)
  target_compile_definitions(probe_h_${header} PRIVATE PROBE_H_${header} PROBE_ENTRY_MAIN)
  target_compile_options(probe_h_${header} PRIVATE ${PROBE_OPTIONS})
  target_link_libraries(probe_h_${header} PRIVATE Symbian::EUser Symbian::CxxAbi)
endforeach()
