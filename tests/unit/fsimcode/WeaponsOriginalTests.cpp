// sim's weapons in the air against the original's own routines, run from the player's FSIM.LBB (Windows x86, with the
// game folder given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): each object's making, its step
// and its moves over random states of the object, its shooter and the flight, for every weapon type of the player's
// file
// (.claude/docs/weapons.md "Shells and rockets"). The tests write the same state into an object of the original's
// layout and into this code's, run both and compare every field. What the original calls outside is led into this test:
// its collision check runs this program's own on the original's object (compared elsewhere), an explosion is kept.
#include "core/Pose.h"
#include "data/FsimTables.h"
#include "data/SimTables.h"
#include "data/WeaponTables.h"
#include "sim/Aircraft.h"
#include "sim/DropBody.h"
#include "sim/GameData.h"
#include "sim/GuidedBody.h"
#include "sim/SeekerPick.h"
#include "sim/Sensors.h"
#include "sim/Shell.h"
#include "sim/TerrainAhead.h"
#include "sim/WeaponStore.h"
#include "sim/World.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace reborn;
using namespace reborn::core::fixed;
using namespace reborn::sim;
using reborn::test::OriginalImage;
using reborn::test::OriginalResult;

namespace
{
// The routines: thiscall on the object.
constexpr uint32_t kMakeShell = 0x450B90;      // (shooter*, offset*, weapon type*)
constexpr uint32_t kMakeAimedShell = 0x450E20; // (axis*, position*, weapon type*, shooter*, steps)
constexpr uint32_t kShellStep = 0x451060;
constexpr uint32_t kMakeDropBody = 0x413AB0; // (shooter*, offset*, weapon type*, target*)
constexpr uint32_t kDropBodyStep = 0x413F60;
constexpr uint32_t kMakeGuidedBody = 0x41F080; // (launcher*, offset*, axis*, target*, weapon type*, owner*)
constexpr uint32_t kGuidedBodyStep = 0x41F590;
constexpr uint32_t kGuidedBodyReceive = 0x420110; // (message*: the kind at +8, 16 bits)
constexpr uint32_t kRelease = 0x441E70;           // thiscall on the stations (aircraft*, station, target*)
constexpr uint32_t kLaunch = 0x441D10;            // thiscall on the stations (aircraft*, target*, station)
constexpr uint32_t kOldStep = 0x434CD0;
constexpr uint32_t kFlightModelStep = 0x434D00;
// What they call outside, led into this test.
constexpr uint32_t kCollisionCheck = 0x411A90; // thiscall on the collision (object*)
constexpr uint32_t kExplode = 0x42FA60;        // cdecl (source*, position*, warhead*, hit*)
constexpr uint32_t kNewObject = 0x434D40;      // cdecl (size)
constexpr uint32_t kNewDrawn = 0x419E00;       // cdecl (size): a trail's
constexpr uint32_t kAddObject = 0x42E120;      // cdecl (object*)
constexpr uint32_t kSeekerPick = 0x4457B0;     // cdecl (flags, cosine, distance, seeker*, current*, direction*)
constexpr uint32_t kTerrainAhead = 0x4150E0;   // thiscall (steepest, height*, floor, ground)
constexpr uint32_t kSendMessage = 0x42E9E0;    // cdecl (from, to, kind, argument)
constexpr uint32_t kOperatorDelete = 0x432040; // cdecl (block)
// The memory.
constexpr uint32_t kClock = 0x462B70;
constexpr uint32_t kFormatVersion = 0x4643F8;
constexpr uint32_t kRandomSeed = 0x465768;
constexpr uint32_t kSunLight = 0x51AFBB;     // 16 bits
constexpr uint32_t kSunDirection = 0x51AFC5; // 3 of 16 bits
constexpr uint32_t kPlayer = 0x481D50;
constexpr uint32_t kStoresDrag = 0x463CE0;
constexpr uint32_t kObjectKinds = 0x47E9A8; // of 0x12 bytes: the flags at +0xA, the health at +0xC
constexpr uint32_t kObjectKindSize = 0x12;
constexpr std::array<uint32_t, 4> kVersions{0x30314D46, 0x31314D46, 0x32314D46, 0x35314D46}; // "FM10".."FM15"

// An object's fields.
namespace at
{
constexpr uint32_t kHolds = 0x4;
constexpr uint32_t kId = 0x10;
constexpr uint32_t kSide = 0x12;
constexpr uint32_t kPose = 0x13; // the axes, then the position at +0x12
constexpr uint32_t kDrawn = 0x31;
constexpr uint32_t kPoseFine = 0x4F; // the axes (36 bytes), then the position at +0x24
constexpr uint32_t kKind = 0x7F;
constexpr uint32_t kHealth = 0x83;
constexpr uint32_t kFlags = 0x87;
constexpr uint32_t kEcm = 0x8C;
constexpr uint32_t kSpeed = 0x91;
constexpr uint32_t kVelocity = 0x95;
constexpr uint32_t kCreated = 0xA2;
constexpr uint32_t kStations = 0x11D; // emptied, the weapon chosen (4), its station, the layout (4), 12 of 6 bytes
constexpr uint32_t kMassFine = 0x324; // the player's
constexpr uint32_t kMass = 0x328;
} // namespace at

// Each weapon's own fields.
namespace shell
{
constexpr uint32_t kLifetime = 0xA6;
constexpr uint32_t kVelocityFine = 0xAA;
constexpr uint32_t kWeapon = 0xB6;
constexpr uint32_t kCollision = 0xBA; // the countdown (16 bits), the flags, the three looks' counters
constexpr uint32_t kShooter = 0xC0;
} // namespace shell

namespace drop
{
constexpr uint32_t kState = 0xA6;
constexpr uint32_t kDirection = 0xA8;
constexpr uint32_t kFallFine = 0xAE;
constexpr uint32_t kWeapon = 0xB2;
constexpr uint32_t kFastestFall = 0xB6;
constexpr uint32_t kNoseTurn = 0xBA;
constexpr uint32_t kDeceleration = 0xBE;
constexpr uint32_t kLevelSpeed = 0xC2;
constexpr uint32_t kAge = 0xC6;
constexpr uint32_t kLevelSteps = 0xCA;
constexpr uint32_t kReleaseX = 0xCE;
constexpr uint32_t kReleaseZ = 0xD2;
constexpr uint32_t kCollision = 0xD6;
constexpr uint32_t kShooter = 0xDC;
} // namespace drop

namespace guided
{
constexpr uint32_t kAge = 0xA6;
constexpr uint32_t kTerrainIn = 0xAA;
constexpr uint32_t kState = 0xAE;
constexpr uint32_t kTarget = 0xB0;
constexpr uint32_t kOwner = 0xB4;
constexpr uint32_t kTargetDistance = 0xB8;
constexpr uint32_t kHoldHeight = 0xBC;
constexpr uint32_t kCollision = 0xC0;
constexpr uint32_t kWeapon = 0xC6;
constexpr uint32_t kMotor = 0xCA;
constexpr uint32_t kShooter = 0xCE;
} // namespace guided

constexpr uint64_t kCalls = 200000;

class Random
{
public:
    uint32_t next()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;

        return state_;
    }

    int32_t range(int32_t low, int32_t high) // low..high
    {
        return low + static_cast<int32_t>(next() % static_cast<uint32_t>(high - low + 1));
    }

    int16_t shortRange(int32_t low, int32_t high)
    {
        return static_cast<int16_t>(range(low, high));
    }

    bool chance(uint32_t percent)
    {
        return next() % 100 < percent;
    }

private:
    uint32_t state_ = 0x57656170u;
};

class Comparison
{
public:
    explicit Comparison(const char* name) : name_(name) {}

    void call()
    {
        ++calls_;
    }

    void skip()
    {
        ++skipped_;
    }

    // A call that reached the part the case is about: some must.
    void reached()
    {
        ++reached_;
    }

    void same(int64_t ours, int64_t theirs, const char* field, uint64_t call)
    {
        if (ours == theirs)
        {
            return;
        }

        if (call != lastDifferent_)
        {
            lastDifferent_ = call;
            ++differences_;
        }

        if (first_.empty())
        {
            char buffer[256];

            std::snprintf(buffer, sizeof buffer, "call %llu, %s: ours %lld, the original's %lld",
                          static_cast<unsigned long long>(call), field, static_cast<long long>(ours),
                          static_cast<long long>(theirs));
            first_ = buffer;
        }
    }

    void check() const
    {
        MESSAGE(std::string(name_) << ": " << calls_ << " calls, " << reached_ << " with an event looked for, "
                                   << skipped_ << " skipped (a fault in the original)");

        if (differences_ != 0)
        {
            MESSAGE(std::string(name_) << ": " << differences_ << " differ, the first: " << first_);
        }

        CHECK(calls_ > 0);
        CHECK(reached_ > 0);
        CHECK(skipped_ < calls_ / 2);
        CHECK(differences_ == 0);
    }

private:
    const char* name_;
    uint64_t calls_ = 0;
    uint64_t reached_ = 0;
    uint64_t skipped_ = 0;
    uint64_t differences_ = 0;
    uint64_t lastDifferent_ = ~uint64_t{0};
    std::string first_;
};

uint32_t address(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

std::optional<std::vector<uint8_t>> readWhole(const std::string& path)
{
    std::FILE* file = nullptr;

    if (fopen_s(&file, path.c_str(), "rb") != 0 || file == nullptr)
    {
        return std::nullopt;
    }

    std::vector<uint8_t> bytes;
    uint8_t buffer[65536];
    size_t got = 0;

    while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
    {
        bytes.insert(bytes.end(), buffer, buffer + got);
    }

    std::fclose(file);

    return bytes;
}

// The object of the original's layout, in this test's memory or the image's.
class Block
{
public:
    explicit Block(uint8_t* bytes) : bytes_(bytes) {}

    uint32_t self() const
    {
        return address(bytes_);
    }

    template <typename T>
    void put(uint32_t place, const T& value)
    {
        std::memcpy(bytes_ + place, &value, sizeof(T));
    }

    template <typename T>
    T get(uint32_t place) const
    {
        T value{};

        std::memcpy(&value, bytes_ + place, sizeof(T));

        return value;
    }

    void putObject(const SimObject& object)
    {
        put(at::kHolds, 1);
        put(at::kId, object.id);
        put(at::kSide, object.side);
        put(at::kPose, object.pose.axes);
        put(at::kPose + 0x12, object.pose.position);
        put(at::kDrawn, object.drawn.axes);
        put(at::kDrawn + 0x12, object.drawn.position);
        put(at::kPoseFine, object.poseFine.axes);
        put(at::kPoseFine + 0x24, object.poseFine.position);
        put(at::kKind, object.kind);
        put(at::kHealth, object.health);
        put(at::kFlags, object.flags);
        put(at::kEcm, object.ecm);
        put(at::kSpeed, object.speed);
        put(at::kVelocity, object.velocity);
    }

    void compareObject(const SimObject& object, Comparison& c, uint64_t call) const
    {
        c.same(object.id, get<uint16_t>(at::kId), "the id", call);
        c.same(object.side, get<uint8_t>(at::kSide), "the side", call);

        for (uint32_t a = 0; a < 3; ++a)
        {
            compare(object.pose.axes.axis[a], at::kPose + 6 * a, "an axis", c, call);
            compare(object.drawn.axes.axis[a], at::kDrawn + 6 * a, "a drawn axis", c, call);
            compare(object.poseFine.axes.axis[a], at::kPoseFine + 12 * a, "a fine axis", c, call);
        }

        compare(object.pose.position, at::kPose + 0x12, "the position", c, call);
        compare(object.drawn.position, at::kDrawn + 0x12, "the drawn position", c, call);
        compare(object.poseFine.position, at::kPoseFine + 0x24, "the fine position", c, call);
        c.same(object.kind, get<uint32_t>(at::kKind), "the kind", call);
        c.same(object.health, get<int32_t>(at::kHealth), "the health", call);
        c.same(object.flags, get<uint32_t>(at::kFlags), "the flags", call);
        c.same(object.speed, get<int32_t>(at::kSpeed), "the speed", call);
        compare(object.velocity, at::kVelocity, "the velocity", c, call);
    }

    void putCollision(uint32_t place, const Collision& collision)
    {
        put(place, collision.countdown);
        put(place + 2, collision.flags);
        put(place + 3, collision.groundIn);
        put(place + 4, collision.cellObjectsIn);
        put(place + 5, collision.objectsIn);
    }

    void compareCollision(const Collision& collision, uint32_t place, Comparison& c, uint64_t call) const
    {
        c.same(collision.countdown, get<int16_t>(place), "the collision's countdown", call);
        c.same(collision.flags, get<uint8_t>(place + 2), "the collision's flags", call);
        c.same(collision.groundIn, get<uint8_t>(place + 3), "the ground's look", call);
        c.same(collision.cellObjectsIn, get<uint8_t>(place + 4), "the cells' look", call);
        c.same(collision.objectsIn, get<uint8_t>(place + 5), "the objects' look", call);
    }

    void compare(const Vector3s& v, uint32_t place, const char* what, Comparison& c, uint64_t call) const
    {
        c.same(v.x, get<int16_t>(place), what, call);
        c.same(v.y, get<int16_t>(place + 2), what, call);
        c.same(v.z, get<int16_t>(place + 4), what, call);
    }

    void compare(const Vector3i& v, uint32_t place, const char* what, Comparison& c, uint64_t call) const
    {
        c.same(v.x, get<int32_t>(place), what, call);
        c.same(v.y, get<int32_t>(place + 4), what, call);
        c.same(v.z, get<int32_t>(place + 8), what, call);
    }

private:
    uint8_t* bytes_;
};

class Target final : public SimObject
{
};

class OtherAircraft final : public Aircraft
{
};

// An object that guides one of its own, or not.
class Guide final : public SimObject
{
public:
    bool guides = false;

    SimObject* radarTarget(World&) override
    {
        return guides ? this : nullptr;
    }
};

// What the original's routines called outside.
struct Told
{
    std::array<std::array<uint8_t, 0x2A0>, 4> made{}; // the memory of the objects made, in turn
    size_t madeCount = 0;
    std::vector<Message> messages;
    // This program's objects and the original's of the same.
    std::array<SimObject*, 3> known{};
    std::array<uint32_t, 3> theirs{};
    std::vector<uint32_t> added;
    World* world = nullptr;
    uint32_t explosions = 0;
    uint32_t source = 0;
    uint32_t hit = 0;
    Vector3i at{};
    data::Warhead warhead{};
};

Told& told()
{
    static Told t;

    return t;
}

int32_t __fastcall hookCollisionCheck(uint8_t* collision, void*, uint8_t* object)
{
    const Block look(collision);
    Block theirs(object);
    Collision c;

    c.countdown = look.get<int16_t>(0);
    c.flags = look.get<uint8_t>(2);
    c.groundIn = look.get<uint8_t>(3);
    c.cellObjectsIn = look.get<uint8_t>(4);
    c.objectsIn = look.get<uint8_t>(5);

    Target own;

    own.kind = theirs.get<uint32_t>(at::kKind);
    own.flags = theirs.get<uint32_t>(at::kFlags);
    own.pose.position = theirs.get<Vector3i>(at::kPose + 0x12);
    own.poseFine.position = theirs.get<Vector3i>(at::kPoseFine + 0x24);
    own.velocity = theirs.get<Vector3s>(at::kVelocity);
    own.speed = theirs.get<int32_t>(at::kSpeed);

    const CollisionHit hit = c.check(*told().world, own);

    Block(collision).putCollision(0, c);
    theirs.put(at::kPose + 0x12, own.pose.position);
    theirs.put(at::kPoseFine + 0x24, own.poseFine.position);

    return static_cast<int32_t>(hit);
}

void __cdecl hookExplode(const void* source, const Vector3i* position, const int16_t* warhead, const void* hit)
{
    Told& t = told();

    ++t.explosions;
    t.source = address(source);
    t.hit = address(hit);
    std::memcpy(&t.at, position, sizeof t.at);

    std::array<int16_t, 3> values{};

    std::memcpy(values.data(), warhead, sizeof values);
    t.warhead = {values[0], values[1], values[2]};
}

void* __cdecl hookNewObject(uint32_t)
{
    Told& t = told();

    REQUIRE(t.madeCount < t.made.size());
    t.made[t.madeCount].fill(0);

    return t.made[t.madeCount++].data();
}

uint32_t __cdecl hookSeekerPick(uint32_t seen, int32_t cone, int32_t distance, uint8_t* seeker, uint8_t* current,
                                const int16_t* direction)
{
    Told& t = told();
    Target own;

    own.pose.position = Block(seeker).get<Vector3i>(at::kPose + 0x12);

    SimObject* now = nullptr;

    for (size_t i = 0; i < t.known.size(); ++i)
    {
        now = t.known[i] != nullptr && t.theirs[i] == address(current) ? t.known[i] : now;
    }

    const SimObject* taken = seekerPick(*t.world, seen, static_cast<int16_t>(cone), distance, own, now,
                                        {direction[0], direction[1], direction[2]});

    for (size_t i = 0; i < t.known.size(); ++i)
    {
        if (taken != nullptr && t.known[i] == taken)
        {
            return t.theirs[i];
        }
    }

    return 0;
}

int32_t __fastcall hookTerrainAhead(uint8_t* object, void*, int32_t steepest, int32_t* height, int32_t floor,
                                    int32_t ground)
{
    const Block theirs(object);
    Target own;

    own.pose.axes = theirs.get<Axes>(at::kPose);
    own.pose.position = theirs.get<Vector3i>(at::kPose + 0x12);
    own.velocity = theirs.get<Vector3s>(at::kVelocity);
    own.speed = theirs.get<int32_t>(at::kSpeed);

    int32_t wanted = 0;
    const int32_t steps = terrainAhead(*told().world, own, steepest, wanted, floor, ground);

    std::memcpy(height, &wanted, sizeof wanted);

    return steps;
}

void __cdecl hookSendMessage(uint32_t from, uint32_t to, int32_t kind, uint32_t arg)
{
    told().messages.push_back({static_cast<uint16_t>(from), static_cast<uint16_t>(to), static_cast<int16_t>(kind),
                               static_cast<int16_t>(arg)});
}

void __cdecl hookDelete(void*) {}

// The original's virtual call of what an object's radar guides to: the object says it by its byte past its own.
constexpr uint32_t kGuidesPlace = 0xF8;

uint32_t __fastcall hookRadarTarget(uint8_t* self, void*)
{
    return self[kGuidesPlace] != 0 ? address(self) : 0;
}

const std::array<const void*, 24>& guideTable()
{
    static const std::array<const void*, 24> table = []
    {
        std::array<const void*, 24> t{};

        t[0x3C / 4] = reinterpret_cast<const void*>(&hookRadarTarget);

        return t;
    }();

    return table;
}

void __cdecl hookAddObject(const void* object)
{
    told().added.push_back(address(object));
}

// The game's FSIM.LBB mapped once, its tables, the calls led here, a world without ground or objects.
struct Original
{
    OriginalImage image;
    GameData game;
    std::string error;
    std::unique_ptr<World> world;
    std::unique_ptr<WeaponStore> store;
    std::unique_ptr<TrailStore> trails;
    std::vector<uint8_t> guns; // the types by what they make
    std::vector<uint8_t> bombs;
    std::vector<uint8_t> missiles;
    std::vector<uint8_t> others; // (nothing leaves a station with them)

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

    uint32_t weapon(uint8_t slot)
    {
        return get<uint32_t>(data::kWeaponTypesAddress + 4u * slot);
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

        if (!trig || !tables || !weapons)
        {
            o->error = path + ": the tables cannot be read";
            return o;
        }

        o->game.trig = *trig;
        o->game.tables = *tables;
        o->game.weapons = *weapons;

        for (size_t i = 0; i < weapons->types.size(); ++i)
        {
            const data::WeaponType& type = weapons->types[i];

            if (!type.present)
            {
                continue;
            }

            const uint8_t slot = static_cast<uint8_t>(i);

            switch (type.category())
            {
            case data::WeaponCategory::Gun:
            case data::WeaponCategory::Rocket:
                o->guns.push_back(slot);
                break;
            case data::WeaponCategory::Bomb:
                o->bombs.push_back(slot);
                break;
            case data::WeaponCategory::Missile:
                o->missiles.push_back(slot);
                break;
            default:
                o->others.push_back(slot);
                break;
            }
        }

        // Kinds of all sorts of flags and healths, the same on both sides: no program's start filled the original's.
        Random random;

        for (uint32_t k = 0; k < data::kObjectKinds; ++k)
        {
            const uint16_t flags = static_cast<uint16_t>(random.next());
            const int16_t health = static_cast<int16_t>(random.next());

            o->game.kinds[k].flags = flags;
            o->game.kinds[k].health = health;
            o->put(kObjectKinds + k * kObjectKindSize + 0xA, flags);
            o->put(kObjectKinds + k * kObjectKindSize + 0xC, health);
        }

        o->lead(kCollisionCheck, reinterpret_cast<const void*>(&hookCollisionCheck));
        o->lead(kExplode, reinterpret_cast<const void*>(&hookExplode));
        o->lead(kNewObject, reinterpret_cast<const void*>(&hookNewObject));
        o->lead(kSeekerPick, reinterpret_cast<const void*>(&hookSeekerPick));
        o->lead(kTerrainAhead, reinterpret_cast<const void*>(&hookTerrainAhead));
        o->lead(kSendMessage, reinterpret_cast<const void*>(&hookSendMessage));
        o->lead(kOperatorDelete, reinterpret_cast<const void*>(&hookDelete));
        o->lead(kNewDrawn, reinterpret_cast<const void*>(&hookNewObject));
        o->lead(kAddObject, reinterpret_cast<const void*>(&hookAddObject));
        o->world = std::make_unique<World>(o->game);
        o->store = std::make_unique<WeaponStore>();
        o->world->weaponStore = o->store.get();
        o->trails = std::make_unique<TrailStore>();
        o->world->trailStore = o->trails.get();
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

Vector3s randomUnit(Random& r)
{
    Vector3s v{r.shortRange(-0x4000, 0x4000), r.shortRange(-0x4000, 0x4000), r.shortRange(-0x4000, 0x4000)};

    if (v.x == 0 && v.y == 0 && v.z == 0)
    {
        v.x = 0x4000;
    }

    normalize(v);

    return v;
}

void randomAxes(Random& r, Axes& axes)
{
    axes.axis[0] = randomUnit(r);
    axes.axis[1] = randomUnit(r);

    if (r.chance(60))
    {
        axes.axis[1] = {r.shortRange(-0x1000, 0x1000), 0x3E00, r.shortRange(-0x1000, 0x1000)};
        axes.axis[0].y = static_cast<int16_t>(axes.axis[0].y / 4);

        if (axes.axis[0].x == 0 && axes.axis[0].z == 0)
        {
            axes.axis[0].x = 0x4000;
        }

        normalize(axes.axis[0]);
    }

    axes.axis[2] = cross14(axes.axis[0], axes.axis[1]);
    normalize(axes.axis[2]);
    axes.axis[1] = cross14(axes.axis[2], axes.axis[0]);
    normalize(axes.axis[1]);
}

Vector3s randomVelocity(Random& r, int32_t most = 700)
{
    return {r.shortRange(-most, most), r.shortRange(-most, most), r.shortRange(-most, most)};
}

Vector3i randomPosition(Random& r)
{
    return {r.range(-3000000, 3000000), r.chance(70) ? r.range(-20, 0x30000) : r.range(-600, 600),
            r.range(-3000000, 3000000)};
}

// An object in the air (or a launcher), as the makings and the steps find one.
void randomObject(Random& r, SimObject& object)
{
    object.id = static_cast<uint16_t>(r.range(1, 0xFFF));
    object.side = static_cast<uint8_t>(r.range(0, 4));
    object.kind = static_cast<uint32_t>(r.range(1, data::kObjectKinds - 1));
    object.health = r.chance(90) ? r.range(1, 1000) : r.range(-5, 0);
    object.flags = kObjectMovingParts | (r.chance(95) ? kObjectAlive : 0u) | static_cast<uint32_t>(r.range(0, 0x7FF));
    object.ecm = r.chance(20) ? static_cast<uint8_t>(r.next()) : uint8_t{0};
    randomAxes(r, object.pose.axes);
    object.pose.position = randomPosition(r);
    object.poseFine.axes = toFine(object.pose.axes);
    object.poseFine.position = positionToFine(object.pose.position);
    object.drawn = object.pose;
    object.velocity = randomVelocity(r);
    object.speed = approxLength3(object.velocity.x, object.velocity.y, object.velocity.z);
}

// The flight's state on both sides; nothing told yet.
void randomFlight(Random& r, Original& o)
{
    World& w = *o.world;

    w.version = static_cast<data::MissionVersion>(r.range(0, 3));
    w.clock = r.chance(50) ? r.next() & 0xFFFFFFF0u : r.next();
    w.random.seed(r.next());
    w.wentOff = {};
    o.put(kClock, w.clock);
    o.put(kFormatVersion, kVersions[static_cast<size_t>(w.version)]);
    o.put(kRandomSeed, w.random.state());
    told().explosions = 0;
    told().madeCount = 0;
    told().messages.clear();
    told().known = {};
    told().theirs = {};
    told().added.clear();
}

void compareWentOff(const World& w, const SimObject& source, uint32_t theirSource, const SimObject* target,
                    uint32_t theirTarget, Comparison& c, uint64_t call)
{
    const Told& t = told();

    c.same(w.wentOff.count, t.explosions, "the explosions", call);

    if (w.wentOff.count == 0 || t.explosions == 0)
    {
        return;
    }

    c.reached();
    c.same(w.wentOff.source == &source, t.source == theirSource, "what went off", call);
    c.same(w.wentOff.hit != nullptr, t.hit != 0, "something hit", call);
    c.same(w.wentOff.hit == target, t.hit == theirTarget, "the object hit", call);
    c.same(w.wentOff.at.x, t.at.x, "where it went off", call);
    c.same(w.wentOff.at.y, t.at.y, "where it went off", call);
    c.same(w.wentOff.at.z, t.at.z, "where it went off", call);
    c.same(w.wentOff.warhead.kind, t.warhead.kind, "the warhead's kind", call);
    c.same(w.wentOff.warhead.damage, t.warhead.damage, "the warhead's damage", call);
    c.same(w.wentOff.warhead.radius, t.warhead.radius, "the warhead's radius", call);
}

// A shooter: the player's aircraft (its place in the image) or another object.
struct Shooter
{
    Original& o;
    Target other;
    std::array<uint8_t, 0x100> otherBytes{};

    const SimObject* ours = nullptr;
    uint32_t theirs = 0;

    void make(Random& r)
    {
        const bool player = r.chance(40);
        SimObject& object = player ? static_cast<SimObject&>(o.world->player) : other;

        randomObject(r, object);

        Block block(player ? o.image.bytesAt(kPlayer) : otherBytes.data());

        block.putObject(object);
        ours = &object;
        theirs = block.self();
    }
};

void compareShell(const Shell& s, const Block& theirs, Original& o, Comparison& c, uint64_t call)
{
    theirs.compareObject(s, c, call);
    c.same(s.created, theirs.get<uint32_t>(at::kCreated), "the clock made at", call);
    c.same(s.lifetime, theirs.get<int32_t>(shell::kLifetime), "the steps left", call);
    theirs.compare(s.velocityFine, shell::kVelocityFine, "the fine velocity", c, call);
    c.same(o.weapon(s.weaponType), theirs.get<uint32_t>(shell::kWeapon), "the weapon type", call);
    theirs.compareCollision(s.collision, shell::kCollision, c, call);
    c.same(s.shooterId, theirs.get<uint16_t>(shell::kShooter), "the shooter", call);
}

void compareDropBody(const DropBody& s, const Block& theirs, Original& o, Comparison& c, uint64_t call)
{
    theirs.compareObject(s, c, call);
    c.same(s.created, theirs.get<uint32_t>(at::kCreated), "the clock made at", call);
    c.same(s.state, theirs.get<int16_t>(drop::kState), "the state", call);
    theirs.compare(s.direction, drop::kDirection, "the level direction", c, call);
    c.same(s.fallFine, theirs.get<int32_t>(drop::kFallFine), "the fine fall", call);
    c.same(o.weapon(s.weaponType), theirs.get<uint32_t>(drop::kWeapon), "the weapon type", call);
    c.same(s.fastestFall, theirs.get<int32_t>(drop::kFastestFall), "the fastest fall", call);
    c.same(s.noseTurn, theirs.get<int32_t>(drop::kNoseTurn), "the nose's turn", call);
    c.same(s.deceleration, theirs.get<int32_t>(drop::kDeceleration), "the deceleration", call);
    c.same(s.levelSpeed, theirs.get<int32_t>(drop::kLevelSpeed), "the level speed", call);
    c.same(s.age, theirs.get<int32_t>(drop::kAge), "the age", call);
    c.same(s.levelSteps, theirs.get<int32_t>(drop::kLevelSteps), "the level steps", call);
    c.same(s.releaseX, theirs.get<int32_t>(drop::kReleaseX), "the release's x", call);
    c.same(s.releaseZ, theirs.get<int32_t>(drop::kReleaseZ), "the release's z", call);
    theirs.compareCollision(s.collision, drop::kCollision, c, call);
    c.same(s.shooterId, theirs.get<uint16_t>(drop::kShooter), "the shooter", call);
}

uint32_t theirsOf(const SimObject* object)
{
    const Told& t = told();

    for (size_t i = 0; object != nullptr && i < t.known.size(); ++i)
    {
        if (t.known[i] == object)
        {
            return t.theirs[i];
        }
    }

    return 0;
}

void compareGuidedBody(const GuidedBody& s, const Block& theirs, Original& o, Comparison& c, uint64_t call)
{
    theirs.compareObject(s, c, call);
    c.same(s.created, theirs.get<uint32_t>(at::kCreated), "the clock made at", call);
    c.same(s.age, theirs.get<int32_t>(guided::kAge), "the age", call);
    c.same(s.terrainIn, theirs.get<int32_t>(guided::kTerrainIn), "the terrain's look", call);
    c.same(s.state, theirs.get<uint16_t>(guided::kState), "the state", call);
    c.same(theirsOf(s.target.get()), theirs.get<uint32_t>(guided::kTarget), "the target", call);
    c.same(theirsOf(s.owner.get()), theirs.get<uint32_t>(guided::kOwner), "the owner", call);
    c.same(s.targetDistance, theirs.get<int32_t>(guided::kTargetDistance), "the target's distance", call);
    c.same(s.holdHeight, theirs.get<int32_t>(guided::kHoldHeight), "the height held", call);
    theirs.compareCollision(s.collision, guided::kCollision, c, call);
    c.same(o.weapon(s.weaponType), theirs.get<uint32_t>(guided::kWeapon), "the weapon type", call);
    c.same(o.mapped(data::kMotorTablesAddress) + static_cast<uint32_t>(s.motor), theirs.get<uint32_t>(guided::kMotor),
           "the motor's entry", call);
    c.same(s.shooterId, theirs.get<uint16_t>(guided::kShooter), "the shooter", call);
}

// The objects a guided body meets: its target, another near it, its guide; the first two in the world's list.
struct Company
{
    Original& o;
    Target followed;
    Target near;
    Guide guide;
    std::array<std::array<uint8_t, 0x100>, 3> bytes{};

    void make(Random& r, const Vector3i& from)
    {
        const std::array<SimObject*, 3> all{&followed, &near, &guide};

        guide.guides = r.chance(85);

        for (size_t i = 0; i < all.size(); ++i)
        {
            randomObject(r, *all[i]);
            all[i]->flags |= r.chance(80) ? kObjectMoving : 0u;
        }

        const int32_t far = r.chance(50) ? 20000 : 700000;

        followed.pose.position = {from.x + r.range(-far, far), from.y + r.range(-far / 4, far / 4),
                                  from.z + r.range(-far, far)};
        near.pose.position = {followed.pose.position.x + r.range(-60, 60), followed.pose.position.y + r.range(-60, 60),
                              followed.pose.position.z + r.range(-60, 60)};

        for (size_t i = 0; i < 2; ++i)
        {
            const uint32_t flags = all[i]->flags;

            o.world->objects.add(*all[i]);
            all[i]->flags = flags;
        }

        if (r.chance(15))
        {
            followed.flags &= ~kObjectNotRemovable;
            o.world->objects.remove(followed); // a map's own: no id
            followed.flags |= kObjectAlive;
        }

        for (size_t i = 0; i < all.size(); ++i)
        {
            bytes[i].fill(0);

            Block block(bytes[i].data());

            block.putObject(*all[i]);
            block.put(0, address(guideTable().data()));
            block.put(at::kHolds, 100);
            bytes[i][kGuidesPlace] = guide.guides ? 1 : 0;
            told().known[i] = all[i];
            told().theirs[i] = block.self();
        }
    }

    void leave()
    {
        while (o.world->objects.first() != nullptr)
        {
            SimObject* const first = o.world->objects.first();

            first->flags &= ~kObjectNotRemovable;
            o.world->objects.remove(*first);
        }
    }
};

// The original writes the later motor into its types at the first making of a flight after FM12: here every call is a
// flight of its own.
void ownMotors(Original& o)
{
    for (const uint8_t slot : o.missiles)
    {
        const uint32_t motor = o.mapped(data::kMotorTablesAddress) + o.game.weapons.types[slot].motor;

        std::memcpy(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(o.weapon(slot))) +
                        offsetof(data::WeaponRecord, motor),
                    &motor, sizeof motor);
    }
}

void compareMessages(const std::vector<Message>& ours, Comparison& c, uint64_t call)
{
    const std::vector<Message>& theirs = told().messages;

    c.same(static_cast<int64_t>(ours.size()), static_cast<int64_t>(theirs.size()), "the messages", call);

    for (size_t i = 0; i < ours.size() && i < theirs.size(); ++i)
    {
        c.same(ours[i].from, theirs[i].from, "a message's sender", call);
        c.same(ours[i].to, theirs[i].to, "a message's receiver", call);
        c.same(ours[i].kind, theirs[i].kind, "a message's kind", call);
        c.same(ours[i].arg, theirs[i].arg, "a message's argument", call);
    }
}

uint8_t pick(Random& r, const std::vector<uint8_t>& slots)
{
    return slots[r.next() % slots.size()];
}
} // namespace

TEST_CASE("weapons, the original's: a shell or a rocket fired from a station and along an aim")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Random r;
    Comparison fired("a shell from a station");
    Comparison aimed("an aimed shell");
    Shooter shooter{o, {}, {}, nullptr, 0};
    auto shell = std::make_unique<Shell>();
    std::array<uint8_t, 0x100> bytes{};

    for (uint64_t call = 0; call < kCalls; ++call)
    {
        randomFlight(r, o);
        shooter.make(r);

        const uint8_t slot = pick(r, o.guns);

        bytes.fill(0);

        Block theirs(bytes.data());

        if (call % 2 == 0)
        {
            const Vector3s offset{r.shortRange(-2000, 2000), r.shortRange(-600, 600), r.shortRange(-2000, 2000)};
            const uint32_t args[] = {shooter.theirs, address(&offset), o.weapon(slot)};

            fired.call();
            fired.reached();

            const OriginalResult result = o.image.callThis(kMakeShell, theirs.self(), args, 3);

            REQUIRE(result.exception == 0);
            shell->make(*o.world, *shooter.ours, offset, slot);
            compareShell(*shell, theirs, o, fired, call);

            continue;
        }

        const Vector3s axis =
            r.chance(10) ? Vector3s{0, static_cast<int16_t>(r.chance(50) ? 0x4000 : -0x4000), 0} : randomUnit(r);
        const Vector3i position = randomPosition(r);
        const int32_t steps = r.range(1, 0x90);
        const bool nobody = r.chance(20);
        const uint32_t args[] = {address(&axis), address(&position), o.weapon(slot), nobody ? 0 : shooter.theirs,
                                 static_cast<uint32_t>(steps)};

        aimed.call();
        aimed.reached();

        const OriginalResult result = o.image.callThis(kMakeAimedShell, theirs.self(), args, 5);

        REQUIRE(result.exception == 0);
        shell->makeAimed(*o.world, axis, position, slot, nobody ? nullptr : shooter.ours, steps);
        compareShell(*shell, theirs, o, aimed, call);
    }

    fired.check();
    aimed.check();
}

TEST_CASE("weapons, the original's: a shell's step and its moves")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Random r;
    Comparison step("a shell's step");
    Comparison moves("a shell's moves");
    auto shell = std::make_unique<Shell>();
    std::array<uint8_t, 0x100> bytes{};

    for (uint64_t call = 0; call < kCalls; ++call)
    {
        randomFlight(r, o);

        Shell& s = *shell;

        randomObject(r, s);
        s.created = r.next();
        s.weaponType = pick(r, o.guns);
        s.shooterId = static_cast<uint16_t>(r.next());
        s.lifetime = r.chance(30) ? r.range(-1, 3) : r.range(1, 0x90);
        s.velocityFine = r.chance(80) ? Vector3i{r.range(-0x2000000, 0x2000000), r.range(-0x2000000, 0x2000000),
                                                 r.range(-0x2000000, 0x2000000)}
                                      : Vector3i{static_cast<int32_t>(r.next()), static_cast<int32_t>(r.next()),
                                                 static_cast<int32_t>(r.next())};
        s.collision.init(static_cast<uint8_t>(r.range(0, 15)), static_cast<uint8_t>(r.range(0, 3)));
        s.collision.groundIn = static_cast<uint8_t>(r.range(0, 3));
        s.collision.cellObjectsIn = static_cast<uint8_t>(r.range(0, 3));
        s.collision.objectsIn = static_cast<uint8_t>(r.range(0, 3));
        bytes.fill(0);

        Block theirs(bytes.data());

        theirs.putObject(s);
        theirs.put(at::kCreated, s.created);
        theirs.put(shell::kLifetime, s.lifetime);
        theirs.put(shell::kVelocityFine, s.velocityFine);
        theirs.put(shell::kWeapon, o.weapon(s.weaponType));
        theirs.putCollision(shell::kCollision, s.collision);
        theirs.put(shell::kShooter, s.shooterId);

        if (call % 4 == 0)
        {
            const bool fine = r.chance(50);

            moves.call();
            moves.reached();
            o.image.callThis(fine ? kFlightModelStep : kOldStep, theirs.self());
            fine ? s.flightModelStep(*o.world) : s.oldStep(*o.world);
            compareShell(s, theirs, o, moves, call);

            continue;
        }

        step.call();

        const OriginalResult result = o.image.callThis(kShellStep, theirs.self());

        if (result.exception != 0)
        {
            step.skip();
            continue;
        }

        const StepResult ours = s.step(*o.world);

        step.same(static_cast<int32_t>(ours), static_cast<int32_t>(result.eax), "the result", call);
        compareShell(s, theirs, o, step, call);
        compareWentOff(*o.world, s, theirs.self(), nullptr, 0, step, call);
    }

    step.check();
    moves.check();
}

TEST_CASE("weapons, the original's: a station's release")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Random r;
    Comparison c("a release");
    World& w = *o.world;
    OtherAircraft other;
    std::array<uint8_t, 0x200> otherBytes{};
    std::vector<uint8_t> all = o.guns;

    all.insert(all.end(), o.bombs.begin(), o.bombs.end());
    all.insert(all.end(), o.others.begin(), o.others.end());

    for (uint64_t call = 0; call < kCalls / 4; ++call)
    {
        randomFlight(r, o);

        const bool player = r.chance(50);
        Aircraft& aircraft = player ? static_cast<Aircraft&>(w.player) : other;

        randomObject(r, aircraft);

        do
        {
            aircraft.typeIndex = static_cast<size_t>(r.range(0, static_cast<int32_t>(data::kAircraftTypes) - 1));
        } while (!o.game.weapons.stationLayouts[aircraft.typeIndex].present ||
                 o.game.weapons.stationLayouts[aircraft.typeIndex].count < 1);

        Block theirs(player ? o.image.bytesAt(kPlayer) : otherBytes.data());

        theirs.putObject(aircraft);

        Stations& stations = aircraft.stations;
        const int32_t count = o.game.weapons.stationLayouts[aircraft.typeIndex].count;
        const int32_t n = r.range(0, count - 1);

        stations.emptied = static_cast<uint16_t>(r.next());
        theirs.put(at::kStations, stations.emptied);
        theirs.put(at::kStations + 8,
                   o.get<uint32_t>(data::kAircraftTypesAddress +
                                   static_cast<uint32_t>(aircraft.typeIndex * sizeof(data::AircraftTypeRecord) +
                                                         offsetof(data::AircraftTypeRecord, stationLayout))));

        for (uint32_t i = 0; i < Stations::kCount; ++i)
        {
            Station& s = stations.station[i];

            s = {r.chance(10) ? -1 : int32_t{pick(r, all)}, r.shortRange(0, 3)};
            theirs.put(at::kStations + 0xC + 6 * i, s.count);
            theirs.put(at::kStations + 0xE + 6 * i, s.weapon < 0 ? 0u : o.weapon(static_cast<uint8_t>(s.weapon)));
        }

        w.player.massFine = r.range(0x1000000, 0x3000000);
        w.player.mass = w.player.massFine >> 12;
        w.player.aero.storesDrag = r.range(0, 500);
        o.put(kPlayer + at::kMassFine, w.player.massFine);
        o.put(kPlayer + at::kMass, w.player.mass);
        o.put(kStoresDrag, w.player.aero.storesDrag);

        const uint32_t args[] = {theirs.self(), static_cast<uint32_t>(n), 0};

        c.call();

        const OriginalResult result = o.image.callThis(kRelease, theirs.self() + at::kStations, args, 3);

        REQUIRE(result.exception == 0);
        stations.release(w, aircraft, n, nullptr);

        c.same(stations.emptied, theirs.get<uint16_t>(at::kStations), "the emptied bits", call);

        for (uint32_t i = 0; i < Stations::kCount; ++i)
        {
            const Station& s = stations.station[i];

            c.same(s.count, theirs.get<int16_t>(at::kStations + 0xC + 6 * i), "a count", call);
            c.same(s.weapon < 0 ? 0u : o.weapon(static_cast<uint8_t>(s.weapon)),
                   theirs.get<uint32_t>(at::kStations + 0xE + 6 * i), "a station's weapon", call);
        }

        c.same(w.player.massFine, o.get<int32_t>(kPlayer + at::kMassFine), "the fine mass", call);
        c.same(w.player.mass, o.get<int32_t>(kPlayer + at::kMass), "the mass", call);
        c.same(w.player.aero.storesDrag, o.get<int32_t>(kStoresDrag), "the stores' drag", call);

        SimObject* first = w.objects.first();

        c.same(first != nullptr, told().added.size() == 1, "an object added", call);

        if (first == nullptr || told().added.size() != 1)
        {
            continue;
        }

        c.reached();

        const Weapon* made = first->weapon();

        REQUIRE(made != nullptr);
        first->id = 0; // (ours was numbered by the list)

        Block theirMade(told().made[0].data());

        theirMade.put(at::kFlags, theirMade.get<uint32_t>(at::kFlags) | kObjectAlive); // (the list's, led away there)
        c.same(theirMade.self(), told().added[0], "what was added", call);

        if (made->shell() != nullptr)
        {
            compareShell(*made->shell(), theirMade, o, c, call);
        }

        if (made->dropBody() != nullptr)
        {
            compareDropBody(*made->dropBody(), theirMade, o, c, call);
        }

        while (w.objects.first() != nullptr)
        {
            w.objects.remove(*w.objects.first());
        }
    }

    c.check();
}

TEST_CASE("weapons, the original's: a falling body let go, over a target and without one")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Random r;
    Comparison free("a falling body without a target");
    Comparison over("a falling body over a target");
    Shooter shooter{o, {}, {}, nullptr, 0};
    auto body = std::make_unique<DropBody>();
    std::array<uint8_t, 0x100> bytes{};
    Target target;
    std::array<uint8_t, 0x100> targetBytes{};

    for (uint64_t call = 0; call < kCalls; ++call)
    {
        randomFlight(r, o);
        shooter.make(r);

        const uint8_t slot = pick(r, o.bombs);
        const Vector3s offset{r.shortRange(-2000, 2000), r.shortRange(-600, 600), r.shortRange(-2000, 2000)};
        const bool aimed = call % 2 == 0;

        randomObject(r, target);

        if (aimed)
        {
            // High enough to fall a while, not right over its target: the original divides by the fall's steps and by
            // the direction, and a fault inside its making ends the process (its own handler is no known one here).
            SimObject& from = shooter.ours == &shooter.other ? static_cast<SimObject&>(shooter.other) : o.world->player;

            from.pose.position.y = r.range(6000, 0x40000);
            Block(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(shooter.theirs)))
                .put(at::kPose + 0x12, from.pose.position);
        }

        const int32_t far = r.chance(20) ? 200 : 60000;

        target.pose.position = {shooter.ours->pose.position.x + r.range(-far, far), r.range(0, 3000),
                                shooter.ours->pose.position.z + r.range(-far, far)};

        Block theirTarget(targetBytes.data());

        theirTarget.putObject(target);
        bytes.fill(0);

        Block theirs(bytes.data());
        Comparison& c = aimed ? over : free;
        const uint32_t args[] = {shooter.theirs, address(&offset), o.weapon(slot), aimed ? theirTarget.self() : 0};

        c.call();

        const OriginalResult result = o.image.callThis(kMakeDropBody, theirs.self(), args, 4);

        if (result.exception != 0)
        {
            c.skip();
            continue;
        }

        c.reached();
        body->make(*o.world, *shooter.ours, offset, slot, aimed ? &target : nullptr);
        compareDropBody(*body, theirs, o, c, call);
    }

    free.check();
    over.check();
}

TEST_CASE("weapons, the original's: a falling body's step")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Random r;
    Comparison c("a falling body's step");
    auto body = std::make_unique<DropBody>();
    std::array<uint8_t, 0x100> bytes{};

    for (uint64_t call = 0; call < kCalls; ++call)
    {
        randomFlight(r, o);

        DropBody& s = *body;

        randomObject(r, s);
        s.created = r.next();
        s.weaponType = pick(r, o.bombs);
        s.shooterId = static_cast<uint16_t>(r.next());
        s.state = r.shortRange(0, 2);
        s.direction = randomUnit(r);
        s.direction.y = 0;
        s.fallFine = core::x86::shl(int32_t{s.velocity.y}, 14) + r.range(0, 0x3FFF);
        s.fastestFall = r.chance(20) ? s.velocity.y : (r.chance(50) ? -100 : -0x46);
        s.noseTurn = r.chance(50) ? 0x33 : 0x66;
        s.deceleration = r.range(-0x4000, 0x14000);
        s.levelSpeed = r.range(0, 700);
        s.levelSteps = r.range(0, 400);
        s.age = r.chance(20) ? s.levelSteps - r.range(0, 2) : r.range(0, 500);
        s.releaseX = s.pose.position.x + r.range(-20000, 20000);
        s.releaseZ = s.pose.position.z + r.range(-20000, 20000);
        s.collision.init(static_cast<uint8_t>(r.range(0, 15)), static_cast<uint8_t>(r.range(0, 9)));
        bytes.fill(0);

        Block theirs(bytes.data());

        theirs.putObject(s);
        theirs.put(at::kCreated, s.created);
        theirs.put(drop::kState, s.state);
        theirs.put(drop::kDirection, s.direction);
        theirs.put(drop::kFallFine, s.fallFine);
        theirs.put(drop::kWeapon, o.weapon(s.weaponType));
        theirs.put(drop::kFastestFall, s.fastestFall);
        theirs.put(drop::kNoseTurn, s.noseTurn);
        theirs.put(drop::kDeceleration, s.deceleration);
        theirs.put(drop::kLevelSpeed, s.levelSpeed);
        theirs.put(drop::kAge, s.age);
        theirs.put(drop::kLevelSteps, s.levelSteps);
        theirs.put(drop::kReleaseX, s.releaseX);
        theirs.put(drop::kReleaseZ, s.releaseZ);
        theirs.putCollision(drop::kCollision, s.collision);
        theirs.put(drop::kShooter, s.shooterId);
        c.call();

        const OriginalResult result = o.image.callThis(kDropBodyStep, theirs.self());

        if (result.exception != 0)
        {
            c.skip();
            continue;
        }

        const StepResult ours = s.step(*o.world);

        c.same(static_cast<int32_t>(ours), static_cast<int32_t>(result.eax), "the result", call);

        if (o.world->wentOff.count != 0)
        {
            s.pose.position = o.world->wentOff.at; // (the explosion, led away there, puts it on the ground)
        }

        compareDropBody(s, theirs, o, c, call);
        compareWentOff(*o.world, s, theirs.self(), nullptr, 0, c, call);
    }

    c.check();
}

TEST_CASE("weapons, the original's: a guided body made, from the air and from the ground")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Random r;
    Comparison c("a guided body's making");
    auto body = std::make_unique<GuidedBody>();
    auto company = std::unique_ptr<Company>(new Company{o, {}, {}, {}, {}});
    std::array<uint8_t, 0x100> bytes{};

    for (uint64_t call = 0; call < kCalls; ++call)
    {
        randomFlight(r, o);
        ownMotors(o);

        const Vector3i about = randomPosition(r);

        company->make(r, about);

        // The launcher is the guide; now and then another object guides.
        Guide& launcher = company->guide;

        launcher.pose.position = about;

        Block theirLauncher(company->bytes[2].data());

        theirLauncher.put(at::kPose + 0x12, about);

        const uint8_t slot = pick(r, o.missiles);
        const Vector3s offset{r.shortRange(-2000, 2000), r.shortRange(-600, 600), r.shortRange(-2000, 2000)};
        const Vector3s axis = r.chance(10) ? Vector3s{0, 0x4000, 0} : randomUnit(r);
        SimObject* const owner = r.chance(30) ? &company->near : nullptr;

        bytes.fill(0);

        Block theirs(bytes.data());
        const uint32_t args[] = {theirLauncher.self(),         address(&offset), address(&axis),
                                 theirsOf(&company->followed), o.weapon(slot),   theirsOf(owner)};

        c.call();

        const OriginalResult result = o.image.callThis(kMakeGuidedBody, theirs.self(), args, 6);

        if (result.exception != 0)
        {
            c.skip();
        }
        else
        {
            c.reached();

            // (The original leaves the height held as the memory has it: here 0.)
            body->make(*o.world, launcher, offset, axis, company->followed, slot, owner);
            compareGuidedBody(*body, theirs, o, c, call);
        }

        body->target.set(nullptr);
        body->owner.set(nullptr);
        company->leave();
    }

    c.check();
}

TEST_CASE("weapons, the original's: a station's launch")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Random r;
    Comparison c("a launch");
    World& w = *o.world;
    auto company = std::unique_ptr<Company>(new Company{o, {}, {}, {}, {}});
    std::vector<uint8_t> all = o.missiles;

    all.insert(all.end(), o.missiles.begin(), o.missiles.end());
    all.insert(all.end(), o.bombs.begin(), o.bombs.end());

    for (uint64_t call = 0; call < kCalls / 4; ++call)
    {
        randomFlight(r, o);
        ownMotors(o);

        PlayerAircraft& aircraft = w.player;

        randomObject(r, aircraft);
        aircraft.flags |= kObjectMoving;
        company->make(r, aircraft.pose.position);

        do
        {
            aircraft.typeIndex = static_cast<size_t>(r.range(0, static_cast<int32_t>(data::kAircraftTypes) - 1));
        } while (!o.game.weapons.stationLayouts[aircraft.typeIndex].present ||
                 o.game.weapons.stationLayouts[aircraft.typeIndex].count < 1);

        Block theirs(o.image.bytesAt(kPlayer));

        theirs.putObject(aircraft);
        told().known[2] = &aircraft;
        told().theirs[2] = theirs.self();

        Stations& stations = aircraft.stations;
        const int32_t n = r.range(0, o.game.weapons.stationLayouts[aircraft.typeIndex].count - 1);
        Station& station = stations.station[static_cast<size_t>(n)];

        station = {r.chance(10) ? -1 : int32_t{pick(r, all)}, r.shortRange(0, 3)};
        stations.emptied = static_cast<uint16_t>(r.next());

        const uint32_t place = at::kStations + 0xC + 6 * static_cast<uint32_t>(n);

        theirs.put(at::kStations, stations.emptied);
        theirs.put(at::kStations + 8,
                   o.get<uint32_t>(data::kAircraftTypesAddress +
                                   static_cast<uint32_t>(aircraft.typeIndex * sizeof(data::AircraftTypeRecord) +
                                                         offsetof(data::AircraftTypeRecord, stationLayout))));
        theirs.put(place, station.count);
        theirs.put(place + 2, station.weapon < 0 ? 0u : o.weapon(static_cast<uint8_t>(station.weapon)));
        aircraft.massFine = r.range(0x1000000, 0x3000000);
        aircraft.mass = aircraft.massFine >> 12;
        aircraft.aero.storesDrag = r.range(0, 500);
        o.put(kPlayer + at::kMassFine, aircraft.massFine);
        o.put(kPlayer + at::kMass, aircraft.mass);
        o.put(kStoresDrag, aircraft.aero.storesDrag);

        const uint32_t args[] = {theirs.self(), theirsOf(&company->followed), static_cast<uint32_t>(n)};
        const uint32_t before = w.objects.first() != nullptr ? 1u : 0u;

        c.call();

        const OriginalResult result = o.image.callThis(kLaunch, theirs.self() + at::kStations, args, 3);

        REQUIRE(result.exception == 0);
        stations.launch(w, aircraft, n, &company->followed);
        c.same(stations.emptied, theirs.get<uint16_t>(at::kStations), "the emptied bits", call);
        c.same(station.count, theirs.get<int16_t>(place), "the count", call);
        c.same(station.weapon < 0 ? 0u : o.weapon(static_cast<uint8_t>(station.weapon)),
               theirs.get<uint32_t>(place + 2), "the station's weapon", call);
        c.same(aircraft.massFine, o.get<int32_t>(kPlayer + at::kMassFine), "the fine mass", call);
        c.same(aircraft.mass, o.get<int32_t>(kPlayer + at::kMass), "the mass", call);
        c.same(aircraft.aero.storesDrag, o.get<int32_t>(kStoresDrag), "the stores' drag", call);

        // The body, then its trail, each added at the list's head.
        SimObject* trail = w.objects.first();
        SimObject* made = trail != nullptr ? trail->next() : nullptr;
        const bool launched = before != 0 && made != nullptr && made->weapon() != nullptr;

        c.same(launched, told().added.size() == 2, "a body and its trail added", call);

        if (launched && told().added.size() == 2)
        {
            c.reached();

            GuidedBody* const body = &o.store->guidedBodies.slots[0];

            c.same(made == body, 1, "the first slot", call);

            Block theirMade(told().made[0].data());
            const uint16_t id = made->id;

            made->id = 0; // (ours was numbered by the list)
            theirMade.put(at::kFlags, theirMade.get<uint32_t>(at::kFlags) | kObjectAlive);
            compareGuidedBody(*body, theirMade, o, c, call);
            made->id = id;
            body->target.set(nullptr);
            body->owner.set(nullptr);
            static_cast<Trail*>(trail)->letGo();
        }

        company->leave();
    }

    c.check();
}

TEST_CASE("weapons, the original's: a guided body's step and the word that its target is lost")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Random r;
    Comparison step("a guided body's step");
    Comparison lost("a guided body told");
    World& w = *o.world;
    auto body = std::make_unique<GuidedBody>();
    auto company = std::unique_ptr<Company>(new Company{o, {}, {}, {}, {}});
    std::array<uint8_t, 0x100> bytes{};

    for (uint64_t call = 0; call < kCalls * 2; ++call)
    {
        randomFlight(r, o);
        ownMotors(o);

        GuidedBody& s = *body;

        randomObject(r, s);
        company->make(r, s.pose.position);
        s.flags |= kObjectWeapon | kObjectMoving;
        s.created = r.next();
        s.weaponType = pick(r, o.missiles);

        const data::WeaponType& type = o.game.weapons.types[s.weaponType];

        s.shooterId = static_cast<uint16_t>(r.next());
        s.age = r.chance(10) ? type.flightTime - r.range(0, 2) : r.range(0, 300);
        s.terrainIn = r.range(0, 5);
        s.holdHeight = r.range(0, 0x2000);
        s.speed = r.range(0, 1800);
        s.state = r.chance(70) ? static_cast<uint16_t>(r.range(0, 1) * 4) : static_cast<uint16_t>(r.range(0, 31));
        s.collision.init(static_cast<uint8_t>(r.range(0, 15)), static_cast<uint8_t>(r.range(1, 9)));

        const Vector3i away = sub(company->followed.pose.position, s.pose.position);

        s.targetDistance = approxLength3(away.x, away.y, away.z) + r.range(-300, 1500);

        // Most look at their target.
        if (r.chance(80))
        {
            Vector3s nose{};

            scaleTo14(away, nose);
            nose = {static_cast<int16_t>(nose.x + r.range(-900, 900)),
                    static_cast<int16_t>(nose.y + r.range(-900, 900)),
                    static_cast<int16_t>(nose.z + r.range(-900, 900))};
            normalize(nose);
            s.pose.axes.axis[0] = nose;
            orthonormalize(s.pose.axes);
        }

        int32_t entries = r.range(0, 3);

        s.motor = type.motor + entries * static_cast<int32_t>(data::kMotorStepSize);
        s.target.set(&company->followed);
        s.owner.set(&company->guide);
        w.timeOfDay.state.sunLight = static_cast<int16_t>(r.range(0, 1) * 0x2000);
        w.timeOfDay.state.sunDirection = r.chance(20) ? s.pose.axes.axis[0] : randomUnit(r);
        o.put(kSunLight, w.timeOfDay.state.sunLight);
        o.put(kSunDirection, w.timeOfDay.state.sunDirection);
        bytes.fill(0);

        Block theirs(bytes.data());

        theirs.putObject(s);
        theirs.put(at::kCreated, s.created);
        theirs.put(guided::kAge, s.age);
        theirs.put(guided::kTerrainIn, s.terrainIn);
        theirs.put(guided::kState, s.state);
        theirs.put(guided::kTarget, theirsOf(s.target.get()));
        theirs.put(guided::kOwner, theirsOf(s.owner.get()));
        theirs.put(guided::kTargetDistance, s.targetDistance);
        theirs.put(guided::kHoldHeight, s.holdHeight);
        theirs.putCollision(guided::kCollision, s.collision);
        theirs.put(guided::kWeapon, o.weapon(s.weaponType));
        theirs.put(guided::kMotor, o.mapped(data::kMotorTablesAddress) + static_cast<uint32_t>(s.motor));
        theirs.put(guided::kShooter, s.shooterId);

        if (call % 8 == 0)
        {
            Message message{5, s.id, static_cast<int16_t>(r.range(1, 3)), 0};
            std::array<int16_t, 8> theirMessage{};

            theirMessage[4] = message.kind;

            const uint32_t args[] = {address(theirMessage.data())};

            lost.call();
            lost.reached();

            const OriginalResult result = o.image.callThis(kGuidedBodyReceive, theirs.self(), args, 1);

            REQUIRE(result.exception == 0);
            s.receive(w, message);
            compareGuidedBody(s, theirs, o, lost, call);
        }
        else
        {
            step.call();

            const OriginalResult result = o.image.callThis(kGuidedBodyStep, theirs.self());

            if (result.exception != 0)
            {
                step.skip();
            }
            else
            {
                w.messages.clear();

                const StepResult ours = s.step(w);

                step.same(static_cast<int32_t>(ours), static_cast<int32_t>(result.eax), "the result", call);

                if (w.wentOff.count != 0 && w.wentOff.hit == nullptr)
                {
                    s.pose.position = w.wentOff.at; // (the explosion, led away there, puts it on the ground)
                }

                if (ours == StepResult::Finished)
                {
                    // (The original lets its references go when the world removes it.)
                    theirs.put(guided::kTarget, 0u);
                    theirs.put(guided::kOwner, 0u);
                }

                compareGuidedBody(s, theirs, o, step, call);

                const bool atTarget = w.wentOff.hit != nullptr;

                compareWentOff(w, s, theirs.self(), atTarget ? &company->followed : nullptr,
                               atTarget ? theirsOf(&company->followed) : 0, step, call);

                std::vector<Message> sent;

                while (!w.messages.empty())
                {
                    // (The explosion's own, of the damage, are not the body's.)
                    const Message message = w.messages.take();

                    if (message.kind == kMessageLaunched)
                    {
                        sent.push_back(message);
                    }
                }

                compareMessages(sent, step, call);
            }
        }

        s.target.set(nullptr);
        s.owner.set(nullptr);
        w.messages.clear();
        company->leave();
    }

    step.check();
    lost.check();
}
