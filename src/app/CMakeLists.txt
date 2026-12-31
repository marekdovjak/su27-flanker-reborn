# The executable: ties every library together (architecture.md "The layers"). Its entry point is the platform's
# (src/platform/sdl/Main.cpp), which calls programMain (Main.cpp).
# On Android a library, which the application's Java part loads (build.md "The application on Android").
if(ANDROID)
  add_library(reborn SHARED)
  set_target_properties(reborn PROPERTIES OUTPUT_NAME main)
  # The entry point lies in a static library and only Java asks for it.
  target_link_options(reborn PRIVATE -Wl,--undefined=SDL_main)
else()
  add_executable(reborn)
endif()
target_sources(reborn PRIVATE
  Main.cpp
  CommandLine.h CommandLine.cpp
  GameCheck.h GameCheck.cpp
  GameCopy.h GameCopy.cpp
  Files.h Files.cpp
  Capture.h Capture.cpp
  ViewerPages.h ViewerPages.cpp
  Display.h Display.cpp
  Flight.h Flight.cpp
  FlightPictures.h FlightPictures.cpp
  ModernPictures.h ModernPictures.cpp
  SmoothPictures.h SmoothPictures.cpp
  WindowFlight.h WindowFlight.cpp
  LoopClock.h
  FlightGraphics.h FlightGraphics.cpp
  PageInput.h PageInput.cpp
  NumpadByAlt.h NumpadByAlt.cpp
  ControlKeys.h ControlKeys.cpp
  FlightControls.h FlightControls.cpp
  ControlsFile.h ControlsFile.cpp
  Seconds.h Seconds.cpp
  PicturePace.h PicturePace.cpp
  Settings.h Settings.cpp
  Callsign.h Callsign.cpp
  MissionFolders.h MissionFolders.cpp
  LastMission.h LastMission.cpp
  MenuScript.h MenuScript.cpp
  LiveBackground.h LiveBackground.cpp
  NoonLight.h NoonLight.cpp
  GameModels.h GameModels.cpp
  EncyclopediaView.h EncyclopediaView.cpp
  EditorWindow.h EditorWindow.cpp
  MenuWindow.h MenuWindow.cpp
  FrameTimesFile.h FrameTimesFile.cpp
  Reports.h Reports.cpp
  FlightAudio.h FlightAudio.cpp
  FlightTouch.h FlightTouch.cpp
  FlightGamepad.h FlightGamepad.cpp
  VirtualJoystick.h VirtualJoystick.cpp
  FlightVideo.h FlightVideo.cpp
  Film.h Film.cpp
  FilmHand.h FilmHand.cpp
  NetGame.h NetGame.cpp
  NetSocket.h NetSocket.cpp
  GameFinder.h GameFinder.cpp
  KeptFiles.h KeptFiles.cpp
  FileSharing.h FileSharing.cpp
  ReceivedFiles.h ReceivedFiles.cpp
  FlightNotice.h FlightNotice.cpp
  LastHost.h LastHost.cpp
  StartPlan.h StartPlan.cpp
  Dialogs.h Dialogs.cpp
  Start.h Start.cpp
)
target_link_libraries(reborn PRIVATE
  reborn::core reborn::data reborn::sim reborn::net reborn::scene reborn::audio reborn::menu reborn::ui
  reborn::render_gl reborn::render_classic reborn::render_modern reborn::render_touch
  reborn::render_ui reborn::render_map reborn::render_model reborn::editor
  reborn::platform
)
target_compile_definitions(reborn PRIVATE REBORN_VERSION="${PROJECT_VERSION}")
# Windows' icon and version resource, the numbers from the project's VERSION, and the application's manifest (build.md "The program's resources on Windows").
if(WIN32)
  target_sources(reborn PRIVATE windows/reborn.rc windows/reborn.manifest)
  set_source_files_properties(windows/reborn.rc PROPERTIES OBJECT_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/windows/reborn.ico)
  set_source_files_properties(windows/reborn.rc PROPERTIES COMPILE_DEFINITIONS
    "REBORN_VERSION_MAJOR=${PROJECT_VERSION_MAJOR};REBORN_VERSION_MINOR=${PROJECT_VERSION_MINOR};REBORN_VERSION_PATCH=${PROJECT_VERSION_PATCH}")
endif()
# Linux: GCC's own run-time libraries in the program, which then starts with an older system's too, without the parts of
# them it does not use: one asks for a newer system (build.md "Building for Linux"). The icon beside the program, for its window (platform.md "Linux").
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_link_options(reborn PRIVATE -static-libstdc++ -static-libgcc -Wl,--gc-sections)
  add_custom_command(TARGET reborn POST_BUILD VERBATIM
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/linux/icon.png $<TARGET_FILE_DIR:reborn>)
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
  # The icon: the Mac's file beside the program's resources; the iPad's and the iPhone's catalogue by Xcode's actool.
  if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    set(catalogue ${CMAKE_CURRENT_SOURCE_DIR}/ios/Assets.xcassets)
    file(GLOB_RECURSE pictures CONFIGURE_DEPENDS ${catalogue}/*)
    set(platform iphoneos)
    if(CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
      set(platform iphonesimulator)
    endif()
    add_custom_command(TARGET reborn POST_BUILD
      COMMAND xcrun actool ${catalogue} --compile $<TARGET_BUNDLE_DIR:reborn> --app-icon AppIcon
        --platform ${platform} --minimum-deployment-target ${CMAKE_OSX_DEPLOYMENT_TARGET}
        --target-device ipad --target-device iphone --errors --warnings --output-format human-readable-text
        --output-partial-info-plist ${CMAKE_CURRENT_BINARY_DIR}/icon.plist
      VERBATIM)
    set_target_properties(reborn PROPERTIES LINK_DEPENDS "${pictures}")
  else()
    target_sources(reborn PRIVATE macos/reborn.icns)
    set_source_files_properties(macos/reborn.icns PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  endif()
endif()
reborn_compile_options(reborn)
