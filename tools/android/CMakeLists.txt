# The tests' programs built for Android run from this PC's ctest: in each Android program's place a copy of device-run,
# which runs the Android one, moved beside it, on the device or in the emulator (device-run/DeviceRun.cpp; build.md "The
# tests in the emulator"). Built by this PC's own compiler: configure and build in its environment (tools/msvc.cmd).
if(NOT CMAKE_HOST_WIN32)
  message(STATUS "Android: the programs are built; ctest runs them from Windows only (tools/android/device-run)")
  return()
endif()
find_program(REBORN_HOST_CL cl NO_CMAKE_FIND_ROOT_PATH)
find_program(REBORN_ADB adb PATHS "$ENV{ANDROID_HOME}/platform-tools" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
if(NOT REBORN_HOST_CL OR NOT REBORN_ADB)
  message(STATUS "Android: no cl (tools/msvc.cmd) or no adb (ANDROID_HOME): the tests cannot run in the emulator")
  return()
endif()
set(REBORN_PC_TRACE_DIFF "${PROJECT_SOURCE_DIR}/build/windows-msvc-x64/tools/trace-diff/Release/trace-diff.exe" CACHE
  FILEPATH "The PC's own trace-diff, for the traces too large to send to the device; without it they are sent")
configure_file(device-run/DeviceRunConfig.h.in device-run/DeviceRunConfig.h @ONLY)

set(launcher ${CMAKE_CURRENT_BINARY_DIR}/device-run/device-run.exe)
add_custom_command(OUTPUT ${launcher}
  COMMAND ${REBORN_HOST_CL} /nologo /std:c++20 /permissive- /utf-8 /O1 /EHsc /MT /W4 /WX
    /I${CMAKE_CURRENT_BINARY_DIR}/device-run /Fe${launcher} /Fo${CMAKE_CURRENT_BINARY_DIR}/device-run/
    ${CMAKE_CURRENT_SOURCE_DIR}/device-run/DeviceRun.cpp
  DEPENDS device-run/DeviceRun.cpp ${CMAKE_CURRENT_BINARY_DIR}/device-run/DeviceRunConfig.h
  VERBATIM)
set(programs "")
foreach(program reborn_unit_tests reborn-headless trace-diff frame-diff frame-replay reborn_trace_samples
    reborn_frame_samples reborn_debriefing_check)
  if(TARGET ${program})
    list(APPEND programs ${program})
    list(APPEND files $<TARGET_FILE:${program}>)
  endif()
endforeach()
add_custom_target(reborn_device_run ALL COMMAND ${launcher} --place ${files} DEPENDS ${launcher} VERBATIM
  COMMENT "device-run put in the Android programs' places")
add_dependencies(reborn_device_run ${programs})
