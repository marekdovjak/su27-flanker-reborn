#include "sim/DebriefingLog.h"

#include "sim/Aircraft.h"
#include "sim/Effect.h"
#include "sim/GroundObjects.h"
#include "sim/GuidedBody.h"
#include "sim/PlayerAircraft.h"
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

    if (notes_ != nullptr)
    {
        notes_->clear();
        notes_->start = head.clock;
        notes_->end = head.clock;
    }

    begun_ = false;
    onGround_ = false;
    changing_ = false;
    changedAt_ = 0;
    ejections_ = 0;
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

    if (notes_ == nullptr)
    {
        return;
    }

    if ((what & data::kDebriefHitAround) != 0)
    {
        data::FlightNotes::keep(notes_->groundHits, notes_->groundHitCount,
                                {object.id, object.pose.position.x, object.pose.position.z});
    }
    else if (const Weapon* weapon = object.weapon(); (what & data::kDebriefAdded) != 0 && weapon != nullptr)
    {
        if (const GuidedBody* body = weapon->guidedBody(); body != nullptr && body->target.get() != nullptr)
        {
            const SimObject& target = *body->target.get();

            data::FlightNotes::keep(notes_->aims, notes_->aimCount,
                                    {object.id, target.id, static_cast<uint16_t>(target.kind), target.side});
        }
    }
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

void DebriefingLog::marked(const SimObject& object)
{
    if (notes_ == nullptr)
    {
        return;
    }

    for (size_t i = 0; i < notes_->markCount; ++i)
    {
        if (notes_->marks[i].id == object.id)
        {
            return;
        }
    }

    data::FlightNotes::keep(notes_->marks, notes_->markCount, {object.id, object.side});
}

void DebriefingLog::noteMoment(uint32_t clock, data::FlightNotes::Happened what)
{
    data::FlightNotes::keep(notes_->moments, notes_->momentCount, {clock, what});
}

void DebriefingLog::noteNames()
{
    for (SimObject* object = world_->objects.first(); object != nullptr; object = object->next())
    {
        const Aircraft* aircraft = (object->flags & kObjectRemote) != 0 ? asAircraft(object) : nullptr;

        if (aircraft == nullptr || aircraft->nameText().empty() || !notes_->nameOf(object->id).empty())
        {
            continue;
        }

        data::FlightNotes::Name name;

        name.id = object->id;

        for (const char letter : aircraft->nameText())
        {
            if (name.length < name.letters.size())
            {
                name.letters[name.length++] = letter;
            }
        }

        data::FlightNotes::keep(notes_->names, notes_->nameCount, name);
    }
}

void DebriefingLog::stepDone()
{
    if (notes_ == nullptr)
    {
        return;
    }

    const PlayerAircraft& player = world_->player;
    const uint32_t clock = world_->clock;

    if (player.ejections != ejections_)
    {
        ejections_ = player.ejections;
        noteMoment(clock, data::FlightNotes::Happened::Ejected);
    }

    if ((clock & 15) == 0 && world_->networkOn())
    {
        noteNames();
    }

    if (player.health <= 0 || player.ejections != 0)
    {
        changing_ = false;
        return;
    }

    if (!world_->playerPlaced)
    {
        return; // its flight is still to come: the regime it waits with is no standing on the ground
    }

    const bool ground = player.regime == PlayerAircraft::kRegimeGround;

    if (!begun_)
    {
        begun_ = true;
        onGround_ = ground;
    }

    if (ground == onGround_)
    {
        changing_ = false;
    }
    else if (!changing_)
    {
        changing_ = true;
        changedAt_ = clock;
    }
    else if (clock - changedAt_ >= kStays)
    {
        changing_ = false;
        onGround_ = ground;
        noteMoment(changedAt_, ground ? data::FlightNotes::Happened::Landed : data::FlightNotes::Happened::TookOff);
    }
}

void DebriefingLog::flightOver()
{
    if (notes_ == nullptr)
    {
        return;
    }

    const PlayerAircraft& player = world_->player;

    notes_->end = world_->clock;

    if (world_->networkOn())
    {
        noteNames();
    }

    if (player.health <= 0)
    {
        notes_->player = data::FlightNotes::Player::Lost;
        return;
    }

    // A change too young to be told counts now: the flight was left with it.
    if (changing_)
    {
        onGround_ = !onGround_;
        noteMoment(changedAt_, onGround_ ? data::FlightNotes::Happened::Landed : data::FlightNotes::Happened::TookOff);
        changing_ = false;
    }

    notes_->player = begun_ && onGround_ ? data::FlightNotes::Player::OnTheGround : data::FlightNotes::Player::InTheAir;
}

bool DebriefingLog::write(data::TraceSink& sink) const
{
    return data::writeDebriefing(sink, head_, title_, events());
}

} // namespace reborn::sim
