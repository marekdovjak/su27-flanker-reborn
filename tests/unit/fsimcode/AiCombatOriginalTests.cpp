// What an AI aircraft decides in the air against the original's own routines, run from the player's FSIM.LBB (Windows
// x86, with REBORN_GAME_DIR; without it the cases say so and pass; .claude/docs/ai.md "An AI aircraft's target and
// weapons", "An AI aircraft's modes that fight"): its target, its radar's lock and launch, its gun, the stations'
// choice, a member of the flight free again, the messages it answers, the air combat's step, a missile evaded and the
// defence against it. A small sky of five AI aircraft in flights of both sides, the player and two missiles, the same
// in the original's layout and in this code's; every field of every aircraft, its stations and the objects it refers
// to, the messages sent, the launches, the shells and the random generator compared after each call.
#include "unit/fsimcode/AiOriginalSky.h"

using namespace reborn::test::aisky;

TEST_CASE("original: the AI aircraft's target found, its own and an attacker's")
{
    static constexpr std::array<int32_t, 7> kWhys{0, 1, 6, 8, 0xE, 0x11, 0x12};
    int32_t why = 0;
    SimObject* attacker = nullptr;
    std::array<uint32_t, 2> found{};

    compareSkies(
        "findTarget", kFindTarget,
        [&](Random& r, Sky& sky)
        {
            why = kWhys[static_cast<size_t>(r.range(0, static_cast<int32_t>(kWhys.size()) - 1))];
            attacker = r.chance(50) ? nullptr : &sky.aircraft(sky.pick(r, 0));
        },
        [&](Sky& sky, Arguments& a)
        {
            a.stack = {sky.theirsOf(attacker), static_cast<uint32_t>(why)};
            a.count = 2;
        },
        [&](Sky& sky)
        {
            const uint32_t result = sky.theirsOf(sky.ai[0]->findTarget(sky.w, attacker, why));
            ++found[result != 0 ? 1 : 0];
            return result;
        },
        nothingAfter);

    if (available())
    {
        MESSAGE("found " << found[1] << ", none " << found[0]);
        CHECK(found[0] > 1000);
        CHECK(found[1] > 1000);
    }
}

TEST_CASE("original: the AI aircraft's radar: the lock and the launch")
{
    compareSkies(
        "lockAndLaunch", kLockAndLaunch,
        [](Random& r, Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            a.target.set(&sky.aircraft(sky.pick(r, 0)));
            if (a.stations.selectedWeapon < 0)
            {
                a.stations.selectedWeapon = sky.o.guided.front();
            }
        },
        [](Sky&, Arguments&) {},
        [](Sky& sky)
        {
            sky.ai[0]->lockAndLaunch(sky.w);
            return 0u;
        },
        nothingAfter, false, 3 * kCalls);
}

TEST_CASE("original: the AI aircraft's gun")
{
    size_t shots = 0;

    compareSkies(
        "fireGun", kFireGun,
        [](Random& r, Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            sky.w.weaponStore = sky.o.store.get();
            a.target.set(&sky.aircraft(sky.pick(r, 0)));
            gunAtFirstStation(r, a);
        },
        [](Sky&, Arguments&) {},
        [](Sky& sky)
        {
            sky.ai[0]->fireGun(sky.w);
            return 0u;
        },
        [&](Sky& sky, Comparison& c, uint64_t call)
        {
            // The shell as this code makes it of the original's arguments (its making is compared by itself).
            const std::vector<AimedShell>& theirs = told().shells;
            SimObject* const head = sky.w.objects.first();
            Shell* const shell = head != nullptr && head->weapon() != nullptr ? static_cast<Shell*>(head) : nullptr;
            c.same(shell != nullptr, !theirs.empty(), "a shell", call);
            if (shell != nullptr && !theirs.empty())
            {
                ++shots;
                const AimedShell& t = theirs.front();
                const AiAircraft& a = *sky.ai[0];
                c.same(sky.o.weapon(a.stations.station[0].weapon), t.weapon, "the shell's weapon", call);
                c.same(address(sky.theirs(0)), t.shooter, "the shell's shooter", call);
                Shell expected;
                expected.makeAimed(sky.w, t.along, t.muzzle, static_cast<uint8_t>(a.stations.station[0].weapon), &a,
                                   t.steps);
                c.same(shell->velocity.x, expected.velocity.x, "the shell's velocity", call);
                c.same(shell->velocity.y, expected.velocity.y, "the shell's velocity", call);
                c.same(shell->velocity.z, expected.velocity.z, "the shell's velocity", call);
                c.same(shell->pose.position.x, expected.pose.position.x, "the shell's place", call);
                c.same(shell->pose.position.y, expected.pose.position.y, "the shell's place", call);
                c.same(shell->pose.position.z, expected.pose.position.z, "the shell's place", call);
                c.same(shell->lifetime, expected.lifetime, "the shell's steps", call);
            }
            if (shell != nullptr)
            {
                sky.w.objects.remove(*shell);
            }
        },
        false);

    if (available())
    {
        original().world->weaponStore = nullptr;
        original().store->reset();
        CHECK(shots > 1000);
    }
}

TEST_CASE("original: the weapon chosen among an aircraft's stations")
{
    uint32_t family = 0;
    int32_t weapon = -1;
    const auto count = [](Sky& sky)
    { return static_cast<size_t>(sky.w.game.tables.aircraftTypes[sky.ai[0]->typeIndex].stationCount); };

    compareSkies(
        "chooseBest", kChooseBest,
        [&](Random& r, Sky&) { family = r.chance(70) ? Stations::kFamilyAtAircraft : Stations::kFamilyAtRadars; },
        [&](Sky& sky, Arguments& a)
        {
            a.self = address(sky.theirs(0)) + at::kStations;
            a.stack[0] = family;
            a.count = 1;
        },
        [&](Sky& sky)
        {
            Stations& s = sky.ai[0]->stations;
            return s.chooseBest(family, count(sky), sky.w.game.tables) ? 1u << (s.selectedStation & 0x1F) : 0u;
        },
        nothingAfter);

    compareSkies(
        "choose", kChoose,
        [&](Random& r, Sky& sky)
        {
            const std::vector<int32_t>& from = r.chance(75) ? sky.o.guided : sky.o.others;
            weapon = r.chance(10) ? -1 : from[static_cast<size_t>(r.range(0, static_cast<int32_t>(from.size()) - 1))];
        },
        [&](Sky& sky, Arguments& a)
        {
            a.self = address(sky.theirs(0)) + at::kStations;
            a.stack[0] = sky.o.weapon(weapon);
            a.count = 1;
        },
        [&](Sky& sky)
        {
            Stations& s = sky.ai[0]->stations;
            return s.choose(weapon, count(sky), sky.w.game.tables) ? 1u << (s.selectedStation & 0x1F) : 0u;
        },
        nothingAfter);
}

TEST_CASE("original: the flight's member with a target, and a member free again")
{
    uint16_t id = 0;

    const auto idArgument = [&](Sky&, Arguments& a)
    {
        a.stack[0] = id;
        a.count = 1;
    };

    compareSkies(
        "memberTargeting", kTargeting, [&](Random& r, Sky& sky) { id = sky.aircraft(sky.pick(r)).id; }, idArgument,
        [&](Sky& sky) { return sky.theirsOf(sky.ai[0]->memberTargeting(sky.w, id)); }, nothingAfter);

    compareSkies(
        "freeWingman", kFreeWingman,
        [&](Random& r, Sky& sky)
        {
            id = sky.aircraft(sky.pick(r)).id;
            Aircraft* const wingman = sky.ai[0]->wingman(sky.w);
            if (wingman != nullptr && r.chance(70))
            {
                id = wingman->id;
            }
        },
        idArgument,
        [&](Sky& sky)
        {
            sky.ai[0]->freeWingman(sky.w, id);
            return 0u;
        },
        nothingAfter, false, 3 * kCalls);
}

TEST_CASE("original: the messages an AI aircraft answers in the air")
{
    static constexpr std::array<int16_t, 9> kKinds{0x1, 0x6, 0x7, 0x8, 0xE, 0xF, 0x11, 0x12, 0x13};
    Message message;
    std::array<uint16_t, 6> theirMessage{}; // the next in its queue, then the four

    compareSkies(
        "receive", kReceive,
        [&](Random& r, Sky& sky)
        {
            const uint16_t own = sky.ai[0]->id;
            message.kind = kKinds[static_cast<size_t>(r.range(0, static_cast<int32_t>(kKinds.size()) - 1))];
            message.from = r.chance(95) ? sky.aircraft(sky.pick(r, 0)).id : uint16_t{0x700};
            message.to = own;
            // (An attack handed on, or answered for a wingman: to one of the computer's own.)
            if (r.chance(40))
            {
                message.to = sky.ai[static_cast<size_t>(r.range(0, static_cast<int32_t>(kAiCount) - 1))]->id;
            }
            message.arg = static_cast<int16_t>(r.chance(95) ? sky.aircraft(sky.pick(r)).id : 0x700);
            sky.ai[0]->phase = 2;
            if (r.chance(30))
            {
                besideTheFlight(r, sky);
            }
            if (r.chance(50))
            {
                sky.ai[0]->target.set(&sky.aircraft(sky.pick(r, 0)));
            }
            if (message.kind == kMessageDamaged && sky.ai[0]->topLeader() == &sky.w.player)
            {
                message.kind = kMessageTracked; // (passed to the player it would damage this program's)
            }
            if (message.kind == kMessageLaunched || message.kind == kMessageDefend)
            {
                message.arg = static_cast<int16_t>(sky.bodies[static_cast<size_t>(r.range(0, 1))].id);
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
        nothingAfter, false, 5 * kCalls);
}

TEST_CASE("original: the AI aircraft's air combat")
{
    compareSkies(
        "modeAirCombat", kAirCombat,
        [](Random& r, Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            a.mode = kAiAirCombat;
            gunAtFirstStation(r, a);
            if (r.chance(30))
            {
                // In a dogfight.
                const Vector3i& beside = sky.aircraft(1).pose.position;
                a.pose.position = {beside.x + r.range(-15000, 15000), beside.y + r.range(-4000, 4000),
                                   beside.z + r.range(-15000, 15000)};
                a.poseFine.position = positionToFine(a.pose.position);
                a.target.set(&sky.aircraft(1));
            }
            else if (a.phase == 2 || a.phase == 3)
            {
                // An aircraft, a guided body (now and then a mission's target: the player's [ may give one its
                // flight), or none: the original faults there (ai.md "An AI aircraft's modes that fight"; skipped, this
                // code must not fault).
                if (r.chance(75))
                {
                    a.target.set(&sky.aircraft(sky.pick(r, 0)));
                }
                else if (r.chance(85))
                {
                    GuidedBody& body = sky.bodies[static_cast<size_t>(r.range(0, 1))];
                    body.flags |= r.chance(70) ? uint32_t{kObjectTarget} : 0u;
                    a.target.set(&body);
                }
                else
                {
                    a.target.set(nullptr);
                }
            }
            // (Without a target only the level-off is flown.)
            if (a.phase == 5)
            {
                a.manoeuvre = kManoeuvreLevelOff;
            }
        },
        [](Sky&, Arguments&) {}, [](Sky& sky) { return static_cast<uint32_t>(sky.ai[0]->modeAirCombat(sky.w)); },
        nothingAfter, true, 3 * kCalls);
}

TEST_CASE("original: the AI aircraft evades a missile")
{
    std::array<uint32_t, 2> kept{};

    compareSkies(
        "evade", kEvade,
        [](Random& r, Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            if (r.chance(30))
            {
                besideTheFlight(r, sky);
            }
            a.mode = r.chance(30) ? kAiFormation : r.range(kAiRoute, kAiMissileDefence);
            // (An attack past its first phase looks for the object at its aim: AiAttackOriginalTests.cpp.)
            if (a.mode == kAiAttack || a.mode == kAiAttackMissile)
            {
                a.phase = 1;
            }
            if (r.chance(75))
            {
                Aircraft& at = sky.aircraft(sky.pick(r, 0));
                a.target.set(&at);
                if (r.chance(40))
                {
                    at.flags &= ~kObjectMoving;
                    at.flags &= r.chance(30) ? ~uint32_t{kObjectSteps} : ~0u;
                }
            }
        },
        [](Sky& sky, Arguments& a)
        {
            a.stack[0] = sky.theirsOf(&sky.bodies[0]);
            a.count = 1;
        },
        [&](Sky& sky)
        {
            sky.ai[0]->evade(sky.w, sky.bodies[0]);
            ++kept[sky.ai[0]->threat.get() != nullptr ? 1 : 0];
            return 0u;
        },
        nothingAfter, false, 3 * kCalls);

    if (available())
    {
        MESSAGE("the missile kept in mind: " << kept[1]);
        CHECK(kept[1] > 1000);
    }
}

TEST_CASE("original: the AI aircraft's missile defence")
{
    compareSkies(
        "modeDefence", kMissileDefence,
        [](Random& r, Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            a.mode = kAiMissileDefence;
            a.target2.set(&sky.bodies[static_cast<size_t>(r.range(0, 1))]);
            a.manoeuvre = r.chance(20) ? kManoeuvreStraightAway : r.range(kManoeuvreBeamNoseSide, kManoeuvreBeamClimbB);
            a.manoeuvreTime = r.chance(30) ? 0 : (r.chance(40) ? 0x136 : r.range(1, 0x140));
            a.decoyIn = r.chance(50) ? 0 : r.range(1, 0x40);
            besideTheFlight(r, sky);
            if (a.phase == 5 && (sky.w.game.tables.aircraftTypes[a.typeIndex].flags & 0xF) >= 4)
            {
                a.target2.set(nullptr);
                a.manoeuvre = kManoeuvreLevelOff;
            }
        },
        [](Sky&, Arguments&) {}, [](Sky& sky) { return static_cast<uint32_t>(sky.ai[0]->modeDefence(sky.w)); },
        nothingAfter, true, 5 * kCalls);
}
