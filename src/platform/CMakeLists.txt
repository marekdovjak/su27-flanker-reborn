# The backend of this platform: sdl (Windows, macOS, iOS, Android); symbian comes with M8.
set(mac_sources "")
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  set(mac_sources sdl/TouchBar.mm)
  set(objective -fobjc-arc -Wall -Wextra)
  if(REBORN_WARNINGS_AS_ERRORS)
    list(APPEND objective -Werror)
  endif()
  set_source_files_properties(sdl/TouchBar.mm PROPERTIES COMPILE_OPTIONS "${objective}")
endif()
reborn_add_library(platform
  SOURCES Platform.h sdl/Platform.cpp sdl/Main.cpp sdl/WindowsClipboard.cpp sdl/WindowsConsole.cpp
    sdl/PosixConsole.cpp sdl/Dialogs.cpp sdl/CommandKeys.h sdl/TouchBar.h
    ${mac_sources}
  LIBRARIES SDL3::SDL3-static
)
