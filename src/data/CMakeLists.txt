reborn_add_library(data
  DEPENDS core
  SOURCES Sha256.h Sha256.cpp GameFiles.h GameFiles.cpp PeImage.h PeImage.cpp FsimTables.h FsimTables.cpp
    Crc16.h Library.h Library.cpp FileLookup.h FileLookup.cpp
    Palette.h Palette.cpp Pcx.h Pcx.cpp Picture.h Picture.cpp Font.h Font.cpp
    Trace.h Trace.cpp TraceCompare.h TraceCompare.cpp TraceKeys.h TraceKeys.cpp
    Frame.h Frame.cpp FrameCompare.h FrameCompare.cpp FrameManifest.h FrameManifest.cpp
    Mission.h Mission.cpp GameText.h GameText.cpp MissionSummary.h MissionSummary.cpp SharedFile.h SharedFile.cpp
    MissionWriter.h MissionWriter.cpp Corrections.h Corrections.cpp
    Debriefing.h Debriefing.cpp DebriefingSummary.h DebriefingSummary.cpp FlightNotes.h TrackSteps.h TrackSteps.cpp TrackWriter.h TrackWriter.cpp
    Map.h Map.cpp
    SimTables.h SimTables.cpp ObjectKinds.h ObjectKinds.cpp GroundUnitTypes.h GroundUnitTypes.cpp
    WeaponTables.h WeaponTables.cpp
    Model.h Model.cpp Symbol.h Symbol.cpp PictureTables.h PictureTables.cpp TimeOfDay.h TimeOfDay.cpp
    EditorTables.h EditorTables.cpp TechTexts.h TechTexts.cpp
    HudLayout.h HudLayout.cpp ViewTables.h ViewTables.cpp OverlayTables.h OverlayTables.cpp MapTables.h MapTables.cpp
    InstrumentTables.h InstrumentTables.cpp
    MirrorFile.h MirrorFile.cpp Settings.h Settings.cpp JoystickCalibration.h JoystickCalibration.cpp Controls.h Controls.cpp ProgramSettings.h ProgramSettings.cpp FrameTimes.h FrameTimes.cpp Png.h Png.cpp
    Sound.h Sound.cpp
)
