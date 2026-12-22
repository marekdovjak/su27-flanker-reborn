// The cockpit view's padlock (.claude/docs/scene.md "The padlock"): what numpad * chooses, and the look turned to it at
// each picture before the camera is placed. The fire control reads the look, so it is computed the same without a
// picture (FlightViews).
#include "core/X86.h"
#include "scene/Views.h"
#include "sim/GroundRay.h"
#include "sim/World.h"

namespace reborn::scene
{

namespace x86 = core::x86;
namespace fixed = core::fixed;
using fixed::Vector3i;
using fixed::Vector3s;

namespace
{
constexpr int32_t kAirfieldReach = 480000; // 15 km
constexpr int32_t kReach = 0x46500;        // 9 km: an aircraft's, the ground's point's, and in sight
constexpr int32_t kReachLong = 0x17700;    // 3 km more for a kind longer than ...
constexpr int16_t kLongKind = 0x460;       // ... this from its middle (35 m)
constexpr int32_t kReachMost = 0x5DC00;
constexpr int32_t kNearAhead =
    0x376C; // the cosine to the camera's middle an aircraft is chosen within (about 30 degrees)

// The look's angles: in sight, held and shown.
constexpr int32_t kSideMost = 0x1555;   // 120 degrees
constexpr int32_t kSideHeld = 0x1AAA;   // 150 degrees, from FM12 on
constexpr int32_t kLowest = -0x38E;     // 20 degrees down
constexpr int32_t kHoldAircraft = 0x50; // pictures out of sight
constexpr int32_t kHoldGround = 0x960;

// The pan's pixels of the look's angles.
constexpr int32_t kPanAcross = 0x500;
constexpr int32_t kPanUp = 0x30C;
constexpr int32_t kPanUpAngle = 0xE8F;
constexpr int32_t kPanDown = -0xF0;

int32_t mulDivInt(int32_t a, int32_t b, int32_t c)
{
    return x86::idiv(static_cast<int64_t>(x86::mul(a, b)), c).quotient;
}

int32_t approxLength(const Vector3i& v)
{
    return fixed::approxLength3(v.x, v.y, v.z);
}

int32_t within(int32_t v, int32_t low, int32_t high)
{
    return v < low ? low : v > high ? high : v;
}
} // namespace

void Views::padlockKey(sim::World& world)
{
    const sim::SimObject* subject = world.objects.find(subjectId);
    if (subject == nullptr)
    {
        return;
    }
    const sim::PlayerAircraft& player = world.player;
    const int32_t navigation = player.navigation.mode;
    const uint8_t aim = player.fireControl.aimMode;
    if (world.keys.masterMode == sim::kMasterNavigation &&
        (navigation == sim::Navigation::kReturn || navigation == sim::Navigation::kLanding))
    {
        padlockAirfield(world, *subject);
    }
    else if (world.keys.masterMode == sim::kMasterGround &&
             (aim == sim::FireControl::kAimGunGround || aim == sim::FireControl::kAimBombs ||
              aim == sim::FireControl::kAimNothing))
    {
        padlockGround(world);
    }
    else
    {
        padlockNextAircraft(world, *subject);
    }
}

void Views::padlockAirfield(const sim::World& world, const sim::SimObject& subject)
{
    const int32_t slot = world.airfields.nearest(subject.drawn.position);
    if (slot < 0)
    {
        return;
    }
    const Vector3i& at = world.airfields.slot(static_cast<size_t>(slot)).position;
    if (sim::roughDistance(at, subject.drawn.position) < kAirfieldReach)
    {
        padlock.airfield = slot;
        cockpit.state = static_cast<uint8_t>(cockpit.state | kCockpitPadlockAirfield);
    }
}

void Views::padlockGround(const sim::World& world)
{
    // The aim mark's direction from the player's drawn pose down to the ground.
    const sim::PlayerAircraft& player = world.player;
    const fixed::TrigTables trig = world.game.trigTables();
    fixed::Axes aim = player.drawn.axes;
    fixed::turnHeading(trig, aim, x86::neg(player.fireControl.markAzimuth));
    fixed::turnPitch(trig, aim, player.fireControl.markElevation);
    // The point moves even when it turns out too far: a padlock on the ground's point already on goes with it.
    if (sim::rayToGround(padlock.ground, player.drawn.position, aim.axis[0]) &&
        approxLength(fixed::sub(player.drawn.position, padlock.ground)) < kReach)
    {
        padlock.airfield = CockpitPadlock::kGroundPoint;
        cockpit.state = static_cast<uint8_t>(cockpit.state | kCockpitPadlockGround);
    }
}

void Views::padlockNextAircraft(sim::World& world, const sim::SimObject& subject)
{
    // From the one after the padlocked round the list once, so the padlocked one itself comes last.
    sim::SimObject* candidate = padlock.target.get() != nullptr ? padlock.target.get()->next() : world.objects.first();
    for (int32_t round = 0; round < 2; ++round)
    {
        for (; candidate != nullptr; candidate = candidate->next())
        {
            constexpr uint32_t kWanted = sim::kObjectAircraft | sim::kObjectTarget;
            if ((candidate->flags & kWanted) != kWanted)
            {
                continue;
            }
            const Vector3i away = fixed::sub(candidate->drawn.position, subject.drawn.position);
            const int32_t distance = approxLength(away);
            const uint32_t kind = candidate->kind;
            const bool longKind = kind < world.game.kinds.size() && world.game.kinds[kind].halfLength > kLongKind;
            if (distance >= kReachMost || distance > (longKind ? kReach + kReachLong : kReach))
            {
                continue;
            }
            Vector3s direction;
            fixed::scaleTo14(away, direction);
            fixed::normalize(direction);
            if (fixed::dot14(camera.pose.axes.axis[2], direction) > kNearAhead)
            {
                padlock.target.set(candidate);
                cockpit.state = static_cast<uint8_t>(cockpit.state | kCockpitPadlockAircraft);
                return;
            }
        }
        candidate = world.objects.first();
    }
}

void Views::padlockLetGo(sim::World& world)
{
    padlock.target.set(nullptr);
    if ((cockpit.state & kCockpitPadlockAny) != 0)
    {
        cockpitCommand(world, sim::kKeyNum5);
    }
}

void Views::padlockPicture(sim::World& world, const sim::SimObject& subject)
{
    const auto on = [this](uint8_t flag) { return (cockpit.state & flag) != 0; };
    const sim::SimObject* target = padlock.target.get();
    Vector3i at;
    if (target != nullptr && (target->flags & sim::kObjectAlive) != 0)
    {
        at = target->drawn.position;
    }
    else if (on(kCockpitPadlockAirfield | kCockpitPadlockGround))
    {
        at = padlock.airfield >= 0 ? world.airfields.slot(static_cast<size_t>(padlock.airfield)).position
                                   : padlock.ground;
    }
    else
    {
        padlockLetGo(world);
        return;
    }

    // The direction in the player's axes.
    const fixed::TrigTables trig = world.game.trigTables();
    const Vector3i away = fixed::sub(at, subject.drawn.position);
    Vector3s direction;
    fixed::scaleTo14(away, direction);
    const Vector3s local = fixed::toInner(world.player.drawn.axes, direction);
    const int32_t azimuth = fixed::arctangent(trig, local.z, local.x);
    const int32_t elevation =
        fixed::arctangent(trig, local.y, static_cast<int32_t>(fixed::length2(int32_t{local.z}, int32_t{local.x})));

    const bool padlocked = on(kCockpitPadlockAny);
    const bool fromFm12 = world.version >= data::MissionVersion::FM12;
    bool follow = false;
    if (azimuth <= kSideMost && azimuth >= -kSideMost && elevation >= kLowest && approxLength(away) <= kReach)
    {
        padlock.hold = on(kCockpitPadlockGround) ? kHoldGround : kHoldAircraft;
        if (!padlocked)
        {
            return;
        }
        follow = true;
    }
    else if (padlocked)
    {
        // Out of sight it lasts a while, counted in pictures.
        follow = fromFm12 && azimuth <= kSideHeld && azimuth >= -kSideHeld;
        if (!follow)
        {
            padlock.hold = x86::sub(padlock.hold, 1);
            if (padlock.hold <= 0)
            {
                padlockLetGo(world);
                return;
            }
            follow = fromFm12;
        }
    }
    if (!follow)
    {
        // Below FM12 the look stays while the padlock lasts; the ground's point's goes straight ahead.
        if (on(kCockpitPadlockGround))
        {
            cockpit.lookX = 0;
            cockpit.lookY = 0;
            cockpitCommand(world, kCommandEnter);
        }
        return;
    }

    int16_t lookAzimuth = static_cast<int16_t>(azimuth);
    int16_t lookElevation = static_cast<int16_t>(elevation);
    if (fromFm12)
    {
        lookAzimuth = static_cast<int16_t>(within(lookAzimuth, -kSideMost, kSideMost));
        lookElevation = static_cast<int16_t>(lookElevation < kLowest ? kLowest : int32_t{lookElevation});
    }
    world.input.lookAzimuth = lookAzimuth;
    world.input.lookElevation = lookElevation;

    // The pan, evened as bits without a sign: a pan to the left or down never equals its own, so it is set again at
    // every picture (the original's slip; the same pan comes out).
    const int32_t x = within(mulDivInt(azimuth, kPanAcross, kSideMost), -kPanAcross, kPanAcross) & 0xFFFC;
    const int32_t y = within(mulDivInt(elevation, kPanUp, kPanUpAngle), kPanDown, kPanUp) & 0xFFFE;
    if (x == cockpit.lookX && y == cockpit.lookY)
    {
        return;
    }
    cockpit.lookX = static_cast<int16_t>(x);
    cockpit.lookY = static_cast<int16_t>(y);
    cockpitCommand(world, kCommandEnter);
}

} // namespace reborn::scene
