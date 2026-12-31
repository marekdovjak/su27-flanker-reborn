// The player's aircraft's commands from the keys (.claude/docs/sim.md "The aircraft's commands").
#include "sim/Keys.h"
#include "sim/PlayerAircraft.h"
#include "sim/Sensors.h"
#include "sim/World.h"

namespace reborn::sim
{

namespace x86 = core::x86;
using core::fixed::Vector3i;
using core::fixed::Vector3s;

namespace
{
constexpr int32_t kWheelBrakeFriction = 0x800;
constexpr int32_t kChuteAboveSpeed = 0x32;     // the drag chute opens on the ground above this speed
constexpr int32_t kGearDownBelowQ = 0x708;     // the gear goes down in the air only below this pressure
constexpr int16_t kJettisonRollBelow = 0xCC;   // the stores are jettisoned only below this roll rate
constexpr int16_t kJettisonAlphaBelow = 0x38E; // and this angle of attack
constexpr uint8_t kSoundDecoys = 0xC;
constexpr int32_t kOrderReach = 480000;       // [ and ]: the enemies within 15 km
constexpr int32_t kOrderMemberReach = 800000; // the members within 25 km of it
constexpr int32_t kOrderNear = 0x1F400;       // without a guided body at aircraft, only within 4 km

// |value| of a 16-bit value, in 32 bits and back to 16 (as the original compares it: -0x8000 stays negative).
int16_t magnitude16(int16_t value)
{
    const int32_t v = value;

    return static_cast<int16_t>(v < 0 ? -v : v);
}

// The autopilot's function started (engage) or released by its key, with its lamp; not while the other's lamp is lit.
void autopilotKey(PlayerAircraft& player, uint32_t lamp, uint32_t otherLamp)
{
    if ((player.lamps & otherLamp) != 0)
    {
        return;
    }

    if ((player.lamps & lamp) != 0)
    {
        player.autopilot.active = Autopilot::kRelease;
        player.lamps &= ~lamp;
    }
    else
    {
        player.autopilot.active = Autopilot::kEngage;
        player.lamps |= lamp;
    }
}
} // namespace

void PlayerAircraft::command(World& world, uint8_t key)
{
    if ((cockpit & kCockpitEjected) != 0)
    {
        return;
    }

    const std::array<int16_t, 7>& wholeTravel = world.game.tables.switchTravel;

    switch (key)
    {
    case kKeyW: // the wheel brakes while held
        switches.on = static_cast<uint16_t>(switches.on | Switches::kWheelBrakes);
        wheelBrake = kWheelBrakeFriction;
        break;

    case kKeyW | kKeyReleased:
        switches.on = static_cast<uint16_t>(switches.on & ~Switches::kWheelBrakes);
        wheelBrake = 0;
        break;

    case kKeyP: // the drag chute, once, on the ground while rolling
        if ((cockpit & kCockpitChuteUsed) == 0 && regime == kRegimeGround && speed > kChuteAboveSpeed)
        {
            world.sounds.queue(kSoundChute);
            switches.toggle(Switches::kChute, world.clock, wholeTravel);
            cockpit = static_cast<uint16_t>(cockpit | kCockpitChuteUsed);
        }

        break;

    case kKeyA: // the autopilot holds the bank and the pitch
        autopilotKey(*this, kLampAuto, kLampAltitudeHold);
        break;

    case kKeyH: // the autopilot holds the altitude
        autopilotKey(*this, kLampAltitudeHold, kLampAuto);
        break;

    case kKeyF: // the flaps
        if ((failures & kFailHydraulics) == 0)
        {
            world.sounds.queue(kSoundFlaps);
            switches.toggle(Switches::kFlaps, world.clock, wholeTravel);
        }

        break;

    case kKeyB: // the air brake
        if ((failures & kFailHydraulics) == 0)
        {
            world.sounds.queue(kSoundAirbrake);
            switches.toggle(Switches::kAirbrake, world.clock, wholeTravel);
        }

        break;

    case kKeyL: // refuelling on the ground at rest, dumping fuel in the air, while held
        switches.on = static_cast<uint16_t>(switches.on | Switches::kRefuel);
        break;

    case kKeyL | kKeyReleased:
        switches.on = static_cast<uint16_t>(switches.on & ~Switches::kRefuel);
        break;

    case kKeyK: // the Cobra, within its limits (the flight model's)
        startCobra();
        break;

    case kKeyE: // the jammer
        if ((failures & kFailJammer) == 0)
        {
            ecm = static_cast<uint8_t>(ecm ^ kEcmByKey);
        }

        break;

    case kKeyI: // the radar
        if ((failures & kFailRadar) == 0)
        {
            fireControl.radarKey(world);
        }

        break;

    case kKeyO: // the EOS
        if ((failures & kFailEos) == 0)
        {
            fireControl.eosKey(world);
        }

        break;

    case kKeyC: // the gun before the other weapons
        fireControl.gunModeKey(world);
        break;

    case kKeyV: // the ripple
        fireControl.rippleKey();
        break;

    default:
        break;
    }

    if (regime == kRegimeGround)
    {
        return;
    }

    switch (key)
    {
    case kKeyHome: // the flight's orders: rejoin (to every follower)
        tellFollowers(world, kMessageRejoin, 0);
        return;

    case kKeyEnd: // the wingmen let go (to the first that answers)
        tellFlight(world, kMessageOrderBugout, 0);
        return;

    case kKeyInsert: // the close formation toggled (to every follower)
        tellFollowers(world, kMessageCloseFormation, 0);
        return;

    case kKeyDelete: // break off, then back on the route (to the first that answers)
        tellFlight(world, kMessageOrderRoute, 0);
        return;

    case kKeyQ: // the decoys: a pair every 0x20 steps while any are left and the dispenser works
        if ((failures & kFailDecoys) == 0 && world.clock >= static_cast<uint32_t>(decoys.nextClock) && decoys.count > 0)
        {
            decoys.count -= 1;
            decoys.nextClock = static_cast<int32_t>(world.clock + PlayerDecoys::kInterval);
            dropDecoys(world, *this);
            world.sounds.queue(kSoundDecoys);
        }

        return;

    case kKeyLeftBracket:
    case kKeyRightBracket:
        orderAttack(world, key);
        return;

    default:
        break;
    }

    if (key == kKeyG)
    {
        if ((switches.on & Switches::kGear) != 0)
        {
            if ((failures & kFailHydraulics) == 0)
            {
                switches.toggle(Switches::kGear, world.clock, wholeTravel);
                world.sounds.queue(kSoundGear);
            }

            return;
        }

        if (qScaled >= kGearDownBelowQ)
        {
            return;
        }

        switches.toggle(Switches::kGear, world.clock, wholeTravel);
        world.sounds.queue(kSoundGear);
        cockpit = static_cast<uint16_t>(cockpit | kCockpitReload);

        if (world.keys.masterMode != kMasterNavigation)
        {
            // Back to НАВ, its submode to НАВ through the landing's next mode; the fire control's stations unselected
            // and its radar's lock off.
            world.keys.masterMode = kMasterNavigation;
            navigation.mode = Navigation::kLanding;
            navigation.directorPitch = 0;
            navigation.nextMode(*this, world);
            fireControl.gearLowered();
        }
    }
}

void PlayerAircraft::orderAttack(World& world, uint8_t key)
{
    if (tailId == 0)
    {
        return;
    }

    const bool ahead = key == kKeyLeftBracket;

    // The radar searching in ДВБ ([ only) or the EOS searching: their current contact, an enemy, to the flight.
    const uint16_t sensors = fireControl.flags;

    if ((ahead && world.keys.masterMode == kMasterLongRange && fireControl.radarMode == FireControl::kRadarSearch &&
         (sensors & FireControl::kRadarSearching) != 0) ||
        (sensors & FireControl::kEosSearching) != 0)
    {
        const SimObject* const contact =
            fireControl.contacts[static_cast<size_t>(fireControl.currentContact)].object.get();

        if (contact != nullptr)
        {
            if (contact->side != side)
            {
                tellFlight(world, kMessageAttack, static_cast<int16_t>(contact->id));
            }

            return;
        }
    }

    // The nearest enemy aircraft its side's radars see within 15 km ahead or behind: first one no member has as its
    // target, then any. Each round without one: its first member that answers says no (so twice, the original's;
    // corrected, after the last).
    for (int32_t round = 0;;)
    {
        SimObject* best = nullptr;
        int32_t nearest = kOrderReach;

        for (SimObject* object = world.objects.first(); object != nullptr; object = object->next())
        {
            if ((object->flags & kObjectMoving) == 0 || !isEnemyInTheAir(*object) ||
                (round == 0 && memberTargeting(world, object->id) != nullptr))
            {
                continue;
            }

            Vector3s direction{};
            const int32_t distance = directionTo(direction, object->pose.position, pose.position);
            const int32_t along = core::fixed::dot14(pose.axes.axis[0], direction);

            if ((ahead && along < 0) || (!ahead && along > 0) || distance >= nearest)
            {
                continue;
            }

            nearest = distance;
            best = object;
        }

        ++round;

        if (best == nullptr && round < 2 && world.corrections.has(data::Correction::FlightOrders))
        {
            continue;
        }

        if (best == nullptr)
        {
            for (Aircraft* member = flightTail(world); member != nullptr && member != this; member = member->leader)
            {
                if ((member->flightFlags & kFlightJoined) != 0)
                {
                    radioSay(world, *member, kCallNo);
                    break;
                }
            }
        }
        else
        {
            // The nearest member that answers with a guided body at aircraft (each member's choice made) or near it.
            Aircraft* chosen = nullptr;
            int32_t closest = kOrderMemberReach;

            for (Aircraft* member = flightTail(world); member != nullptr && member != this; member = member->leader)
            {
                if ((member->flightFlags & kFlightJoined) == 0)
                {
                    continue;
                }

                const Vector3i apart = core::fixed::sub(member->pose.position, best->pose.position);
                const int32_t distance = core::fixed::approxLength3(apart.x, apart.y, apart.z);

                if ((member->chooseGuided(world) || distance <= kOrderNear) && distance < closest)
                {
                    closest = distance;
                    chosen = member;
                }
            }

            if (chosen != nullptr)
            {
                world.messages.send({id, chosen->id, kMessageAttack, static_cast<int16_t>(best->id)});
                return;
            }
        }

        if (round >= 2)
        {
            return;
        }
    }
}

void PlayerAircraft::storesKey(World& world)
{
    const data::SimTables& tables = world.game.tables;

    if (regime == kRegimeGround)
    {
        if (speed != 0 || (cockpit & kCockpitReload) == 0)
        {
            return;
        }

        // Reloaded: the stations from the group's record (its weapon types were checked when it was placed), the mass
        // and the stores' drag of the layout's stations (the original's onto the drag there), the decoys filled.
        stations.load(groupExtra, tables);
        changed |= kStateStations;
        world.sendStatesNow = true;
        massFine = x86::add(engines.fuel, tables.flight.emptyMass);

        if (world.corrections.has(data::Correction::ReloadDrag))
        {
            aero.storesDrag = 0;
        }

        const size_t count = static_cast<size_t>(tables.aircraftTypes[typeIndex].stationCount);

        for (size_t i = 0; i < count && i < Stations::kCount; ++i)
        {
            const Station& s = stations.station[i];

            if (s.weapon >= 0)
            {
                const data::WeaponTypeData& weapon = tables.weaponTypes[static_cast<size_t>(s.weapon)];
                const int32_t stores = static_cast<uint16_t>(s.count);

                massFine = x86::add(massFine, x86::shl(x86::mul(weapon.mass, stores), 10));
                aero.storesDrag = x86::add(aero.storesDrag, x86::mul(int32_t{weapon.drag}, stores));
            }
        }

        decoys.fill(PlayerDecoys::kFull);
        mass = x86::sar(massFine, 12);
        cockpit = static_cast<uint16_t>(cockpit & ~kCockpitReload);
        emptyMassRatio =
            x86::idiv(x86::Dividend<int32_t>{x86::shl(
                          static_cast<int32_t>(static_cast<uint32_t>(tables.flight.emptyMass) & 0xFFFFF000u), 2)},
                      mass)
                .quotient;

        return;
    }

    if (magnitude16(rates.x) < kJettisonRollBelow && magnitude16(alpha) < kJettisonAlphaBelow)
    {
        int16_t rounds = 0;
        const uint32_t gone = stations.jettison(world, *this, rounds);

        cockpit = static_cast<uint16_t>(cockpit | kCockpitReload);
        fireControl.storesJettisoned(gone, rounds);
    }
}

void PlayerAircraft::releaseStore(const data::WeaponTypeData& weapon)
{
    massFine = x86::sub(massFine, x86::shl(weapon.mass, 10));
    mass = x86::sar(massFine, 12);
    aero.storesDrag = x86::sub(aero.storesDrag, int32_t{weapon.drag});
}

void PlayerAircraft::eject(World& world)
{
    if ((cockpit & kCockpitEjected) != 0)
    {
        return;
    }

    cockpit = static_cast<uint16_t>((cockpit | kCockpitEjected) & ~kCockpitMessages);
    world.radio.timer = 0;

    const int16_t throttle = world.input.throttle;

    world.input.clear();
    world.input.throttle = throttle;
    flightFlags = static_cast<uint16_t>(flightFlags | kFlightPilotOut);
    pilotOutToSend = true;
    ejectSeat(world, *this);
    tellWingman(world, kMessageTakeTheLead, 0);
    world.flightEnd = kFlightEjected;
    ++ejections;
}

} // namespace reborn::sim
