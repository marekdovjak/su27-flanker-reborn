reborn_add_library(sim
  DEPENDS core data
  SOURCES Ground.h Ground.cpp
    SimObject.h ObjectList.h ObjectList.cpp Events.h Events.cpp GameData.h GameData.cpp
    MapCells.h MapCells.cpp GroundObjects.h GroundObjects.cpp
    UnitFire.h UnitChannel.cpp UnitMount.cpp GroundUnitSteps.cpp
    Airfields.h Airfields.cpp Stations.h Stations.cpp FlightGroup.h FlightGroup.cpp
    Atmosphere.h Atmosphere.cpp Engines.h Engines.cpp Controls.h Controls.cpp
    Aircraft.h Aircraft.cpp NetworkGame.h RemoteAircraft.h RemoteAircraft.cpp Collision.h Collision.cpp
    AiAircraft.h AiAircraft.cpp AiAttack.cpp AiCombat.cpp AiDefence.cpp AiFlight.cpp AiMessages.cpp AiModes.cpp
    AiPursuit.cpp AiWeapons.cpp
    Trail.h Trail.cpp MovingObject.h MovingObject.cpp Effect.h Effect.cpp
    DebriefingLog.h DebriefingLog.cpp SmokePlume.h SmokePlume.cpp EjectionSeat.h EjectionSeat.cpp Hits.h Hits.cpp
    Weapon.h Weapon.cpp Shell.h Shell.cpp DropBody.h DropBody.cpp GuidedBody.h GuidedBody.cpp
    TerrainAhead.h TerrainAhead.cpp WeaponStore.h WeaponStore.cpp
    Navigation.h Navigation.cpp
    ObjectHold.h FireControl.h FireControl.cpp FireControlRadar.cpp FireControlAim.cpp
    BombFall.h BombFall.cpp GroundRay.h GroundRay.cpp GunLead.h GunLead.cpp SeekerPick.h SeekerPick.cpp
    PlayerAircraft.h PlayerAircraft.cpp PlayerStep.cpp PlayerRegimes.cpp PlayerCommand.cpp PlayerMessages.cpp
    SideContacts.h SideContacts.cpp Sensors.h Sensors.cpp Radio.h Radio.cpp
    RadarScreenContacts.h RadarScreenContacts.cpp
    Input.h Input.cpp Joystick.h Joystick.cpp Keys.h Keys.cpp TrackPlayer.h TrackPlayer.cpp Rates.h SoundRequests.h FrameClock.h FrameClock.cpp TimeOfDay.h TimeOfDay.cpp World.h World.cpp
    TraceRecorder.h TraceRecorder.cpp HeadlessFlight.h HeadlessFlight.cpp
)
