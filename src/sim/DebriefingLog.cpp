#include "sim/DebriefingLog.h"

#include "sim/Aircraft.h"
#include "sim/Effect.h"
#include "sim/GroundObjects.h"
#include "sim/Weapon.h"
#include "sim/World.h"

namespace reborn::sim
{

namespace
{
uint16_t groundClassOf(GroundClass unitClass)
{
    switch (unitClass)
    {
    case GroundClass::Object:
        return data::kDebriefGroundObject;
    case GroundClass::Combat:
        return data::kDebriefCombatUnit;
    case GroundClass::Launcher:
        return data::kDebriefLauncher;
    case GroundClass::LauncherRadar:
        return data::kDebriefLauncherRadar;
    case GroundClass::SearchRadar:
        return data::kDebriefSearchRadar;
    case GroundClass::TrackRadar:
        return data::kDebriefTrackRadar;
    case GroundClass::SearchTrackRadar:
        return data::kDebriefSearchTrackRadar;
    case GroundClass::EarlyWarningRadar:
        return data::kDebriefEarlyWarningRadar;
    case GroundClass::SamSite:
        return data::kDebriefSamSite;
    case GroundClass::Remote:
        return data::kDebriefRemoteUnit;
    }
    return data::kDebriefGroundObject;
}
} // namespace

void DebriefingLog::begin(World& world, const data::MissionHeadRecord& head, std::string_view title)
{
    world_ = &world;
    head_ = head;
    title_ = title;
    count_ = 0;
    lost_ = 0;
}

uint16_t DebriefingLog::classOf(const World& world, const SimObject& object)
{
    if (&object == &world.player)
    {
        return data::kDebriefPlayer;
    }
    if (const GroundObject* ground = object.groundObject())
    {
        return groundClassOf(ground->unitClass);
    }
    if (const Weapon* weapon = object.weapon())
    {
        return weapon->guidedBody() != nullptr ? data::kDebriefMissile
               : weapon->dropBody() != nullptr ? data::kDebriefBomb
                                               : data::kDebriefShell;
    }
    if (const Effect* effect = object.effect())
    {
        return effect->droppedStore ? data::kDebriefDroppedStore : data::kDebriefEffect;
    }
    if (object.trail() != nullptr)
    {
        return data::kDebriefTrail;
    }
    if (object.plume() != nullptr)
    {
        return data::kDebriefPlume;
    }
    if (object.ejectionSeat() != nullptr)
    {
        return data::kDebriefEjectionSeat;
    }
    if (object.remoteAircraft() != nullptr)
    {
        return data::kDebriefRemoteAircraft;
    }
    return (object.flags & kObjectAircraft) != 0 ? data::kDebriefAiAircraft : data::kDebriefObject;
}

void DebriefingLog::add(uint16_t what, SimObject& object, uint16_t value)
{
    if (count_ == events_.size())
    {
        ++lost_;
        return;
    }
    data::DebriefingEvent event{};
    event.clock = world_->clock;
    event.what = what;
    event.side = object.side;
    event.objectClass = classOf(*world_, object);
    event.kind = static_cast<uint16_t>(object.kind);
    event.id = (what & data::kDebriefWithId) != 0 ? object.id : uint16_t{0};
    if ((what & data::kDebriefAdded) != 0)
    {
        // Its flight's leader (itself when it leads or is alone), or who fired it. The clock it was made at: now for
        // every object but the player's aircraft, which the original makes once, before any flight, and another
        // computer's, whose state tells its own.
        const bool remote = (object.flags & kObjectRemote) != 0;
        if (Aircraft* aircraft = asAircraft(&object))
        {
            event.value = aircraft->topLeader()->id;
            event.clock = remote ? aircraft->created : event.clock;
        }
        else if (const Weapon* weapon = object.weapon())
        {
            event.value = weapon->shooterId;
            event.clock = remote ? weapon->created : event.clock;
        }
        if (&object == &world_->player)
        {
            event.clock = 0;
        }
    }
    else if ((what & (data::kDebriefDamaged | data::kDebriefDestroyed | data::kDebriefExploded)) != 0)
    {
        event.value = value;
    }
    events_[count_++] = event;
}

void DebriefingLog::added(SimObject& object)
{
    if ((object.flags & (kObjectTarget | kObjectWeapon)) != 0)
    {
        add(data::kDebriefAdded | data::kDebriefWithId, object);
    }
}

void DebriefingLog::removed(SimObject& object)
{
    if ((object.flags & kObjectTarget) != 0 && object.health > 0)
    {
        add(data::kDebriefRemoved | data::kDebriefWithId, object);
    }
}

bool DebriefingLog::write(data::TraceSink& sink) const
{
    return data::writeDebriefing(sink, head_, title_, events());
}

} // namespace reborn::sim
