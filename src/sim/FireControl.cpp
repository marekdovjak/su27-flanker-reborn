#include "sim/FireControl.h"

#include "core/Pose.h"
#include "core/X86.h"
#include "sim/BombFall.h"
#include "sim/World.h"

#include <span>

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;
using x86::sar;

namespace
{
// The kinds of the weapons the master modes and the aim modes ask for (data.md "The weapons' and the avionics' tables":
// the category in bits 8..15, the guidance in the low byte).
constexpr uint32_t kKindGun = 0x100;
constexpr uint32_t kKindBombs = 0x220;
constexpr uint32_t kKindClusterBomb = 0x223;
constexpr uint32_t kKindRockets = 0x320;
constexpr uint32_t kKindMissiles = 0x400;
constexpr uint32_t kKindRearInfrared = 0x411;
constexpr uint32_t kKindInfrared = 0x412;
constexpr uint32_t kKindActive = 0x414;
constexpr uint32_t kKindAirMissiles = 0x410;
constexpr uint32_t kKindTvMissile = 0x425;
constexpr uint32_t kKindTvMissile2 = 0x426;
constexpr uint32_t kKindLaserMissile = 0x428;
constexpr uint32_t kKindRadarMissile = 0x467;
constexpr uint32_t kKindAntiRadar = 0x489;
constexpr uint32_t kKindAntiRadar2 = 0x48A;

constexpr uint32_t kFamilyBits = 0x7F0;        // a kind's family: without its low nibble
constexpr uint32_t kNotFamily = 0xFFFFF80F;    // a wanted kind with none of these is a family
constexpr uint32_t kCategoryBits = 0xFFFFFF00; // a kind without its guidance
constexpr uint32_t kGroundWeaponBits = 0xE0;   // the guidance of a weapon for the ground
constexpr int16_t kSeekerLimit = 0x1C7;        // the seeker is steered no higher than this
constexpr int16_t kGuidedBombSeeker = -0x1C7;  // the KAB's seeker starts looking down
constexpr int16_t kGroundCursorStart = -0x1C7; // the ground radar's cursor starts below the horizon
constexpr int16_t kFilterTv = 4;               // the kind flags the seekers of the ground weapons look for
constexpr int16_t kFilterHeat = 1;
constexpr int16_t kFilterRadar = 0x200;

constexpr std::array<uint16_t, 4> kFirstLongRange{0x413, 0x412, 0x411, 0x414};
constexpr std::array<uint16_t, 4> kFirstClose{0x412, 0x411, 0x414, 0x413};
constexpr std::array<uint16_t, 6> kFirstGround{0x320, 0x220, 0x420, 0x467, 0x480, 0x40B};

constexpr uint8_t kSoundGun = 0xA;
constexpr uint8_t kSoundLaunch = 0xB;

const data::StationLayout& layoutOf(const World& world)
{
    return world.game.weapons.stationLayouts[world.player.typeIndex];
}

// The aircraft type's stations, none past those this program keeps.
int32_t stationCount(const World& world)
{
    const int32_t count = layoutOf(world).count;

    return count < static_cast<int32_t>(Stations::kCount) ? count : static_cast<int32_t>(Stations::kCount);
}

uint32_t kindOfWeapon(const World& world, int32_t weapon)
{
    return world.game.weapons.types[static_cast<size_t>(weapon)].kind;
}

uint16_t stationBit(int32_t station)
{
    return static_cast<uint16_t>(1u << (static_cast<uint32_t>(station) & 0x1F));
}
} // namespace

void FireControl::reset(World& world)
{
    readyStations = 0;
    selectedStations = 0;
    radarOff(world);
    eosOff(world);
    groundTarget.set(nullptr);
    radarMode = kRadarCloseCombat;
    aimMode = kAimCleared;
}

void FireControl::clearContacts(World& world)
{
    currentContact = 0;
    scanClock = world.clock;
    contactCount = 0;
    canFire = 0;

    const int32_t limit = world.game.weapons.radar.contactLimit;

    for (int32_t i = 0; i < limit && i < static_cast<int32_t>(kMaxContacts); ++i)
    {
        contacts[static_cast<size_t>(i)].object.set(nullptr);
    }
}

void FireControl::radarOff(World& world)
{
    flags = static_cast<uint16_t>(flags & ~kRadarOn);
    clearContacts(world);

    if ((flags & kEosOn) == 0)
    {
        sensorsOff(world);
    }
}

void FireControl::eosOff(World& world)
{
    flags = static_cast<uint16_t>(flags & ~kEosOn);
    clearContacts(world);

    if ((flags & kRadarOn) == 0)
    {
        sensorsOff(world);
    }
}

void FireControl::sensorsOff(World& world)
{
    target.set(nullptr);

    switch (world.keys.masterMode)
    {
    case kMasterLongRange:
        radarMode = kRadarSearch;
        break;

    case kMasterCloseCombat:
        radarMode = kRadarCloseCombat;
        break;

    case kMasterHelmet:
        groundTarget.set(nullptr);
        radarMode = kRadarCloseCombat;
        setAimMode(world);
        break;

    default:
        break;
    }
}

void FireControl::enterMasterMode(World& world)
{
    flags = static_cast<uint16_t>(flags & ~kEosOn);
    radarOff(world);

    const int16_t mode = world.keys.masterMode;

    if ((flags & kGunMode) != 0)
    {
        selectKind(world, kKindGun);

        if (mode != kMasterGround)
        {
            radarMode = kRadarOff;
        }

        setAimMode(world);

        return;
    }

    switch (mode)
    {
    case kMasterLongRange:
        radarMode = kRadarSearch;
        break;

    case kMasterCloseCombat:
    case kMasterHelmet:
        radarMode = kRadarCloseCombat;
        break;

    case kMasterGround:
        if (radarMode != kRadarGroundCursor && radarMode != kRadarGroundLocked)
        {
            radarMode = kRadarGroundStart;
        }

        break;

    case kMasterBoresight:
        radarMode = kRadarOff;
        break;

    default:
        break;
    }

    selectDefault(world);
}

void FireControl::selectDefault(World& world)
{
    std::span<const uint16_t> wanted;
    constexpr std::array<uint16_t, 1> kGunFirst{kKindGun};

    if ((flags & kGunMode) != 0)
    {
        wanted = kGunFirst;
    }
    else
    {
        switch (world.keys.masterMode)
        {
        case kMasterLongRange:
            wanted = kFirstLongRange;
            break;
        case kMasterGround:
            wanted = kFirstGround;
            break;
        case kMasterCloseCombat:
        case kMasterBoresight:
        case kMasterHelmet:
            wanted = kFirstClose;
            break;
        default:
            break;
        }
    }

    for (const uint16_t kind : wanted)
    {
        if (selectKind(world, kind) != 0)
        {
            break;
        }
    }

    setAimMode(world);
}

void FireControl::setAimMode(World& world)
{
    aimMode = kAimCleared;
    targetFilter = 0;
    lastShotClock = world.clock;
    markElevation = 0;
    markAzimuth = 0;
    groundTarget.set(nullptr);
    maxRange = 0;
    seekerLimit = kSeekerLimit;
    minRange = 0;
    elevation = 0;
    azimuth = 0;
    lineOfSight = 0;
    readyStations = 0;

    const int32_t weapon = world.player.stations.selectedWeapon;

    if (selectedStations != 0 && weapon >= 0)
    {
        const uint32_t kind = kindOfWeapon(world, weapon);
        const int16_t mode = world.keys.masterMode;

        if (mode == kMasterGround)
        {
            switch (kind)
            {
            case kKindGun:
            case kKindRockets:
                readyStations = selectedStations;
                aimMode = kAimGunGround;
                break;

            case kKindBombs:
            case kBombParachute:
            case kKindClusterBomb:
                aimMode = (flags & kRadarOn) != 0 ? kAimBombsAtPoint : kAimBombs;
                readyStations = selectedStations;
                break;

            case kBombGuided:
                aimMode = kAimGuidedBomb;
                targetFilter = kFilterTv;
                elevation = kGuidedBombSeeker;
                seekerLimit = 0;
                break;

            case kKindTvMissile:
                aimMode = kAimTvMissile;
                targetFilter = kFilterTv;
                break;

            case kKindTvMissile2:
                aimMode = kAimTvMissile;
                targetFilter = kFilterHeat;
                break;

            case kKindLaserMissile:
                aimMode = kAimTvMissile;
                break;

            case kKindRadarMissile:
                aimMode = kAimRadarMissile;
                targetFilter = kFilterRadar;
                break;

            case kKindAntiRadar:
            case kKindAntiRadar2:
                aimMode = kAimAntiRadar;
                break;

            default:
                break;
            }
        }
        else if (sar(static_cast<int32_t>(kind), 8) == static_cast<int32_t>(data::WeaponCategory::Gun))
        {
            readyStations = selectedStations;
            aimMode = kAimGunAir;
        }
        else if (sar(static_cast<int32_t>(kind), 8) == static_cast<int32_t>(data::WeaponCategory::Missile))
        {
            // The missile's own seeker in ФИ0, and in ШЛЕМ with no sensor looking while the helmet works.
            const bool bySeeker = mode == kMasterBoresight || (mode == kMasterHelmet && (flags & kSearching) == 0 &&
                                                               (world.player.failures & kFailHelmet) == 0);

            if (!bySeeker)
            {
                aimMode = kAimMissile;
            }
            else if (kind == kKindRearInfrared || kind == kKindInfrared || kind == kKindActive)
            {
                aimMode = kAimSeeker;
            }
        }
    }

    seekerAxisFromAngles(world);
}

uint16_t FireControl::selectStation(World& world, int32_t n)
{
    Stations& stations = world.player.stations;

    readyStations = 0;
    selectedStations = 0;
    rounds = 0;

    const int32_t count = stationCount(world);

    if (n < 0 || n >= count || stations.station[static_cast<size_t>(n)].weapon < 0)
    {
        stations.selectedStation = 0;
        stations.selectedWeapon = -1;

        return 0;
    }

    const int32_t weapon = stations.station[static_cast<size_t>(n)].weapon;

    stations.selectedStation = static_cast<int16_t>(n);
    stations.selectedWeapon = weapon;

    for (int32_t i = 0; i < count; ++i)
    {
        const Station& s = stations.station[static_cast<size_t>(i)];

        if (s.weapon == weapon && s.count != 0)
        {
            selectedStations = static_cast<uint16_t>(selectedStations | stationBit(i));
            rounds = static_cast<int16_t>(rounds + s.count);
        }
    }

    if ((kindOfWeapon(world, weapon) & kCategoryBits) != kKindMissiles)
    {
        readyStations = selectedStations;
    }

    return selectedStations;
}

uint16_t FireControl::selectKind(World& world, uint16_t kind)
{
    Stations& stations = world.player.stations;
    const uint32_t bits = (kind & kNotFamily) == 0 ? kFamilyBits : 0xFFFFFFFFu;
    const int32_t count = stationCount(world);

    for (int32_t i = 0; i < count; ++i)
    {
        const int32_t weapon = stations.station[static_cast<size_t>(i)].weapon;

        if (weapon >= 0 && (kindOfWeapon(world, weapon) & bits) == kind && selectStation(world, i) != 0)
        {
            return selectedStations;
        }
    }

    stations.selectedWeapon = -1;
    readyStations = 0;
    selectedStations = 0;
    rounds = 0;

    return 0;
}

bool FireControl::nextStation(World& world)
{
    Stations& stations = world.player.stations;

    selectedStations = 0;
    readyStations = 0;
    stations.selectedWeapon = -1;

    const int32_t count = stationCount(world);
    bool round = false;

    for (;;)
    {
        stations.selectedStation = static_cast<int16_t>(stations.selectedStation + 1);

        if (count <= stations.selectedStation)
        {
            stations.selectedStation = 0;

            if (round)
            {
                return false;
            }

            round = true;
        }

        const int32_t n = stations.selectedStation;
        const int32_t weapon = n < 0 ? -1 : stations.station[static_cast<size_t>(n)].weapon;

        if (weapon < 0)
        {
            continue;
        }

        int32_t first = 0;

        while (first < n && stations.station[static_cast<size_t>(first)].weapon != weapon)
        {
            ++first;
        }

        if (first == n && selectStation(world, n) != 0)
        {
            return true;
        }
    }
}

void FireControl::nextWeapon(World& world)
{
    Stations& stations = world.player.stations;

    groundTarget.set(nullptr);

    if ((flags & kGunMode) != 0)
    {
        selectStation(world, 0);
        setAimMode(world);

        return;
    }

    if (nextStation(world))
    {
        const int16_t start = stations.selectedStation;
        const int16_t mode = world.keys.masterMode;

        const auto fits = [&]
        {
            const uint32_t kind = kindOfWeapon(world, stations.selectedWeapon);

            return mode == kMasterGround ? (kind & kGroundWeaponBits) != 0 : (kind & kFamilyBits) == kKindAirMissiles;
        };

        bool found = false;

        if (mode != kMasterNavigation)
        {
            // (Every round comes back to the first one found.)
            do
            {
                found = fits();
            } while (!found && nextStation(world) && stations.selectedStation != start);
        }

        if (!found)
        {
            selectStation(world, -1);
        }
    }

    setAimMode(world);
}

void FireControl::radarKey(World& world)
{
    flags = static_cast<uint16_t>(flags ^ kRadarSearching);
    radarOff(world);
}

void FireControl::eosKey(World& world)
{
    flags = static_cast<uint16_t>(flags ^ kEosSearching);
    eosOff(world);
}

void FireControl::gunModeKey(World& world)
{
    flags = static_cast<uint16_t>(flags ^ kGunMode);

    if ((flags & kSensorOn) == 0 || world.keys.masterMode == kMasterGround)
    {
        enterMasterMode(world);
    }
    else
    {
        selectDefault(world);
    }
}

void FireControl::centreCursor(World& world)
{
    if ((flags & kSensorOn) != 0)
    {
        return;
    }

    if (world.keys.masterMode == kMasterGround)
    {
        cursorX = 0;
        cursorY = kGroundCursorStart;

        return;
    }

    clearContacts(world);
    cursorX = 0;
    cursorY = 0;
}

void FireControl::limitGroundStep(int16_t masterMode)
{
    if (groundStep < 0)
    {
        groundStep = 0;
    }
    else if (groundStep > 1)
    {
        groundStep = 2;
    }

    if (masterMode == kMasterGround && groundStep == 2)
    {
        cursorX = 0;
    }
}

void FireControl::gearLowered()
{
    selectedStations = 0;
    readyStations = 0;
    flags = static_cast<uint16_t>(flags & ~kRadarOn);
}

void FireControl::storesJettisoned(uint32_t stations, int16_t gone)
{
    if ((stations & selectedStations) == 0)
    {
        return;
    }

    selectedStations = static_cast<uint16_t>(selectedStations & ~stations);
    readyStations = static_cast<uint16_t>(readyStations & ~stations);
    rounds = static_cast<int16_t>(rounds - gone);
}

void FireControl::step(World& world)
{
    PlayerAircraft& player = world.player;

    player.hudSymbols = 0;
    canFire = 0;
    radarStep(world);
    aimStep(world);

    const bool contactKey = (world.input.keys & kButtonContact) != 0;

    world.input.keys = static_cast<uint16_t>(world.input.keys & ~kButtonContact);

    if (contactKey && radarMode == kRadarCloseCombat && world.viewKeys != nullptr)
    {
        world.viewKeys->viewCommand(world, kKeyNumStar); // the padlock
    }

    trigger(world);
}

void FireControl::trigger(World& world)
{
    PlayerAircraft& player = world.player;
    const int32_t selected = player.stations.selectedWeapon;

    if ((world.input.keys & kButtonFire) == 0 || canFire == 0 || readyStations == 0 || selected < 0)
    {
        return;
    }

    const data::WeaponType& weapon = world.game.weapons.types[static_cast<size_t>(selected)];
    const int16_t waited = static_cast<int16_t>(static_cast<uint16_t>(world.clock) - weapon.fireInterval -
                                                static_cast<uint16_t>(lastShotClock));

    if (waited <= 0)
    {
        return;
    }

    lastShotClock = world.clock;

    Stations& stations = player.stations;
    const int32_t station = lowestSetBit(readyStations);

    switch (static_cast<data::WeaponCategory>(sar(static_cast<int32_t>(weapon.kind), 8)))
    {
    case data::WeaponCategory::Gun:
        world.sounds.queue(kSoundGun);
        stations.release(world, player, station, nullptr);
        rounds = static_cast<int16_t>(rounds - 2);

        if (static_cast<size_t>(station) < Stations::kCount)
        {
            Station& gun = stations.station[static_cast<size_t>(station)];

            gun.count = static_cast<int16_t>(gun.count - 1);
        }

        break;

    case data::WeaponCategory::Rocket:
        world.sounds.queue(kSoundLaunch);
        [[fallthrough]];

    case data::WeaponCategory::Bomb:
        if (weapon.kind != kBombGuided)
        {
            // The neighbours with the same weapon first: the next one, with the ripple all that follow it. (Looked for
            // past the type's last station too: the original's slip.)
            const auto same = [&](int32_t n)
            {
                return static_cast<size_t>(n) < Stations::kCount &&
                       stations.station[static_cast<size_t>(n)].weapon == selected;
            };

            const bool corrected = world.corrections.has(data::Correction::SpentStations);

            for (int32_t next = station + 1; same(next); ++next)
            {
                if (corrected && stations.station[static_cast<size_t>(next)].count == 0)
                {
                    continue; // an empty neighbour: the original counts a round off for it
                }

                dropFrom(world, next, nullptr);
                toggleSpent(world, next);

                if ((flags & kRipple) == 0)
                {
                    break;
                }
            }
        }

        dropFrom(world, station, groundTarget.get());
        break;

    case data::WeaponCategory::Missile:
        rounds = static_cast<int16_t>(rounds - 1);
        stations.launch(world, player, station, target.get() != nullptr ? target.get() : groundTarget.get());
        world.sounds.queue(kSoundLaunch);
        break;

    default:
        break;
    }

    if (rounds < 1)
    {
        selectDefault(world);
        return;
    }

    toggleSpent(world, station);
}

void FireControl::dropFrom(World& world, int32_t station, SimObject* at)
{
    rounds = static_cast<int16_t>(rounds - 1);
    world.player.stations.release(world, world.player, station, at);
}

void FireControl::toggleSpent(World& world, int32_t station)
{
    if (static_cast<size_t>(station) >= Stations::kCount)
    {
        return;
    }

    // The original turns the bits over instead of clearing them (a slip): one already clear is set again.
    const bool corrected = world.corrections.has(data::Correction::SpentStations);
    const auto without = [corrected, station](uint16_t bits)
    { return static_cast<uint16_t>(corrected ? bits & ~stationBit(station) : bits ^ stationBit(station)); };
    const Station& s = world.player.stations.station[static_cast<size_t>(station)];

    if (s.weapon < 0)
    {
        selectedStations = without(selectedStations);
    }

    if (s.count == 0)
    {
        readyStations = without(readyStations);
    }
}

} // namespace reborn::sim
