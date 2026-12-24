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
  Settings.h Settings.cpp
  FrameTimesFile.h FrameTimesFile.cpp
  Reports.h Reports.cpp
  FlightAudio.h FlightAudio.cpp
)
target_link_libraries(reborn PRIVATE
  reborn::core reborn::data reborn::sim reborn::scene reborn::audio
  reborn::render_gl reborn::render_classic reborn::render_modern reborn::platform
)
target_compile_definitions(reborn PRIVATE REBORN_VERSION="${PROJECT_VERSION}")
reborn_compile_options(reborn)
