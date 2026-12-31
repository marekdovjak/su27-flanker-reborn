// The AWACS, a tail gunner, the player's attack orders and the wingmen's radio against the original's own routines, run
// from the player's FSIM.LBB (Windows x86, with REBORN_GAME_DIR; without it the cases say so and pass;
// .claude/docs/ai.md "The player's orders, the radio and the tail gunner"), on the sky of AiCombatOriginalTests.cpp:
// the AWACS's reports with its side's whole table, a tail gunner's step (the whole step of an AI aircraft), its
// turret's words, the brackets' orders, a wingman's message passed on to the player, the radio's own routines and its
// texts; every field of the five, the messages, the shells, the radio and the generator compared after each call.
#include "unit/fsimcode/AiOriginalSky.h"

#include "data/OverlayTables.h"
#include "sim/Keys.h"
#include "sim/Shell.h"

using namespace reborn::test::aisky;

namespace
{
constexpr uint32_t kModeAwacs = 0x443DF0;        // thiscall ()
constexpr uint32_t kStep = 0x433840;             // thiscall (): the AI aircraft's step
constexpr uint32_t kDrawState = 0x449580;        // thiscall (item*)
constexpr uint32_t kCommand = 0x453310;          // thiscall on the player (key)
constexpr uint32_t kRadioAddAircraft = 0x452A80; // cdecl (aircraft*)
constexpr uint32_t kRadioSay = 0x439210;         // cdecl (aircraft*, call)
constexpr uint32_t kRadioAddMember = 0x452AC0;   // thiscall on the radio (member)
constexpr uint32_t kRadioSayAt = 0x452B10;       // thiscall on the radio (member, call)
constexpr uint32_t kRadioTick = 0x452BA0;        // thiscall on the radio ()
constexpr uint32_t kRadioText = 0x452B70;        // thiscall on the radio (place)
constexpr uint32_t kRadioTexts = 0x464090;       // the texts' addresses by call

// The sides' tables of contacts in the original's layout: the side, the count (32 bits), the entries.
constexpr uint32_t kTableEntries = 5;
constexpr uint32_t kTableEntry = 0x16;
constexpr size_t kTableBytes = kTableEntries + SideContacts::kEntries * kTableEntry;

// The player's globals and fields the orders read.
constexpr uint32_t kCockpitFlags = 0x463820;
constexpr uint32_t kMasterMode = 0x481D2C;
constexpr uint32_t kFireControl = 0x481B80; // its flags (16 bits), the current contact at 4, the contacts at 6
constexpr uint32_t kFireControlRadarMode = 0xD4;
constexpr uint32_t kPlayerRegime = 0x1D8;
constexpr uint32_t kCountdown = 0x246; // the steps an AI aircraft only flies on

// The model item of the turret's words: its pose at 0xA, the words from 0x2A.
constexpr size_t kItemPose = 0xA;
constexpr size_t kItemStates = 0x2A;
constexpr size_t kItemSize = kItemStates + 2 * 128;

// The sides' whole tables for the original; this code's made the same, some entries the sky's objects.
class SideTables
{
public:
    void fill(Random& r, Sky& sky)
    {
        std::vector<uint16_t> ids;

        for (size_t i = 0; i <= kAiCount; ++i)
        {
            ids.push_back(sky.aircraft(i).id);
        }

        for (size_t side = 0; side < bytes_.size(); ++side)
        {
            SideContacts* const table = sky.w.contacts.peek(static_cast<uint8_t>(side));

            if (table == nullptr || sky.contacts[side] < 0)
            {
                continue;
            }

            table->count = 0;

            for (SideContact& entry : table->entries)
            {
                entry = SideContact{};

                if (r.chance(r.chance(20) ? 95 : 15))
                {
                    entry.id = r.chance(60) ? ids[static_cast<size_t>(r.range(0, static_cast<int32_t>(ids.size()) - 1))]
                                            : static_cast<uint16_t>(r.range(1, 0x7FF));
                    entry.seen = r.next();
                    entry.position = {r.range(-2000000, 2000000), r.range(0, 0x40000), r.range(-2000000, 2000000)};
                    entry.marks = static_cast<uint16_t>(r.range(0, 0xF));
                    entry.heading = static_cast<uint16_t>(r.range(0, 0x3FFF));
                    ++table->count;
                }
            }

            put(side, *table);
            sky.o.put(kSideTables + 4 * static_cast<uint32_t>(side), address(bytes_[side].data()));
        }
    }

    void compare(Sky& sky, Comparison& c, uint64_t call)
    {
        for (size_t side = 0; side < bytes_.size(); ++side)
        {
            const SideContacts* const table = sky.w.contacts.peek(static_cast<uint8_t>(side));

            if (table == nullptr || sky.contacts[side] < 0)
            {
                continue;
            }

            const uint8_t* const b = bytes_[side].data();

            c.same(table->count, read<int32_t>(b, 1), "a side's count", call);

            for (size_t i = 0; i < SideContacts::kEntries; ++i)
            {
                const SideContact& e = table->entries[i];
                const uint8_t* const at = b + kTableEntries + kTableEntry * i;

                c.same(e.id, read<uint16_t>(at, 0), "a contact's id", call);
                c.same(e.seen, read<uint32_t>(at, 2), "a contact's clock", call);
                c.same(e.position.x, read<int32_t>(at, 6), "a contact's x", call);
                c.same(e.position.y, read<int32_t>(at, 10), "a contact's y", call);
                c.same(e.position.z, read<int32_t>(at, 14), "a contact's z", call);
                c.same(e.marks, read<uint16_t>(at, 0x12), "a contact's marks", call);
                c.same(e.heading, read<uint16_t>(at, 0x14), "a contact's heading", call);
                reported += e.id != 0 && e.seen == sky.w.clock ? 1u : 0u;
            }
        }

        // Each object known to the sides it was reported to.
        for (size_t i = 0; i <= kAiCount; ++i)
        {
            c.same(sky.aircraft(i).reportedTo, read<uint8_t>(sky.theirs(i), at::kReportedTo), "known to the sides",
                   call);
        }
    }

    uint32_t reported = 0;

private:
    template <typename T>
    static T read(const uint8_t* bytes, size_t place)
    {
        T value{};

        std::memcpy(&value, bytes + place, sizeof(T));

        return value;
    }

    template <typename T>
    static void write(uint8_t* bytes, size_t place, const T& value)
    {
        std::memcpy(bytes + place, &value, sizeof(T));
    }

    void put(size_t side, const SideContacts& table)
    {
        uint8_t* const b = bytes_[side].data();

        std::memset(b, 0, kTableBytes);
        b[0] = table.side;
        write(b, 1, table.count);

        for (size_t i = 0; i < SideContacts::kEntries; ++i)
        {
            const SideContact& e = table.entries[i];
            uint8_t* const at = b + kTableEntries + kTableEntry * i;

            write(at, 0, e.id);
            write(at, 2, e.seen);
            write(at, 6, e.position);
            write(at, 0x12, e.marks);
            write(at, 0x14, e.heading);
        }
    }

    std::array<std::array<uint8_t, kTableBytes>, SideContactsTables::kSides> bytes_{};
};

// The aircraft types with a tail gunner (type flag 0x40).
std::vector<size_t> tailGunnerTypes()
{
    std::vector<size_t> types;
    const data::SimTables& tables = original().game.tables;

    for (size_t i = 0; i < tables.aircraftTypes.size(); ++i)
    {
        if ((tables.aircraftTypes[i].flags & 0x40) != 0)
        {
            types.push_back(i);
        }
    }

    return types;
}

// The first aircraft a tail gunner with its gun, its target one of the sky's (or none), often close behind it.
void tailGunner(Random& r, Sky& sky, const std::vector<size_t>& types)
{
    AiAircraft& a = *sky.ai[0];

    a.typeIndex = types[static_cast<size_t>(r.range(0, static_cast<int32_t>(types.size()) - 1))];
    gunAtFirstStation(r, a);

    if (r.chance(10))
    {
        a.stations.station[0].count = 0;
    }

    a.radarIn = r.chance(40) ? r.range(-2, 2) : r.range(0x90, 0xB0);
    a.target.set(nullptr);

    if (r.chance(75))
    {
        SimObject* const at = r.chance(85) ? static_cast<SimObject*>(&sky.aircraft(sky.pick(r, 0)))
                                           : static_cast<SimObject*>(&sky.bodies[static_cast<size_t>(r.range(0, 1))]);

        a.target.set(at);

        if (r.chance(70))
        {
            // Behind it, near.
            const Vector3s& nose = a.pose.axes.axis[0];
            const int32_t back = r.range(0x800, 0xC000);

            at->pose.position = {a.pose.position.x - ((nose.x * back) >> 14) + r.range(-0x1800, 0x1800),
                                 a.pose.position.y - ((nose.y * back) >> 14) + r.range(-0x1800, 0x1800),
                                 a.pose.position.z - ((nose.z * back) >> 14) + r.range(-0x1800, 0x1800)};
            at->poseFine.position = positionToFine(at->pose.position);
        }
    }
}
} // namespace

TEST_CASE("original: the AWACS reports what its radar sees to its side's contacts")
{
    Random own;
    SideTables tables;

    compareSkies(
        "modeAwacs", kModeAwacs,
        [](Random& r, Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            a.mode = kAiAwacs;
            a.taskMask = AiAircraft::kTaskAwacs;
            // Its side has a table, the others now and then.
            sky.contacts[a.side & 7] = r.range(0, 2);
            if (r.chance(60))
            {
                a.pose.position.y = r.range(0x8000, 0x60000);
            }
        },
        [&](Sky& sky, Arguments&) { tables.fill(own, sky); },
        [](Sky& sky) { return static_cast<uint32_t>(sky.ai[0]->modeAwacs(sky.w)); },
        [&](Sky& sky, Comparison& c, uint64_t call) { tables.compare(sky, c, call); });

    if (available())
    {
        MESSAGE("contacts reported anew: " << tables.reported);
        CHECK(tables.reported > 1000);
    }
}

TEST_CASE("original: a tail gunner's step")
{
    if (!available())
    {
        return;
    }

    const std::vector<size_t> types = tailGunnerTypes();

    REQUIRE(!types.empty());

    // The route, destroyed (no gun) and the air combat: the modes whose steps the sky holds (not the AWACS's reports).
    // In the air combat its target any of the sky's, a guided body too (now and then a mission's target), or none: its
    // tail gunner lets a target beyond 1.4 km go, and the next step the original reads through none and faults (ai.md
    // "An AI aircraft's modes that fight"; those calls are skipped, this code must not fault).
    static constexpr std::array<int32_t, 4> kModes{kAiRoute, kAiAirCombat, kAiDestroyed, kAiRoute};
    size_t shots = 0;
    size_t searches = 0;
    size_t fights = 0;
    size_t fightsAtBodies = 0;
    size_t withoutTarget = 0;

    compareSkies(
        "step", kStep,
        [&](Random& r, Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            sky.w.weaponStore = sky.o.store.get();
            tailGunner(r, sky, types);
            // The step's other parts kept simple: no slow part (no air data), no terrain's look, no decoys, no
            // threat, no collision check, no steps only flown on.
            a.mode = kModes[static_cast<size_t>(r.range(0, static_cast<int32_t>(kModes.size()) - 1))];
            a.slowIn = r.range(1, 15);
            a.terrainIn = r.range(1, 0x20);
            a.decoyIn = 0;
            a.threat.set(nullptr);
            a.collision.countdown = 100;
            a.holdSteps = 0;
            a.modeStep = r.range(1, 2);
            if (a.mode == kAiAirCombat)
            {
                for (GuidedBody& body : sky.bodies)
                {
                    body.flags |= r.chance(50) ? uint32_t{kObjectTarget} : 0u;
                }
                if (r.chance(30))
                {
                    a.target.set(&sky.bodies[static_cast<size_t>(r.range(0, 1))]);
                }
                else if (r.chance(10))
                {
                    a.target.set(nullptr);
                }
                fights += a.phase == 2 || a.phase == 3 ? 1u : 0u;
                fightsAtBodies += (a.phase == 2 || a.phase == 3) && a.target.get() != nullptr &&
                                          a.target.get()->weapon() != nullptr &&
                                          (a.target.get()->flags & kObjectTarget) != 0
                                      ? 1u
                                      : 0u;
                withoutTarget += (a.phase == 2 || a.phase == 3) && a.target.get() == nullptr ? 1u : 0u;
                // Its end flies the level-off its phase 4 began (another manoeuvre is flown only at a target).
                if (a.phase == 5)
                {
                    a.manoeuvre = kManoeuvreLevelOff;
                }
            }
        },
        [](Sky& sky, Arguments&) { std::memset(sky.theirs(0) + kCountdown, 0, 4); },
        [&](Sky& sky)
        {
            AiAircraft& a = *sky.ai[0];
            const SimObject* const before = a.target.get();
            const uint32_t result = static_cast<uint32_t>(a.step(sky.w));
            searches += a.target.get() != before ? 1u : 0u;
            return result;
        },
        [&](Sky& sky, Comparison& c, uint64_t call)
        {
            // The tail gunner's shell as this code makes it of the original's arguments: the last object made, the
            // list's first. (The air combat's own gun, ahead, never fires in the same step as the tail gunner, behind:
            // its shell is compared with the weapons released.)
            const std::vector<AimedShell>& theirs = told().shells;
            SimObject* const head = sky.w.objects.first();
            Shell* const shell =
                !theirs.empty() && head != nullptr && head->weapon() != nullptr && head->weapon()->shell() != nullptr
                    ? static_cast<Shell*>(head)
                    : nullptr;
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
            }
            if (shell != nullptr)
            {
                sky.w.objects.remove(*shell);
            }
        },
        true, 2 * kCalls);

    original().world->weaponStore = nullptr;
    original().store->reset();
    MESSAGE("tail gunner: " << shots << " shots, " << searches << " targets changed; air combat's fights " << fights
                            << " (at a guided body " << fightsAtBodies << ", without a target " << withoutTarget
                            << ")");
    CHECK(shots > 1000);
    CHECK(searches > 1000);
    CHECK(fightsAtBodies > 1000);
    CHECK(withoutTarget > 1000);
}

TEST_CASE("original: a tail gunner's turret")
{
    if (!available())
    {
        return;
    }

    const std::vector<size_t> types = tailGunnerTypes();

    REQUIRE(!types.empty());
    alignas(8) std::array<uint8_t, kItemSize> item{};

    size_t aimed = 0;

    compareSkies(
        "turret", kDrawState,
        [&](Random& r, Sky& sky)
        {
            tailGunner(r, sky, types);
            AiAircraft& a = *sky.ai[0];
            const SimObject* const at = a.target.get();
            if (at != nullptr && r.chance(80))
            {
                a.measure(*at);
            }
            if (r.chance(5))
            {
                a.target.set(&a);
            }
        },
        [&](Sky& sky, Arguments& a)
        {
            item.fill(0);
            const Axes& axes = sky.ai[0]->pose.axes;
            std::memcpy(item.data() + kItemPose, &axes, sizeof(Axes));
            a.stack[0] = address(item.data());
            a.count = 1;
        },
        [](Sky&) { return 0u; },
        [&](Sky& sky, Comparison& c, uint64_t call)
        {
            int16_t azimuth = 0x1234;
            int16_t elevation = 0x1234;
            const bool written = sky.ai[0]->turretAim(sky.w, azimuth, elevation);
            int16_t theirAzimuth = 0;
            int16_t theirElevation = 0;
            std::memcpy(&theirAzimuth, item.data() + kItemStates + 2 * 26, 2);
            std::memcpy(&theirElevation, item.data() + kItemStates + 2 * 27, 2);
            // Not written (no tail gunner, no rounds): the words the aircraft's own drawing put there (its stores'),
            // compared by the state words' own case.
            if (!written)
            {
                return;
            }
            c.same(azimuth, theirAzimuth, "word 26", call);
            c.same(elevation, theirElevation, "word 27", call);
            aimed += azimuth != 0 || elevation != 0 ? 1u : 0u;
        },
        false, kCalls);

    MESSAGE("turret aimed: " << aimed);
    CHECK(aimed > 1000);
}

TEST_CASE("original: the player's attack orders")
{
    std::array<uint32_t, 3> outcomes{}; // a message, a call, nothing
    uint8_t key = 0;

    compareSkies(
        "command", kCommand,
        [&](Random& r, Sky& sky)
        {
            PlayerAircraft& p = sky.w.player;
            key = r.chance(50) ? kKeyLeftBracket : kKeyRightBracket;
            p.regime = r.chance(90) ? r.range(1, 6) : 0;
            p.cockpit = static_cast<uint16_t>(r.chance(95) ? 0 : kCockpitEjected);
            sky.w.keys.masterMode = static_cast<int16_t>(r.chance(50) ? kMasterLongRange : r.range(0, 5));
            FireControl& f = p.fireControl;
            f.flags = static_cast<uint16_t>(r.range(0, 0xFF) & (r.chance(50) ? 0xFF : ~0x50));
            f.radarMode = static_cast<uint8_t>(r.chance(50) ? FireControl::kRadarSearch : r.range(0, 6));
            f.currentContact = static_cast<int16_t>(r.range(0, 3));
            for (size_t i = 0; i < 4; ++i)
            {
                f.contacts[i].object.set(r.chance(70) ? &sky.aircraft(sky.pick(r, kAiCount)) : nullptr);
            }
            // Enemies near the player now and then; its members with their guns or none.
            for (size_t i = 0; i < kAiCount; ++i)
            {
                Aircraft& a = sky.aircraft(i);
                if (r.chance(40))
                {
                    a.pose.position = {p.pose.position.x + r.range(-500000, 500000),
                                       r.chance(90) ? r.range(0x200, 0x40000) : r.range(0, 0x200),
                                       p.pose.position.z + r.range(-500000, 500000)};
                    a.poseFine.position = positionToFine(a.pose.position);
                }
            }
        },
        [&](Sky& sky, Arguments& a)
        {
            const PlayerAircraft& p = sky.w.player;
            uint8_t* const player = sky.theirs(kAiCount);
            std::memcpy(player + kPlayerRegime, &p.regime, 4);
            sky.o.put(kCockpitFlags, p.cockpit);
            sky.o.put(kMasterMode, int32_t{sky.w.keys.masterMode});
            const FireControl& f = p.fireControl;
            sky.o.put(kFireControl, f.flags);
            sky.o.put(kFireControl + 4, f.currentContact);
            for (size_t i = 0; i < FireControl::kMaxContacts; ++i)
            {
                sky.o.put(kFireControl + 6 + 8 * static_cast<uint32_t>(i), sky.theirsOf(f.contacts[i].object.get()));
            }
            sky.o.put(kFireControl + kFireControlRadarMode, f.radarMode);
            a.self = address(player);
            a.stack[0] = key;
            a.count = 1;
        },
        [&](Sky& sky)
        {
            sky.w.player.command(sky.w, key);
            return 0u;
        },
        [&](Sky& sky, Comparison&, uint64_t)
        {
            bool said = false;
            for (const WingmenRadio::Place& place : sky.w.radio.places)
            {
                said = said || (place.timer == WingmenRadio::kShown && place.call == kCallNo);
            }
            ++outcomes[!told().messages.empty() ? 0 : (said ? 1 : 2)];
            for (FireControl::Contact& contact : sky.w.player.fireControl.contacts)
            {
                contact.object.set(nullptr);
            }
        },
        false, 2 * kCalls);

    if (available())
    {
        MESSAGE("orders: " << outcomes[0] << " sent, " << outcomes[1] << " refused on the radio, " << outcomes[2]
                           << " neither");
        CHECK(outcomes[0] > 1000);
    }
}

TEST_CASE("original: a wingman's message passed on to the player, said on the radio")
{
    static constexpr std::array<int16_t, 4> kKinds{kMessageLocked, kMessageDamaged, kMessageLaunched, kMessageTracked};
    Message message;
    std::array<uint16_t, 6> theirMessage{}; // the next in its queue, then the four

    compareSkies(
        "the player's receive", kPlayerReceive,
        [&](Random& r, Sky& sky)
        {
            message.kind = kKinds[static_cast<size_t>(r.range(0, static_cast<int32_t>(kKinds.size()) - 1))];
            message.from = sky.aircraft(sky.pick(r, kAiCount)).id;
            if (r.chance(20))
            {
                // From a ground unit's or a missile's place: a sender that does not move.
                message.from = sky.bodies[static_cast<size_t>(r.range(0, 1))].id;
            }
            message.to = sky.ai[static_cast<size_t>(r.range(0, static_cast<int32_t>(kAiCount) - 1))]->id;
            if (r.chance(5) && message.kind != kMessageDamaged)
            {
                message.to = 0x700; // gone
            }
            message.arg = static_cast<int16_t>(r.range(0, 3));
            if (r.chance(40))
            {
                // A wingman near the player: the launch's warning too.
                Aircraft& to = *sky.ai[0];
                message.to = to.id;
                const Vector3i& at = sky.w.player.pose.position;
                to.pose.position = {at.x + r.range(-0x3000, 0x3000), at.y + r.range(-0x3000, 0x3000),
                                    at.z + r.range(-0x3000, 0x3000)};
                to.poseFine.position = positionToFine(to.pose.position);
            }
        },
        [&](Sky& sky, Arguments& a)
        {
            theirMessage = {0,
                            0,
                            message.from,
                            message.to,
                            static_cast<uint16_t>(message.kind),
                            static_cast<uint16_t>(message.arg)};
            a.self = address(sky.theirs(kAiCount));
            a.stack[0] = address(theirMessage.data());
            a.count = 1;
        },
        [&](Sky& sky)
        {
            sky.w.player.receive(sky.w, message);
            return 0u;
        },
        nothingAfter, false);
}

TEST_CASE("original: the wingmen's radio, its places and its calls")
{
    if (!available())
    {
        return;
    }

    FpuAsTheGame fpu;
    Original& o = original();
    Random random;
    Comparison comparison("radio");
    auto sky = std::make_unique<Sky>();
    const uint32_t radio = o.mapped(kRadioState);

    // The calls' texts this program reads, against the ones the original's routine gives.
    const std::optional<std::vector<uint8_t>> fsim = readWhole(reborn::test::gameFolder() + "/FSIM.LBB");

    REQUIRE(fsim.has_value());

    const std::optional<data::OverlayTables> tables = data::readOverlayTables(*fsim);

    REQUIRE(tables.has_value());

    size_t textsCompared = 0;
    std::array<uint32_t, 6> done{};

    for (uint64_t call = 0; call < 2 * kCalls; ++call)
    {
        sky->scatter(random);

        WingmenRadio& ours = sky->w.radio;
        const int32_t what = random.range(0, 5);
        const uint32_t member = static_cast<uint32_t>(random.chance(5) ? random.range(0, 300) : random.range(0, 5));
        const uint8_t said = static_cast<uint8_t>(random.range(0, static_cast<int32_t>(kRadioCalls) - 1));
        const size_t place = static_cast<size_t>(random.range(0, 2));
        Aircraft& aircraft = sky->aircraft(sky->pick(random));

        sky->copy();
        comparison.call();

        OriginalResult theirs{};
        int64_t result = 0;
        int64_t theirResult = 0;

        switch (what)
        {
        case 0:
            theirs = o.image.callThis(kRadioAddMember, radio, &member, 1);
            ours.addMember(member);
            break;

        case 1:
        {
            const std::array<uint32_t, 2> args{member, said};

            theirs = o.image.callThis(kRadioSayAt, radio, args.data(), 2);
            ours.say(member, said);

            break;
        }

        case 2:
            theirs = o.image.callThis(kRadioTick, radio);
            ours.tick();
            break;

        case 3:
        {
            const uint32_t at = static_cast<uint32_t>(place);

            theirs = o.image.callThis(kRadioText, radio, &at, 1);

            const int32_t shown = ours.shown(place);

            result = shown < 0 ? 0 : o.get<uint32_t>(kRadioTexts + 4 * static_cast<uint32_t>(shown));
            theirResult = theirs.eax;

            if (shown >= 0 && theirs.exception == 0 && theirs.eax != 0)
            {
                // (The image's addresses are where it lies in this process.)
                const std::string_view text = tables->radioTexts[static_cast<size_t>(shown)].view();
                const std::string_view theirText(reinterpret_cast<const char*>(static_cast<uintptr_t>(theirs.eax)));

                comparison.same(text == theirText, true, "the text read", call);
                ++textsCompared;
            }

            break;
        }

        case 4:
        {
            const uint32_t self = sky->theirsOf(&aircraft);

            theirs = o.image.callStack(kRadioAddAircraft, &self, 1);
            radioJoin(sky->w, aircraft);

            break;
        }

        default:
        {
            const std::array<uint32_t, 2> args{sky->theirsOf(&aircraft), said};

            theirs = o.image.callStack(kRadioSay, args.data(), 2);
            radioSay(sky->w, aircraft, said);

            break;
        }
        }

        if (theirs.exception != 0)
        {
            comparison.skip();
            continue;
        }

        ++done[static_cast<size_t>(what)];
        comparison.same(result, theirResult, "the text shown", call);
        sky->compareRadio(comparison, call);
    }

    comparison.check();
    MESSAGE("radio: addMember " << done[0] << ", say " << done[1] << ", tick " << done[2] << ", text " << done[3]
                                << ", addAircraft " << done[4] << ", a member says " << done[5] << "; calls said anew "
                                << sky->calls << "; texts compared " << textsCompared);
    CHECK(textsCompared > 1000);
}
