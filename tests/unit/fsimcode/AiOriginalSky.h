// The small sky of AiCombatOriginalTests.cpp, AiAttackOriginalTests.cpp and AiOrdersOriginalTests.cpp (Windows x86,
// with REBORN_GAME_DIR; .claude/docs/ai.md "What verifies the AI aircraft's part"): five AI aircraft in flights of both
// sides, the player, two missiles and, for the attacks, ground objects, the wingmen's radio, the same in the original's
// layout and in this code's, the original's routines it calls led here, and the comparison of one routine over many
// random skies.
#pragma once

#include "core/Pose.h"
#include "data/FsimTables.h"
#include "data/SimTables.h"
#include "data/WeaponTables.h"
#include "sim/AiAircraft.h"
#include "sim/GameData.h"
#include "sim/GroundObjects.h"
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

namespace reborn::test::aisky
{

using namespace reborn;
using namespace reborn::core;
using namespace reborn::core::fixed;
using namespace reborn::sim;
using namespace reborn::test::aicode;
using reborn::test::OriginalImage;
using reborn::test::OriginalResult;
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
constexpr uint32_t kPlayerReceive = 0x453CE0;  // the player's (message*): a wingman's message passed on to it
// The routines led here.
constexpr uint32_t kFindObject = 0x42E490;   // cdecl (id)
constexpr uint32_t kLineOfSight = 0x4127A0;  // cdecl (from*, to*, hit*)
constexpr uint32_t kQueueMessage = 0x42E9E0; // cdecl (from, to, kind, argument)
constexpr uint32_t kGroundRegion = 0x412BF0; // cdecl (position*, detail)
constexpr uint32_t kLaunch = 0x441D10;       // the stations', thiscall (aircraft*, target*, station)
constexpr uint32_t kNewObject = 0x434D40;    // cdecl (size)
constexpr uint32_t kMakeAimed = 0x450E20;    // a shell's, thiscall (along*, muzzle*, weapon*, shooter*, steps)
constexpr uint32_t kAddObject = 0x42E120;    // cdecl (object*)
// Led here for the attacks on the ground.
constexpr uint32_t kFindNearest = 0x403A90;    // cdecl (reference* out, z, x, radius, flags, not flags)
constexpr uint32_t kOperatorNew = 0x432030;    // cdecl (size)
constexpr uint32_t kSchedule = 0x456810;       // an event's, thiscall (delay)
constexpr uint32_t kMaxHeightAlong = 0x412EA0; // cdecl (from*, to*)
constexpr uint32_t kMakeShell = 0x450B90;      // thiscall on the object (shooter*, offset*, weapon type*)
constexpr uint32_t kMakeDropBody = 0x413AB0;   // thiscall on the object (shooter*, offset*, weapon type*, target*)
// The memory.
constexpr uint32_t kAiAircraftVtable = 0x45E710;
constexpr uint32_t kMissileVtable = 0x45E4B0;
constexpr uint32_t kGroundObjectVtable = 0x45E068;
constexpr uint32_t kTargetClaimVtable = 0x45E288;
constexpr uint32_t kAircraftTypes = 0x4663E0; // of 0x63 bytes
constexpr uint32_t kAircraftTypeSize = 0x63;
constexpr uint32_t kTypeStationLayout = 0x5B; // in a type's record: the stations' layout's address
constexpr uint32_t kFormatVersion = 0x4643F8;
constexpr uint32_t kClock = 0x462B70;
constexpr uint32_t kRandomSeed = 0x465768;
constexpr uint32_t kObjectListHead = 0x482450;
constexpr uint32_t kPlayer = 0x481D50;
constexpr uint32_t kSideTables = 0x468FD0; // 8 addresses; a table's count at +1
constexpr uint32_t kRadioState = 0x481C58; // the wingmen's radio: its timer (32 bits), 3 places of 6 bytes
constexpr uint32_t kFtolImport = 0x51C488;
constexpr std::array<uint32_t, 4> kVersions{0x30314D46, 0x31314D46, 0x32314D46, 0x35314D46}; // "FM10".."FM15"
constexpr uint32_t kRadarModeSize = 0x10;

constexpr size_t kAiCount = 5;
constexpr size_t kMissileCount = 2;
constexpr uint32_t kMissileTarget = 0xB0; // in a missile, an address
constexpr size_t kAiSize = 0x256;
constexpr size_t kGroundMost = 8;        // ground objects in a sky at most
constexpr size_t kGroundSize = 0xC0;     // a ground object's bytes (0xBF)
constexpr uint32_t kGroundKind = 0x7F;   // in an object: its kind (32 bits)
constexpr uint32_t kGroundClaim = 0xA2;  // in a ground object: its claim (16 bits)
constexpr uint32_t kGroundKinds = 0x140; // the kinds the sky's ground objects are, eight from it
constexpr uint32_t kClaimAttacker = 0xC; // in a claim's event: the attacker's and the target's references
constexpr uint32_t kClaimTarget = 0x10;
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

// A weapon made by the original's release.
struct Released
{
    uint32_t shooter;
    uint32_t weapon;
    uint32_t target; // a drop body's
    Vector3s offset; // its station's place
    bool dropped;
};

// An event scheduled: its memory and its delay.
struct Scheduled
{
    uint32_t event;
    uint32_t delay;
};

// What the original's routines called outside, and the sky they look up in.
struct Told
{
    World* world = nullptr;
    // Ids with the original's objects.
    std::array<std::pair<uint16_t, uint32_t>, kAiCount + 1 + kMissileCount + kGroundMost> known{};
    std::vector<Message> messages;
    std::vector<Launch> launches;
    std::vector<AimedShell> shells;
    std::vector<Released> released;
    std::vector<Scheduled> scheduled;
    uint32_t playerTold = 0;
    uint32_t playerReceiveAt = 0; // the original's routine, where the image has it
    std::array<uint32_t, 0x40> made{};
    // The memory the original's events take (OperatorNew), and how much of it is taken.
    std::array<std::array<uint32_t, 8>, 16> news{};
    size_t newsTaken = 0;
    // The sky's ground objects with the original's, for the search.
    std::vector<std::pair<GroundObject*, uint8_t*>> grounds;
    GroundStore* store = nullptr;
};

inline Told& told()
{
    static Told t;

    return t;
}

inline uint32_t __cdecl hookFindObject(uint32_t id)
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

inline int32_t __cdecl hookLineOfSight(const Vector3i* from, const Vector3i* to, Vector3i*)
{
    Vector3i a;
    Vector3i b;

    std::memcpy(&a, from, sizeof a);
    std::memcpy(&b, to, sizeof b);

    return lineOfSight(*told().world, a, b) ? 1 : 0;
}

inline void __cdecl hookQueueMessage(uint32_t from, uint32_t to, int32_t kind, uint32_t arg)
{
    told().messages.push_back({static_cast<uint16_t>(from), static_cast<uint16_t>(to), static_cast<int16_t>(kind),
                               static_cast<int16_t>(arg)});
}

// No map here: the ground at 0 on both sides.
inline int32_t __cdecl hookGroundRegion(const void*, int32_t)
{
    return 0;
}

// The launch's effect on the station, as this code's Stations::launch leaves it (WeaponsOriginalTests.cpp compares the
// routine itself).
inline void __fastcall hookLaunch(uint8_t* stations, void*, uint32_t aircraft, uint32_t target, int32_t n)
{
    told().launches.push_back({aircraft, target, n});

    uint8_t* station = stations + (at::kStation - at::kStations) + 6 * n;
    uint16_t count = 0;
    uint32_t weapon = 0;

    std::memcpy(&count, station, 2);
    std::memcpy(&weapon, station + 2, 4);

    // Nothing without a guided body there (its kind's category 4: the record's kind at +1).
    uint32_t kind = 0;

    if (weapon != 0)
    {
        std::memcpy(&kind, reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(weapon)) + 1, 4);
    }

    if (weapon == 0 || count == 0 || (kind & 0xFFFFFF00u) != 0x400)
    {
        return;
    }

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

inline void* __cdecl hookNewObject(uint32_t)
{
    return told().made.data();
}

inline void* __fastcall hookMakeAimed(void* self, void*, const int16_t* along, const Vector3i* muzzle, uint32_t weapon,
                                      uint32_t shooter, int32_t steps)
{
    AimedShell shell{{along[0], along[1], along[2]}, {}, weapon, shooter, steps};

    std::memcpy(&shell.muzzle, muzzle, sizeof shell.muzzle);
    told().shells.push_back(shell);

    return self;
}

inline void __cdecl hookAddObject(const void*) {}

// The nearest ground object by this code's search over the sky's, as the original holds their claims now; the
// reference's counts are left alone (every object of the sky is held many times).
inline void __cdecl hookFindNearest(uint32_t* out, int32_t z, int32_t x, int32_t radius, uint32_t flags,
                                    uint32_t notFlags)
{
    Told& t = told();
    std::array<int16_t, kGroundMost> own{};

    for (size_t i = 0; i < t.grounds.size(); ++i)
    {
        own[i] = t.grounds[i].first->claimEnd;
        std::memcpy(&t.grounds[i].first->claimEnd, t.grounds[i].second + kGroundClaim, 2);
    }

    const NearestGround found = findNearestGround(t.store->cells, t.world->game.kinds, z, x, radius,
                                                  static_cast<uint16_t>(flags), static_cast<uint16_t>(notFlags));
    uint32_t theirs = 0;

    for (size_t i = 0; i < t.grounds.size(); ++i)
    {
        t.grounds[i].first->claimEnd = own[i];

        if (found.object == t.grounds[i].first)
        {
            theirs = address(t.grounds[i].second);
        }
    }

    *out = theirs;
}

inline void* __cdecl hookOperatorNew(uint32_t)
{
    Told& t = told();

    return t.newsTaken < t.news.size() ? t.news[t.newsTaken++].data() : nullptr;
}

inline void __fastcall hookSchedule(void* event, void*, uint32_t delay)
{
    told().scheduled.push_back({address(event), delay});
}

// No map here: the ground's highest at 0.
inline int32_t __cdecl hookMaxHeightAlong(const void*, const void*)
{
    return 0;
}

inline void* __fastcall hookMakeShell(void* self, void*, uint32_t shooter, const int16_t* offset, uint32_t weapon)
{
    told().released.push_back({shooter, weapon, 0, {offset[0], offset[1], offset[2]}, false});
    return self;
}

inline void* __fastcall hookMakeDropBody(void* self, void*, uint32_t shooter, const int16_t* offset, uint32_t weapon,
                                         uint32_t target)
{
    told().released.push_back({shooter, weapon, target, {offset[0], offset[1], offset[2]}, true});
    return self;
}

inline uint32_t __fastcall playerClass(void*, void*)
{
    return 0x3005;
}

// A wingman's message passed on to the player: the original's own (the radio's call, the launch's warning).
inline void __fastcall playerReceive(void* self, void*, const void* message)
{
    ++told().playerTold;

    using Receive = void(__fastcall*)(void*, void*, const void*);
    const Receive receive = reinterpret_cast<Receive>(static_cast<uintptr_t>(told().playerReceiveAt));

    receive(self, nullptr, message);
}

// The axes the player is measured by: its flight path's.
inline const void* __fastcall playerAxes(void*, void*)
{
    return &told().world->player.flightPose().axes;
}

inline const std::array<const void*, 32>& playerTable()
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
    std::unique_ptr<GroundStore> ground = std::make_unique<GroundStore>();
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

inline Original& original()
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
        o->lead(kGroundRegion, reinterpret_cast<const void*>(&hookGroundRegion));
        o->lead(kLaunch, reinterpret_cast<const void*>(&hookLaunch));
        o->lead(kNewObject, reinterpret_cast<const void*>(&hookNewObject));
        o->lead(kMakeAimed, reinterpret_cast<const void*>(&hookMakeAimed));
        o->lead(kAddObject, reinterpret_cast<const void*>(&hookAddObject));
        o->lead(kFindNearest, reinterpret_cast<const void*>(&hookFindNearest));
        o->lead(kOperatorNew, reinterpret_cast<const void*>(&hookOperatorNew));
        o->lead(kSchedule, reinterpret_cast<const void*>(&hookSchedule));
        o->lead(kMaxHeightAlong, reinterpret_cast<const void*>(&hookMaxHeightAlong));
        o->lead(kMakeShell, reinterpret_cast<const void*>(&hookMakeShell));
        o->lead(kMakeDropBody, reinterpret_cast<const void*>(&hookMakeDropBody));
        o->world = std::make_unique<World>(o->game);
        o->ground->reset(nullptr, &o->game.kinds, 3);
        o->world->groundStore = o->ground.get();
        told().world = o->world.get();
        told().store = o->ground.get();
        told().playerReceiveAt = o->mapped(kPlayerReceive);

        return o;
    }();

    return *loaded;
}

inline bool available()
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
        w.events.clear();
        grounds.clear();
        told().grounds.clear();
        o.ground->reset(nullptr, &o.game.kinds, 3);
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

        randomRadio(r);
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

    // Ground objects of kinds with random flags near a point (the map's cells' own coordinates are not below 0), in
    // this code's store and in the original's layout; some claimed already.
    void addGround(Random& r, size_t count, const Vector3i& at, int32_t reach)
    {
        for (uint32_t k = 0; k < 8; ++k)
        {
            uint16_t flags = r.chance(90) ? uint16_t{0x8} : uint16_t{0};

            flags = static_cast<uint16_t>(flags | (r.chance(50) ? 0x4 : 0) | (r.chance(25) ? 0x100 : 0) |
                                          (r.chance(25) ? 0x200 : 0));
            o.game.kinds[kGroundKinds + k].flags = flags;
        }

        for (size_t i = 0; i < count && grounds.size() < kGroundMost; ++i)
        {
            GroundObject* const g = w.newGroundObject();

            g->kind = kGroundKinds + static_cast<uint32_t>(r.range(0, 7));
            g->side = static_cast<uint8_t>(r.range(1, 2));
            g->health = r.chance(90) ? r.range(1, 200) : r.range(-5, 0);
            g->flags = kObjectOnGround | (o.game.kinds[g->kind].flags & 0xFu) |
                       (r.chance(50) ? uint32_t{kObjectSteps} : 0u) | (r.chance(10) ? uint32_t{kObjectMoving} : 0u);
            g->pose.axes = identityAxes();
            g->pose.position = {std::max(at.x + r.range(-reach, reach), 0x1000), r.range(0, 0x800),
                                std::max(at.z + r.range(-reach, reach), 0x1000)};
            g->velocity = (g->flags & kObjectMoving) != 0 ? Vector3s{static_cast<int16_t>(r.range(-30, 30)), 0,
                                                                     static_cast<int16_t>(r.range(-30, 30))}
                                                          : Vector3s{};
            g->claimEnd = r.chance(70) ? int16_t{0}
                                       : (r.chance(50) ? int16_t{-1} : static_cast<int16_t>(r.range(-0x8000, 0x7FFF)));

            const uint32_t flags = g->flags;

            addGroundObject(w, *g);
            g->flags = flags | (r.chance(95) ? uint32_t{kObjectAlive} : 0u);
            grounds.push_back(g);
        }
    }

    // The original's side made the same.
    void copy()
    {
        Told& t = told();

        t.messages.clear();
        t.launches.clear();
        t.shells.clear();
        t.released.clear();
        t.scheduled.clear();
        t.newsTaken = 0;
        t.grounds.clear();
        t.playerTold = 0;

        for (size_t i = 0; i < o.ground->claims.size(); ++i)
        {
            goingBefore[i] = o.ground->claims[i].going;
        }

        targetBefore = theirsOf(ai[0]->target.get());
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
            write(bytes, at::kNumber, a.number);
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

        for (size_t i = 0; i < kGroundMost; ++i)
        {
            t.known[kAiCount + 1 + kMissileCount + i] = {0, 0};
        }

        for (size_t i = 0; i < grounds.size(); ++i)
        {
            uint8_t* const bytes = groundBytes_[i].data();
            const GroundObject& g = *grounds[i];

            std::memset(bytes, 0, kGroundSize);
            write(bytes, at::kVtable, o.mapped(kGroundObjectVtable));
            write(bytes, at::kRefCount, kManyHolds);
            write(bytes, at::kNext, theirsOf(g.next()));
            write(bytes, at::kId, g.id);
            write(bytes, at::kSide, g.side);
            write(bytes, at::kPose, g.pose.axes);
            write(bytes, at::kPose + 0x12, g.pose.position);
            write(bytes, kGroundKind, g.kind);
            write(bytes, at::kHealth, g.health);
            write(bytes, at::kFlags, g.flags);
            write(bytes, at::kSpeed, g.speed);
            write(bytes, at::kVelocity, g.velocity);
            write(bytes, kGroundClaim, g.claimEnd);
            t.known[kAiCount + 1 + kMissileCount + i] = {g.id, address(bytes)};
            t.grounds.emplace_back(grounds[i], bytes);
        }

        o.put(kObjectListHead, theirsOf(w.objects.first()));
        putRadio(w.radio);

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
            c.same(launch.target, targetBefore, "a launch's target", call);
            c.same(launch.aircraft, address(theirs(0)), "a launch's aircraft", call);
            ++launched;
        }

        compareGround(c, call);
        compareRadio(c, call);
    }

    // The wingmen's radio in the original's layout.
    void putRadio(const WingmenRadio& radio)
    {
        o.put(kRadioState, radio.timer);

        for (size_t i = 0; i < WingmenRadio::kPlaces; ++i)
        {
            const uint32_t place = kRadioState + 4 + 6 * static_cast<uint32_t>(i);

            o.put(place, radio.places[i].member);
            o.put(place + 1, radio.places[i].call);
            o.put(place + 2, radio.places[i].timer);
        }
    }

    void compareRadio(Comparison& c, uint64_t call)
    {
        const WingmenRadio& radio = w.radio;

        c.same(radio.timer, o.get<int32_t>(kRadioState), "the radio's time", call);

        for (size_t i = 0; i < WingmenRadio::kPlaces; ++i)
        {
            const uint32_t place = kRadioState + 4 + 6 * static_cast<uint32_t>(i);

            c.same(radio.places[i].member, o.get<uint8_t>(place), "a radio place's member", call);
            c.same(radio.places[i].call, o.get<uint8_t>(place + 1), "a radio place's call", call);
            c.same(radio.places[i].timer, o.get<int32_t>(place + 2), "a radio place's time", call);
            calls += radio.places[i].timer == WingmenRadio::kShown ? 1u : 0u;
        }
    }

    // Some places taken by the sky's members (their numbers + 1), some calls still shown (none just said).
    void randomRadio(Random& r)
    {
        WingmenRadio& radio = w.radio;

        radio.timer = r.chance(40) ? 0 : r.range(1, WingmenRadio::kShown - 1);

        for (WingmenRadio::Place& place : radio.places)
        {
            place.member = r.chance(30) ? uint8_t{0} : static_cast<uint8_t>(r.range(1, 5));
            place.call = static_cast<uint8_t>(r.range(0, static_cast<int32_t>(kRadioCalls) - 1));
            place.timer = r.chance(50) ? 0 : r.range(1, WingmenRadio::kShown - 1);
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

        for (size_t i = 0; i < grounds.size(); ++i)
        {
            if (object == grounds[i])
            {
                return address(groundBytes_[i].data());
            }
        }

        return 0;
    }

    // This code's object of one of the original's; null for none.
    SimObject* oursOf(uint32_t theirs)
    {
        for (size_t i = 0; i <= kAiCount; ++i)
        {
            if (theirs == address(this->theirs(i)))
            {
                return &aircraft(i);
            }
        }

        for (size_t i = 0; i < grounds.size(); ++i)
        {
            if (theirs == address(groundBytes_[i].data()))
            {
                return grounds[i];
            }
        }

        return nullptr;
    }

    // The claims and the claims' events made, the weapons released, against the original's.
    void compareGround(Comparison& c, uint64_t call)
    {
        const Told& t = told();

        for (size_t i = 0; i < grounds.size(); ++i)
        {
            c.same(grounds[i]->claimEnd, read<int16_t>(groundBytes_[i].data(), kGroundClaim), "a ground object's claim",
                   call);
        }

        // The claims' events made in the call (this code's take the first free slots, in turn).
        size_t made = 0;

        for (size_t i = 0; i < o.ground->claims.size(); ++i)
        {
            const TargetClaim& claim = o.ground->claims[i];

            if (!claim.going || goingBefore[i])
            {
                continue;
            }

            if (made < t.scheduled.size())
            {
                const auto* event = reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(t.scheduled[made].event));

                c.same(theirsOf(claim.attacker.get()), read<uint32_t>(event, kClaimAttacker), "a claim's attacker",
                       call);
                c.same(theirsOf(claim.target.get()), read<uint32_t>(event, kClaimTarget), "a claim's target", call);
                c.same(TargetClaim::kPeriod, t.scheduled[made].delay, "a claim's delay", call);
                c.same(claim.due(), w.clock + TargetClaim::kPeriod, "a claim's time", call);
                ++claimsMade;
            }

            ++made;
        }

        c.same(static_cast<int64_t>(made), static_cast<int64_t>(t.scheduled.size()), "the claims made", call);

        // The weapons released: this code's shells and drop bodies in its world (taken out again), the original's made
        // by its release.
        std::vector<SimObject*> ours;

        for (SimObject* object = w.objects.first(); object != nullptr; object = object->next())
        {
            const Weapon* const weapon = object->weapon();

            if (weapon != nullptr && (weapon->shell() != nullptr || weapon->dropBody() != nullptr))
            {
                ours.push_back(object);
            }
        }

        c.same(static_cast<int64_t>(ours.size()), static_cast<int64_t>(t.released.size()), "the weapons released",
               call);

        for (size_t i = 0; i < ours.size() && i < t.released.size(); ++i)
        {
            const Released& theirs = t.released[i];
            const Weapon& weapon = *ours[i]->weapon();

            c.same(o.weapon(weapon.weaponType), theirs.weapon, "a released weapon's type", call);
            c.same(theirs.shooter, theirsOf(&aircraft(0)), "a released weapon's shooter", call);

            const DropBody* const body = weapon.dropBody();

            c.same(body != nullptr, theirs.dropped, "a drop body released", call);

            if (body != nullptr && theirs.dropped)
            {
                // As this code makes it of the original's arguments (the making is compared by itself): its station
                // and its target.
                DropBody expected;

                expected.make(w, aircraft(0), theirs.offset, weapon.weaponType, oursOf(theirs.target));
                c.same(body->deceleration, expected.deceleration, "a drop body's braking", call);
                c.same(body->pose.position.x, expected.pose.position.x, "a drop body's place", call);
                c.same(body->pose.position.y, expected.pose.position.y, "a drop body's place", call);
                c.same(body->pose.position.z, expected.pose.position.z, "a drop body's place", call);
                ++drops;
            }

            ++releases;
        }

        for (SimObject* object : ours)
        {
            w.objects.remove(*object);
        }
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
    std::vector<GroundObject*> grounds;
    std::array<bool, GroundStore::kMaxClaims> goingBefore{};
    uint32_t targetBefore = 0; // the first aircraft's as the call begins: what it launches at
    uint32_t claimsMade = 0;
    uint32_t releases = 0;
    uint32_t drops = 0;
    uint32_t calls = 0; // the radio's places that say a call anew after a call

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
        for (TargetClaim& claim : o.ground->claims)
        {
            claim.attacker.set(nullptr);
            claim.target.set(nullptr);
        }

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
        a.number = static_cast<uint8_t>(r.range(0, 3));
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
    std::array<std::array<uint8_t, kGroundSize>, kGroundMost> groundBytes_{};
};

constexpr uint64_t kCalls = 40000;

// A gun at the first station, as every type of the game has (another weapon there would divide by its speed of 0).
inline void gunAtFirstStation(Random& r, AiAircraft& a)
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
inline void besideTheFlight(Random& r, Sky& sky)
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

    MESSAGE(std::string(name) << ": the messages compared by kind:" << kinds << "; launches: " << sky->launched
                              << "; claims made: " << sky->claimsMade << "; weapons released: " << sky->releases << " ("
                              << sky->drops << " drop bodies); radio calls: " << sky->calls);
}

inline void nothingAfter(Sky&, Comparison&, uint64_t) {}
} // namespace reborn::test::aisky
