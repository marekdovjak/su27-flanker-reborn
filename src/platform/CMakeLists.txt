# The backend of this platform: sdl (Windows, macOS, iOS, Android); symbian comes with M8.
reborn_add_library(platform
  SOURCES Platform.h sdl/Platform.cpp sdl/Main.cpp sdl/WindowsClipboard.cpp sdl/WindowsConsole.cpp
    sdl/PosixConsole.cpp sdl/Dialogs.cpp
  LIBRARIES SDL3::SDL3-static
)
