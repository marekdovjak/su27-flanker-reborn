// What an AI aircraft decides in the air against the original's own routines, run from the player's FSIM.LBB (Windows
// x86, with REBORN_GAME_DIR; without it the cases say so and pass; .claude/docs/ai.md "An AI aircraft's target and
// weapons", "An AI aircraft's modes that fight"): its target, its radar's lock and launch, its gun, the stations'
// choice, a member of the flight free again, the messages it answers, the air combat's step, a missile evaded and the
// defence against it. A small sky of five AI aircraft in flights of both sides, the player and two missiles, the same
// in the original's layout and in this code's; every field of every aircraft, its stations and the objects it refers
// to, the messages sent, the launches, the shells and the random generator compared after each call.
#include "core/Pose.h"
#include "data/FsimTables.h"
#include "data/SimTables.h"
#include "data/WeaponTables.h"
#include "sim/AiAircraft.h"
#include "sim/GameData.h"
#include "sim/GuidedBody.h"
#include "sim/Sensors.h"
#include "sim/WeaponStore.h"
#include "sim/World.h"
#include "unit/fsimcode/AiOriginalAircraft.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace reborn;
using namespace reborn::core;
using namespace reborn::core::fixed;
using namespace reborn::sim;
using namespace reborn::test::aicode;
using reborn::test::OriginalImage;
using reborn::test::OriginalResult;

namespace
{
// The routines (thiscall unless said).
constexpr uint32_t kFindTarget = 0x4559D0;     // (attacker*, why)
constexpr uint32_t kLockAndLaunch = 0x455D40;  // ()
constexpr uint32_t kFireGun = 0x4562A0;        // ()
constexpr uint32_t kChooseBest = 0x4420A0;     // the stations' (family)
constexpr uint32_t kChoose = 0x442110;         // the stations' (weapon*)
constexpr uint32_t kFreeWingman = 0x4598A0;    // (id)
constexpr uint32_t kTargeting = 0x459FB0;      // (id)
constexpr uint32_t kReceive = 0x439250;        // (message*)
constexpr uint32_t kAirCombat = 0x40F5B0;      // ()
constexpr uint32_t kEvade = 0x424190;          // (missile*)
constexpr uint32_t kMissileDefence = 0x423B30; // ()
// The routines led here.
constexpr uint32_t kFindObject = 0x42E490;   // cdecl (id)
constexpr uint32_t kLineOfSight = 0x4127A0;  // cdecl (from*, to*, hit*)
constexpr uint32_t kQueueMessage = 0x42E9E0; // cdecl (from, to, kind, argument)
constexpr uint32_t kRadio = 0x439210;        // cdecl (aircraft*, call)
constexpr uint32_t kGroundRegion = 0x412BF0; // cdecl (position*, detail)
constexpr uint32_t kLaunch = 0x441D10;       // the stations', thiscall (aircraft*, target*, station)
constexpr uint32_t kNewObject = 0x434D40;    // cdecl (size)
constexpr uint32_t kMakeAimed = 0x450E20;    // a shell's, thiscall (along*, muzzle*, weapon*, shooter*, steps)
constexpr uint32_t kAddObject = 0x42E120;    // cdecl (object*)
// The memory.
constexpr uint32_t kAiAircraftVtable = 0x45E710;
constexpr uint32_t kMissileVtable = 0x45E4B0;
constexpr uint32_t kAircraftTypes = 0x4663E0; // of 0x63 bytes
constexpr uint32_t kAircraftTypeSize = 0x63;
constexpr uint32_t kTypeStationLayout = 0x5B; // in a type's record: the stations' layout's address
constexpr uint32_t kFormatVersion = 0x4643F8;
constexpr uint32_t kClock = 0x462B70;
constexpr uint32_t kRandomSeed = 0x465768;
constexpr uint32_t kObjectListHead = 0x482450;
constexpr uint32_t kPlayer = 0x481D50;
constexpr uint32_t kSideTables = 0x468FD0; // 8 addresses; a table's count at +1
constexpr uint32_t kFtolImport = 0x51C488;
constexpr std::array<uint32_t, 4> kVersions{0x30314D46, 0x31314D46, 0x32314D46, 0x35314D46}; // "FM10".."FM15"
constexpr uint32_t kRadarModeSize = 0x10;

constexpr size_t kAiCount = 5;
constexpr size_t kMissileCount = 2;
constexpr uint32_t kMissileTarget = 0xB0; // in a missile, an address
constexpr size_t kAiSize = 0x256;
constexpr int32_t kManyHolds = 1000;

struct Launch
{
    uint32_t aircraft;
    uint32_t target;
    int32_t station;
};

struct AimedShell
{
    Vector3s along;
    Vector3i muzzle;
    uint32_t weapon;
    uint32_t shooter;
    int32_t steps;
};

// What the original's routines called outside, and the sky they look up in.
struct Told
{
    World* world = nullptr;
    std::array<std::pair<uint16_t, uint32_t>, kAiCount + 1 + kMissileCount> known{}; // ids with the original's objects
    std::vector<Message> messages;
    std::vector<Launch> launches;
    std::vector<AimedShell> shells;
    uint32_t playerTold = 0;
    std::array<uint32_t, 0x40> made{};
};

Told& told()
{
    static Told t;
    return t;
}

uint32_t __cdecl hookFindObject(uint32_t id)
{
    for (const auto& [known, object] : told().known)
    {
        if (known == static_cast<uint16_t>(id))
        {
            return object;
        }
    }
    return 0;
}

int32_t __cdecl hookLineOfSight(const Vector3i* from, const Vector3i* to, Vector3i*)
{
    Vector3i a;
    Vector3i b;
    std::memcpy(&a, from, sizeof a);
    std::memcpy(&b, to, sizeof b);
    return lineOfSight(*told().world, a, b) ? 1 : 0;
}

void __cdecl hookQueueMessage(uint32_t from, uint32_t to, int32_t kind, uint32_t arg)
{
    told().messages.push_back({static_cast<uint16_t>(from), static_cast<uint16_t>(to), static_cast<int16_t>(kind),
                               static_cast<int16_t>(arg)});
}

void __cdecl hookRadio(const void*, int32_t) {}

// No map here: the ground at 0 on both sides.
int32_t __cdecl hookGroundRegion(const void*, int32_t)
{
    return 0;
}

// The launch's effect on the station, as this code's Stations::launch leaves it (WeaponsOriginalTests.cpp compares the
// routine itself).
void __fastcall hookLaunch(uint8_t* stations, void*, uint32_t aircraft, uint32_t target, int32_t n)
{
    told().launches.push_back({aircraft, target, n});
    uint8_t* station = stations + (at::kStation - at::kStations) + 6 * n;
    uint16_t count = 0;
    std::memcpy(&count, station, 2);
    count = static_cast<uint16_t>(count - 1);
    std::memcpy(station, &count, 2);
    if (count == 0)
    {
        std::memset(station + 2, 0, 4);
        uint16_t emptied = 0;
        std::memcpy(&emptied, stations, 2);
        emptied = static_cast<uint16_t>(emptied | (1u << n));
        std::memcpy(stations, &emptied, 2);
    }
}

void* __cdecl hookNewObject(uint32_t)
{
    return told().made.data();
}

void* __fastcall hookMakeAimed(void* self, void*, const int16_t* along, const Vector3i* muzzle, uint32_t weapon,
                               uint32_t shooter, int32_t steps)
{
    AimedShell shell{{along[0], along[1], along[2]}, {}, weapon, shooter, steps};
    std::memcpy(&shell.muzzle, muzzle, sizeof shell.muzzle);
    told().shells.push_back(shell);
    return self;
}

void __cdecl hookAddObject(const void*) {}

uint32_t __fastcall playerClass(void*, void*)
{
    return 0x3005;
}

void __fastcall playerReceive(void*, void*, const void*)
{
    ++told().playerTold;
}

// The axes the player is measured by: its flight path's.
const void* __fastcall playerAxes(void*, void*)
{
    return &told().world->player.flightPose().axes;
}

const std::array<const void*, 32>& playerTable()
{
    static const std::array<const void*, 32> table = []
    {
        std::array<const void*, 32> t{};
        t[0x4 / 4] = reinterpret_cast<const void*>(&playerClass);
        t[0x30 / 4] = reinterpret_cast<const void*>(&playerReceive);
        t[0x48 / 4] = reinterpret_cast<const void*>(&playerAxes);
        return t;
    }();
    return table;
}

struct Original
{
    OriginalImage image;
    GameData game;
    std::unique_ptr<World> world;
    std::unique_ptr<WeaponStore> store = std::make_unique<WeaponStore>();
    std::vector<int32_t> guided; // the weapon types' slots of the guided bodies
    std::vector<int32_t> others;
    std::string error;

    template <typename T>
    void put(uint32_t place, const T& value)
    {
        std::memcpy(image.bytesAt(place), &value, sizeof(T));
    }
    template <typename T>
    T get(uint32_t place)
    {
        T value{};
        std::memcpy(&value, image.bytesAt(place), sizeof(T));
        return value;
    }
    uint32_t mapped(uint32_t place)
    {
        return address(image.bytesAt(place));
    }
    void lead(uint32_t place, const void* to)
    {
        uint8_t* code = image.bytesAt(place);
        const uint32_t distance = address(to) - (address(code) + 5);
        code[0] = 0xE9;
        std::memcpy(code + 1, &distance, 4);
    }
    // A weapon type's address, 0 for none.
    uint32_t weapon(int32_t slot)
    {
        return slot < 0 ? 0 : get<uint32_t>(data::kWeaponTypesAddress + 4u * static_cast<uint32_t>(slot));
    }
};

Original& original()
{
    static Original* loaded = []
    {
        Original* o = new Original;
        const std::string folder = reborn::test::gameFolder();
        if (folder.empty())
        {
            o->error = "no game folder (REBORN_GAME_DIR)";
            return o;
        }
        const std::string path = folder + "/FSIM.LBB";
        if (!o->image.load(path))
        {
            o->error = o->image.error();
            return o;
        }
        const std::optional<std::vector<uint8_t>> bytes = readWhole(path);
        const std::optional<data::TrigTableData> trig = bytes ? data::readTrigTables(*bytes) : std::nullopt;
        const std::optional<data::SimTables> tables = bytes ? data::readSimTables(*bytes) : std::nullopt;
        const std::optional<data::WeaponTables> weapons = bytes ? data::readWeaponTables(*bytes) : std::nullopt;
        const HMODULE msvcrt = LoadLibraryA("msvcrt.dll");
        void* ftol = msvcrt != nullptr ? reinterpret_cast<void*>(GetProcAddress(msvcrt, "_ftol")) : nullptr;
        if (!trig || !tables || !weapons || ftol == nullptr)
        {
            o->error = path + ": the tables cannot be read, or no _ftol in msvcrt.dll";
            return o;
        }
        o->game.trig = *trig;
        o->game.tables = *tables;
        o->game.weapons = *weapons;
        o->put<uint32_t>(kFtolImport, address(ftol));
        for (size_t i = 0; i < weapons->types.size(); ++i)
        {
            if (weapons->types[i].present)
            {
                const bool body = weapons->types[i].category() == data::WeaponCategory::Missile;
                (body ? o->guided : o->others).push_back(static_cast<int32_t>(i));
            }
        }
        o->lead(kFindObject, reinterpret_cast<const void*>(&hookFindObject));
        o->lead(kLineOfSight, reinterpret_cast<const void*>(&hookLineOfSight));
        o->lead(kQueueMessage, reinterpret_cast<const void*>(&hookQueueMessage));
        o->lead(kRadio, reinterpret_cast<const void*>(&hookRadio));
        o->lead(kGroundRegion, reinterpret_cast<const void*>(&hookGroundRegion));
        o->lead(kLaunch, reinterpret_cast<const void*>(&hookLaunch));
        o->lead(kNewObject, reinterpret_cast<const void*>(&hookNewObject));
        o->lead(kMakeAimed, reinterpret_cast<const void*>(&hookMakeAimed));
        o->lead(kAddObject, reinterpret_cast<const void*>(&hookAddObject));
        o->world = std::make_unique<World>(o->game);
        told().world = o->world.get();
        return o;
    }();
    return *loaded;
}

bool available()
{
    if (!original().error.empty())
    {
        MESSAGE("skipped: " << original().error);
        return false;
    }
    return true;
}

#pragma pack(push, 1)
struct OriginalWaypoint
{
    int32_t x, y, z;
    int16_t speed;
    int16_t kind;
    uint16_t count;
};
#pragma pack(pop)
static_assert(sizeof(OriginalWaypoint) == 0x12);

// Five AI aircraft and the player, the same in both layouts.
class Sky
{
public:
    Sky() : o(original()), w(*o.world)
    {
        for (size_t i = 0; i < kAiCount; ++i)
        {
            ai[i] = std::make_unique<AiAircraft>();
        }
    }
    ~Sky()
    {
        letGo();
        w.objects.clear();
    }
    Sky(const Sky&) = delete;
    Sky& operator=(const Sky&) = delete;

    // A new random sky, in this code's objects.
    void scatter(Random& r)
    {
        letGo();
        w.objects.clear();
        w.version = static_cast<data::MissionVersion>(r.range(0, 3));
        w.clock = r.chance(50) ? r.next() & 0xFFFFFF80u : r.next();
        w.random.seed(r.next());
        while (!w.messages.empty())
        {
            w.messages.take();
        }
        // Near one another, or far apart.
        const int32_t reach = r.chance(30) ? 20000 : (r.chance(60) ? 300000 : 2500000);
        std::array<size_t, kAiCount + 1> order{};
        for (size_t i = 0; i < order.size(); ++i)
        {
            order[i] = i;
            place(r, aircraft(i), reach);
        }
        for (size_t i = 0; i < kAiCount; ++i)
        {
            randomAi(r, *ai[i]);
        }
        w.player.typeIndex = 0;
        w.player.fmPose.axes = ai[0]->pose.axes; // (its flight path, not its nose)
        if (r.chance(60) && w.version == data::MissionVersion::FM15)
        {
            w.player.flags |= kObjectPlayer;
        }
        for (size_t i = order.size() - 1; i > 0; --i)
        {
            std::swap(order[i], order[static_cast<size_t>(r.range(0, static_cast<int32_t>(i)))]);
        }
        for (const size_t i : order)
        {
            const uint32_t flags = aircraft(i).flags;
            w.objects.add(aircraft(i));
            aircraft(i).flags = flags;
        }
        for (GuidedBody& body : bodies)
        {
            body.pose.position = {r.range(-reach, reach), r.range(0, 0x40000), r.range(-reach, reach)};
            body.velocity = {static_cast<int16_t>(r.range(-900, 900)), static_cast<int16_t>(r.range(-300, 300)),
                             static_cast<int16_t>(r.range(-900, 900))};
            body.side = static_cast<uint8_t>(r.range(1, 2));
            body.health = 1;
            body.speed = r.range(300, 1500);
            body.flags = 0;
            w.objects.add(body);
            body.flags = kObjectMovingParts | kObjectWeapon | (r.chance(90) ? uint32_t{kObjectAlive} : 0u);
            const size_t at = pick(r);
            body.target.set(r.chance(85) ? static_cast<SimObject*>(&aircraft(at))
                                         : (r.chance(50) ? &bodies[0] : nullptr));
        }
        flights(r);
        for (size_t i = 0; i <= kAiCount; ++i)
        {
            aircraft(i).targetId = r.chance(60) ? uint16_t{0} : aircraft(pick(r)).id;
        }
        for (size_t side = 0; side < sides.size(); ++side)
        {
            contacts[side] = r.range(0, 2);
        }
    }

    // The original's side made the same.
    void copy()
    {
        Told& t = told();
        t.messages.clear();
        t.launches.clear();
        t.shells.clear();
        t.playerTold = 0;
        o.put(kFormatVersion, kVersions[static_cast<size_t>(w.version)]);
        o.put(kClock, w.clock);
        o.put(kRandomSeed, w.random.state());
        for (size_t i = 0; i < 3; ++i)
        {
            theirRoute[i] = {route[i].position.x, route[i].position.y, route[i].position.z,
                             route[i].speed,      route[i].kind,       0};
        }
        for (size_t i = 0; i <= kAiCount; ++i)
        {
            uint8_t* const bytes = theirs(i);
            std::memset(bytes, 0, i < kAiCount ? kAiSize : 0x180);
            const Aircraft& a = aircraft(i);
            if (i < kAiCount)
            {
                for (const Field& field : fieldsOf(*ai[i]))
                {
                    writeField(bytes, field);
                }
                write(bytes, at::kVtable, o.mapped(kAiAircraftVtable));
                write(bytes, at::kRoute, address(theirRoute.data()));
                write(bytes, at::kRadarMode,
                      o.mapped(data::kAiRadarModesAddress + kRadarModeSize * static_cast<uint32_t>(ai[i]->radarMode)));
                write(bytes, at::kTarget, theirsOf(ai[i]->target.get()));
                write(bytes, at::kTarget2, theirsOf(ai[i]->target2.get()));
                write(bytes, at::kThreat, theirsOf(ai[i]->threat.get()));
            }
            else
            {
                write(bytes, at::kVtable, address(playerTable().data()));
                write(bytes, at::kPose, a.pose.axes);
                write(bytes, at::kPose + 0x12, a.pose.position);
                write(bytes, at::kFlags, a.flags);
                write(bytes, at::kSpeed, a.speed);
                write(bytes, at::kVelocity, a.velocity);
                write(bytes, at::kTailId, a.tailId);
                write(bytes, at::kFlightFlags, a.flightFlags);
                write(bytes, at::kTargetId, a.targetId);
            }
            write(bytes, at::kRefCount, kManyHolds);
            write(bytes, at::kNext, theirsOf(a.next()));
            write(bytes, at::kId, a.id);
            write(bytes, at::kSide, a.side);
            write(bytes, at::kHealth, a.health);
            write(bytes, at::kReportedTo, a.reportedTo);
            write(bytes, at::kLeader, theirsOf(a.leader));
            const uint32_t type = kAircraftTypes + kAircraftTypeSize * static_cast<uint32_t>(a.typeIndex);
            write(bytes, at::kType, o.mapped(type));
            write(bytes, at::kStations, a.stations.emptied);
            write(bytes, at::kSelectedWeapon, o.weapon(a.stations.selectedWeapon));
            write(bytes, at::kSelectedStation, a.stations.selectedStation);
            write(bytes, at::kStationsLayout, o.get<uint32_t>(type + kTypeStationLayout));
            for (uint32_t n = 0; n < Stations::kCount; ++n)
            {
                write(bytes, at::kStation + 6 * n, a.stations.station[n].count);
                write(bytes, at::kStation + 6 * n + 2, o.weapon(a.stations.station[n].weapon));
            }
            t.known[i] = {a.id, address(bytes)};
        }
        for (size_t i = 0; i < kMissileCount; ++i)
        {
            uint8_t* const bytes = bodyBytes_[i].data();
            const GuidedBody& m = bodies[i];
            std::memset(bytes, 0, bodyBytes_[i].size());
            write(bytes, at::kVtable, o.mapped(kMissileVtable));
            write(bytes, at::kRefCount, kManyHolds);
            write(bytes, at::kNext, theirsOf(m.next()));
            write(bytes, at::kId, m.id);
            write(bytes, at::kSide, m.side);
            write(bytes, at::kPose, m.pose.axes);
            write(bytes, at::kPose + 0x12, m.pose.position);
            write(bytes, at::kFlags, m.flags);
            write(bytes, at::kSpeed, m.speed);
            write(bytes, at::kVelocity, m.velocity);
            write(bytes, at::kHealth, m.health);
            write(bytes, kMissileTarget, theirsOf(m.target.get()));
            t.known[kAiCount + 1 + i] = {m.id, address(bytes)};
        }
        o.put(kObjectListHead, theirsOf(w.objects.first()));
        for (size_t side = 0; side < sides.size(); ++side)
        {
            uint32_t table = 0;
            if (contacts[side] >= 0)
            {
                w.contacts.forSide(w, static_cast<uint8_t>(side)).count = static_cast<uint8_t>(contacts[side]);
                sides[side][1] = static_cast<uint8_t>(contacts[side]);
                table = address(sides[side].data());
            }
            o.put(kSideTables + 4 * static_cast<uint32_t>(side), table);
        }
    }

    // Both sides after a call of each.
    void compare(Comparison& c, uint64_t call)
    {
        static const std::array<std::string, kAiCount> kWhose{"the first's ", "the second's ", "the third's ",
                                                              "the fourth's ", "the fifth's "};
        const Told& t = told();
        c.same(w.random.state(), o.get<uint32_t>(kRandomSeed), "the random generator", call);
        for (size_t i = 0; i <= kAiCount; ++i)
        {
            const uint8_t* const bytes = theirs(i);
            const Aircraft& a = aircraft(i);
            const auto same = [&](int64_t ours, int64_t theirValue, const char* what)
            {
                if (ours != theirValue)
                {
                    c.same(ours, theirValue, text("aircraft %u's %s", static_cast<unsigned>(i), what).c_str(), call);
                }
            };
            if (i < kAiCount)
            {
                for (const Field& field : fieldsOf(*ai[i]))
                {
                    compareField(field, bytes, kWhose[i], c, call);
                }
                same(o.mapped(data::kAiRadarModesAddress + kRadarModeSize * static_cast<uint32_t>(ai[i]->radarMode)),
                     read<uint32_t>(bytes, at::kRadarMode), "radar's mode");
                same(theirsOf(ai[i]->target.get()), read<uint32_t>(bytes, at::kTarget), "target");
                same(theirsOf(ai[i]->target2.get()), read<uint32_t>(bytes, at::kTarget2), "second target");
                same(theirsOf(ai[i]->threat.get()), read<uint32_t>(bytes, at::kThreat), "threat");
            }
            else
            {
                same(a.tailId, read<uint16_t>(bytes, at::kTailId), "tail");
                same(a.flightFlags, read<uint16_t>(bytes, at::kFlightFlags), "flight flags");
            }
            same(theirsOf(a.leader), read<uint32_t>(bytes, at::kLeader), "leader");
            same(a.stations.emptied, read<uint16_t>(bytes, at::kStations), "stations emptied");
            same(o.weapon(a.stations.selectedWeapon), read<uint32_t>(bytes, at::kSelectedWeapon), "weapon chosen");
            same(a.stations.selectedStation, read<int16_t>(bytes, at::kSelectedStation), "station chosen");
            for (uint32_t n = 0; n < Stations::kCount; ++n)
            {
                same(a.stations.station[n].count, read<int16_t>(bytes, at::kStation + 6 * n), "station's count");
                same(o.weapon(a.stations.station[n].weapon), read<uint32_t>(bytes, at::kStation + 6 * n + 2),
                     "station's weapon");
            }
        }
        std::vector<Message> ours;
        while (!w.messages.empty())
        {
            ours.insert(ours.begin(), w.messages.take());
        }
        c.same(static_cast<int64_t>(ours.size()), static_cast<int64_t>(t.messages.size()), "the messages", call);
        for (size_t i = 0; i < ours.size() && i < t.messages.size(); ++i)
        {
            c.same(ours[i].from, t.messages[i].from, "a message's sender", call);
            c.same(ours[i].to, t.messages[i].to, "a message's receiver", call);
            c.same(ours[i].kind, t.messages[i].kind, "a message's kind", call);
            c.same(ours[i].arg, t.messages[i].arg, "a message's argument", call);
            ++sent[static_cast<size_t>(ours[i].kind) & 0x1F];
        }
        for (const Launch& launch : t.launches)
        {
            c.same(launch.target, theirsOf(ai[0]->target.get()), "a launch's target", call);
            c.same(launch.aircraft, address(theirs(0)), "a launch's aircraft", call);
            ++launched;
        }
    }

    Aircraft& aircraft(size_t i)
    {
        return i < kAiCount ? static_cast<Aircraft&>(*ai[i]) : w.player;
    }
    uint8_t* theirs(size_t i)
    {
        return i < kAiCount ? bytes_[i].data() : o.image.bytesAt(kPlayer);
    }
    // The original's object of one of this code's; 0 for none.
    uint32_t theirsOf(const SimObject* object)
    {
        for (size_t i = 0; i <= kAiCount; ++i)
        {
            if (object == &aircraft(i))
            {
                return address(theirs(i));
            }
        }
        for (size_t i = 0; i < kMissileCount; ++i)
        {
            if (object == &bodies[i])
            {
                return address(bodyBytes_[i].data());
            }
        }
        return 0;
    }
    // One of the six; not `but`.
    size_t pick(Random& r, size_t but = kAiCount + 1)
    {
        size_t i = but;
        while (i == but)
        {
            i = static_cast<size_t>(r.range(0, static_cast<int32_t>(kAiCount)));
        }
        return i;
    }

    Original& o;
    World& w;
    std::array<std::unique_ptr<AiAircraft>, kAiCount> ai;
    std::array<GuidedBody, kMissileCount> bodies;
    std::array<Waypoint, 3> route{};
    std::array<int32_t, 8> contacts{}; // each side's: -1 without a table
    std::array<uint32_t, 0x20> sent{}; // the messages compared by their kinds
    uint32_t launched = 0;

private:
    template <typename T>
    static void write(uint8_t* bytes, uint32_t place, const T& value)
    {
        std::memcpy(bytes + place, &value, sizeof(T));
    }
    template <typename T>
    static T read(const uint8_t* bytes, uint32_t place)
    {
        T value{};
        std::memcpy(&value, bytes + place, sizeof(T));
        return value;
    }

    void letGo()
    {
        for (const std::unique_ptr<AiAircraft>& a : ai)
        {
            a->target.set(nullptr);
            a->target2.set(nullptr);
            a->threat.set(nullptr);
        }
        for (GuidedBody& body : bodies)
        {
            body.target.set(nullptr);
        }
    }

    static Vector3s unit(Random& r)
    {
        Vector3s v{static_cast<int16_t>(r.range(-0x4000, 0x4000)), static_cast<int16_t>(r.range(-0x1000, 0x1000)),
                   static_cast<int16_t>(r.range(-0x4000, 0x4000))};
        if (v.x == 0 && v.y == 0 && v.z == 0)
        {
            v.x = 0x4000;
        }
        normalize(v);
        return v;
    }

    void place(Random& r, Aircraft& a, int32_t reach)
    {
        a.leader = nullptr;
        a.tailId = 0;
        a.side = static_cast<uint8_t>(r.range(1, 2));
        a.health = r.chance(95) ? 100 : 0;
        a.reportedTo = static_cast<uint8_t>(r.next());
        a.flags = kObjectMovingParts | kObjectAlive | kObjectAircraft;
        a.flags |= r.chance(92) ? uint32_t{kObjectTarget} : 0u;
        a.flags |= r.chance(92) ? uint32_t{kObjectSeenByRadar} : 0u;
        const TrigTables& trig = w.game.trigTables();
        a.pose.axes = identityAxes();
        turnHeading(trig, a.pose.axes, static_cast<int16_t>(r.range(-0x8000, 0x7FFF)));
        turnPitch(trig, a.pose.axes, static_cast<int16_t>(r.range(-0x800, 0x800)));
        turnRoll(trig, a.pose.axes, static_cast<int16_t>(r.range(-0x2000, 0x2000)));
        for (size_t i = 0; i < 3; ++i)
        {
            a.poseFine.axes.axis[i] = toFine(a.pose.axes.axis[i]);
        }
        a.pose.position = {r.range(-reach, reach), r.chance(90) ? r.range(0, 0x40000) : r.range(0, 0x200),
                           r.range(-reach, reach)};
        a.poseFine.position = positionToFine(a.pose.position);
        a.speed = r.chance(90) ? r.range(100, 900) : r.range(0, 0x30);
        a.velocity = {static_cast<int16_t>(r.range(-500, 500)), static_cast<int16_t>(r.range(-100, 100)),
                      static_cast<int16_t>(r.range(-500, 500))};
        a.typeIndex = static_cast<size_t>(r.range(0, 13));
        a.flightFlags = static_cast<uint16_t>(r.range(0, 0x7F));
        a.stations = Stations{};
        const int32_t stationCount = w.game.tables.aircraftTypes[a.typeIndex].stationCount;
        const auto weapon = [&r, this]
        {
            const std::vector<int32_t>& from = r.chance(75) ? o.guided : o.others;
            return from[static_cast<size_t>(r.range(0, static_cast<int32_t>(from.size()) - 1))];
        };
        for (int32_t n = 0; n < stationCount && n < static_cast<int32_t>(Stations::kCount); ++n)
        {
            Station& s = a.stations.station[static_cast<size_t>(n)];
            s.weapon = r.chance(75) ? weapon() : -1;
            s.count = static_cast<int16_t>(s.weapon >= 0 ? r.range(0, 3) : 0);
        }
        a.stations.selectedWeapon = r.chance(75) ? weapon() : -1;
        a.stations.selectedStation = static_cast<int16_t>(r.range(0, 3));
    }

    void randomAi(Random& r, AiAircraft& a)
    {
        a.switches = Switches{};
        a.route = route.data();
        a.waypointCount = 3;
        a.waypoint = static_cast<int16_t>(r.range(1, 2));
        a.approachSlot = -1;
        a.skillShift = r.range(0, 3);
        a.reactionTime = r.range(0x10, 0x80);
        a.fuel = r.chance(95) ? r.range(1, 100000) : 0;
        a.taskMask = r.chance(50) ? 1u << r.range(0, 13) : static_cast<uint32_t>(r.range(0, 0x3FFF));
        a.aiFlags = static_cast<uint32_t>(r.range(0, 0x3FF));
        a.mode = r.range(kAiAirCombat, kAiAirCombat + 3) == kAiAirCombat ? kAiAirCombat : kAiFormation;
        a.phase = r.range(1, 5);
        a.modeStep = r.range(1, 3);
        a.turnStep = r.range(1, 2);
        a.manoeuvre = r.range(1, 0x15);
        a.manoeuvreTime = r.range(0, 0x40);
        a.slowIn = r.range(0, 15);
        a.searchIn = r.range(-1, 3);
        a.radarIn = r.chance(80) ? r.range(-1, 0) : r.range(1, 0x20);
        a.lockTime = r.chance(40) ? 0 : r.range(1, 0x100);
        a.missileTime = r.chance(60) ? 0 : r.range(-1, 0x200);
        a.radarMode = static_cast<size_t>(r.range(0, 5));
        a.decoyIn = r.range(0, 0x40);
        a.shots = r.range(0, 4);
        a.targetRange = r.chance(50) ? r.range(1, 0x400) : r.range(0, 0x2000);
        a.rangeRate = r.range(-300, 300);
        a.targetCos = r.chance(70) ? r.range(0x3800, 0x4000) : r.range(-0x4000, 0x4000);
        a.aspectCos = r.range(-0x4000, 0x4000);
        a.toPoint = unit(r);
        a.pitchLimit = 200;
        a.maxSpeed = r.range(600, 1200);
        a.minSpeed = r.range(100, 200);
        a.wantedSpeed = r.range(100, 900);
        a.collision.flags = static_cast<uint8_t>(r.range(0, 15));
    }

    // The six into flights: each aircraft behind the one before it on the same side, or the first of a new one. The
    // player only first.
    void flights(Random& r)
    {
        std::array<size_t, kAiCount + 1> order{kAiCount, 0, 1, 2, 3, 4};
        for (size_t i = kAiCount; i > 0; --i)
        {
            const size_t low = r.chance(50) ? 1u : 0u;
            if (i > low)
            {
                std::swap(order[i],
                          order[static_cast<size_t>(r.range(static_cast<int32_t>(low), static_cast<int32_t>(i)))]);
            }
        }
        Aircraft* before = nullptr;
        for (const size_t i : order)
        {
            Aircraft& a = aircraft(i);
            if (before != nullptr && i != kAiCount && r.chance(75))
            {
                a.leader = before;
                a.side = before->side;
                a.topLeader()->tailId = a.id;
            }
            else
            {
                a.flightFlags = static_cast<uint16_t>(a.flightFlags & ~kFlightJoined);
            }
            before = &a;
        }
        for (Waypoint& point : route)
        {
            point.position = {r.range(-2000000, 2000000), r.range(0x4000, 0x20000), r.range(-2000000, 2000000)};
            point.speed = static_cast<int16_t>(r.range(200, 600));
            point.kind = static_cast<int16_t>(r.chance(50) ? 0 : r.range(0xB, 0xC));
        }
    }

    std::array<std::array<uint8_t, 8>, 8> sides{};
    std::array<OriginalWaypoint, 3> theirRoute{};
    std::array<std::array<uint8_t, kAiSize + 2>, kAiCount> bytes_{};
    std::array<std::array<uint8_t, 0x100>, kMissileCount> bodyBytes_{};
};

constexpr uint64_t kCalls = 40000;

// A gun at the first station, as every type of the game has (another weapon there would divide by its speed of 0).
void gunAtFirstStation(Random& r, AiAircraft& a)
{
    const auto isGun = [](int32_t slot)
    { return original().game.weapons.types[static_cast<size_t>(slot)].category() == data::WeaponCategory::Gun; };
    Station& gun = a.stations.station[0];
    if (gun.weapon < 0 || !isGun(gun.weapon))
    {
        const std::vector<int32_t>& from = original().others;
        gun = {*std::find_if(from.begin(), from.end(), isGun), static_cast<int16_t>(r.range(0, 5))};
    }
}

// Now and then the first aircraft near its leader or its wingman.
void besideTheFlight(Random& r, Sky& sky)
{
    AiAircraft& a = *sky.ai[0];
    const Aircraft* const other = r.chance(50) ? a.leader : a.wingman(sky.w);
    if (other != nullptr && r.chance(60))
    {
        const Vector3i& beside = other->pose.position;
        a.pose.position = {beside.x + r.range(-9000, 9000), beside.y + r.range(-9000, 9000),
                           beside.z + r.range(-9000, 9000)};
        a.poseFine.position = positionToFine(a.pose.position);
    }
}

// One routine over random skies: `prepare` finishes the sky, `args` the original's arguments (its `this`, when not the
// first aircraft, too), `ours` runs this code's and gives its result in the original's terms.
struct Arguments
{
    uint32_t self = 0;
    std::array<uint32_t, 3> stack{};
    uint32_t count = 0;
};

template <typename Prepare, typename Args, typename Ours, typename After>
void compareSkies(const char* name, uint32_t routine, Prepare prepare, Args args, Ours ours, After after,
                  bool result = true, uint64_t calls = kCalls)
{
    if (!available())
    {
        return;
    }
    FpuAsTheGame fpu;
    Original& o = original();
    Random random;
    Comparison comparison(name);
    auto sky = std::make_unique<Sky>();
    for (uint64_t call = 0; call < calls; ++call)
    {
        sky->scatter(random);
        prepare(random, *sky);
        sky->copy();
        Arguments a;
        a.self = address(sky->theirs(0));
        args(*sky, a);
        comparison.call();
        const OriginalResult theirs = o.image.callThis(routine, a.self, a.stack.data(), a.count);
        const uint32_t ourResult = ours(*sky);
        if (theirs.exception != 0)
        {
            comparison.skip();
            while (!sky->w.messages.empty())
            {
                sky->w.messages.take();
            }
            continue;
        }
        if (result)
        {
            comparison.same(ourResult, theirs.eax, "the result", call);
        }
        after(*sky, comparison, call);
        sky->compare(comparison, call);
    }
    comparison.check();
    std::string kinds;
    for (size_t kind = 0; kind < sky->sent.size(); ++kind)
    {
        if (sky->sent[kind] != 0)
        {
            kinds += text(" %02X: %u", static_cast<unsigned>(kind), sky->sent[kind]);
        }
    }
    MESSAGE(std::string(name) << ": the messages compared by kind:" << kinds << "; launches: " << sky->launched);
}

void nothingAfter(Sky&, Comparison&, uint64_t) {}
} // namespace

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
                a.target.set(&sky.aircraft(sky.pick(r, 0)));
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
            // (The attacks on the ground look for their object again: M6b step 7.)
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
