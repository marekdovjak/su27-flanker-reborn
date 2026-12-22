// sim's weapons in the air against the original's own routines, run from the player's FSIM.LBB (Windows x86, with the
// game folder given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): each object's making, its step
// and its moves over random states of the object, its shooter and the flight, for every weapon type of the player's file
// (.claude/docs/weapons.md "Shells and rockets"). The tests write the same state into an object of the original's
// layout and into this code's, run both and compare every field. What the original calls outside is led into this test:
// its collision check runs this program's own on the original's object (compared elsewhere), an explosion is kept.
#include "core/Pose.h"
#include "data/FsimTables.h"
#include "data/SimTables.h"
#include "data/WeaponTables.h"
#include "sim/Aircraft.h"
#include "sim/GameData.h"
#include "sim/Shell.h"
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
constexpr uint32_t kMakeBomb = 0x413AB0; // (shooter*, offset*, weapon type*, target*)
constexpr uint32_t kRelease = 0x441E70; // thiscall on the stations (aircraft*, station, target*)
constexpr uint32_t kOldStep = 0x434CD0;
constexpr uint32_t kFlightModelStep = 0x434D00;
// What they call outside, led into this test.
constexpr uint32_t kCollisionCheck = 0x411A90; // thiscall on the collision (object*)
constexpr uint32_t kExplode = 0x42FA60;        // cdecl (source*, position*, warhead*, hit*)
constexpr uint32_t kNewObject = 0x434D40;      // cdecl (size)
constexpr uint32_t kAddObject = 0x42E120;      // cdecl (object*)
// The memory.
constexpr uint32_t kClock = 0x462B70;
constexpr uint32_t kFormatVersion = 0x4643F8;
constexpr uint32_t kRandomSeed = 0x465768;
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

// What the original's routines called outside.
struct Told
{
    std::array<std::array<uint8_t, 0x2A0>, 4> made{}; // the memory of the objects made, in turn
    size_t madeCount = 0;
    uint32_t bombs = 0;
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

void* __fastcall hookMakeBomb(void* self, void*, void*, void*, void*, void*)
{
    ++told().bombs;
    return self;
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
        o->lead(kMakeBomb, reinterpret_cast<const void*>(&hookMakeBomb));
        o->lead(kAddObject, reinterpret_cast<const void*>(&hookAddObject));
        o->world = std::make_unique<World>(o->game);
        o->store = std::make_unique<WeaponStore>();
        o->world->weaponStore = o->store.get();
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
    told().bombs = 0;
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
        const Vector3s axis = r.chance(10) ? Vector3s{0, static_cast<int16_t>(r.chance(50) ? 0x4000 : -0x4000), 0}
                                           : randomUnit(r);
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
        if (told().bombs != 0)
        {
            continue; // (a bomb's own making: below)
        }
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
        while (w.objects.first() != nullptr)
        {
            w.objects.remove(*w.objects.first());
        }
    }
    c.check();
}
