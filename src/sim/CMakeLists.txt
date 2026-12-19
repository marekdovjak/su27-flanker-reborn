reborn_add_library(sim
  DEPENDS core data
  SOURCES Ground.h Ground.cpp
    SimObject.h ObjectList.h ObjectList.cpp Events.h Events.cpp GameData.h GameData.cpp
    Airfields.h Airfields.cpp Stations.h Stations.cpp FlightGroup.h FlightGroup.cpp
    PlayerAircraft.h PlayerAircraft.cpp PlayerCommand.cpp Input.h Input.cpp Keys.h Keys.cpp
    TrackPlayer.h TrackPlayer.cpp World.h World.cpp TraceRecorder.h TraceRecorder.cpp
)
