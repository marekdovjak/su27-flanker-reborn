# The backend of this platform: sdl (Windows, macOS, Linux, iOS, Android), with the app. Symbian has none: only what the
# GL layer asks (glProcAddress), which the player gives (tools/symbian/player/GlFunctions.cpp). The tests without the app
# have a platform without a graphics driver.
if(REBORN_SYMBIAN)
  reborn_add_library(platform)
  return()
endif()
if(NOT REBORN_BUILD_APP)
  reborn_add_library(platform SOURCES Platform.h none/NoGl.cpp)
  return()
endif()
set(apple_sources "")
if(APPLE)
  set(apple_sources sdl/AppleShare.mm sdl/AppleFiles.mm)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
    list(APPEND apple_sources sdl/TouchBar.mm)
  endif()
  set(objective -fobjc-arc -Wall -Wextra)
  if(REBORN_WARNINGS_AS_ERRORS)
    list(APPEND objective -Werror)
  endif()
  set_source_files_properties(${apple_sources} PROPERTIES COMPILE_OPTIONS "${objective}")
endif()
set(network_libraries "")
if(WIN32)
  set(network_libraries ws2_32 iphlpapi runtimeobject) # the last one: the window for sharing
endif()
reborn_add_library(platform
  SOURCES Platform.h UdpSocket.h sdl/UdpSocket.cpp sdl/Platform.cpp sdl/Main.cpp sdl/WindowsClipboard.cpp sdl/WindowsConsole.cpp
    sdl/WindowsShare.cpp
    sdl/PosixConsole.cpp sdl/Dialogs.cpp sdl/AndroidFolder.cpp sdl/AndroidShare.cpp sdl/AndroidFiles.cpp sdl/GivenFiles.h
    sdl/GivenFiles.cpp sdl/CommandKeys.h sdl/TypedText.h sdl/TouchBar.h
    sdl/PathCase.cpp sdl/PathCase.h sdl/HidAxes.cpp sdl/HidAxes.h
    ${apple_sources}
  LIBRARIES SDL3::SDL3-static ${network_libraries}
)
