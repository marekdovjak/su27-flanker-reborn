// sim's fire control against the original's own routines, run from the player's FSIM.LBB (Windows x86, with the game
// folder given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): the weapon chosen, the sensors let
// go, each radar mode's step, each aim mode's step, the whole step with the trigger, and what they stand on (the bombs'
// fall, the gun's lead, the ray to the ground, the seeker's pick), each over random states of the player's aircraft,
// its stations, the fire control and a few objects (.claude/docs/avionics.md "The fire control"). What the original
// calls outside of it is led into this test: the ground between two points is this program's own (compared elsewhere),
// no ground object is near any point, the messages and the sounds are kept, the radar screen's picture does nothing; a
// store's release and launch run on both sides with its count, mass and drag, the object it makes left as it is (its
// making is compared in WeaponsOriginalTests.cpp).
#include "core/Pose.h"
#include "core/X86.h"
#include "data/FsimTables.h"
#include "data/SimTables.h"
#include "data/WeaponTables.h"
#include "sim/BombFall.h"
#include "sim/FireControl.h"
#include "sim/GameData.h"
#include "sim/Ground.h"
#include "sim/GroundRay.h"
#include "sim/GunLead.h"
#include "sim/SeekerPick.h"
#include "sim/Sensors.h"
#include "sim/World.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <windows.h>

#include <float.h>

#include <array>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace reborn;
using namespace reborn::core;
using namespace reborn::core::fixed;
using namespace reborn::sim;
using reborn::test::OriginalImage;
using reborn::test::OriginalResult;

namespace
{
// The routines: thiscall on the fire control's block but where noted.
constexpr uint32_t kStep = 0x408990;
constexpr uint32_t kRadarOffRoutine = 0x408900;
constexpr uint32_t kEosOffRoutine = 0x408920;
constexpr uint32_t kSelectDefault = 0x408C40;
constexpr uint32_t kEnterMasterMode = 0x408D90;
constexpr uint32_t kSetAimMode = 0x408E40;
constexpr uint32_t kNextWeapon = 0x409110;
constexpr uint32_t kSearch = 0x41E050;
constexpr uint32_t kTrack = 0x41E500;
constexpr uint32_t kCloseCombat = 0x41E8B0;
constexpr uint32_t kGroundStart = 0x41EBF0;
constexpr uint32_t kGroundCursor = 0x41EC30;
constexpr uint32_t kGroundLocked = 0x41ED50;
constexpr std::array<uint32_t, 12> kAims{0x409420, 0x409450, 0x409650, 0x409880, 0x409990, 0x409830,
                                         0x409DD0, 0x409F70, 0x40A220, 0x40A410, 0x40A790, 0}; // by the aim mode
constexpr uint32_t kRayToGround = 0x41DF90;   // cdecl (Vector3i* out, from*, direction Vector3s*)
constexpr uint32_t kSeekerPick = 0x4457B0;    // cdecl (flags, cosine, distance, seeker*, current*, direction*)
constexpr uint32_t kInfraredRange = 0x445720; // cdecl (target*, direction*)
constexpr uint32_t kGunLead = 0x444F40;       // cdecl (out*, gun*, weapon type*, target*, shooter*)
constexpr uint32_t kBombFall = 0x414330;      // thiscall on the weapon type (position*, velocity*, impact*, nearest*)

// What they call outside: led into this test.
constexpr uint32_t kLineOfSight = 0x4127A0;    // cdecl (from*, to*, hit*)
constexpr uint32_t kFindNearest = 0x403A90;    // cdecl (reference* out, z, x, radius, flags, not flags)
constexpr uint32_t kQueueMessage = 0x42E9E0;   // cdecl (from, to, kind, argument)
constexpr uint32_t kQueueSound = 0x417E10;     // cdecl (sound, shift)
constexpr uint32_t kMakeShell = 0x450B90;      // thiscall on the object (shooter*, offset*, weapon type*)
constexpr uint32_t kMakeBomb = 0x413AB0;       // thiscall on the object (shooter*, offset*, weapon type*, target*)
constexpr uint32_t kNewObject = 0x434D40;      // cdecl (size)
constexpr uint32_t kAddObject = 0x42E120;      // cdecl (object*)
constexpr uint32_t kShowContacts = 0x43B632;   // cdecl (): the radar screen draws the contacts
constexpr uint32_t kMakeGuidedBody = 0x41F080; // thiscall on the object
constexpr uint32_t kMakeTrail = 0x401000;      // thiscall on the trail
constexpr uint32_t kNewDrawn = 0x419E00;       // cdecl (size): a trail's

// The memory.
constexpr uint32_t kFireControl = 0x481B80;
constexpr size_t kFireControlSize = 0xD6;
constexpr uint32_t kClock = 0x462B70;
constexpr uint32_t kKeys = 0x462A30;
constexpr uint32_t kButtons = 0x462A32;
constexpr uint32_t kMasterModeAt = 0x481D2C;
constexpr uint32_t kHudSymbols = 0x481D30;
constexpr uint32_t kFailures = 0x4820E0;
constexpr uint32_t kFormatVersion = 0x4643F8;
constexpr uint32_t kRandomSeed = 0x465768;
constexpr uint32_t kCurrentView = 0x465970;
constexpr uint32_t kObjectList = 0x482450;
constexpr uint32_t kCouldFire = 0x4628B0;
constexpr uint32_t kHeardRadars = 0x481C70; // 10 of 8 bytes: the object, until when
constexpr uint32_t kHeardCount = 0x481CC0;
constexpr uint32_t kKindHalfLength = 0x480330;
constexpr uint32_t kStoresDrag = 0x463CE0;
constexpr uint32_t kPlayer = 0x481D50;
constexpr std::array<uint32_t, 4> kVersions{0x30314D46, 0x31314D46, 0x32314D46, 0x35314D46}; // "FM10".."FM15"

// An object's fields.
namespace at
{
constexpr uint32_t kHolds = 0x4;
constexpr uint32_t kNext = 0x8;
constexpr uint32_t kId = 0x10;
constexpr uint32_t kSide = 0x12;
constexpr uint32_t kAxes = 0x13;
constexpr uint32_t kPosition = 0x25;
constexpr uint32_t kKind = 0x7F;
constexpr uint32_t kHealth = 0x83;
constexpr uint32_t kFlags = 0x87;
constexpr uint32_t kEcm = 0x8C;
constexpr uint32_t kHeading = 0x8D;
constexpr uint32_t kSpeed = 0x91;
constexpr uint32_t kVelocity = 0x95;
constexpr uint32_t kAlpha = 0xEB;
constexpr uint32_t kRates = 0xF3;
constexpr uint32_t kStations = 0x11D;
constexpr uint32_t kBank = 0x1B2;
constexpr uint32_t kPitch = 0x1B6;
constexpr uint32_t kAirVelocity = 0x1F8;
constexpr uint32_t kFmAxes = 0x21C;
constexpr uint32_t kAccel = 0x2F4;
constexpr uint32_t kMassFine = 0x324;
constexpr uint32_t kMass = 0x328;
} // namespace at

constexpr size_t kObjectSize = 0x200;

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
    uint32_t state_ = 0x46697265u;
};

class Comparison
{
public:
    explicit Comparison(const char* name) : name_(name) {}

    void call()
    {
        ++calls_;
    }

    void skip(uint32_t exception)
    {
        if (skipped_++ == 0)
        {
            exception_ = exception;
        }
    }

    // A call that reached the part the case is about (a lock, a shot): some must.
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
        MESSAGE(std::string(name_) << ": " << calls_ << " calls, " << reached_ << " with an effect looked for, "
                                   << skipped_ << " skipped (a fault in the original, the first " << exception_ << ")");

        if (differences_ != 0)
        {
            MESSAGE(std::string(name_) << ": " << differences_ << " differ, the first: " << first_);
        }

        CHECK(calls_ > 0);
        CHECK(reached_ > 0);
        CHECK(skipped_ < calls_);
        CHECK(differences_ == 0);
    }

private:
    const char* name_;
    uint64_t calls_ = 0;
    uint64_t reached_ = 0;
    uint64_t skipped_ = 0;
    uint32_t exception_ = 0;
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

// What the original's routines called outside of the fire control.
struct Told
{
    World* world = nullptr;
    std::vector<Message> messages;
    std::vector<uint8_t> sounds;
    uint32_t released = 0; // the weapons released and launched
};

Told& told()
{
    static Told t;

    return t;
}

int32_t __cdecl hookLineOfSight(const Vector3i* from, const Vector3i* to, Vector3i*)
{
    Vector3i a;
    Vector3i b;

    std::memcpy(&a, from, sizeof a);
    std::memcpy(&b, to, sizeof b);

    return lineOfSight(*told().world, a, b) ? 1 : 0;
}

void __cdecl hookFindNearest(uint32_t* out, int32_t, int32_t, int32_t, uint32_t, uint32_t)
{
    *out = 0;
}

void __cdecl hookQueueMessage(int32_t from, uint32_t to, int32_t kind, int32_t argument)
{
    told().messages.push_back({static_cast<uint16_t>(from), static_cast<uint16_t>(to), static_cast<int16_t>(kind),
                               static_cast<int16_t>(argument)});
}

void __cdecl hookQueueSound(uint32_t sound, int32_t)
{
    told().sounds.push_back(static_cast<uint8_t>(sound));
}

void __cdecl hookShowContacts() {}

void* __fastcall hookMakeShell(void* self, void*, void*, void*, void*)
{
    ++told().released;
    return self;
}

void* __fastcall hookMakeBomb(void* self, void*, void*, void*, void*, void*)
{
    ++told().released;
    return self;
}

void* __cdecl hookNewObject(uint32_t)
{
    static std::array<uint8_t, 0x100> made{};

    return made.data();
}

void __cdecl hookAddObject(void*) {}

// The guided body's making (launcher*, offset*, axis*, target*, weapon type*, owner*) and its trail's (object*, colour,
// width's shift, width, flags): the launch around them is the original's own.
void* __fastcall hookMakeGuidedBody(void* self, void*, void*, void*, void*, void*, void*, void*)
{
    ++told().released;
    return self;
}

void* __fastcall hookMakeTrail(void* self, void*, void*, int32_t, int32_t, int32_t, int32_t)
{
    return self;
}

// The game's FSIM.LBB mapped once, its tables, and the calls out of the fire control led here.
struct Original
{
    OriginalImage image;
    GameData game;
    std::string error;
    size_t type = 0; // the aircraft type flown: the first with ten stations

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

    // A jump to a routine of this test at the original's.
    void lead(uint32_t place, const void* to)
    {
        uint8_t* code = image.bytesAt(place);
        const uint32_t distance = address(to) - (address(code) + 5);

        code[0] = 0xE9;
        std::memcpy(code + 1, &distance, 4);
    }

    uint32_t weapon(int32_t index)
    {
        return index < 0 ? 0u : get<uint32_t>(data::kWeaponTypesAddress + 4 * static_cast<uint32_t>(index));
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

        while (o->type < weapons->stationLayouts.size() && weapons->stationLayouts[o->type].count < 10)
        {
            ++o->type;
        }

        if (o->type == weapons->stationLayouts.size())
        {
            o->error = path + ": no aircraft type with ten stations";
            return o;
        }

        o->lead(kLineOfSight, reinterpret_cast<const void*>(&hookLineOfSight));
        o->lead(kFindNearest, reinterpret_cast<const void*>(&hookFindNearest));
        o->lead(kQueueMessage, reinterpret_cast<const void*>(&hookQueueMessage));
        o->lead(kQueueSound, reinterpret_cast<const void*>(&hookQueueSound));
        o->lead(kShowContacts, reinterpret_cast<const void*>(&hookShowContacts));
        o->lead(kMakeShell, reinterpret_cast<const void*>(&hookMakeShell));
        o->lead(kMakeBomb, reinterpret_cast<const void*>(&hookMakeBomb));
        o->lead(kNewObject, reinterpret_cast<const void*>(&hookNewObject));
        o->lead(kAddObject, reinterpret_cast<const void*>(&hookAddObject));
        o->lead(kMakeGuidedBody, reinterpret_cast<const void*>(&hookMakeGuidedBody));
        o->lead(kMakeTrail, reinterpret_cast<const void*>(&hookMakeTrail));
        o->lead(kNewDrawn, reinterpret_cast<const void*>(&hookNewObject));

        // The kinds' lengths (the radar's reach asks for them): no program's start filled them.
        for (uint32_t k = 0; k < data::kObjectKinds; ++k)
        {
            const int16_t half = static_cast<int16_t>((k * 97) % 1400);

            o->game.kinds[k].halfLength = half;
            o->put(kKindHalfLength + 2 * k, half);
        }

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

// The x87 FPU as the original's start-up sets it (a vector's length takes a root).
class FpuAsTheGame
{
public:
    FpuAsTheGame()
    {
        _controlfp_s(&saved_, 0, 0);

        unsigned int unused = 0;

        _controlfp_s(&unused, _PC_53 | _RC_NEAR, _MCW_PC | _MCW_RC);
    }

    FpuAsTheGame(const FpuAsTheGame&) = delete;
    FpuAsTheGame& operator=(const FpuAsTheGame&) = delete;

    ~FpuAsTheGame()
    {
        unsigned int unused = 0;

        _controlfp_s(&unused, saved_, _MCW_PC | _MCW_RC);
    }

private:
    unsigned int saved_ = 0;
};

Vector3s randomUnit(Random& random)
{
    Vector3s v{random.shortRange(-0x4000, 0x4000), random.shortRange(-0x4000, 0x4000),
               random.shortRange(-0x4000, 0x4000)};

    if (v.x == 0 && v.y == 0 && v.z == 0)
    {
        v.x = 0x4000;
    }

    normalize(v);

    return v;
}

class Target final : public SimObject
{
};

// The scalar fields of the fire control at their places in the original's block.
template <typename Visit>
void eachField(FireControl& f, Visit visit)
{
    visit(0x00, f.flags, "flags");
    visit(0x02, f.contactCount, "contactCount");
    visit(0x04, f.currentContact, "currentContact");
    visit(0x5E, f.scanClock, "scanClock");
    visit(0x62, f.direction.x, "direction.x");
    visit(0x64, f.direction.y, "direction.y");
    visit(0x66, f.direction.z, "direction.z");
    visit(0x68, f.distance, "distance");
    visit(0x6C, f.closingSpeed, "closingSpeed");
    visit(0x6E, f.minRange, "minRange");
    visit(0x70, f.maxRange, "maxRange");
    visit(0x72, f.aspect, "aspect");
    visit(0x74, f.offNose, "offNose");
    visit(0x76, f.crossingRate, "crossingRate");
    visit(0x78, f.azimuth, "azimuth");
    visit(0x7A, f.elevation, "elevation");
    visit(0x7C, f.zoneAzimuth, "zoneAzimuth");
    visit(0x7E, f.zoneElevation, "zoneElevation");
    visit(0x80, f.markAzimuth, "markAzimuth");
    visit(0x82, f.markElevation, "markElevation");
    visit(0x88, f.aimMarkX, "aimMarkX");
    visit(0x8A, f.aimMarkY, "aimMarkY");
    visit(0x90, f.flightTime, "flightTime");
    visit(0x94, f.canFire, "canFire");
    visit(0x96, f.lastShotClock, "lastShotClock");
    visit(0x9A, f.targetFilter, "targetFilter");
    visit(0x9C, f.groundStep, "groundStep");
    visit(0x9E, f.pointSeen, "pointSeen");
    visit(0xA0, f.point.x, "point.x");
    visit(0xA4, f.point.y, "point.y");
    visit(0xA8, f.point.z, "point.z");
    visit(0xAC, f.cursorX, "cursorX");
    visit(0xAE, f.cursorY, "cursorY");
    visit(0xB4, f.pointAzimuth, "pointAzimuth");
    visit(0xB6, f.pointElevation, "pointElevation");
    visit(0xB8, f.lineOfSight, "lineOfSight");
    visit(0xBA, f.seekerLimit, "seekerLimit");
    visit(0xBC, f.seekerAxis.x, "seekerAxis.x");
    visit(0xBE, f.seekerAxis.y, "seekerAxis.y");
    visit(0xC0, f.seekerAxis.z, "seekerAxis.z");
    visit(0xC2, f.aimPoint.x, "aimPoint.x");
    visit(0xC6, f.aimPoint.y, "aimPoint.y");
    visit(0xCA, f.aimPoint.z, "aimPoint.z");
    visit(0xCE, f.rounds, "rounds");
    visit(0xD0, f.readyStations, "readyStations");
    visit(0xD2, f.selectedStations, "selectedStations");
    visit(0xD4, f.radarMode, "radarMode");
    visit(0xD5, f.aimMode, "aimMode");
}

// One state of the world on both sides: the player's aircraft, six objects, the fire control.
class State
{
public:
    static constexpr size_t kObjects = 6;

    State() : o_(original()), world_(std::make_unique<World>(o_.game))
    {
        World& w = *world_;

        for (Target& t : objects_)
        {
            t.flags = kObjectSteps; // else it goes among the objects that never step
            w.objects.add(t);
        }

        // The player's aircraft in the list as in a flight.
        w.player.flags = kObjectSteps;
        w.objects.add(w.player);
        w.player.typeIndex = o_.type;
        told().world = world_.get();

        for (size_t i = 0; i < data::kWeaponTypes; ++i)
        {
            if (o_.game.weapons.types[i].present)
            {
                present_.push_back(static_cast<int32_t>(i));
            }
        }

        // The list's order for the original: the last added first.
        for (SimObject* object = w.objects.first(); object != nullptr; object = object->next())
        {
            list_.push_back(object);
        }
    }

    World& world()
    {
        return *world_;
    }

    PlayerAircraft& player()
    {
        return world_->player;
    }

    FireControl& fire()
    {
        return world_->player.fireControl;
    }

    Target& object(size_t i)
    {
        return objects_[i];
    }

    uint32_t theirs(const SimObject* object)
    {
        if (object == nullptr)
        {
            return 0;
        }

        if (object == &world_->player)
        {
            return o_.mapped(kPlayer);
        }

        for (size_t i = 0; i < kObjects; ++i)
        {
            if (object == &objects_[i])
            {
                return address(blocks_[i].data());
            }
        }

        return 0xDEADBEEF;
    }

    void make(Random& random)
    {
        World& w = *world_;
        PlayerAircraft& p = w.player;

        w.version = static_cast<data::MissionVersion>(random.range(0, 3));
        w.clock = static_cast<uint32_t>(random.range(0x100, 0x100000));

        if (random.chance(60))
        {
            w.clock &= random.chance(50) ? ~0xFu : ~0x1Fu;
        }

        w.random.seed(random.next());
        w.keys.masterMode = random.shortRange(kMasterLongRange, kMasterHelmet);
        w.input.keys =
            static_cast<uint16_t>((random.chance(40) ? kButtonLock : 0) | (random.chance(20) ? kButtonContact : 0) |
                                  (random.chance(50) ? kButtonFire : 0));
        w.input.buttons = static_cast<uint16_t>(random.chance(50) ? random.next() & kButtonCursors : 0);
        w.input.lookAzimuth = random.shortRange(-0x300, 0x300);
        w.input.lookElevation = random.shortRange(-0x300, 0x300);

        p.side = static_cast<uint8_t>(random.range(1, 2));
        p.pose.position = {random.range(-3000000, 3000000), random.range(0x400, 0x50000),
                           random.range(-3000000, 3000000)};
        makeAxes(random, p.pose.axes, random.chance(80));
        makeAxes(random, p.fmPose.axes, random.chance(80));
        p.heading = random.range(0, 0x3FFF);
        p.pitch = random.range(-0x400, 0x400);
        p.bank = random.range(-0x2000, 0x2000);
        p.alpha = random.shortRange(-0x200, 0x600);
        p.rates = {random.shortRange(-0x200, 0x200), random.shortRange(-0x200, 0x200),
                   random.shortRange(-0x200, 0x200)};
        p.speed = random.range(40, 700);
        p.velocity = randomVelocity(random);
        p.airVelocity = randomVelocity(random);
        p.accel = {random.shortRange(-0x100, 0x100), random.shortRange(-0x100, 0x400),
                   random.shortRange(-0x100, 0x100)};
        p.failures = random.chance(15) ? random.next() & 0x4FFF : 0;
        p.hudSymbols = 0;
        p.ecm = 0;
        p.flags = kObjectAlive | kObjectSteps | kObjectMoving | (random.chance(50) ? 3u : 0u);

        for (Target& t : objects_)
        {
            makeObject(random, t);
        }

        p.radarWarning.radarCount = random.range(0, 4);

        for (size_t i = 0; i < RadarWarning::kRadars; ++i)
        {
            p.radarWarning.radar[i] = objects_[static_cast<size_t>(random.range(0, kObjects - 1))].id;
        }

        makeStations(random);
        makeFireControl(random);
    }

    // The weapon chosen: one of a kind asked for (any without), with it at some of the stations.
    template <typename Wanted>
    void choose(Random& random, Wanted wanted)
    {
        std::vector<int32_t> fit;

        for (const int32_t i : present_)
        {
            if (wanted(o_.game.weapons.types[static_cast<size_t>(i)]))
            {
                fit.push_back(i);
            }
        }

        const int32_t weapon = fit[random.next() % fit.size()];
        Stations& stations = player().stations;
        FireControl& f = fire();

        stations.selectedWeapon = weapon;

        const int32_t first = random.range(0, 6);
        const int32_t last = first + random.range(0, 3);

        for (int32_t n = first; n <= last; ++n)
        {
            stations.station[static_cast<size_t>(n)] = {weapon, random.shortRange(1, 4)};
            f.selectedStations = static_cast<uint16_t>(f.selectedStations | 1u << n);
        }

        stations.selectedStation = static_cast<int16_t>(first);
        f.readyStations = random.chance(50) ? f.selectedStations : uint16_t{0};
        f.rounds = random.shortRange(1, 12);
    }

    void put()
    {
        World& w = *world_;
        PlayerAircraft& p = w.player;

        told().messages.clear();
        told().sounds.clear();
        told().released = 0;
        sounds_ = w.sounds.written();

        while (!w.messages.empty())
        {
            w.messages.take();
        }

        o_.put(kClock, w.clock);
        o_.put(kFormatVersion, kVersions[static_cast<size_t>(w.version)]);
        o_.put(kRandomSeed, w.random.state());
        o_.put(kMasterModeAt, static_cast<int32_t>(w.keys.masterMode));
        o_.put(kKeys, w.input.keys);
        o_.put(kButtons, w.input.buttons);
        o_.put(kHudSymbols, p.hudSymbols);
        o_.put(kFailures, p.failures);
        o_.put(kCurrentView, uint32_t{0});
        o_.put(kCouldFire, p.fireControl.couldFire);

        // The objects and the list.
        for (size_t i = 0; i < kObjects; ++i)
        {
            blocks_[i].fill(0);
            putObject(blocks_[i].data(), objects_[i]);
        }

        uint8_t* own = o_.image.bytesAt(kPlayer);

        putObject(own, p);

        const auto field = [own](uint32_t place, const auto& value) { std::memcpy(own + place, &value, sizeof value); };

        field(at::kHeading, p.heading);
        field(at::kAlpha, p.alpha);
        field(at::kRates, p.rates);
        field(at::kBank, p.bank);
        field(at::kPitch, p.pitch);
        field(at::kAirVelocity, p.airVelocity);
        field(at::kFmAxes, p.fmPose.axes);
        field(at::kAccel, p.accel);
        field(at::kMassFine, p.massFine);
        field(at::kMass, p.mass);
        o_.put(kStoresDrag, p.aero.storesDrag);

        uint32_t next = 0;

        for (size_t i = list_.size(); i-- > 0;)
        {
            const uint32_t place = theirs(list_[i]);

            std::memcpy(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(place)) + at::kNext, &next, 4);
            next = place;
        }

        o_.put(kObjectList, next);
        o_.put(kHeardCount, p.radarWarning.radarCount);

        for (uint32_t i = 0; i < RadarWarning::kRadars; ++i)
        {
            o_.put(kHeardRadars + 8 * i, theirs(w.objects.find(p.radarWarning.radar[i])));
        }

        // The stations: emptied, the weapon chosen, its station, the layout, then the count and the weapon of each.
        const Stations& s = p.stations;

        field(at::kStations, s.emptied);
        field(at::kStations + 2, o_.weapon(s.selectedWeapon));
        field(at::kStations + 6, s.selectedStation);
        field(at::kStations + 8,
              o_.get<uint32_t>(data::kAircraftTypesAddress +
                               static_cast<uint32_t>(o_.type * sizeof(data::AircraftTypeRecord) +
                                                     offsetof(data::AircraftTypeRecord, stationLayout))));

        for (uint32_t n = 0; n < Stations::kCount; ++n)
        {
            field(at::kStations + 0xC + 6 * n, s.station[n].count);
            field(at::kStations + 0xE + 6 * n, o_.weapon(s.station[n].weapon));
        }

        std::memset(o_.image.bytesAt(kFireControl), 0, kFireControlSize);

        FireControl& f = fire();

        eachField(f, [this](uint32_t place, auto& value, const char*) { o_.put(kFireControl + place, value); });

        for (uint32_t i = 0; i < FireControl::kMaxContacts; ++i)
        {
            const FireControl::Contact& contact = f.contacts[i];

            o_.put(kFireControl + 6 + 8 * i, theirs(contact.object.get()));
            o_.put(kFireControl + 10 + 8 * i, contact.blipY);
            o_.put(kFireControl + 12 + 8 * i, contact.blipX);
        }

        o_.put(kFireControl + 0x56, theirs(f.target.get()));
        o_.put(kFireControl + 0x5A, theirs(f.groundTarget.get()));
        o_.put(kFireControl + 0x84, w.input.lookAzimuth);
        o_.put(kFireControl + 0x86, w.input.lookElevation);
    }

    OriginalResult run(uint32_t routine)
    {
        return o_.image.callThis(routine, o_.mapped(kFireControl));
    }

    void compare(Comparison& c, uint64_t call)
    {
        World& w = *world_;
        PlayerAircraft& p = w.player;
        FireControl& f = fire();

        eachField(f,
                  [this, &c, call](uint32_t place, auto& value, const char* name)
                  {
                      using Value = std::remove_reference_t<decltype(value)>;
                      c.same(value, o_.get<Value>(kFireControl + place), name, call);
                  });

        for (uint32_t i = 0; i < FireControl::kMaxContacts; ++i)
        {
            const FireControl::Contact& contact = f.contacts[i];

            c.same(theirs(contact.object.get()), o_.get<uint32_t>(kFireControl + 6 + 8 * i), "a contact", call);
            c.same(contact.blipY, o_.get<int16_t>(kFireControl + 10 + 8 * i), "a contact's blipY", call);
            c.same(contact.blipX, o_.get<int16_t>(kFireControl + 12 + 8 * i), "a contact's blipX", call);
        }

        c.same(theirs(f.target.get()), o_.get<uint32_t>(kFireControl + 0x56), "target", call);
        c.same(theirs(f.groundTarget.get()), o_.get<uint32_t>(kFireControl + 0x5A), "groundTarget", call);
        c.same(w.input.keys, o_.get<uint16_t>(kKeys), "keys", call);
        c.same(w.input.buttons, o_.get<uint16_t>(kButtons), "buttons", call);
        c.same(p.hudSymbols, o_.get<uint32_t>(kHudSymbols), "hudSymbols", call);
        c.same(w.random.state(), o_.get<uint32_t>(kRandomSeed), "random", call);
        c.same(f.couldFire, o_.get<int16_t>(kCouldFire), "couldFire", call);
        c.same(o_.weapon(p.stations.selectedWeapon), o_.get<uint32_t>(kPlayer + at::kStations + 2), "selectedWeapon",
               call);
        c.same(p.stations.selectedStation, o_.get<int16_t>(kPlayer + at::kStations + 6), "selectedStation", call);

        for (uint32_t n = 0; n < Stations::kCount; ++n)
        {
            c.same(p.stations.station[n].count, o_.get<int16_t>(kPlayer + at::kStations + 0xC + 6 * n), "a count",
                   call);
            c.same(o_.weapon(p.stations.station[n].weapon), o_.get<uint32_t>(kPlayer + at::kStations + 0xE + 6 * n),
                   "a station's weapon", call);
        }

        c.same(p.stations.emptied, o_.get<uint16_t>(kPlayer + at::kStations), "the emptied bits", call);
        c.same(p.massFine, o_.get<int32_t>(kPlayer + at::kMassFine), "the fine mass", call);
        c.same(p.mass, o_.get<int32_t>(kPlayer + at::kMass), "the mass", call);
        c.same(p.aero.storesDrag, o_.get<int32_t>(kStoresDrag), "the stores' drag", call);

        // The messages (ours taken off from the last) and the sounds.
        const std::vector<Message>& messages = told().messages;
        size_t left = messages.size();

        while (!w.messages.empty())
        {
            const Message ours = w.messages.take();
            const Message theirs = left > 0 ? messages[--left] : Message{};

            c.same(ours.to, theirs.to, "a message's receiver", call);
            c.same(ours.from, theirs.from, "a message's sender", call);
            c.same(ours.kind, theirs.kind, "a message's kind", call);
            c.same(ours.arg, theirs.arg, "a message's argument", call);
        }

        c.same(0, static_cast<int64_t>(left), "the messages not sent", call);

        const std::vector<uint8_t>& sounds = told().sounds;

        c.same(w.sounds.written() - sounds_, static_cast<int64_t>(sounds.size()), "the sounds", call);

        for (uint32_t i = 0; i < sounds.size() && sounds_ + i < w.sounds.written(); ++i)
        {
            c.same(w.sounds.at(sounds_ + i).sound, sounds[i], "a sound", call);
        }
    }

private:
    static Vector3s randomVelocity(Random& random)
    {
        return {random.shortRange(-600, 600), random.shortRange(-300, 300), random.shortRange(-600, 600)};
    }

    static void makeAxes(Random& random, Axes& axes, bool nearlyLevel)
    {
        axes.axis[0] = randomUnit(random);
        axes.axis[1] = randomUnit(random);

        if (nearlyLevel)
        {
            axes.axis[0].y = static_cast<int16_t>(axes.axis[0].y / 4);
            axes.axis[1] = {random.shortRange(-0x1800, 0x1800), 0x3C00, random.shortRange(-0x1800, 0x1800)};
            normalize(axes.axis[0]);
        }

        axes.axis[2] = cross14(axes.axis[0], axes.axis[1]);
        normalize(axes.axis[2]);
        axes.axis[1] = cross14(axes.axis[2], axes.axis[0]);
        normalize(axes.axis[1]);
    }

    // Mostly near the nose, where the sensors and the seekers look.
    void makeObject(Random& random, Target& t)
    {
        const PlayerAircraft& p = player();
        const int32_t reach = random.chance(70) ? random.range(2000, 120000) : random.range(100, 900000);
        const int32_t wide = random.chance(60) ? reach / 40 : reach / 3;
        const Vector3s& nose = p.pose.axes.axis[0];
        const auto along = [reach](int16_t part) { return static_cast<int32_t>(int64_t{part} * reach / 0x4000); };
        const int32_t back = random.chance(10) ? -1 : 1;

        t.pose.position = {p.pose.position.x + back * along(nose.x) + random.range(-wide, wide),
                           p.pose.position.y + back * along(nose.y) + random.range(-wide, wide),
                           p.pose.position.z + back * along(nose.z) + random.range(-wide, wide)};
        makeAxes(random, t.pose.axes, random.chance(50));
        t.side = static_cast<uint8_t>(random.range(1, 2));

        const int32_t pick = random.range(0, 19);

        t.kind = pick == 0 ? 0x7Fu : pick == 1 ? 0x14u : static_cast<uint32_t>(random.range(0, data::kObjectKinds - 1));
        t.health = random.range(1, 100);
        t.flags = kObjectSteps;
        t.flags |= random.chance(90) ? kObjectAlive : 0u;
        t.flags |= random.chance(85) ? kObjectMoving : 0u;
        t.flags |= random.chance(80) ? kObjectSeenByInfrared : 0u;
        t.flags |= random.chance(80) ? kObjectSeenByRadar : 0u;
        t.flags |= random.chance(10) ? 0x100u : 0u;
        t.flags |= random.chance(20) ? kObjectOnGround : 0u;
        t.ecm = random.chance(20) ? static_cast<uint8_t>(random.next()) : uint8_t{0};
        t.speed = random.chance(80) ? random.range(0x28, 0x514) : random.range(0, 0x600);
        t.velocity = randomVelocity(random);
    }

    void makeStations(Random& random)
    {
        Stations& s = player().stations;
        const int32_t count = o_.game.weapons.stationLayouts[o_.type].count;

        s = {};

        int32_t weapon = -1;

        for (int32_t n = 0; n < count; ++n)
        {
            if (n == 0)
            {
                weapon = gun_ >= 0 ? gun_ : gun_ = findGun();
            }
            else if (random.chance(50) || n == 1)
            {
                weapon = random.chance(20) ? -1 : present_[random.next() % present_.size()];
            }

            s.station[static_cast<size_t>(n)] = {weapon, weapon < 0 ? int16_t{0} : random.shortRange(0, 4)};
        }

        s.selectedStation = random.shortRange(0, count - 1);
        s.selectedWeapon = s.station[static_cast<size_t>(s.selectedStation)].weapon;
    }

    int32_t findGun() const
    {
        for (const int32_t i : present_)
        {
            if (o_.game.weapons.types[static_cast<size_t>(i)].category() == data::WeaponCategory::Gun)
            {
                return i;
            }
        }

        return present_.front();
    }

    void makeFireControl(Random& random)
    {
        FireControl& f = fire();
        World& w = *world_;
        const auto any = [&]() -> SimObject* { return &objects_[static_cast<size_t>(random.range(0, kObjects - 1))]; };

        eachField(f, [&random](uint32_t, auto& value, const char*)
                  { value = static_cast<std::remove_reference_t<decltype(value)>>(random.next()); });
        f.flags = static_cast<uint16_t>(random.next() & 0xFC);
        f.flags = static_cast<uint16_t>(random.chance(75) ? f.flags & ~FireControl::kGunMode : f.flags);
        f.target.set((f.flags & FireControl::kSensorOn) != 0 || random.chance(50) ? any() : nullptr);
        f.groundTarget.set(any());
        f.contactCount = random.shortRange(0, 4);
        f.currentContact = random.shortRange(0, 4);

        for (size_t i = 0; i < FireControl::kMaxContacts; ++i)
        {
            f.contacts[i].object.set(static_cast<int32_t>(i) < f.contactCount ? any() : nullptr);
            f.contacts[i].blipX = random.shortRange(-0x4000, 0x4000);
            f.contacts[i].blipY = random.shortRange(-0x4000, 0x4000);
        }

        f.scanClock = x86::add(w.clock, static_cast<uint32_t>(random.range(-0x40, 0x10)));
        f.lastShotClock = x86::sub(w.clock, static_cast<uint32_t>(random.range(0, 0x60)));
        f.distance = random.chance(80) ? random.range(1000, 200000) : random.range(1, 2000000);
        f.closingSpeed = random.shortRange(-600, 600);
        f.crossingRate = random.shortRange(0, 0x300);
        f.offNose = random.shortRange(0x3000, 0x4000);
        f.aspect = random.shortRange(-0x2000, 0x2000);
        f.azimuth = random.shortRange(-0x600, 0x600);
        f.elevation = random.shortRange(-0x600, 0x600);
        f.cursorX = random.shortRange(-0x600, 0x600);
        f.cursorY = random.shortRange(-0xA00, 0xA00);
        f.pointSeen = random.shortRange(0, 1);
        f.lineOfSight = random.shortRange(0, 1);
        f.seekerLimit = random.chance(50) ? int16_t{0} : int16_t{0x1C7};
        f.groundStep = random.shortRange(0, 2);

        const Vector3i& from = player().pose.position;

        f.point = {from.x + random.range(-200000, 200000), 0, from.z + random.range(-200000, 200000)};
        f.aimPoint = {from.x + random.range(-100000, 100000), 0, from.z + random.range(-100000, 100000)};
        f.selectedStations = 0;
        f.readyStations = 0;

        for (size_t n = 0; n < Stations::kCount; ++n)
        {
            const Station& s = player().stations.station[n];

            if (s.weapon >= 0 && s.weapon == player().stations.selectedWeapon && s.count != 0)
            {
                f.selectedStations = static_cast<uint16_t>(f.selectedStations | 1u << n);
            }
        }

        f.readyStations = random.chance(60) ? f.selectedStations : uint16_t{0};
        f.rounds = random.shortRange(1, 12);
        f.canFire = 0;
        f.couldFire = random.shortRange(0, 1);
        f.radarMode = static_cast<uint8_t>(random.range(0, 6));
        f.aimMode = FireControl::kAimNothing;
    }

    void putObject(uint8_t* block, const SimObject& object)
    {
        const auto field = [block](uint32_t place, const auto& value)
        { std::memcpy(block + place, &value, sizeof value); };

        field(at::kHolds, uint32_t{1000}); // never let go of
        field(at::kId, object.id);
        field(at::kSide, object.side);
        field(at::kAxes, object.pose.axes);
        field(at::kPosition, object.pose.position);
        field(at::kKind, object.kind);
        field(at::kHealth, object.health);
        field(at::kFlags, object.flags);
        field(at::kEcm, object.ecm);
        field(at::kSpeed, object.speed);
        field(at::kVelocity, object.velocity);
    }

    Original& o_;
    std::unique_ptr<World> world_;
    std::array<Target, kObjects> objects_;
    alignas(8) std::array<std::array<uint8_t, kObjectSize>, kObjects> blocks_{};
    std::vector<SimObject*> list_;
    std::vector<int32_t> present_;
    int32_t gun_ = -1;
    uint32_t sounds_ = 0;
};

// The objects are held by the fire control: one state for the whole file, never destroyed.
State& state()
{
    static State* s = new State;

    return *s;
}

// `calls` random states: `prepare` narrows one, the original's routine and `ours` run on it; `effect` says whether
// what the case is about came to pass.
template <typename Prepare, typename Ours, typename Effect>
void compareRoutine(const char* name, uint32_t routine, uint64_t calls, Prepare prepare, Ours ours, Effect effect)
{
    FpuAsTheGame fpu;
    State& s = state();
    Random random;
    Comparison c(name);

    for (uint64_t call = 0; call < calls; ++call)
    {
        s.make(random);
        prepare(s, random);
        s.put();

        const OriginalResult r = s.run(routine);

        if (r.exception != 0)
        {
            c.skip(r.exception);
            continue;
        }

        c.call();
        ours(s);

        if (effect(s))
        {
            c.reached();
        }

        s.compare(c, call);
    }

    c.check();
}

const auto anyEffect = [](State&) { return true; };

constexpr uint64_t kCalls = 300000;
} // namespace

TEST_CASE("fire control (original): the bombs' fall")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    FpuAsTheGame fpu;
    Random random;
    Comparison c("the bombs' fall");
    std::vector<int32_t> bombs;

    for (size_t i = 0; i < data::kWeaponTypes; ++i)
    {
        const data::WeaponType& type = o.game.weapons.types[i];

        if (type.present && type.category() == data::WeaponCategory::Bomb)
        {
            bombs.push_back(static_cast<int32_t>(i));
        }
    }

    REQUIRE(!bombs.empty());

    for (uint64_t call = 0; call < 1000000; ++call)
    {
        const int32_t bomb = bombs[random.next() % bombs.size()];
        const uint32_t kind = o.game.weapons.types[static_cast<size_t>(bomb)].kind;
        const Vector3i position{random.range(-3000000, 3000000), random.range(0, 0x60000),
                                random.range(-3000000, 3000000)};
        const Vector3s velocity{random.shortRange(-900, 900), random.shortRange(-600, 600),
                                random.shortRange(-900, 900)};
        Vector3i impact{};
        Vector3i nearest{};
        const uint32_t args[4] = {address(&position), address(&velocity), address(&impact), address(&nearest)};
        const OriginalResult r = o.image.callThis(kBombFall, o.weapon(bomb), args, 4);

        if (r.exception != 0)
        {
            c.skip(r.exception);
            continue;
        }

        c.call();
        c.reached();

        const BombFall ours = bombFall(kind, position, velocity);

        c.same(ours.time, static_cast<int32_t>(r.eax), "time", call);
        c.same(ours.impact.x, impact.x, "impact.x", call);
        c.same(ours.impact.y, impact.y, "impact.y", call);
        c.same(ours.impact.z, impact.z, "impact.z", call);

        if (kind == kBombGuided)
        {
            c.same(ours.nearest.x, nearest.x, "nearest.x", call);
            c.same(ours.nearest.y, nearest.y, "nearest.y", call);
            c.same(ours.nearest.z, nearest.z, "nearest.z", call);
        }
    }

    c.check();
}

TEST_CASE("fire control (original): the ray to the ground")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Random random;
    Comparison c("the ray to the ground");

    for (uint64_t call = 0; call < 1000000; ++call)
    {
        const Vector3i from{random.range(-3000000, 3000000), random.range(0, 0x60000), random.range(-3000000, 3000000)};
        const Vector3s direction = randomUnit(random);
        Vector3i theirs{1, 2, 3};
        Vector3i ours{1, 2, 3};
        const uint32_t args[3] = {address(&theirs), address(&from), address(&direction)};
        const OriginalResult r = o.image.callStack(kRayToGround, args, 3);

        if (r.exception != 0)
        {
            c.skip(r.exception);
            continue;
        }

        c.call();

        const bool met = rayToGround(ours, from, direction);

        if (met)
        {
            c.reached();
        }

        c.same(met ? 1 : 0, static_cast<int16_t>(r.eax) != 0 ? 1 : 0, "met", call);
        c.same(ours.x, theirs.x, "x", call);
        c.same(ours.y, theirs.y, "y", call);
        c.same(ours.z, theirs.z, "z", call);
    }

    c.check();
}

TEST_CASE("fire control (original): the seeker's pick, the heat's range and the gun's lead")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    FpuAsTheGame fpu;
    State& s = state();
    Random random;
    Comparison pick("the seeker's pick");
    Comparison heat("the heat's range");
    Comparison lead("the gun's lead");

    for (uint64_t call = 0; call < kCalls; ++call)
    {
        s.make(random);

        SimObject& target = s.object(0);
        const Vector3s direction = random.chance(80) ? s.player().pose.axes.axis[0] : randomUnit(random);
        const int32_t distance = random.range(2000, 120000);
        const uint32_t seen = static_cast<uint32_t>(random.range(1, 3));
        const int16_t cone = random.shortRange(0x3000, 0x3FE9);

        s.put();

        const uint32_t args[6] = {seen,
                                  static_cast<uint32_t>(int32_t{cone}),
                                  static_cast<uint32_t>(distance),
                                  s.theirs(&s.player()),
                                  s.theirs(&target),
                                  address(&direction)};
        const OriginalResult r = o.image.callStack(kSeekerPick, args, 6);
        SimObject* const ours = seekerPick(s.world(), seen, cone, distance, s.player(), &target, direction);

        pick.call();

        if (ours != &target)
        {
            pick.reached();
        }

        pick.same(s.theirs(ours), r.eax, "the object", call);

        const uint32_t heatArgs[2] = {s.theirs(&target), address(&direction)};
        const OriginalResult h = o.image.callStack(kInfraredRange, heatArgs, 2);

        heat.call();
        heat.reached();
        heat.same(infraredRange(target, direction), static_cast<int32_t>(h.eax), "the range", call);

        const int32_t gun = s.player().stations.station[0].weapon;
        const Vector3i place = s.player().pose.position;
        Vector3s theirs{};
        const uint32_t leadArgs[5] = {address(&theirs), address(&place), o.weapon(gun), s.theirs(&target),
                                      s.theirs(&s.player())};
        const OriginalResult l = o.image.callStack(kGunLead, leadArgs, 5);

        if (l.exception != 0)
        {
            lead.skip(l.exception);
            continue;
        }

        Vector3s out{};
        const int16_t time =
            gunLead(out, place, o.game.weapons.types[static_cast<size_t>(gun)].muzzleSpeed(), target, s.player());

        lead.call();
        lead.reached();
        lead.same(time, static_cast<int16_t>(l.eax), "the time", call);
        lead.same(out.x, theirs.x, "x", call);
        lead.same(out.y, theirs.y, "y", call);
        lead.same(out.z, theirs.z, "z", call);
    }

    pick.check();
    heat.check();
    lead.check();
}

TEST_CASE("fire control (original): the sensors let go, the master modes and the weapon chosen")
{
    if (!available())
    {
        return;
    }

    const auto nothing = [](State&, Random&) {};
    const auto chosen = [](State& s) { return s.player().stations.selectedWeapon >= 0; };

    compareRoutine(
        "the radar off", kRadarOffRoutine, kCalls, nothing, [](State& s) { s.fire().radarOff(s.world()); }, anyEffect);
    compareRoutine(
        "the EOS off", kEosOffRoutine, kCalls, nothing, [](State& s) { s.fire().eosOff(s.world()); }, anyEffect);
    compareRoutine(
        "the aim mode of the weapon", kSetAimMode, kCalls, nothing, [](State& s) { s.fire().setAimMode(s.world()); },
        chosen);
    compareRoutine(
        "the master mode's first weapon", kSelectDefault, kCalls, nothing,
        [](State& s) { s.fire().selectDefault(s.world()); }, chosen);
    compareRoutine(
        "the master mode entered", kEnterMasterMode, kCalls, nothing,
        [](State& s) { s.fire().enterMasterMode(s.world()); }, chosen);
    compareRoutine(
        "the next weapon", kNextWeapon, kCalls, nothing, [](State& s) { s.fire().nextWeapon(s.world()); }, chosen);
}

TEST_CASE("fire control (original): the radar's modes")
{
    if (!available())
    {
        return;
    }

    const auto mode = [](uint8_t radarMode)
    {
        return [radarMode](State& s, Random& random)
        {
            FireControl& f = s.fire();

            f.radarMode = radarMode;

            if (random.chance(80))
            {
                f.flags = static_cast<uint16_t>(
                    f.flags | (random.chance(60) ? FireControl::kRadarSearching : FireControl::kEosSearching));
            }
        };
    };

    const auto step = [](State& s) { s.fire().radarStep(s.world()); };

    compareRoutine("the search", kSearch, kCalls, mode(FireControl::kRadarSearch), step,
                   [](State& s) { return s.fire().contacts[0].object.get() != nullptr; });
    compareRoutine("the close combat", kCloseCombat, kCalls, mode(FireControl::kRadarCloseCombat), step,
                   [](State& s) { return s.fire().radarMode == FireControl::kRadarTrack; });

    compareRoutine(
        "the track", kTrack, kCalls,
        [&mode](State& s, Random& random)
        {
            mode(FireControl::kRadarTrack)(s, random);
            s.fire().target.set(&s.object(0));
            if (random.chance(70))
            {
                s.world().input.keys = 0;
            }
        },
        step, [](State& s) { return s.fire().target.get() != nullptr; });

    compareRoutine("the ground radar started", kGroundStart, kCalls, mode(FireControl::kRadarGroundStart), step,
                   anyEffect);
    compareRoutine("the ground radar's cursor", kGroundCursor, kCalls, mode(FireControl::kRadarGroundCursor), step,
                   [](State& s) { return s.fire().pointSeen != 0; });
    compareRoutine("the ground radar's point", kGroundLocked, kCalls, mode(FireControl::kRadarGroundLocked), step,
                   [](State& s) { return s.fire().radarMode == FireControl::kRadarGroundLocked; });
}

TEST_CASE("fire control (original): the aim modes")
{
    if (!available())
    {
        return;
    }

    using Weapon = data::WeaponType;

    const auto aim = [](uint8_t aimMode, auto wanted)
    {
        return [aimMode, wanted](State& s, Random& random)
        {
            FireControl& f = s.fire();

            f.selectedStations = 0;
            s.choose(random, wanted);
            f.aimMode = aimMode;

            if (random.chance(50))
            {
                s.world().input.keys = 0;
            }
        };
    };

    const auto step = [](State& s) { s.fire().aimStep(s.world()); };
    const auto fires = [](State& s) { return s.fire().canFire != 0; };
    const auto category = [](data::WeaponCategory wanted)
    { return [wanted](const Weapon& w) { return w.category() == wanted; }; };

    const auto locked = [](auto prepare)
    {
        return [prepare](State& s, Random& random)
        {
            prepare(s, random);

            FireControl& f = s.fire();

            f.target.set(&s.object(0));
            f.flags = static_cast<uint16_t>(f.flags | FireControl::kRadarOn);
        };
    };

    const auto air = [](const Weapon& w) { return (w.kind & 0x7F0) == 0x410; };
    const auto tv = [](const Weapon& w) { return (w.kind & 0x7F0) == 0x420; };
    const auto bomb = [](const Weapon& w)
    { return w.category() == data::WeaponCategory::Bomb && w.kind != kBombGuided; };

    compareRoutine("aim: a missile at the lock", kAims[1], kCalls, locked(aim(FireControl::kAimMissile, air)), step,
                   fires);
    compareRoutine("aim: a missile's own seeker", kAims[2], kCalls, aim(FireControl::kAimSeeker, air), step, fires);
    compareRoutine("aim: a steered missile", kAims[3], kCalls, aim(FireControl::kAimTvMissile, tv), step, fires);
    compareRoutine("aim: a missile at a radar", kAims[4], kCalls,
                   aim(FireControl::kAimAntiRadar, [](const Weapon& w) { return (w.kind & 0x7F0) == 0x480; }), step,
                   fires);
    compareRoutine("aim: a missile at the ground radar's object", kAims[5], kCalls,
                   locked(aim(FireControl::kAimRadarMissile, tv)), step, fires);
    compareRoutine("aim: the gun in the air", kAims[6], kCalls,
                   locked(aim(FireControl::kAimGunAir, category(data::WeaponCategory::Gun))), step, fires);
    compareRoutine("aim: the gun at the ground", kAims[7], kCalls,
                   aim(FireControl::kAimGunGround, category(data::WeaponCategory::Gun)), step, fires);
    compareRoutine("aim: the rockets", kAims[7], kCalls,
                   aim(FireControl::kAimGunGround, category(data::WeaponCategory::Rocket)), step, fires);
    compareRoutine("aim: the bombs", kAims[8], kCalls, aim(FireControl::kAimBombs, bomb), step, fires);
    compareRoutine("aim: the bombs at a point", kAims[9], kCalls, aim(FireControl::kAimBombsAtPoint, bomb), step,
                   fires);
    compareRoutine("aim: the guided bomb", kAims[10], kCalls,
                   aim(FireControl::kAimGuidedBomb, [](const Weapon& w) { return w.kind == kBombGuided; }), step,
                   fires);
}

TEST_CASE("fire control (original): the whole step with the trigger")
{
    if (!available())
    {
        return;
    }

    // A shot: the weapon's rounds went down. (No view is there to take the contact key.)
    static int16_t before = 0;

    const auto prepare = [](State& s, Random& random)
    {
        FireControl& f = s.fire();
        World& w = s.world();

        w.input.keys = static_cast<uint16_t>(w.input.keys & ~kButtonContact);

        if (random.chance(80))
        {
            w.input.keys = static_cast<uint16_t>(w.input.keys | kButtonFire);
        }

        f.setAimMode(w);

        if (random.chance(70))
        {
            f.readyStations = f.selectedStations;
        }

        f.lastShotClock = x86::sub(w.clock, static_cast<uint32_t>(random.range(0, 0x100)));

        if (f.readyStations != 0 && f.groundTarget.get() == nullptr)
        {
            f.groundTarget.set(&s.object(1));
        }

        before = f.rounds;
    };

    compareRoutine(
        "the step", kStep, 2000000, prepare, [](State& s) { s.fire().step(s.world()); },
        [](State& s) { return s.fire().rounds != before && told().released != 0; });
}
