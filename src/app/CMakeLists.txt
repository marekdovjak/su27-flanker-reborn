# The executable: ties every library together (architecture.md "The layers"). Its entry point is the platform's
# (src/platform/sdl/Main.cpp), which calls programMain (Main.cpp).
add_executable(reborn
  Main.cpp
  CommandLine.h CommandLine.cpp
  GameCheck.h GameCheck.cpp
  Files.h Files.cpp
  Capture.h Capture.cpp
  ViewerPages.h ViewerPages.cpp
  Display.h Display.cpp
  Flight.h Flight.cpp
  FlightPictures.h FlightPictures.cpp
  ModernPictures.h ModernPictures.cpp
  SmoothPictures.h SmoothPictures.cpp
  WindowFlight.h WindowFlight.cpp
  NumpadByAlt.h NumpadByAlt.cpp
  Seconds.h Seconds.cpp
  Settings.h Settings.cpp
  FrameTimesFile.h FrameTimesFile.cpp
  Reports.h Reports.cpp
  FlightAudio.h FlightAudio.cpp
  FlightTouch.h FlightTouch.cpp
  FlightVideo.h FlightVideo.cpp
  StartPlan.h StartPlan.cpp
  Dialogs.h Dialogs.cpp
  Start.h Start.cpp
)
target_link_libraries(reborn PRIVATE
  reborn::core reborn::data reborn::sim reborn::scene reborn::audio
  reborn::render_gl reborn::render_classic reborn::render_modern reborn::render_touch
  reborn::platform
)
target_compile_definitions(reborn PRIVATE REBORN_VERSION="${PROJECT_VERSION}")
# Windows' version resource, the numbers from the project's VERSION, and the application's manifest (build.md "The program's resources on Windows").
if(WIN32)
  target_sources(reborn PRIVATE windows/reborn.rc windows/reborn.manifest)
  set_source_files_properties(windows/reborn.rc PROPERTIES COMPILE_DEFINITIONS
    "REBORN_VERSION_MAJOR=${PROJECT_VERSION_MAJOR};REBORN_VERSION_MINOR=${PROJECT_VERSION_MINOR};REBORN_VERSION_PATCH=${PROJECT_VERSION_PATCH}")
endif()
# The Mac's application, and the iPad's and the iPhone's: reborn.app, its Info.plist from the project's VERSION (build.md
# "The application on the Mac", "The application on the iPad and the iPhone").
if(APPLE)
  set(description macos/Info.plist.in)
  if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    set(description ios/Info.plist.in)
  endif()
  set_target_properties(reborn PROPERTIES
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/${description})
endif()
reborn_compile_options(reborn)
