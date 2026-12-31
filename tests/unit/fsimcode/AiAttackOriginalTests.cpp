// An AI aircraft's attacks on the ground against the original's own routines, run from the player's FSIM.LBB (Windows
// x86, with REBORN_GAME_DIR; without it the cases say so and pass; .claude/docs/ai.md "The attacks on the ground",
// "What verifies the attacks on the ground"): a ground target's claim, its end and its event, the weapon chosen at an
// attack's waypoint, the runs (modes 5 and 6), the rockets (mode 7), the weapons at the ground, an attack on an object
// on the ground, a target dropped, the pursuit at the ground, the messages about the ground and a missile evaded in an
// attack. The small sky of AiOriginalSky.h with ground objects near its waypoint, in both layouts; this code's search
// for the nearest one answers the original's (by the original's claims at that moment), its events are recorded, its
// releases make their weapons through the original's own code up to their constructions.
#include "unit/fsimcode/AiOriginalSky.h"

using namespace reborn::test::aisky;

namespace
{
// The routines (thiscall).
constexpr uint32_t kClaim = 0x4175C0;        // a ground object's (attacker*)
constexpr uint32_t kReleaseClaim = 0x4176D0; // a ground object's (hold, 16 bits)
constexpr uint32_t kClaimRun = 0x417550;     // a claim's event's ()
constexpr uint32_t kSetWaypoint = 0x433520;  // (kind)
constexpr uint32_t kModeAttack = 0x40FA20;   // ()
constexpr uint32_t kModeRockets = 0x410740;  // ()
constexpr uint32_t kLaunchAtGround = 0x4563E0;
constexpr uint32_t kFireRockets = 0x4565A0;
constexpr uint32_t kAttackGround = 0x439BE0; // (weapon*, object*)
constexpr uint32_t kDropTarget = 0x439CD0;   // (hold, 16 bits)
constexpr uint32_t kEngage = 0x436BE0;       // (object*)

constexpr uint32_t kGroundCalls = 20000;

// The weapon types by what the attacks do with them.
struct Weapons
{
    std::vector<int32_t> drops;   // drop bodies (bit 0x200, but rockets)
    std::vector<int32_t> rockets; // 0x3xx
    std::vector<int32_t> guided;  // 0x4xx
    std::vector<int32_t> atRadars;
    std::vector<int32_t> special; // the KAB, the BetAB, the decoying one
};

const Weapons& weapons()
{
    static const Weapons w = []
    {
        Weapons out;
        const auto& types = original().game.weapons.types;

        for (size_t i = 0; i < types.size(); ++i)
        {
            if (!types[i].present)
            {
                continue;
            }

            const uint32_t kind = types[i].kind;
            const auto slot = static_cast<int32_t>(i);

            if ((kind & 0xFF00u) == 0x300)
            {
                out.rockets.push_back(slot);
            }
            else if ((kind & 0x200u) != 0)
            {
                out.drops.push_back(slot);
            }
            else if ((kind & 0xFF00u) == 0x400)
            {
                out.guided.push_back(slot);

                if ((kind & 0x80u) != 0)
                {
                    out.atRadars.push_back(slot);
                }
            }

            if (kind == 0x222 || kind == 0x224 || kind == 0x489)
            {
                out.special.push_back(slot);
            }
        }

        return out;
    }();

    return w;
}

int32_t oneOf(Random& r, const std::vector<int32_t>& from)
{
    return from.empty() ? -1 : from[static_cast<size_t>(r.range(0, static_cast<int32_t>(from.size()) - 1))];
}

// A weapon for the ground: a drop body, rockets, a guided body (at radars now and then), one of the special ones.
int32_t groundWeapon(Random& r)
{
    const Weapons& w = weapons();
    const int32_t pick = r.range(0, 99);

    if (pick < 30)
    {
        return oneOf(r, w.drops);
    }

    if (pick < 50)
    {
        return oneOf(r, w.rockets);
    }

    if (pick < 75)
    {
        return oneOf(r, w.guided);
    }

    if (pick < 85)
    {
        return oneOf(r, w.atRadars);
    }

    return oneOf(r, w.special);
}

// The weapon loaded on a station of the type (and now and then on the next one too), chosen; or none chosen.
void loadWeapon(Random& r, Sky& sky, AiAircraft& a, int32_t slot)
{
    const int32_t count = sky.w.game.tables.aircraftTypes[a.typeIndex].stationCount;
    const int32_t last = std::min(count, static_cast<int32_t>(Stations::kCount)) - 1;

    if (slot < 0 || last < 1)
    {
        a.stations.selectedWeapon = -1;
        return;
    }

    const int32_t n = r.range(1, last);
    Station& s = a.stations.station[static_cast<size_t>(n)];

    s = {slot, static_cast<int16_t>(r.chance(10) ? 0 : r.range(1, 6))};

    if (n < last && r.chance(50))
    {
        a.stations.station[static_cast<size_t>(n + 1)] = {slot, static_cast<int16_t>(r.range(0, 6))};
    }

    a.stations.selectedWeapon = r.chance(95) ? slot : -1;
    a.stations.selectedStation = static_cast<int16_t>(n);
}

// The aircraft about `range` (>> 8) from the object, its nose on it, its wings level: its weapon's chance.
void aimedAt(Random& r, AiAircraft& a, const SimObject& at, int32_t range)
{
    const int32_t d = range * 0x100;
    const Vector3i offset{r.range(-d, d), r.range(d / 10, d / 3), r.range(-d, d)};

    a.pose.position = {at.pose.position.x + offset.x, at.pose.position.y + offset.y, at.pose.position.z + offset.z};
    a.poseFine.position = positionToFine(a.pose.position);

    Vector3s toward{};

    scaleTo14(core::fixed::sub(at.pose.position, a.pose.position), toward);
    normalize(toward);
    a.pose.axes.axis[0] = toward;
    a.pose.axes.axis[1] = {0, 0x4000, 0};
    orthonormalize(a.pose.axes);
    a.poseFine.axes = toFine(a.pose.axes);
    a.rates.x = static_cast<int16_t>(r.range(-0x70, 0x70));
    a.lockTime = r.range(0, 0x100);
    a.missileTime = r.chance(70) ? 0 : r.range(-1, 0x40);
}

// What the rockets' attack fires: rockets or a guided body (a drop body's would divide by its speed of 0 in the
// lead).
int32_t rocketsWeapon(Random& r)
{
    return r.chance(50) ? oneOf(r, weapons().rockets) : oneOf(r, r.chance(30) ? weapons().atRadars : weapons().guided);
}

// A weapon chosen for certain: loaded as above, else (a type of one station) at its first.
void armed(Random& r, Sky& sky, AiAircraft& a, bool rockets = false)
{
    for (int32_t i = 0; i < 8 && a.stations.selectedWeapon < 0; ++i)
    {
        loadWeapon(r, sky, a, rockets ? rocketsWeapon(r) : groundWeapon(r));
    }

    if (a.stations.selectedWeapon < 0)
    {
        const int32_t slot = rockets ? oneOf(r, weapons().rockets) : oneOf(r, weapons().drops);

        a.stations.station[1] = {slot, 3};
        a.stations.selectedWeapon = slot;
        a.stations.selectedStation = 1;
    }
}

// The scene of an attack: the waypoint at a centre over the map, ground objects round it, the first aircraft near
// it (or far), its aim at one of them or near, a weapon for the ground; its target one of the objects now and then.
void groundScene(Random& r, Sky& sky)
{
    AiAircraft& a = *sky.ai[0];

    sky.w.weaponStore = sky.o.store.get();

    const Vector3i centre{r.range(0x100000, 0x500000), 0, r.range(0x100000, 0x500000)};

    for (Waypoint& point : sky.route)
    {
        point.position = {centre.x + r.range(-40000, 40000), r.chance(80) ? r.range(0x800, 0x20000) : 400000,
                          centre.z + r.range(-40000, 40000)};
    }

    const int32_t reach = r.chance(40) ? 4000 : (r.chance(70) ? 60000 : 400000);

    a.pose.position = {centre.x + r.range(-reach, reach), r.range(0x200, 0x20000), centre.z + r.range(-reach, reach)};
    a.poseFine.position = positionToFine(a.pose.position);

    const Waypoint& point = sky.route[static_cast<size_t>(a.waypoint)];

    sky.addGround(r, static_cast<size_t>(r.range(0, static_cast<int32_t>(kGroundMost))), point.position,
                  r.chance(60) ? 20000 : 330000);

    if (!sky.grounds.empty() && r.chance(60))
    {
        const GroundObject& g =
            *sky.grounds[static_cast<size_t>(r.range(0, static_cast<int32_t>(sky.grounds.size()) - 1))];

        a.aimPoint = g.pose.position;

        if (r.chance(50))
        {
            a.aimPoint.x += r.range(-300, 300);
            a.aimPoint.z += r.range(-300, 300);
        }
    }
    else
    {
        a.aimPoint = {point.position.x + r.range(-20000, 20000), 0, point.position.z + r.range(-20000, 20000)};
    }

    a.aimPoint.y = r.chance(50) ? 0 : r.range(0, 0x20000);
    a.startHeight = r.range(0x500, 0x20000);
    a.targetDistance = r.range(0, 200000);
    a.targetFlags = r.chance(70) ? 0u : (r.chance(50) ? 0x100u : 0x200u);
    loadWeapon(r, sky, a, groundWeapon(r));

    if (!sky.grounds.empty() && r.chance(60))
    {
        a.target.set(sky.grounds[static_cast<size_t>(r.range(0, static_cast<int32_t>(sky.grounds.size()) - 1))]);
    }
    else
    {
        a.target.set(nullptr);
    }
}

GroundObject* anyGround(Random& r, Sky& sky)
{
    return sky.grounds.empty()
               ? nullptr
               : sky.grounds[static_cast<size_t>(r.range(0, static_cast<int32_t>(sky.grounds.size()) - 1))];
}

void groundsAround(Random& r, Sky& sky)
{
    sky.addGround(r, static_cast<size_t>(r.range(1, static_cast<int32_t>(kGroundMost))),
                  {r.range(0x100000, 0x500000), 0, r.range(0x100000, 0x500000)}, 20000);
}

void afterGround()
{
    if (available())
    {
        original().world->weaponStore = nullptr;
        original().store->reset();
    }
}

// Its velocity along its nose at its speed.
void flying(Random& r, AiAircraft& a)
{
    a.speed = r.range(0x40, 900);

    const Vector3s& nose = a.pose.axes.axis[0];

    a.velocity = {static_cast<int16_t>((nose.x * a.speed) >> 14), static_cast<int16_t>((nose.y * a.speed) >> 14),
                  static_cast<int16_t>((nose.z * a.speed) >> 14)};
}
} // namespace

TEST_CASE("original: a ground target's claim, its end and its event")
{
    GroundObject* g = nullptr;
    SimObject* attacker = nullptr;

    compareSkies(
        "GroundObject::claim", kClaim,
        [&](Random& r, Sky& sky)
        {
            groundsAround(r, sky);
            g = anyGround(r, sky);
            attacker = &sky.aircraft(sky.pick(r));
        },
        [&](Sky& sky, Arguments& a)
        {
            a.self = sky.theirsOf(g);
            a.stack[0] = sky.theirsOf(attacker);
            a.count = 1;
        },
        [&](Sky& sky)
        {
            g->claim(sky.w, *attacker);
            return 0u;
        },
        nothingAfter, false, kGroundCalls);

    int16_t hold = 0;

    compareSkies(
        "GroundObject::releaseClaim", kReleaseClaim,
        [&](Random& r, Sky& sky)
        {
            groundsAround(r, sky);
            g = anyGround(r, sky);
            hold = static_cast<int16_t>(r.chance(50) ? r.range(0, 0x400) : r.range(-0x8000, 0x7FFF));
            // Now and then the end that would be 0 or -1.
            if (r.chance(10))
            {
                hold = static_cast<int16_t>(r.range(-1, 0) - static_cast<int16_t>(sky.w.clock));
            }
        },
        [&](Sky& sky, Arguments& a)
        {
            a.self = sky.theirsOf(g);
            a.stack[0] = static_cast<uint32_t>(int32_t{hold});
            a.count = 1;
        },
        [&](Sky& sky)
        {
            g->releaseClaim(sky.w, hold);
            return 0u;
        },
        nothingAfter, false, kGroundCalls);

    // The event: its attacker one of the aircraft (in the world or not), the object a target or not.
    TargetClaim* event = nullptr;
    std::array<uint32_t, 8> theirEvent{};
    std::array<uint32_t, 3> ended{};

    compareSkies(
        "TargetClaim::run", kClaimRun,
        [&](Random& r, Sky& sky)
        {
            groundsAround(r, sky);
            g = anyGround(r, sky);
            attacker = &sky.aircraft(sky.pick(r));
            if (r.chance(30))
            {
                attacker->flags &= ~uint32_t{kObjectAlive};
            }
            if (r.chance(30))
            {
                g->flags &= ~uint32_t{kObjectTarget};
            }
            if (r.chance(30))
            {
                g->claimEnd = static_cast<int16_t>(static_cast<int32_t>(sky.w.clock) + r.range(-0x80, 0x80));
            }
            else if (r.chance(30))
            {
                g->claimEnd = -1;
            }
            event = sky.w.newTargetClaim();
            event->attacker.set(attacker);
            event->target.set(g);
        },
        [&](Sky& sky, Arguments& a)
        {
            theirEvent = {sky.o.mapped(kTargetClaimVtable), 0, 0, sky.theirsOf(attacker), sky.theirsOf(g), 0, 0, 0};
            a.self = address(theirEvent.data());
        },
        [&](Sky& sky)
        {
            const uint32_t next = event->run(sky.w);
            ++ended[next == 0 ? 0 : (next == TargetClaim::kPeriod ? 1 : 2)];
            return next;
        },
        [&](Sky& sky, Comparison& c, uint64_t call)
        {
            c.same(sky.theirsOf(event->attacker.get()), theirEvent[3], "the event's attacker", call);
            c.same(sky.theirsOf(event->target.get()), theirEvent[4], "the event's target", call);
        },
        true, kGroundCalls);

    if (available())
    {
        MESSAGE("the claims' events: ended " << ended[0] << ", open " << ended[1] << ", to their end " << ended[2]);
        CHECK(ended[0] > 1000);
        CHECK(ended[1] > 1000);
        CHECK(ended[2] > 1000);
    }
}

TEST_CASE("original: the weapon chosen at an attack's waypoint")
{
    static constexpr std::array<int32_t, 8> kKinds{3, 4, 5, 6, 3, 4, 5, 6};
    int32_t kind = 0;
    std::array<uint32_t, 2> chosen{};

    compareSkies(
        "setWaypoint", kSetWaypoint,
        [&](Random& r, Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            kind = r.chance(90) ? kKinds[static_cast<size_t>(r.range(0, 7))] : r.range(0, 0xF);
            if (kind == 0xD && a.leader == nullptr)
            {
                kind = 0; // (the formation's on the ground reads its leader's switches: both would read through none)
            }
            // The weapons the points ask for, now and then on the stations.
            static constexpr std::array<int32_t, 4> kAsked{0x11, 0xA, 0xC, 0x16};
            loadWeapon(r, sky, a, r.chance(60) ? kAsked[static_cast<size_t>(r.range(0, 3))] : groundWeapon(r));
            if (r.chance(50))
            {
                loadWeapon(r, sky, a, kAsked[static_cast<size_t>(r.range(0, 3))]);
            }
        },
        [&](Sky&, Arguments& a)
        {
            a.stack[0] = static_cast<uint32_t>(kind);
            a.count = 1;
        },
        [&](Sky& sky)
        {
            sky.ai[0]->setWaypoint(sky.w, kind);
            ++chosen[sky.ai[0]->stations.selectedWeapon >= 0 ? 1 : 0];
            return 0u;
        },
        nothingAfter, false, kGroundCalls);

    if (available())
    {
        MESSAGE("a weapon chosen " << chosen[1] << ", none " << chosen[0]);
        CHECK(chosen[1] > 1000);
    }
}

TEST_CASE("original: an AI aircraft's attack run")
{
    size_t climbsDone = 0;
    size_t scattered = 0;

    compareSkies(
        "modeAttack", kModeAttack,
        [&](Random& r, Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            groundScene(r, sky);
            a.mode = r.chance(50) ? kAiAttack : kAiAttackMissile;
            a.phase = r.range(1, 9);
            a.searchIn = r.chance(70) ? r.range(-2, 1) : r.range(2, 0x80);
            a.manoeuvreTime = r.chance(50) ? r.range(-2, 1) : r.range(-0x40, 0x80);
            a.lockTime = r.chance(30) ? r.range(0, 4) : r.range(0, 0x80);
            a.missileTime = r.chance(50) ? 0 : r.range(0, 0x100);
            a.shots = r.chance(30) ? 1 : r.range(0, 8);
            flying(r, a);
            a.wantedSpeed = r.range(100, 900);
            a.reactionTime = r.range(0x10, 0x80);
            if (r.chance(20))
            {
                a.aiFlags |= kAiAltitudeLocked;
            }
            if (r.chance(30))
            {
                a.switches.on = static_cast<uint16_t>(a.switches.on | Switches::kPart6);
            }
            // Past the search it has its weapon (the original reads through none), and the guided body's release
            // measures its target: one there.
            if (a.phase >= 3)
            {
                armed(r, sky, a);
            }
            if (a.phase == 4 && r.chance(50))
            {
                // At the climb's end (rolled out level at the attack's height): the drop bodies' scatter above FM11.
                a.turnStep = 4;
                a.pose.axes = identityAxes();
                turnHeading(sky.w.game.trigTables(), a.pose.axes, static_cast<int16_t>(r.range(-0x8000, 0x7FFF)));
                a.poseFine.axes = toFine(a.pose.axes);
                a.pose.position.y = a.startHeight + r.range(-0x100, 0x100);
                a.poseFine.position = positionToFine(a.pose.position);
                a.rates.z = 0;
                a.wantedRates.z = 0;
                if (r.chance(60))
                {
                    loadWeapon(r, sky, a, oneOf(r, weapons().drops));
                    armed(r, sky, a);
                }
                ++climbsDone;
            }
            if (a.phase == 8 && a.target.get() == nullptr)
            {
                if (sky.grounds.empty())
                {
                    groundsAround(r, sky);
                }
                a.target.set(sky.grounds[0]);
            }
            if (a.phase == 8 && r.chance(50))
            {
                // A guided body's release from where it reaches.
                const data::WeaponType& type = sky.w.game.weapons.types[static_cast<size_t>(a.stations.selectedWeapon)];
                aimedAt(r, a, *a.target.get(), r.range(0xFA, std::max<int32_t>(type.range(), 0x100)));
                a.lockTime = r.range(0, 0x100);
            }
        },
        [](Sky&, Arguments&) {},
        [&](Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            const int32_t phase = a.phase;
            const Vector3i aim = a.aimPoint;
            const uint32_t result = static_cast<uint32_t>(a.modeAttack(sky.w));
            scattered += phase == 4 && a.phase == 5 && (aim.x != a.aimPoint.x || aim.z != a.aimPoint.z) ? 1u : 0u;
            return result;
        },
        nothingAfter, true, 4 * kGroundCalls);

    afterGround();
    MESSAGE("attack run: " << climbsDone << " at the climb's end, " << scattered << " drop bodies' aims scattered");
    CHECK(scattered > 1000);
}

TEST_CASE("original: an AI aircraft's rockets")
{
    compareSkies(
        "modeRockets", kModeRockets,
        [](Random& r, Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            groundScene(r, sky);
            a.stations.station = {};
            loadWeapon(r, sky, a, rocketsWeapon(r));
            a.mode = kAiRockets;
            a.phase = r.range(1, 6);
            a.searchIn = r.chance(70) ? r.range(-2, 1) : r.range(2, 0x80);
            a.manoeuvreTime = r.chance(50) ? r.range(-2, 1) : r.range(-0x40, 0x40);
            a.lockTime = r.chance(30) ? r.range(0, 4) : r.range(0, 0x80);
            a.missileTime = r.chance(40) ? 0 : (r.chance(50) ? r.range(-1, 2) : r.range(0, 0x100));
            a.shots = r.range(0, 4);
            flying(r, a);
            a.reactionTime = r.range(0x10, 0x80);
            gunAtFirstStation(r, a);
            // In phase 4 it fires what phase 3 chose (the original reads through none), at its target now and then
            // from where its weapon reaches.
            if (a.phase == 4)
            {
                armed(r, sky, a, true);
                if (a.target.get() != nullptr && r.chance(70))
                {
                    const data::WeaponType& type =
                        sky.w.game.weapons.types[static_cast<size_t>(a.stations.selectedWeapon)];
                    const bool guided = (type.kind & 0x400u) != 0;
                    const int32_t low = guided ? 0xFA : std::min<int32_t>(type.nearRange(), type.farRange());
                    const int32_t high = guided ? std::max<int32_t>(type.range(), 0x100)
                                                : std::max<int32_t>(type.nearRange(), type.farRange());
                    aimedAt(r, a, *a.target.get(), r.range(low, std::max(low, high)));
                }
            }
            // Without a target only the climb-out and the level-off are flown (the original reads through none; a
            // fault in it here would not come back).
            if (a.target.get() == nullptr && a.manoeuvre != kManoeuvreClimbOut)
            {
                a.manoeuvre = r.chance(50) ? kManoeuvreLevelOff : 0;
            }
        },
        [](Sky&, Arguments&) {}, [](Sky& sky) { return static_cast<uint32_t>(sky.ai[0]->modeRockets(sky.w)); },
        nothingAfter, true, 4 * kGroundCalls);

    afterGround();
}

TEST_CASE("original: an AI aircraft's weapons at the ground")
{
    const auto prepare = [](Random& r, Sky& sky)
    {
        AiAircraft& a = *sky.ai[0];

        groundScene(r, sky);
        gunAtFirstStation(r, a);

        if (a.target.get() == nullptr)
        {
            groundsAround(r, sky);
            a.target.set(sky.grounds.back());
        }

        if (a.stations.selectedWeapon < 0)
        {
            loadWeapon(r, sky, a, groundWeapon(r));
            a.stations.selectedWeapon = a.stations.station[static_cast<size_t>(a.stations.selectedStation)].weapon;
        }

        a.mode = r.chance(50) ? kAiRockets : r.range(kAiAttack, kAiAntiRadar);
        a.targetRange = r.chance(70) ? r.range(0, 0x1000) : r.range(0, 0x8000);
        a.targetCos = r.chance(70) ? r.range(0x3800, 0x4000) : r.range(-0x4000, 0x4000);
        a.lockTime = r.chance(50) ? r.range(0, 0x100) : r.range(0, 4);
        a.missileTime = r.chance(50) ? 0 : r.range(-1, 0x100);
        a.rates.x = static_cast<int16_t>(r.chance(80) ? r.range(-0x80, 0x80) : r.range(-0x8000, 0x7FFF));
        a.decoyIn = r.chance(50) ? 0 : r.range(1, 0x40);
        a.reactionTime = r.range(0x10, 0x80);
        flying(r, a);
    };

    compareSkies(
        "launchAtGround", kLaunchAtGround,
        [&](Random& r, Sky& sky)
        {
            prepare(r, sky);
            AiAircraft& a = *sky.ai[0];
            const int32_t slot = r.chance(25) ? oneOf(r, weapons().atRadars) : oneOf(r, weapons().guided);
            loadWeapon(r, sky, a, slot);
            a.stations.selectedWeapon = slot;
        },
        [](Sky&, Arguments&) {},
        [](Sky& sky)
        {
            sky.ai[0]->launchAtGround(sky.w);
            return 0u;
        },
        nothingAfter, false, 2 * kGroundCalls);

    compareSkies(
        "fireRockets", kFireRockets,
        [&](Random& r, Sky& sky)
        {
            prepare(r, sky);
            AiAircraft& a = *sky.ai[0];
            const int32_t slot = oneOf(r, weapons().rockets);
            loadWeapon(r, sky, a, slot);
            a.stations.selectedWeapon = slot;
            const data::WeaponType& type = sky.w.game.weapons.types[static_cast<size_t>(slot)];
            if (r.chance(70))
            {
                // Between its two ranges, nearly ahead.
                a.targetRange = r.range(std::min<int32_t>(type.nearRange(), type.farRange()),
                                        std::max<int32_t>(type.nearRange(), type.farRange()));
                a.targetCos = r.range(0x3FB0, 0x4000);
                a.rates.x = static_cast<int16_t>(r.range(-0x70, 0x70));
            }
        },
        [](Sky&, Arguments&) {},
        [](Sky& sky)
        {
            sky.ai[0]->fireRockets(sky.w);
            return 0u;
        },
        nothingAfter, false, 2 * kGroundCalls);

    afterGround();
}

TEST_CASE("original: an attack on an object on the ground, and a target dropped")
{
    GroundObject* g = nullptr;

    compareSkies(
        "attackGround", kAttackGround,
        [&](Random& r, Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            groundScene(r, sky);
            if (sky.grounds.empty())
            {
                groundsAround(r, sky);
            }
            g = anyGround(r, sky);
            if (r.chance(50))
            {
                loadWeapon(r, sky, a, oneOf(r, weapons().atRadars));
            }
            a.mode = r.range(kAiRoute, kAiMissileDefence);
            a.phase = r.range(1, 9);
        },
        [&](Sky& sky, Arguments& a)
        {
            a.stack = {sky.o.weapon(sky.ai[0]->stations.selectedWeapon), sky.theirsOf(g), 0};
            a.count = 2;
        },
        [&](Sky& sky)
        {
            sky.ai[0]->attackGround(sky.w, *g);
            return 0u;
        },
        nothingAfter, false, kGroundCalls);

    int16_t hold = 0;

    compareSkies(
        "dropTarget", kDropTarget,
        [&](Random& r, Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            groundScene(r, sky);
            a.mode = r.chance(60) ? r.range(kAiAttack, kAiRockets) : r.range(kAiRoute, kAiMissileDefence);
            a.phase = r.range(1, 9);
            hold = static_cast<int16_t>(r.chance(50) ? 0 : r.range(-0x100, 0x400));
            if (r.chance(30))
            {
                a.target.set(&sky.aircraft(sky.pick(r, 0)));
            }
        },
        [&](Sky&, Arguments& a)
        {
            a.stack[0] = static_cast<uint32_t>(int32_t{hold});
            a.count = 1;
        },
        [&](Sky& sky)
        {
            sky.ai[0]->dropTarget(sky.w, hold);
            return 0u;
        },
        nothingAfter, false, kGroundCalls);

    afterGround();
}

TEST_CASE("original: the AI aircraft's pursuit at an object on the ground")
{
    GroundObject* g = nullptr;

    compareSkies(
        "engage", kEngage,
        [&](Random& r, Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            groundScene(r, sky);
            if (sky.grounds.empty())
            {
                groundsAround(r, sky);
            }
            g = anyGround(r, sky);
            a.manoeuvreTime = r.chance(50) ? r.range(-2, 1) : r.range(-0x40, 0x40);
            if (r.chance(50))
            {
                // Near and low, a weapon of its own for the dive or none.
                a.pose.position = {g->pose.position.x + r.range(-30000, 30000), r.range(0, 0x3000),
                                   g->pose.position.z + r.range(-30000, 30000)};
                a.poseFine.position = positionToFine(a.pose.position);
            }
            if (r.chance(10))
            {
                a.pose.axes.axis[1] = {0, 0x4000, 0};
            }
        },
        [&](Sky& sky, Arguments& a)
        {
            a.stack[0] = sky.theirsOf(g);
            a.count = 1;
        },
        [&](Sky& sky)
        {
            sky.ai[0]->engage(sky.w, *g);
            return 0u;
        },
        nothingAfter, false, 2 * kGroundCalls);

    afterGround();
}

TEST_CASE("original: the messages an AI aircraft answers about the ground")
{
    static constexpr std::array<int16_t, 9> kKinds{0x4, 0x4, 0x5, 0x13, 0x1, 0x6, 0x8, 0x11, 0x12};
    Message message;
    std::array<uint16_t, 6> theirMessage{};

    compareSkies(
        "receive", kReceive,
        [&](Random& r, Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            groundScene(r, sky);
            if (sky.grounds.empty())
            {
                groundsAround(r, sky);
            }
            message.kind = kKinds[static_cast<size_t>(r.range(0, static_cast<int32_t>(kKinds.size()) - 1))];
            message.from = r.chance(90) ? anyGround(r, sky)->id : sky.aircraft(sky.pick(r, 0)).id;
            message.to =
                r.chance(60) ? a.id : sky.ai[static_cast<size_t>(r.range(0, static_cast<int32_t>(kAiCount) - 1))]->id;
            message.arg = static_cast<int16_t>(r.chance(50) ? sky.bodies[0].id : 0);
            a.mode = r.chance(40) ? kAiAntiRadar : r.range(kAiRoute, kAiMissileDefence);
            a.phase = r.range(1, 9);
            if (r.chance(50))
            {
                a.aiFlags |= kAiCanAttackGround;
            }
            for (size_t i = 1; i < kAiCount; ++i)
            {
                if (r.chance(50))
                {
                    loadWeapon(r, sky, *sky.ai[i], oneOf(r, weapons().atRadars));
                }
            }
            if (r.chance(50))
            {
                loadWeapon(r, sky, a, oneOf(r, weapons().atRadars));
            }
            if (message.kind == kMessageDestroyed)
            {
                // (A pilot that ejects makes a seat: its making is compared by the seat's own cases.)
                a.typeIndex = 0;
                while (a.typeIndex < 13 && (sky.w.game.tables.aircraftTypes[a.typeIndex].flags & 0x10) != 0)
                {
                    ++a.typeIndex;
                }
            }
            if (message.kind == kMessageDamaged && a.topLeader() == &sky.w.player)
            {
                message.kind = kMessageTracked; // (passed to the player it would damage this program's)
            }
        },
        [&](Sky&, Arguments& a)
        {
            theirMessage = {0,
                            0,
                            message.from,
                            message.to,
                            static_cast<uint16_t>(message.kind),
                            static_cast<uint16_t>(message.arg)};
            a.stack[0] = address(theirMessage.data());
            a.count = 1;
        },
        [&](Sky& sky)
        {
            sky.ai[0]->receive(sky.w, message);
            return 0u;
        },
        nothingAfter, false, 4 * kGroundCalls);

    afterGround();
}

TEST_CASE("original: the AI aircraft evades a missile in an attack")
{
    compareSkies(
        "evade", kEvade,
        [](Random& r, Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            groundScene(r, sky);
            a.mode = r.chance(70) ? r.range(kAiAttack, kAiRockets) : r.range(kAiRoute, kAiMissileDefence);
            a.phase = r.range(1, 9);
            if (r.chance(30))
            {
                besideTheFlight(r, sky);
            }
        },
        [](Sky& sky, Arguments& a)
        {
            a.stack[0] = sky.theirsOf(&sky.bodies[0]);
            a.count = 1;
        },
        [](Sky& sky)
        {
            sky.ai[0]->evade(sky.w, sky.bodies[0]);
            return 0u;
        },
        nothingAfter, false, 2 * kGroundCalls);

    afterGround();
}
