// sim's hits against the original's own routines, run from the player's FSIM.LBB (Windows x86, with the game folder
// given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): the way through a box, the box test of two
// objects, the whole collision check over the map cells' objects and the moving ones, the smoke plume, the ejection
// seat and its parachute from their making to the ground, and whole scenes
// of explosions: every warhead's effects, the sound asked for, the crater, the hits kept, the damage to an object, to
// the ground's objects around and to the aircraft near, and the destructions run by the events: a ground object's to
// its wreck, an aircraft's to its pieces (.claude/docs/weapons.md "Tests"). A scene is made twice from the same
// numbers, in the original's layouts (its objects by its own construction) and in this code's world, and compared whole
// after every step, the debriefing's events among them; and the routine that writes those alone, over objects of every
// class added, hit and removed. The original's allocation, its sound's queue and its ground's height are led to the
// tests' own.
#include "core/Pose.h"
#include "data/FsimTables.h"
#include "data/SimTables.h"
#include "data/ViewTables.h"
#include "data/WeaponTables.h"
#include "sim/AiAircraft.h"
#include "sim/Collision.h"
#include "sim/DebriefingLog.h"
#include "sim/DropBody.h"
#include "sim/Effect.h"
#include "sim/EjectionSeat.h"
#include "sim/GameData.h"
#include "sim/GroundObjects.h"
#include "sim/GuidedBody.h"
#include "sim/Hits.h"
#include "sim/Shell.h"
#include "sim/Trail.h"
#include "sim/World.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

using namespace reborn;
using namespace reborn::core::fixed;
using namespace reborn::sim;
using reborn::test::OriginalImage;
using reborn::test::OriginalResult;

namespace
{
// The routines' places in SCE 1.5's FSIM.LBB.
constexpr uint32_t kSegmentInBox = 0x403E30;     // cdecl (half length, height, width, from*, to*)
constexpr uint32_t kObjectBox = 0x412070;        // cdecl (mover, object)
constexpr uint32_t kCollisionCheck = 0x411A90;   // this (the check's 6 bytes; the object)
constexpr uint32_t kGroundObjectMake = 0x403570; // this (kind, record*)
constexpr uint32_t kPlaceFromRecord = 0x4181E0;  // cdecl (object, record*)
constexpr uint32_t kAddObject = 0x42E120;        // cdecl (object)
constexpr uint32_t kRemoveObject = 0x42E4F0;     // cdecl (object)
constexpr uint32_t kDebriefingEvent = 0x431E80;  // cdecl (what, object, value)
constexpr uint32_t kExplode = 0x42FA60;          // cdecl (source, point*, warhead*, object hit)
constexpr uint32_t kRunDueEvents = 0x4567B0;     // cdecl ()
constexpr uint32_t kPlumeFollowing = 0x454A37;   // this (object, size)
constexpr uint32_t kPlumeAt = 0x454B08;          // this (position*, size, age)
constexpr uint32_t kPlumeStep = 0x4553FA;        // this ()
constexpr uint32_t kEject = 0x4409F0;            // cdecl (from, 0 the seat or the parachute's kind)
constexpr uint32_t kSeatStep = 0x440DF0;         // this ()
constexpr uint32_t kPlayerReceive = 0x453CE0;    // this (message*)
constexpr uint32_t kMovingOldStep = 0x434CD0;    // this ()
constexpr uint32_t kMovingFineStep = 0x434D00;   // this ()
// Those led to the tests' own.
constexpr uint32_t kOperatorNew = 0x432030;
constexpr uint32_t kOperatorDelete = 0x432040;
constexpr uint32_t kMallocOrFail = 0x432460;
constexpr uint32_t kFreeIfNotNull = 0x4324B0;
constexpr uint32_t kSoundQueue = 0x417E10;    // cdecl (sound, halvings)
constexpr uint32_t kTerrainHeight = 0x412AF0; // cdecl (z, x)
constexpr uint32_t kPlayerFail = 0x453BD0;    // this (the systems)
// The globals.
constexpr uint32_t kSimClock = 0x462B70;
constexpr uint32_t kFormatVersion = 0x4643F8;
constexpr uint32_t kSimRandom = 0x465768;
constexpr uint32_t kSoundFlags = 0x462CC0;
constexpr uint32_t kObjectKinds = 0x47E9A8; // 0x12 bytes a kind
constexpr uint32_t kHalfLengths = 0x480330; // 16 bits a kind, as the two below
constexpr uint32_t kHalfWidths = 0x480608;
constexpr uint32_t kHalfHeights = 0x4808E0;
constexpr uint32_t kBlockHash = 0x4659D0; // 256 chains of the map blocks' slots
constexpr uint32_t kObjectListHead = 0x482450;
constexpr uint32_t kObjectIds = 0x482458;
constexpr uint32_t kStillObjects = 0x46444C;
constexpr uint32_t kDestroyedUnits = 0x464450;
constexpr uint32_t kObjectsAdded = 0x4645DC;
constexpr uint32_t kObjectIdStep = 0x4645E0;
constexpr uint32_t kLastObjectId = 0x4645E4;
constexpr uint32_t kFinishedCount = 0x4645F8;
constexpr uint32_t kOwnIdBase = 0x4645E8;
constexpr uint32_t kMessages = 0x4645F0;
constexpr uint32_t kEvents = 0x47E270;
constexpr uint32_t kDebriefing = 0x4650A4; // the debriefing's open file: an object, its fourth virtual the write
constexpr uint32_t kMapHits = 0x465760;
constexpr uint32_t kCraters = 0x465764;
constexpr uint32_t kCollisionHit = 0x47E988;
constexpr uint32_t kAirfields = 0x463708;
constexpr uint32_t kPlayer = 0x481D50;
constexpr uint32_t kSystemStrengths = 0x463830; // 15 of 16 bits
constexpr uint32_t kFailures = 0x4820E0;
constexpr uint32_t kShakePictures = 0x465964; // 16 bits
constexpr uint32_t kCockpitViewFlags = 0x465960;
constexpr uint32_t kViewSubject = 0x51AE7C;                                                  // a counted reference
constexpr uint32_t kViews = 0x465978;                                                        // 11 addresses
constexpr std::array<uint32_t, 4> kVersions{0x30314D46, 0x31314D46, 0x32314D46, 0x35314D46}; // "FM10".."FM15"
// The classes' vtables.
constexpr uint32_t kPlayerVtable = 0x45E0E8;
constexpr uint32_t kObjectVtable = 0x45E238;
constexpr uint32_t kMissileVtable = 0x45E4B0;
constexpr uint32_t kProjectileVtable = 0x45EBB0;
constexpr uint32_t kEffectVtable = 0x45E670;
constexpr uint32_t kPlumeVtable = 0x45EC58;
constexpr uint32_t kDestructionVtable = 0x45E610;
constexpr uint32_t kTrailVtable = 0x45E000;
constexpr uint32_t kSeatVtable = 0x45E808;
constexpr uint32_t kAiAircraftVtable = 0x45E710;
constexpr uint32_t kBombVtable = 0x45E1E8;
constexpr uint32_t kDroppedStoreVtable = 0x45E6C0;

// An object's fields.
namespace at
{
constexpr uint32_t kReferences = 0x4;
constexpr uint32_t kNext = 0x8;
constexpr uint32_t kId = 0x10;
constexpr uint32_t kSide = 0x12;
constexpr uint32_t kPose = 0x13; // the axes, then the position at +0x12
constexpr uint32_t kPosition = 0x25;
constexpr uint32_t kDrawn = 0x31;
constexpr uint32_t kPoseFine = 0x4F; // the axes (36 bytes), then the position at +0x24
constexpr uint32_t kKind = 0x7F;
constexpr uint32_t kHealth = 0x83;
constexpr uint32_t kFlags = 0x87;
constexpr uint32_t kSpeed = 0x91;
constexpr uint32_t kVelocity = 0x95;
constexpr uint32_t kRecordFlags = 0xAA; // a ground object's record; its kind at +0x13
constexpr uint32_t kEffectCreated = 0xA2;
constexpr uint32_t kEffectAge = 0xA6;
constexpr uint32_t kEffectLifetime = 0xAA;
constexpr uint32_t kEffectScale = 0xAE;
constexpr uint32_t kEffectDrag = 0xB2;
constexpr uint32_t kEffectFine = 0xB6;
constexpr uint32_t kPlumeObject = 0xA2;
constexpr uint32_t kPlumeSize = 0xA6;
constexpr uint32_t kPlumeAge = 0xA8;
constexpr uint32_t kSeatCreated = 0xA2;
constexpr uint32_t kSeatState = 0xA6; // 16 bits: bit 0 a parachute to come
constexpr uint32_t kSeatPhase = 0xA8;
constexpr uint32_t kSeatAge = 0xA9;
constexpr uint32_t kSeatFine = 0xAD;
constexpr uint32_t kTrailFlags = 0xA2;
constexpr uint32_t kTrailWidthShift = 0xA3;
constexpr uint32_t kTrailColour = 0xA4;
constexpr uint32_t kTrailOffsetAt = 0xA5;
constexpr uint32_t kTrailSteps = 0xAB;
constexpr uint32_t kTrailAge = 0xAF;
constexpr uint32_t kTrailWidth = 0xB3;
constexpr uint32_t kTrailObject = 0xB7;
constexpr uint32_t kTrailHead = 0xBB;
constexpr uint32_t kTrailTail = 0xBD;
constexpr uint32_t kCreated = 0xA2; // a moving object's: the clock it was made at
constexpr uint32_t kMissileShooter = 0xCE;
constexpr uint32_t kBombShooter = 0xDC;
constexpr uint32_t kProjectileShooter = 0xC0;
constexpr uint32_t kLeader = 0x171;      // an aircraft's
constexpr uint32_t kAircraftType = 0xFB; // an aircraft's: its type's record
constexpr uint32_t kTypePieces = 0x5F;   // a type's: its four pieces' kinds
} // namespace at

constexpr uint32_t kUnitRecordSize = 0x15;
constexpr size_t kObjectBytes = 0x400; // room enough for the tests' own objects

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

    bool chance(uint32_t percent)
    {
        return next() % 100 < percent;
    }

private:
    uint32_t state_ = 0x2545F491u;
};

std::string text(const char* format, ...)
{
    char buffer[512];
    va_list arguments;

    va_start(arguments, format);
    std::vsnprintf(buffer, sizeof buffer, format, arguments);
    va_end(arguments);

    return buffer;
}

class Comparison
{
public:
    explicit Comparison(const char* name) : name_(name) {}

    void call()
    {
        ++calls_;
    }

    bool same(int64_t ours, int64_t theirs, const char* field)
    {
        if (ours == theirs)
        {
            return true;
        }

        if (calls_ != lastDifferent_)
        {
            lastDifferent_ = calls_;
            ++differences_;
        }

        if (first_.empty())
        {
            first_ = text("call %llu%s, %s: ours %lld, the original's %lld", static_cast<unsigned long long>(calls_),
                          where.c_str(), field, static_cast<long long>(ours), static_cast<long long>(theirs));
        }

        return false;
    }

    void check() const
    {
        MESSAGE(std::string(name_) << ": " << calls_ << " calls");

        if (differences_ != 0)
        {
            MESSAGE(std::string(name_) << ": " << differences_ << " differ, the first: " << first_);
        }

        CHECK(calls_ > 0);
        CHECK(differences_ == 0);
    }

    std::string where; // what of the call is compared now

private:
    const char* name_;
    uint64_t calls_ = 0;
    uint64_t differences_ = 0;
    uint64_t lastDifferent_ = 0;
    std::string first_;
};

uint32_t address(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

uint8_t* pointer(uint32_t place)
{
    return reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(place));
}

template <typename T>
T read(uint32_t place)
{
    T value{};

    std::memcpy(&value, pointer(place), sizeof value);

    return value;
}

template <typename T>
void write(uint32_t place, T value)
{
    std::memcpy(pointer(place), &value, sizeof value);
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

// The original's memory: every block zeroed, freed with the scene when the original did not.
std::unordered_set<void*>& blocks()
{
    static std::unordered_set<void*> all;

    return all;
}

extern "C" void* __cdecl hitsTestNew(uint32_t size)
{
    void* block = std::calloc(1, size == 0 ? 1 : size);

    blocks().insert(block);

    return block;
}

extern "C" void __cdecl hitsTestDelete(void* block)
{
    if (blocks().erase(block) != 0)
    {
        std::free(block);
    }
}

void freeBlocks()
{
    for (void* block : blocks())
    {
        std::free(block);
    }

    blocks().clear();
}

std::vector<SoundRequest>& theirSounds()
{
    static std::vector<SoundRequest> all;

    return all;
}

extern "C" void __cdecl hitsTestSound(uint32_t sound, int32_t shift)
{
    theirSounds().push_back({static_cast<uint8_t>(sound), static_cast<uint8_t>(shift)});
}

std::vector<data::DebriefingEvent>& theirDebriefing()
{
    static std::vector<data::DebriefingEvent> all;

    return all;
}

// The debriefing's file's write, a member routine: its two arguments taken off the stack.
extern "C" int32_t __fastcall hitsTestDebriefing(uint32_t, uint32_t, const void* data, uint32_t size)
{
    if (size == sizeof(data::DebriefingEvent))
    {
        theirDebriefing().emplace_back();
        std::memcpy(&theirDebriefing().back(), data, size);
    }

    return static_cast<int32_t>(size);
}

extern "C" int32_t __cdecl hitsTestHeight(int32_t, int32_t)
{
    return 0;
}

// The systems the original's hit on the player failed; its own member routine takes its one argument off the stack.
uint32_t& theirFailed()
{
    static uint32_t systems = 0;

    return systems;
}

extern "C" void __fastcall hitsTestFail(uint32_t, uint32_t, uint32_t systems)
{
    theirFailed() |= systems;
}

// `mov eax, target; jmp eax` over the routine's first bytes.
template <typename Target>
void redirect(OriginalImage& image, uint32_t routine, Target* target)
{
    uint8_t* code = image.bytesAt(routine);
    const uint32_t to = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(target));

    code[0] = 0xB8;
    std::memcpy(code + 1, &to, 4);
    code[5] = 0xFF;
    code[6] = 0xE0;
}

struct Original
{
    OriginalImage image;
    GameData game;
    std::unique_ptr<World> world;
    std::unique_ptr<GroundStore> ground = std::make_unique<GroundStore>();
    std::unique_ptr<EffectStore> effects = std::make_unique<EffectStore>();
    std::unique_ptr<HitStore> hits = std::make_unique<HitStore>();
    std::unique_ptr<TrailStore> trails = std::make_unique<TrailStore>();
    std::unique_ptr<DebriefingLog> debriefing = std::make_unique<DebriefingLog>();
    // The original's open file of the debriefing: its virtuals, and the object.
    std::array<uint32_t, 8> fileVirtuals{};
    uint32_t file = 0;
    std::string error;

    // Both keep the debriefing's events from here on.
    void beginDebriefing()
    {
        theirDebriefing().clear();
        debriefing->begin(*world, {}, "");
        world->debriefing = debriefing.get();
        world->objects.setDebriefing(debriefing.get());
        put<uint32_t>(kDebriefing, address(&file));
    }

    uint32_t place(uint32_t global)
    {
        return address(image.bytesAt(global));
    }

    template <typename T>
    void put(uint32_t global, T value)
    {
        std::memcpy(image.bytesAt(global), &value, sizeof value);
    }

    template <typename T>
    T get(uint32_t global)
    {
        T value{};

        std::memcpy(&value, image.bytesAt(global), sizeof value);

        return value;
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
        const std::optional<data::ViewTables> views = bytes ? data::readViewTables(*bytes) : std::nullopt;

        if (!trig || !tables || !weapons || !views)
        {
            o->error = path + ": the tables cannot be read";
            return o;
        }

        o->game.trig = *trig;
        o->game.tables = *tables;
        o->game.weapons = *weapons;
        o->game.views = *views;
        o->world = std::make_unique<World>(o->game);
        o->world->groundStore = o->ground.get();
        o->world->effectStore = o->effects.get();
        o->world->hitStore = o->hits.get();
        o->world->trailStore = o->trails.get();
        redirect(o->image, kOperatorNew, hitsTestNew);
        redirect(o->image, kMallocOrFail, hitsTestNew);
        redirect(o->image, kOperatorDelete, hitsTestDelete);
        redirect(o->image, kFreeIfNotNull, hitsTestDelete);
        redirect(o->image, kSoundQueue, hitsTestSound);
        redirect(o->image, kTerrainHeight, hitsTestHeight);
        redirect(o->image, kPlayerFail, hitsTestFail);
        o->fileVirtuals.fill(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&hitsTestDebriefing)));
        o->file = address(o->fileVirtuals.data());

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

void writeVector(uint32_t place, const Vector3s& v)
{
    write<int16_t>(place, v.x);
    write<int16_t>(place + 2, v.y);
    write<int16_t>(place + 4, v.z);
}

void writeVector(uint32_t place, const Vector3i& v)
{
    write<int32_t>(place, v.x);
    write<int32_t>(place + 4, v.y);
    write<int32_t>(place + 8, v.z);
}

void writePose(uint32_t place, const Pose& pose)
{
    for (size_t a = 0; a < 3; ++a)
    {
        writeVector(place + static_cast<uint32_t>(6 * a), pose.axes.axis[a]);
    }

    writeVector(place + 0x12, pose.position);
}

void sameVector(Comparison& c, const Vector3s& v, uint32_t place, const char* what)
{
    c.same(v.x, read<int16_t>(place), what);
    c.same(v.y, read<int16_t>(place + 2), what);
    c.same(v.z, read<int16_t>(place + 4), what);
}

void sameVector(Comparison& c, const Vector3i& v, uint32_t place, const char* what)
{
    c.same(v.x, read<int32_t>(place), what);
    c.same(v.y, read<int32_t>(place + 4), what);
    c.same(v.z, read<int32_t>(place + 8), what);
}

void samePose(Comparison& c, const Pose& pose, uint32_t place, const char* what)
{
    for (size_t a = 0; a < 3; ++a)
    {
        sameVector(c, pose.axes.axis[a], place + static_cast<uint32_t>(6 * a), what);
    }

    sameVector(c, pose.position, place + 0x12, what);
}

// An object of the original's written from this code's.
void writeObject(uint32_t place, const SimObject& object, uint32_t vtable)
{
    write<uint32_t>(place, vtable);
    write<int32_t>(place + at::kReferences, 1000); // never let go
    write<uint8_t>(place + at::kSide, object.side);
    writePose(place + at::kPose, object.pose);
    writePose(place + at::kDrawn, object.drawn);

    for (size_t a = 0; a < 3; ++a)
    {
        writeVector(place + at::kPoseFine + static_cast<uint32_t>(12 * a), object.poseFine.axes.axis[a]);
    }

    writeVector(place + at::kPoseFine + 0x24, object.poseFine.position);
    write<uint32_t>(place + at::kKind, object.kind);
    write<int32_t>(place + at::kHealth, object.health);
    write<uint32_t>(place + at::kFlags, object.flags);
    write<int32_t>(place + at::kSpeed, object.speed);
    writeVector(place + at::kVelocity, object.velocity);
}

// This code's object read from one of the original's.
void readObject(SimObject& object, uint32_t place)
{
    const auto readShorts = [](uint32_t from)
    { return Vector3s{read<int16_t>(from), read<int16_t>(from + 2), read<int16_t>(from + 4)}; };
    const auto readInts = [](uint32_t from)
    { return Vector3i{read<int32_t>(from), read<int32_t>(from + 4), read<int32_t>(from + 8)}; };

    object.side = read<uint8_t>(place + at::kSide);
    object.kind = read<uint32_t>(place + at::kKind);
    object.health = read<int32_t>(place + at::kHealth);
    object.flags = read<uint32_t>(place + at::kFlags);

    for (size_t a = 0; a < 3; ++a)
    {
        object.pose.axes.axis[a] = readShorts(place + at::kPose + static_cast<uint32_t>(6 * a));
        object.drawn.axes.axis[a] = readShorts(place + at::kDrawn + static_cast<uint32_t>(6 * a));
        object.poseFine.axes.axis[a] = readInts(place + at::kPoseFine + static_cast<uint32_t>(12 * a));
    }

    object.pose.position = readInts(place + at::kPosition);
    object.drawn.position = readInts(place + at::kDrawn + 0x12);
    object.poseFine.position = readInts(place + at::kPoseFine + 0x24);
}

class Mover final : public Aircraft
{
public:
    bool isMissile() const override
    {
        return missile;
    }

    bool missile = false;
};

int16_t anyShort(Random& r)
{
    return static_cast<int16_t>(r.next());
}

// Axes turned any way.
Axes randomAxes(Random& r, const GameData& game)
{
    Axes axes = identityAxes();

    turnHeading(game.trigTables(), axes, anyShort(r));
    turnPitch(game.trigTables(), axes, anyShort(r));
    turnRoll(game.trigTables(), axes, anyShort(r));

    return axes;
}

constexpr int32_t kUsedKinds = 30;
constexpr uint32_t kRunway = 0x148;

// Kinds 1..kUsedKinds and the runway's of random numbers, the same in both.
void randomKinds(Random& r, Original& o)
{
    for (int32_t i = 1; i <= kUsedKinds + 1; ++i)
    {
        const uint32_t index = i <= kUsedKinds ? static_cast<uint32_t>(i) : kRunway;
        data::ObjectKind& k = o.game.kinds[index];

        k.hasShape = true;
        k.radius = static_cast<int16_t>(r.chance(70) ? r.range(1, 70) : r.range(0, 300));
        k.height = static_cast<int16_t>(r.range(0, 60));
        k.flags = static_cast<uint16_t>(r.next() & 0x7FF & ~(r.chance(50) ? 0x400u : 0u));
        k.flags = static_cast<uint16_t>(k.flags | (r.chance(20) ? (r.next() & 0x3000u) : 0u));
        k.health = static_cast<int16_t>(r.chance(80) ? r.range(1, 400) : r.range(-10, 3000));
        k.wreck = static_cast<uint16_t>(r.chance(40) ? 0 : r.range(1, kUsedKinds));
        k.halfLength = static_cast<int16_t>(r.chance(80) ? r.range(0, 0x400) : r.range(0, 0x1000));
        k.halfHeight = static_cast<int16_t>(r.range(0, 0x200));
        k.halfWidth = static_cast<int16_t>(r.range(0, 0x400));

        const uint32_t place = kObjectKinds + index * 0x12;

        o.put<int16_t>(place + 0x4, k.radius);
        o.put<int16_t>(place + 0x6, k.height);
        o.put<uint16_t>(place + 0xA, k.flags);
        o.put<int16_t>(place + 0xC, k.health);
        o.put<uint16_t>(place + 0x10, k.wreck);
        o.put<int16_t>(kHalfLengths + 2 * index, k.halfLength);
        o.put<int16_t>(kHalfHeights + 2 * index, k.halfHeight);
        o.put<int16_t>(kHalfWidths + 2 * index, k.halfWidth);
    }
}

// A scene over one sub-block of the map: its cells' objects, the mission's ground objects, a few moving objects and the
// player, all around one point, the same in the original's memory and in this code's world.
class Scene
{
public:
    static constexpr uint16_t kLowZ = 0x100;
    static constexpr uint16_t kLowX = 0x200;
    static constexpr size_t kMovers = 5;

    Scene(Original& o, Random& r) : o_(o), w_(*o.world), r_(r)
    {
        randomKinds(r, o);
        freeBlocks();
        theirSounds().clear();
        clearWorld();
        centre = {cellCentre(static_cast<uint16_t>(kLowX + 1)) + r.range(0, 0x20000), r.range(0, 0x600),
                  cellCentre(static_cast<uint16_t>(kLowZ + 1)) + r.range(0, 0x20000)};
        makeCells();
        makeGroundObjects();
        makeMovers();
        placeAirfields();
        o.beginDebriefing();
    }

    Vector3i near(int32_t spread, int32_t lowY, int32_t highY)
    {
        return {centre.x + r_.range(-spread, spread), r_.range(lowY, highY), centre.z + r_.range(-spread, spread)};
    }

    uint32_t theirMover(size_t i)
    {
        return address(theirMovers_[i].data());
    }

    uint32_t theirPlayer()
    {
        return o_.place(kPlayer);
    }

    void clock()
    {
        ++w_.clock;
        o_.put<uint32_t>(kSimClock, w_.clock);
    }

    void compare(Comparison& c)
    {
        c.same(w_.random.state(), o_.get<uint32_t>(kSimRandom), "the generator");
        c.same(w_.finishedCount, o_.get<uint32_t>(kFinishedCount), "the finished objects");
        compareDebriefing(c);
        compareObjects(c);
        compareStill(c);
        compareDestroyed(c);
        compareEvents(c);
        compareCells(c);
        compareMap(c);

        for (size_t i = 0; i < 6; ++i)
        {
            c.same(w_.airfields.slot(i).busyUntil, read<int32_t>(o_.get<uint32_t>(kAirfields + 4 * i) + 6),
                   "an airfield's time");
        }
    }

    void compareDebriefing(Comparison& c)
    {
        const std::span<const data::DebriefingEvent> ours = o_.debriefing->events();

        if (!c.same(static_cast<int64_t>(ours.size()), static_cast<int64_t>(theirDebriefing().size()),
                    "the debriefing's count"))
        {
            return;
        }

        for (size_t i = 0; i < ours.size(); ++i)
        {
            const data::DebriefingEvent& theirs = theirDebriefing()[i];

            c.same(ours[i].clock, theirs.clock, "a debriefing's event's clock");
            c.same(ours[i].what, theirs.what, "a debriefing's event");
            c.same(ours[i].side, theirs.side, "a debriefing's event's side");
            c.same(ours[i].kind, theirs.kind, "a debriefing's event's kind");
            c.same(ours[i].id, theirs.id, "a debriefing's event's id");
            c.same(ours[i].value, theirs.value, "a debriefing's event's value");

            // The scene's movers are of any class of the original's.
            if (ours[i].objectClass != data::kDebriefAiAircraft && ours[i].objectClass != data::kDebriefObject)
            {
                c.same(ours[i].objectClass, theirs.objectClass, "a debriefing's event's class");
            }

            ++debriefed;
            whatDebriefed |= ours[i].what;
        }

        o_.beginDebriefing();
    }

    void compareObjects(Comparison& c)
    {
        uint32_t theirs = o_.get<uint32_t>(kObjectListHead);
        const SimObject* ours = w_.objects.first();

        for (; ours != nullptr && theirs != 0; ours = ours->next())
        {
            compareObject(c, *ours, theirs);
            theirs = read<uint32_t>(theirs + at::kNext);
        }

        c.same(ours == nullptr, theirs == 0, "the objects' count");
    }

    void compareMessages(Comparison& c)
    {
        uint32_t message = o_.get<uint32_t>(kMessages);

        while (!w_.messages.empty() && message != 0)
        {
            const Message m = w_.messages.take();

            c.same(m.from, read<uint16_t>(message + 4), "a message's sender");
            c.same(m.to, read<uint16_t>(message + 6), "a message's receiver");
            c.same(m.kind, read<int16_t>(message + 8), "a message");
            c.same(m.arg, read<int16_t>(message + 0xA), "a message's argument");
            message = read<uint32_t>(message);
        }

        c.same(w_.messages.empty(), message == 0, "the messages' count");
        w_.messages.clear();
        o_.put<uint32_t>(kMessages, 0);
    }

    void compareSounds(Comparison& c)
    {
        const uint32_t written = w_.sounds.written();

        if (c.same(written - soundsRead_, static_cast<int64_t>(theirSounds().size()), "the sounds' count"))
        {
            for (size_t i = 0; i < theirSounds().size(); ++i)
            {
                const SoundRequest ours = w_.sounds.at(soundsRead_ + static_cast<uint32_t>(i));

                c.same(ours.sound, theirSounds()[i].sound, "a sound");
                c.same(ours.shift, theirSounds()[i].shift, "a sound's halvings");
            }
        }

        soundsRead_ = written;
        theirSounds().clear();
    }

    Vector3i centre{};
    std::array<Mover, kMovers> movers{};
    std::vector<GroundObject*> units;
    std::vector<uint32_t> theirUnits;
    int64_t debriefed = 0;      // the debriefing's events compared
    uint32_t whatDebriefed = 0; // the bits of what they told

private:
    void clearWorld()
    {
        w_.objects.clear();
        w_.messages.clear();
        w_.events.clear();
        o_.ground->reset(nullptr, &o_.game.kinds, 3);
        o_.effects->reset();
        o_.hits->reset();
        o_.trails->reset();
        w_.finishedCount = 0;
        w_.clock = r_.chance(90) ? static_cast<uint32_t>(r_.range(0, 100000)) : r_.next() & 0x7FFFFFFF;
        w_.version = static_cast<data::MissionVersion>(r_.range(0, 3));
        w_.random.seed(r_.next());
        soundsRead_ = w_.sounds.written();

        for (const uint32_t global :
             {kObjectListHead, kStillObjects, kDestroyedUnits, kObjectsAdded, kLastObjectId, kOwnIdBase, kMessages,
              kEvents, kMapHits, kCraters, kCollisionHit, kFinishedCount})
        {
            o_.put<uint32_t>(global, 0);
        }

        std::memset(o_.image.bytesAt(kObjectIds), 0, 256 * 4);
        std::memset(o_.image.bytesAt(kBlockHash), 0, 256 * 4);
        o_.put<uint32_t>(kObjectIdStep, 1);
        o_.put<uint32_t>(kSoundFlags, 1);
        o_.put<uint32_t>(kSimClock, w_.clock);
        o_.put<uint32_t>(kFormatVersion, kVersions[static_cast<size_t>(w_.version)]);
        o_.put<uint32_t>(kSimRandom, w_.random.state());
    }

    // The map's own objects, most around the centre, with free entries left in every cell's list (a crater or a wreck
    // finds room: no list of the original's grows).
    void makeCells()
    {
        MapCells& cells = o_.ground->cells;

        for (uint16_t i = 0; i < 16; ++i)
        {
            CellList& list =
                *cells.cell(static_cast<uint16_t>(kLowZ + (i & 3)), static_cast<uint16_t>(kLowX + (i >> 2)), true);

            for (int32_t n = 0; n < 48; ++n)
            {
                cells.add(list, 1, 0, 0, 0, 0);
            }

            for (int32_t n = 0; n < 48; ++n)
            {
                cells.remove(list, n);
            }
        }

        const int32_t count = r_.range(0, 24);

        for (int32_t n = 0; n < count; ++n)
        {
            const Vector3i p = near(r_.chance(70) ? 6000 : 20000, 0, 0x300);
            const uint16_t bz = static_cast<uint16_t>(p.z >> 17);
            const uint16_t bx = static_cast<uint16_t>(p.x >> 17);
            CellList& list = *cells.cell(bz, bx, true);
            const uint16_t kind =
                static_cast<uint16_t>(r_.chance(5) ? kRunway : static_cast<uint32_t>(r_.range(1, kUsedKinds)));
            const int32_t index = cells.add(list, kind, static_cast<int16_t>((p.z - cellCentre(bz)) >> 3),
                                            static_cast<int16_t>((p.x - cellCentre(bx)) >> 3),
                                            static_cast<int16_t>(p.y >> 3), anyShort(r_));

            if (r_.chance(20))
            {
                cells.entry(list, index).health = static_cast<int16_t>(r_.range(-5, 50));
            }
        }

        // The same in the original's cache of blocks: the sub-block, a list a cell.
        block_ = address(hitsTestNew(0x8A));

        for (uint32_t i = 0; i < 16; ++i)
        {
            const CellList& list = ourList(i);
            const uint32_t theirs = address(hitsTestNew(0xA + 0x10 * static_cast<uint32_t>(list.capacity)));

            write<int16_t>(theirs + 4, list.count);
            write<int16_t>(theirs + 6, list.capacity);
            write<int16_t>(theirs + 8, list.next);

            for (int32_t n = 0; n < list.capacity; ++n)
            {
                const CellEntry& e = cells.entry(list, n);
                const uint32_t entry = theirs + 0xA + 0x10 * static_cast<uint32_t>(n);

                write<int16_t>(entry, e.z);
                write<int16_t>(entry + 2, e.x);
                write<int16_t>(entry + 4, e.y);
                write<uint16_t>(entry + 6, e.kind);
                write<int16_t>(entry + 8, e.heading);
                write<int16_t>(entry + 0xA, e.health);
            }

            write<uint32_t>(block_ + 0xE + 8 * i, theirs);
        }

        const uint32_t slot = address(hitsTestNew(0x12));

        write<uint8_t>(slot + 5, 2);
        write<uint16_t>(slot + 6, kLowZ);
        write<uint16_t>(slot + 8, kLowX);
        write<uint32_t>(slot + 0xE, block_);
        o_.put<uint32_t>(kBlockHash + 4 * ((kLowX * 32u + 2u + kLowZ) & 0xFF), slot);
    }

    void makeGroundObjects()
    {
        const int32_t count = r_.range(0, 6);

        for (int32_t n = 0; n < count; ++n)
        {
            const Vector3i p = near(6000, 0, 0x300);
            data::UnitRecord record{};

            record.flags = static_cast<uint8_t>(r_.range(0, 0x3F));
            record.number = static_cast<uint8_t>(n + 1);
            record.side = static_cast<uint8_t>(r_.range(0, 4));
            record.type = 0xFF;
            record.x = p.x;
            record.y = p.y;
            record.z = p.z;
            record.heading = anyShort(r_);
            record.kind =
                static_cast<uint16_t>(r_.chance(10) ? kRunway : static_cast<uint32_t>(r_.range(1, kUsedKinds)));

            const uint32_t theirs = address(hitsTestNew(0xBF));
            const std::array<uint32_t, 2> args{record.kind, address(&record)};

            o_.image.callThis(kGroundObjectMake, theirs, args.data(), 2);

            const std::array<uint32_t, 2> placed{theirs, address(&record)};

            o_.image.callStack(kPlaceFromRecord, placed.data(), 2);

            GroundObject* ours = nullptr;

            if (r_.chance(50))
            {
                readUnitRecord(w_, record);
                ours = &o_.ground->objects[o_.ground->objectCount - 1];
            }
            else
            {
                // One that steps, as a unit does: told of its hits, in the object list. Placed as the original's.
                write<uint32_t>(theirs + at::kFlags, read<uint32_t>(theirs + at::kFlags) | kObjectSteps);
                ours = w_.newGroundObject();
                ours->record = record;
                ours->heading = record.heading;
                readObject(*ours, theirs);
                addGroundObject(w_, *ours);
            }

            o_.image.callStack(kAddObject, &theirs, 1);
            units.push_back(ours);
            theirUnits.push_back(theirs);
        }
    }

    void randomMover(SimObject& m)
    {
        m.side = static_cast<uint8_t>(r_.range(0, 4));
        m.kind = static_cast<uint32_t>(r_.range(1, kUsedKinds));
        m.health = r_.chance(85) ? r_.range(1, 500) : r_.range(-5, 0);
        m.flags = kObjectMovingParts | (r_.chance(75) ? uint32_t{kObjectAircraft} : 0u) | (r_.chance(80) ? 0x8u : 0u) |
                  (r_.next() & 0xF7u);
        m.pose.axes = randomAxes(r_, o_.game);
        m.pose.position = near(r_.chance(80) ? 5000 : 60000, 0, r_.chance(80) ? 0x1000 : 0x8000);
        m.drawn = m.pose;
        m.poseFine.axes = toFine(m.pose.axes);
        m.poseFine.position = positionToFine(m.pose.position);

        const int32_t most = r_.chance(50) ? 200 : 1200;

        m.velocity = {static_cast<int16_t>(r_.range(-most, most)), static_cast<int16_t>(r_.range(-most, most)),
                      static_cast<int16_t>(r_.range(-most, most))};
        m.speed = r_.chance(95) ? approxLength3(m.velocity.x, m.velocity.y, m.velocity.z) : 0;
    }

    void makeMovers()
    {
        std::memset(o_.image.bytesAt(kPlayer), 0, 0xA2);
        w_.player.id = 0;
        randomMover(w_.player);
        writeObject(theirPlayer(), w_.player, o_.place(kPlayerVtable));
        makeType(w_.player, theirPlayer(), 0);
        addBoth(w_.player, theirPlayer());

        for (size_t i = 0; i < kMovers; ++i)
        {
            Mover& m = movers[i];

            randomMover(m);
            m.missile = r_.chance(40);
            theirMovers_[i].fill(0);
            writeObject(theirMover(i), m,
                        o_.place(m.missile       ? kMissileVtable
                                 : r_.chance(50) ? kProjectileVtable
                                                 : kObjectVtable));
            makeType(m, theirMover(i), i + 1);
            addBoth(m, theirMover(i));
        }
    }

    // An aircraft type of the mover's own: only its pieces' kinds are read.
    void makeType(Aircraft& ours, uint32_t theirs, size_t type)
    {
        const uint32_t record = address(hitsTestNew(0x80));
        const uint32_t pieces = address(hitsTestNew(2 * data::kAircraftPieces));

        for (size_t i = 0; i < data::kAircraftPieces; ++i)
        {
            const int16_t kind = static_cast<int16_t>(r_.range(1, kUsedKinds));

            o_.game.tables.aircraftTypes[type].ai.pieceKinds[i] = kind;
            write<int16_t>(pieces + 2 * static_cast<uint32_t>(i), kind);
        }

        ours.typeIndex = type;
        write<uint32_t>(record + at::kTypePieces, pieces);
        write<uint32_t>(theirs + at::kAircraftType, record);
    }

    void addBoth(SimObject& ours, uint32_t theirs)
    {
        w_.objects.add(ours);
        o_.image.callStack(kAddObject, &theirs, 1);
    }

    void placeAirfields()
    {
        w_.airfields.reset(o_.game.tables);

        for (size_t i = 0; i < 6; ++i)
        {
            const uint32_t theirs = o_.get<uint32_t>(kAirfields + 4 * i);

            write<int32_t>(theirs + 6, w_.airfields.slot(i).busyUntil);
            write<uint32_t>(theirs + 0x22, theirs); // the approach's own airfield, as the start-up sets it
        }
    }

    const CellList& ourList(uint32_t i)
    {
        return *o_.ground->cells.cell(static_cast<uint16_t>(kLowZ + (i & 3)), static_cast<uint16_t>(kLowX + (i >> 2)),
                                      true);
    }

    void compareObject(Comparison& c, const SimObject& object, uint32_t theirs)
    {
        c.same(object.id, read<uint16_t>(theirs + at::kId), "an object's id");
        c.same(object.kind, read<uint32_t>(theirs + at::kKind), "an object's kind");
        c.same(object.side, read<uint8_t>(theirs + at::kSide), "an object's side");
        c.same(object.flags, read<uint32_t>(theirs + at::kFlags), "an object's flags");
        c.same(object.health, read<int32_t>(theirs + at::kHealth), "an object's health");
        samePose(c, object.pose, theirs + at::kPose, "an object's pose");
        samePose(c, object.drawn, theirs + at::kDrawn, "an object's drawn pose");
        sameVector(c, object.poseFine.position, theirs + at::kPoseFine + 0x24, "an object's fine position");
        sameVector(c, object.velocity, theirs + at::kVelocity, "an object's velocity");
        c.same(object.speed, read<int32_t>(theirs + at::kSpeed), "an object's speed");

        if (const Effect* effect = object.effect())
        {
            c.same(o_.place(kEffectVtable), read<uint32_t>(theirs), "an effect's class");
            c.same(effect->created, read<uint32_t>(theirs + at::kEffectCreated), "an effect's clock");
            c.same(effect->age, read<int32_t>(theirs + at::kEffectAge), "an effect's age");
            c.same(effect->lifetime, read<int32_t>(theirs + at::kEffectLifetime), "an effect's lifetime");
            c.same(effect->scale, read<int32_t>(theirs + at::kEffectScale), "an effect's scale");
            c.same(effect->drag, read<int32_t>(theirs + at::kEffectDrag), "an effect's drag");

            if (effect->drag >= 0)
            {
                sameVector(c, effect->velocityFine, theirs + at::kEffectFine, "an effect's fine velocity");
            }
        }

        if (const SmokePlume* plume = object.plume())
        {
            c.same(o_.place(kPlumeVtable), read<uint32_t>(theirs), "a plume's class");
            c.same(followedId(plume->followed), theirFollowedId(theirs + at::kPlumeObject), "a plume's object");
            c.same(plume->size, read<int16_t>(theirs + at::kPlumeSize), "a plume's size");
            c.same(plume->age, read<int32_t>(theirs + at::kPlumeAge), "a plume's age");
        }

        if (const EjectionSeat* seat = object.ejectionSeat())
        {
            c.same(o_.place(kSeatVtable), read<uint32_t>(theirs), "a seat's class");
            c.same(seat->created, read<uint32_t>(theirs + at::kSeatCreated), "a seat's clock");
            c.same(seat->parachuteToCome ? 1 : 0, read<uint16_t>(theirs + at::kSeatState), "a seat's state");
            c.same(seat->phase, read<uint8_t>(theirs + at::kSeatPhase), "a seat's phase");
            c.same(seat->age, read<int32_t>(theirs + at::kSeatAge), "a seat's age");
            sameVector(c, seat->velocityFine, theirs + at::kSeatFine, "a seat's fine velocity");
        }

        if (const Trail* trail = object.trail())
        {
            c.same(o_.place(kTrailVtable), read<uint32_t>(theirs), "a trail's class");
            c.same(trail->kindFlags, read<uint8_t>(theirs + at::kTrailFlags), "a trail's flags");
            c.same(trail->widthShift, read<uint8_t>(theirs + at::kTrailWidthShift), "a trail's width's shift");
            c.same(trail->colour, read<uint8_t>(theirs + at::kTrailColour), "a trail's colour");
            sameVector(c, trail->offset, theirs + at::kTrailOffsetAt, "a trail's offset");
            c.same(trail->steps, read<uint32_t>(theirs + at::kTrailSteps), "a trail's steps");
            c.same(trail->age, read<uint32_t>(theirs + at::kTrailAge), "a trail's age");
            c.same(trail->width, read<int32_t>(theirs + at::kTrailWidth), "a trail's width");
            c.same(followedId(trail->followed), theirFollowedId(theirs + at::kTrailObject), "a trail's object");
            c.same(trail->head, read<int16_t>(theirs + at::kTrailHead), "a trail's head");
            c.same(trail->tail, read<int16_t>(theirs + at::kTrailTail), "a trail's tail");
        }
    }

    static int64_t followedId(const SimObject* object)
    {
        return object != nullptr ? object->id : 0;
    }

    static int64_t theirFollowedId(uint32_t reference)
    {
        const uint32_t object = read<uint32_t>(reference);

        return object != 0 ? read<uint16_t>(object + at::kId) : 0;
    }

    void compareStill(Comparison& c)
    {
        uint32_t node = o_.get<uint32_t>(kStillObjects); // the object, the next
        const SimObject* ours = w_.objects.firstStill();

        for (; ours != nullptr && node != 0; ours = ours->next())
        {
            compareObject(c, *ours, read<uint32_t>(node));
            node = read<uint32_t>(node + 4);
        }

        c.same(ours == nullptr, node == 0, "the still objects' count");
    }

    // The records of the destroyed, which the original also keeps for a flight saved (the record, then the next).
    void compareDestroyed(Comparison& c)
    {
        int32_t theirs = 0;

        for (uint32_t kept = o_.get<uint32_t>(kDestroyedUnits); kept != 0;
             kept = read<uint32_t>(kept + kUnitRecordSize))
        {
            ++theirs;

            const uint32_t number = read<uint8_t>(kept + 1);

            for (const GroundObject* unit : units)
            {
                if (unit->record.number == number)
                {
                    c.same(unit->record.flags, read<uint8_t>(kept), "a destroyed record's flags");
                    c.same(unit->record.kind, read<uint16_t>(kept + 0x13), "a destroyed record's kind");
                }
            }
        }

        int32_t ours = 0;

        for (const GroundObject* unit : units)
        {
            ours += (unit->record.flags & 0x80) != 0 ? 1 : 0;
        }

        c.same(ours, theirs, "the destroyed units' count");
    }

    void compareEvents(Comparison& c)
    {
        uint32_t theirs = o_.get<uint32_t>(kEvents);
        const Event* ours = w_.events.first();

        for (; ours != nullptr && theirs != 0; ours = EventList::next(*ours))
        {
            c.same(ours->due(), read<uint32_t>(theirs + 8), "a destruction's time");

            const bool ground = ours->type() == EventType::Destruction;

            if (!c.same(ground, read<uint32_t>(theirs) == o_.place(kDestructionVtable), "a destruction's class"))
            {
                return;
            }

            if (!ground)
            {
                const AircraftDestructionEvent& own = static_cast<const AircraftDestructionEvent&>(*ours);

                c.same(own.aircraft, read<uint16_t>(theirs + 0xC), "a destruction's aircraft");
                c.same(own.stage, read<uint8_t>(theirs + 0xE), "an aircraft's destruction's stage");
                theirs = read<uint32_t>(theirs + 4);

                continue;
            }

            const DestructionEvent& event = static_cast<const DestructionEvent&>(*ours);

            c.same(event.stage, read<uint8_t>(theirs + 0x10), "a destruction's stage");

            const uint32_t object = read<uint32_t>(theirs + 0xC);

            c.same(event.object->kind, read<uint32_t>(object + at::kKind), "a destruction's object's kind");
            c.same(event.object->health, read<int32_t>(object + at::kHealth), "a destruction's object's health");
            sameVector(c, event.object->pose.position, object + at::kPosition, "a destruction's object's place");
            theirs = read<uint32_t>(theirs + 4);
        }

        c.same(ours == nullptr, theirs == 0, "the destructions' count");
    }

    void compareCells(Comparison& c)
    {
        for (uint32_t i = 0; i < 16; ++i)
        {
            const CellList& list = ourList(i);
            const uint32_t theirs = read<uint32_t>(block_ + 0xE + 8 * i);

            c.same(list.count, read<int16_t>(theirs + 4), "a cell's count");
            c.same(list.capacity, read<int16_t>(theirs + 6), "a cell's capacity");
            c.same(list.next, read<int16_t>(theirs + 8), "a cell's next entry");

            for (int32_t n = 0; n < list.capacity; ++n)
            {
                const CellEntry& e = o_.ground->cells.entry(list, n);
                const uint32_t entry = theirs + 0xA + 0x10 * static_cast<uint32_t>(n);

                c.same(e.kind, read<uint16_t>(entry + 6), "an entry's kind");

                if (e.kind == 0)
                {
                    continue;
                }

                c.same(e.z, read<int16_t>(entry), "an entry's z");
                c.same(e.x, read<int16_t>(entry + 2), "an entry's x");
                c.same(e.y, read<int16_t>(entry + 4), "an entry's height");
                c.same(e.heading, read<int16_t>(entry + 8), "an entry's heading");
                c.same(e.health, read<int16_t>(entry + 0xA), "an entry's health");
                c.same(e.object != nullptr, read<uint32_t>(entry + 0xC) != 0, "an entry's object");
            }
        }
    }

    void compareMap(Comparison& c)
    {
        uint32_t hit = o_.get<uint32_t>(kMapHits);

        for (size_t n = o_.hits->mapHitCount; n-- > 0 && hit != 0; hit = read<uint32_t>(hit))
        {
            const MapHit& ours = o_.hits->mapHits[n];

            sameVector(c, ours.position, hit + 4, "a hit's place");
            c.same(ours.damage, read<int16_t>(hit + 0x10), "a hit's damage");
            c.same(ours.radius, read<int16_t>(hit + 0x12), "a hit's radius");
            c.same(ours.clock, read<uint32_t>(hit + 0x14), "a hit's clock");
        }

        uint32_t crater = o_.get<uint32_t>(kCraters);

        for (size_t n = o_.hits->craterCount; n-- > 0 && crater != 0; crater = read<uint32_t>(crater))
        {
            const Crater& ours = o_.hits->craters[n];

            c.same(ours.kind, read<uint16_t>(crater + 4), "a crater's kind");
            sameVector(c, ours.position, crater + 6, "a crater's place");
            c.same(ours.heading, read<int16_t>(crater + 0x12), "a crater's heading");
            c.same(ours.clock, read<uint32_t>(crater + 0x14), "a crater's clock");
        }

        c.same(static_cast<int64_t>(o_.hits->mapHitCount), length(o_.get<uint32_t>(kMapHits)), "the hits' count");
        c.same(static_cast<int64_t>(o_.hits->craterCount), length(o_.get<uint32_t>(kCraters)), "the craters' count");
    }

    static int64_t length(uint32_t list)
    {
        int64_t count = 0;

        for (; list != 0; list = read<uint32_t>(list))
        {
            ++count;
        }

        return count;
    }

    Original& o_;
    World& w_;
    Random& r_;
    std::array<std::array<uint8_t, kObjectBytes>, kMovers> theirMovers_{};
    uint32_t block_ = 0;
    uint32_t soundsRead_ = 0;
};
} // namespace

TEST_CASE("original: a way through a box")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Random r;
    Comparison c("segmentInBox");
    int64_t inside = 0;

    for (int i = 0; i < 2000000; ++i)
    {
        const int32_t most = r.chance(70) ? 3000 : 70000;
        const auto any = [&r, most] { return r.range(-most, most); };
        const Vector3i half{r.range(0, 2000), r.range(0, 2000), r.range(0, 2000)};
        const Vector3i from{any(), any(), any()};
        const Vector3i to = r.chance(80) ? Vector3i{any(), any(), any()} : Vector3i{from.x, any(), from.z};
        const std::array<uint32_t, 5> args{static_cast<uint32_t>(half.x), static_cast<uint32_t>(half.y),
                                           static_cast<uint32_t>(half.z), address(&from), address(&to)};

        c.call();

        const OriginalResult result = o.image.callStack(kSegmentInBox, args.data(), 5);

        c.same(0, result.exception, "an exception");

        const int32_t ours = segmentInBox(half, from, to);

        c.same(ours, static_cast<int32_t>(result.eax), "the result");
        inside += ours >= 0 ? 1 : 0;
    }

    c.check();
    CHECK(inside > 100000);
}

TEST_CASE("original: the box test of two objects")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Random r;
    Comparison c("boxTest");
    int64_t hits = 0;

    for (int s = 0; s < 3000; ++s)
    {
        Scene scene(o, r);
        World& w = *o.world;

        for (size_t i = 0; i < Scene::kMovers; ++i)
        {
            for (size_t j = 0; j <= Scene::kMovers; ++j)
            {
                if (i == j)
                {
                    continue;
                }

                // The mover: another, or the player with its five points; near the object more often than not.
                SimObject& mover = j == Scene::kMovers ? static_cast<SimObject&>(w.player) : scene.movers[j];
                const uint32_t theirs = j == Scene::kMovers ? scene.theirPlayer() : scene.theirMover(j);

                if (r.chance(80))
                {
                    const Vector3i& p = scene.movers[i].pose.position;

                    mover.pose.position = {p.x + r.range(-3000, 3000), p.y + r.range(-2000, 2000),
                                           p.z + r.range(-3000, 3000)};
                    writePose(theirs + at::kPose, mover.pose);
                }

                c.call();

                const std::array<uint32_t, 2> args{theirs, scene.theirMover(i)};
                const OriginalResult result = o.image.callStack(kObjectBox, args.data(), 2);

                c.same(0, result.exception, "an exception");

                const int32_t ours = boxTest(w, mover, scene.movers[i]);

                c.same(ours, static_cast<int32_t>(result.eax), "the result");
                samePose(c, mover.pose, theirs + at::kPose, "the mover's pose");

                if (ours == 0)
                {
                    ++hits;
                    sameVector(c, mover.poseFine.position, theirs + at::kPoseFine + 0x24, "the mover's fine position");
                }
            }
        }
    }

    c.check();
    CHECK(hits > 1000);
}

TEST_CASE("original: the collision check over the cells' and the moving objects")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Random r;
    Comparison c("Collision::check");
    std::array<int64_t, 5> met{};

    for (int s = 0; s < 6000; ++s)
    {
        Scene scene(o, r);
        World& w = *o.world;

        for (size_t j = 0; j <= Scene::kMovers; ++j)
        {
            SimObject& mover = j == Scene::kMovers ? static_cast<SimObject&>(w.player) : scene.movers[j];
            const uint32_t theirs = j == Scene::kMovers ? scene.theirPlayer() : scene.theirMover(j);

            // The sea level only: the relief needs the map's meshes (the ground's own tests).
            Collision ours;

            ours.init(static_cast<uint8_t>(r.range(0, 7) << 1), static_cast<uint8_t>(r.range(1, 20)));
            ours.groundIn = static_cast<uint8_t>(r.range(0, 2));
            ours.cellObjectsIn = static_cast<uint8_t>(r.range(0, 1));
            ours.objectsIn = static_cast<uint8_t>(r.range(0, 1));

            std::array<uint8_t, 8> check{};

            std::memcpy(check.data(), &ours.countdown, 2);
            check[2] = ours.flags;
            check[3] = ours.groundIn;
            check[4] = ours.cellObjectsIn;
            check[5] = ours.objectsIn;
            c.call();

            const OriginalResult result = o.image.callThis(kCollisionCheck, address(check.data()), &theirs, 1);

            c.same(0, result.exception, "an exception");

            const CollisionHit hit = ours.check(w, mover);

            ++met[static_cast<size_t>(hit)];
            c.same(static_cast<int64_t>(hit), static_cast<int32_t>(result.eax), "what it met");

            if (hit == CollisionHit::Object)
            {
                c.same(ours.hitObject, read<uint16_t>(o.get<uint32_t>(kCollisionHit) + at::kId), "the object met");
            }

            c.same(ours.countdown, read<int16_t>(address(check.data())), "the countdown");
            c.same(ours.groundIn, check[3], "the ground's counter");
            c.same(ours.cellObjectsIn, check[4], "the cells' objects' counter");
            c.same(ours.objectsIn, check[5], "the moving objects' counter");
            scene.compare(c);
        }
    }

    c.check();
    CHECK(met[2] > 100);
    CHECK(met[4] > 100);
}

TEST_CASE("original: the explosions, the damage and the destructions to their wrecks")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Random r;
    Comparison c("scenes of explosions");
    int64_t destructions = 0;
    int64_t aircraftDestroyed = 0;
    std::array<int64_t, 4> aircraftStages{};
    int64_t debriefed = 0;
    uint32_t whatDebriefed = 0;

    for (int s = 0; s < 5000; ++s)
    {
        Scene scene(o, r);
        World& w = *o.world;

        c.call();

        const int32_t second = r.chance(60) ? r.range(1, 60) : -1;
        const int32_t third = r.chance(20) ? r.range(1, 100) : -1;

        for (int32_t step = 0; step < 160; ++step)
        {
            c.where = text(", step %d", step);

            if (step == 0 || step == second || step == third)
            {
                // The source: a mover or the player; the point its own place or another; the object hit none, a mover
                // or one of the ground.
                const bool own = r.chance(15);
                const size_t from = static_cast<size_t>(r.range(0, Scene::kMovers - 1));
                SimObject& source = own ? static_cast<SimObject&>(w.player) : scene.movers[from];
                const uint32_t theirSource = own ? scene.theirPlayer() : scene.theirMover(from);

                if (r.chance(5))
                {
                    source.flags ^= kObjectRemote;
                    write<uint32_t>(theirSource + at::kFlags, source.flags);
                }

                Vector3i point = scene.near(3000, 0, r.chance(70) ? 0x500 : 0x3000);
                Vector3i theirPoint = point;
                const bool ownPlace = r.chance(60);

                if (ownPlace)
                {
                    source.pose.position = point;
                    writePose(theirSource + at::kPose, source.pose);
                }

                SimObject* hit = nullptr;
                uint32_t theirHit = 0;

                if (r.chance(35))
                {
                    const size_t i = static_cast<size_t>(r.range(0, Scene::kMovers - 1));

                    hit = &scene.movers[i];
                    theirHit = scene.theirMover(i);
                }
                else if (r.chance(15) && !scene.units.empty() && scene.units[0]->id != 0)
                {
                    hit = scene.units[0];
                    theirHit = scene.theirUnits[0];
                }

                data::Warhead warhead;

                warhead.kind = static_cast<int16_t>(r.chance(97) ? r.range(1, 10) : r.range(-1, 12));
                warhead.damage = static_cast<int16_t>(r.chance(85) ? r.range(1, 600) : r.range(-2, 3000));
                warhead.radius = static_cast<int16_t>(r.range(0, 150));

                const std::array<int16_t, 3> theirWarhead{warhead.kind, warhead.damage, warhead.radius};

                std::array<int32_t, Scene::kMovers + 1> before{};
                const auto mover = [&](size_t i) -> SimObject&
                { return i == Scene::kMovers ? static_cast<SimObject&>(w.player) : scene.movers[i]; };

                for (size_t i = 0; i < before.size(); ++i)
                {
                    before[i] = mover(i).health;
                }

                const std::array<uint32_t, 4> args{theirSource,
                                                   ownPlace ? theirSource + at::kPosition : address(&theirPoint),
                                                   address(theirWarhead.data()), theirHit};
                const OriginalResult result = o.image.callStack(kExplode, args.data(), 4);

                c.same(0, result.exception, "an exception");
                explode(w, source, ownPlace ? source.pose.position : point, warhead, hit);

                for (size_t i = 0; i < before.size(); ++i)
                {
                    const bool dead = before[i] > 0 && mover(i).health <= 0;

                    aircraftDestroyed += dead && (mover(i).flags & kObjectAircraft) != 0 ? 1 : 0;
                }

                sameVector(c, point, address(&theirPoint), "the point");
                scene.compareMessages(c);
                scene.compareSounds(c);
                scene.compare(c);
            }

            scene.clock();

            const OriginalResult ran = o.image.callStack(kRunDueEvents, nullptr, 0);

            c.same(0, ran.exception, "an exception of the events");

            const Event* first = w.events.first();
            const bool due = first != nullptr && first->due() <= w.clock;

            if (due && first->type() == EventType::AircraftDestruction)
            {
                ++aircraftStages[static_cast<const AircraftDestructionEvent&>(*first).stage];
            }

            destructions += due ? 1 : 0;
            w.events.runDue(w);
            scene.compareMessages(c);

            if (due)
            {
                scene.compare(c);
            }
        }

        scene.compare(c);
        debriefed += scene.debriefed;
        whatDebriefed |= scene.whatDebriefed;
        c.where.clear();
    }

    c.check();
    MESSAGE("the debriefing's events: " << debriefed);
    CHECK(debriefed > 10000);

    // Every bit but those of an object that comes or leaves and a mission's mark.
    CHECK((whatDebriefed & 0x53F) == 0x53F);
    CHECK(destructions > 1000);
    CHECK(aircraftDestroyed > 100);

    for (const int64_t stage : aircraftStages)
    {
        CHECK(stage > 100);
    }

    CHECK(o.world->hitsNotKept == 0);
    CHECK(o.world->destructionsNotMade == 0);
    CHECK(o.world->plumesNotMade == 0);
    CHECK(o.world->effectsNotMade == 0);
    CHECK(o.world->trailsNotMade == 0);
    CHECK(o.ground->passingNotMade == 0);
}

TEST_CASE("original: the debriefing's events of every class, added, hit and removed")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    World& w = *o.world;
    Random r;
    Comparison c("the debriefing's events");

    // Every class of this program's beside the original's of the same.
    struct Classes
    {
        AiAircraft wingman;
        AiAircraft lead;
        GuidedBody missile;
        DropBody bomb;
        Shell shell;
        Effect effect;
        Effect store;
        EjectionSeat seat;
        SmokePlume plume;
        std::array<GroundObject, 9> units;
    };

    const std::unique_ptr<Classes> all = std::make_unique<Classes>();

    all->store.droppedStore = true;

    struct Pair
    {
        SimObject* ours;
        uint32_t vtable;
        uint32_t shooter; // where the original's keeps its shooter, else 0
    };

    std::vector<Pair> pairs{{&w.player, kPlayerVtable, 0},
                            {&all->wingman, kAiAircraftVtable, 0},
                            {&all->lead, kAiAircraftVtable, 0},
                            {&all->missile, kMissileVtable, at::kMissileShooter},
                            {&all->bomb, kBombVtable, at::kBombShooter},
                            {&all->shell, kProjectileVtable, at::kProjectileShooter},
                            {&all->effect, kEffectVtable, 0},
                            {&all->store, kDroppedStoreVtable, 0},
                            {&all->seat, kSeatVtable, 0},
                            {&all->plume, kPlumeVtable, 0}};
    constexpr std::array<uint32_t, 9> kUnitVtables{0x45E068, 0x45E2F8, 0x45E8C0, 0x45E960, 0x45E9B0,
                                                   0x45E910, 0x45EA50, 0x45EA00, 0x45EAA0}; // in GroundClass's order

    for (size_t i = 0; i < all->units.size(); ++i)
    {
        all->units[i].unitClass = static_cast<GroundClass>(i);
        pairs.push_back({&all->units[i], kUnitVtables[i], 0});
    }

    std::vector<std::array<uint8_t, kObjectBytes>> memory(pairs.size());
    const Aircraft* const oldLeader = w.player.leader;
    std::array<int64_t, 3> written{};

    for (int n = 0; n < 200000; ++n)
    {
        c.call();

        const size_t i = static_cast<size_t>(r.range(0, static_cast<int32_t>(pairs.size()) - 1));
        SimObject& ours = *pairs[i].ours;
        const uint32_t theirs = address(memory[i].data());

        if (n % 50 == 0)
        {
            // A new world of nothing.
            w.objects.clear();

            for (const uint32_t global : {kObjectListHead, kStillObjects, kObjectsAdded, kLastObjectId, kOwnIdBase})
            {
                o.put<uint32_t>(global, 0);
            }

            std::memset(o.image.bytesAt(kObjectIds), 0, 256 * 4);
            o.put<uint32_t>(kObjectIdStep, 1);
            o.beginDebriefing();

            for (size_t k = 0; k < pairs.size(); ++k)
            {
                pairs[k].ours->id = 0;
                memory[k].fill(0);
            }

            w.player.leader = nullptr;
            all->wingman.leader = nullptr;
            all->lead.leader = nullptr;
        }

        w.clock = r.next();
        o.put<uint32_t>(kSimClock, w.clock);

        const bool in = ours.id != 0;
        const uint16_t id = ours.id;
        const bool aircraft = i < 3;
        const bool moving = i < 9;

        if (!in)
        {
            ours.side = static_cast<uint8_t>(r.range(0, 4));
            ours.kind = r.next() & 0x1FF;
            ours.health = r.range(-3, 5);
            ours.flags = (r.next() & 0x1FF) | (r.chance(70) ? uint32_t{kObjectSteps} : 0u) |
                         (moving ? uint32_t{kObjectMoving} : 0u) | (aircraft ? uint32_t{kObjectAircraft} : 0u) |
                         (r.chance(10) ? uint32_t{kObjectNotRemovable} : 0u);

            const uint32_t next = read<uint32_t>(theirs + at::kNext);

            writeObject(theirs, ours, o.place(pairs[i].vtable));
            write<uint32_t>(theirs + at::kNext, next);

            // Made now: as every object of a flight but the player's aircraft, made once with the clock 0.
            if (moving)
            {
                write<uint32_t>(theirs + at::kCreated, i == 0 ? 0 : w.clock);
            }

            if (pairs[i].shooter != 0)
            {
                const uint16_t shooter = static_cast<uint16_t>(r.next());

                write<uint16_t>(theirs + pairs[i].shooter, shooter);
                (i == 3 ? all->missile.shooterId : i == 4 ? all->bomb.shooterId : all->shell.shooterId) = shooter;
            }

            if (aircraft)
            {
                // The wingman follows the player or the lead, which follows nobody or the player.
                Aircraft& own = i == 0 ? static_cast<Aircraft&>(w.player) : i == 1 ? all->wingman : all->lead;

                own.leader = i == 0 || r.chance(30)   ? nullptr
                             : i == 1 && r.chance(50) ? static_cast<Aircraft*>(&all->lead)
                                                      : static_cast<Aircraft*>(&w.player);
                write<uint32_t>(theirs + at::kLeader, own.leader == nullptr      ? 0
                                                      : own.leader == &all->lead ? address(memory[2].data())
                                                                                 : address(memory[0].data()));
            }

            w.objects.add(ours);

            const OriginalResult result = o.image.callStack(kAddObject, &theirs, 1);

            c.same(0, result.exception, "an exception of the adding");
            c.same(ours.id, read<uint16_t>(theirs + at::kId), "an id");
            ++written[0];
        }
        else if (r.chance(60))
        {
            // An event of any other kind, now.
            const uint16_t what = static_cast<uint16_t>(r.next() & 0x7BF);
            const uint16_t value = static_cast<uint16_t>(r.next());
            const std::array<uint32_t, 3> args{what, theirs, value};
            const OriginalResult result = o.image.callStack(kDebriefingEvent, args.data(), 3);

            c.same(0, result.exception, "an exception of the event");
            w.debrief(what, ours, value);
            ++written[1];
        }
        else
        {
            const int32_t health = r.range(-2, 3);

            ours.health = health;
            write<int32_t>(theirs + at::kHealth, health);

            // The object stays the test's: the original only unlinks it.
            write<int32_t>(theirs + at::kReferences, 1000);
            w.objects.remove(ours);

            const OriginalResult result = o.image.callStack(kRemoveObject, &theirs, 1);

            c.same(0, result.exception, "an exception of the removing");
            c.same(ours.id, read<uint16_t>(theirs + at::kId), "an id removed");
            ++written[2];
        }

        c.where = text(", class %d, id %u", static_cast<int>(i), unsigned{id});

        const std::span<const data::DebriefingEvent> events = o.debriefing->events();

        if (c.same(static_cast<int64_t>(events.size()), static_cast<int64_t>(theirDebriefing().size()), "the count") &&
            !events.empty())
        {
            const data::DebriefingEvent& a = events.back();
            const data::DebriefingEvent& b = theirDebriefing().back();

            c.same(a.clock, b.clock, "the clock");
            c.same(a.what, b.what, "what");
            c.same(a.side, b.side, "the side");
            c.same(a.objectClass, b.objectClass, "the class");
            c.same(a.kind, b.kind, "the kind");
            c.same(a.id, b.id, "the id");
            c.same(a.value, b.value, "the value");
        }

        c.where.clear();
    }

    c.check();

    for (const int64_t count : written)
    {
        CHECK(count > 10000);
    }

    // The objects are this case's own: out of the world before they go.
    w.objects.clear();
    o.put<uint32_t>(kObjectListHead, 0);
    o.put<uint32_t>(kStillObjects, 0);
    std::memset(o.image.bytesAt(kObjectIds), 0, 256 * 4);
    w.player.leader = const_cast<Aircraft*>(oldLeader);
    w.player.id = 0;
}

TEST_CASE("original: the smoke plume made and its step")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    World& w = *o.world;
    Random r;

    randomKinds(r, o);

    Comparison c("SmokePlume");
    auto plume = std::make_unique<SmokePlume>();
    auto followed = std::make_unique<Mover>();
    std::array<uint8_t, 0xAC + 0x10> bytes{};
    std::array<uint8_t, kObjectBytes> object{};
    const uint32_t theirs = address(bytes.data());

    for (int i = 0; i < 200000; ++i)
    {
        const int16_t health = anyShort(r);
        const uint16_t flags = static_cast<uint16_t>(r.next());

        o.game.kinds[0].health = health;
        o.game.kinds[0].flags = flags;
        o.put<int16_t>(kObjectKinds + 0xC, health);
        o.put<uint16_t>(kObjectKinds + 0xA, flags);
        bytes.fill(0);
        c.call();
        followed->flags = r.next();
        writeObject(address(object.data()), *followed, o.place(kObjectVtable));

        const int32_t size = static_cast<int32_t>(r.next());

        if (r.chance(50))
        {
            const Vector3i p{static_cast<int32_t>(r.next()), static_cast<int32_t>(r.next()),
                             static_cast<int32_t>(r.next())};
            const int32_t age = r.chance(50) ? r.range(0x12B0, 0x12D0) : r.range(-0x100, 0x100);
            const std::array<uint32_t, 3> args{address(&p), static_cast<uint32_t>(size), static_cast<uint32_t>(age)};

            c.same(0, o.image.callThis(kPlumeAt, theirs, args.data(), 3).exception, "an exception");
            plume->makeAt(w, p, size, age);
        }
        else
        {
            const std::array<uint32_t, 2> args{address(object.data()), static_cast<uint32_t>(size)};

            c.same(0, o.image.callThis(kPlumeFollowing, theirs, args.data(), 2).exception, "an exception");
            plume->makeFollowing(w, followed.get(), size);
        }

        const auto compare = [&]
        {
            c.same(plume->id, read<uint16_t>(theirs + at::kId), "the id");
            c.same(plume->kind, read<uint32_t>(theirs + at::kKind), "the kind");
            c.same(plume->flags, read<uint32_t>(theirs + at::kFlags), "the flags");
            c.same(plume->health, read<int32_t>(theirs + at::kHealth), "the health");
            samePose(c, plume->pose, theirs + at::kPose, "the pose");
            samePose(c, plume->drawn, theirs + at::kDrawn, "the drawn pose");
            sameVector(c, plume->poseFine.position, theirs + at::kPoseFine + 0x24, "the fine position");
            c.same(plume->size, read<int16_t>(theirs + at::kPlumeSize), "the size");
            c.same(plume->age, read<int32_t>(theirs + at::kPlumeAge), "the age");
            c.same(plume->followed != nullptr, read<uint32_t>(theirs + at::kPlumeObject) != 0, "the object");
        };

        compare();

        const OriginalResult step = o.image.callThis(kPlumeStep, theirs);

        c.same(0, step.exception, "an exception of the step");
        c.same(static_cast<int64_t>(plume->step(w)), static_cast<int32_t>(step.eax), "the step's result");
        compare();
    }

    c.check();
}

// A hit told to the player: the systems drawn, what each loses, those that fail, the draws of the generator, the shake
// asked for. (What a failed system does at once is the tests' own on the original's side; the recordings check it.)
TEST_CASE("original: a hit on the player's systems")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    World& w = *o.world;
    Random r;
    Comparison c("PlayerAircraft::receive, a hit");

    w.objects.clear();
    std::memset(o.image.bytesAt(kObjectIds), 0, 256 * 4);
    std::memset(o.image.bytesAt(kPlayer), 0, 0xA2);

    PlayerAircraft& player = w.player;

    player.id = 1;
    write<uint16_t>(o.place(kPlayer) + at::kId, 1);

    std::array<uint8_t, 0x10> message{};
    const uint32_t theirMessage = address(message.data());
    int64_t failed = 0;
    int64_t most = 0;

    for (int i = 0; i < 500000; ++i)
    {
        c.call();

        if (w.engineTrails[0] != nullptr || w.engineTrails[1] != nullptr)
        {
            w.objects.clear();
            o.trails->reset();
            w.engineTrails = {};
        }

        w.version = static_cast<data::MissionVersion>(r.range(0, 3));
        w.random.seed(r.next());

        const uint32_t before = w.random.state();
        const int32_t damage = r.chance(80) ? r.range(0, 60) : r.chance(80) ? r.range(-20, 400) : r.range(0, 30000);
        int32_t whole = 0;
        const int32_t level = r.range(0, 3);

        for (size_t n = 0; n < World::kSystems; ++n)
        {
            int32_t strength = (n < 13 ? 10 : 30) << level;

            strength = r.chance(40) ? 0 : r.chance(50) ? strength : r.range(0, strength);
            w.systemStrengths[n] = static_cast<int16_t>(strength);
            whole += strength;
        }

        if (w.version <= data::MissionVersion::FM12 && whole <= damage)
        {
            // The older files' draws end only at a system with strength left.
            w.systemStrengths[static_cast<size_t>(r.range(0, 14))] = 0x7FFF;
        }

        for (size_t n = 0; n < World::kSystems; ++n)
        {
            o.put<int16_t>(kSystemStrengths + 2 * static_cast<uint32_t>(n), w.systemStrengths[n]);
        }

        player.health = r.chance(95) ? r.range(1, 640) : r.range(-5, 0);
        player.failures = r.next() & r.next() & 0x7FFF;
        player.shake = {};
        write<int32_t>(o.place(kPlayer) + at::kHealth, player.health);
        o.put<uint32_t>(kFailures, player.failures);
        o.put<int16_t>(kShakePictures, 0);
        o.put<uint8_t>(kCockpitViewFlags, 0);
        o.put<uint32_t>(kFormatVersion, kVersions[static_cast<size_t>(w.version)]);
        o.put<uint32_t>(kSimRandom, w.random.state());
        theirFailed() = player.failures;

        const uint16_t to = r.chance(90) ? uint16_t{1} : uint16_t{7}; // a wingman's passed on

        write<uint16_t>(theirMessage + 4, 0);
        write<uint16_t>(theirMessage + 6, to);
        write<int16_t>(theirMessage + 8, kMessageDamaged);
        write<int16_t>(theirMessage + 0xA, static_cast<int16_t>(damage));
        c.same(0, o.image.callThis(kPlayerReceive, o.place(kPlayer), &theirMessage, 1).exception, "an exception");

        const uint32_t had = player.failures;

        player.receive(w, {0, to, kMessageDamaged, static_cast<int16_t>(damage)});
        c.same(w.random.state(), o.get<uint32_t>(kSimRandom), "the generator");

        for (size_t n = 0; n < World::kSystems; ++n)
        {
            c.same(w.systemStrengths[n], o.get<int16_t>(kSystemStrengths + 2 * static_cast<uint32_t>(n)),
                   "a system's strength");
        }

        c.same(player.failures, theirFailed(), "the failures");
        c.same(player.shake.pictures, o.get<int16_t>(kShakePictures), "the shake");
        c.same(player.shake.hits != 0 ? 1 : 0, o.get<uint8_t>(kCockpitViewFlags), "the view's flag");
        failed += player.failures != had ? 1 : 0;

        int64_t draws = 0;

        for (core::random::SimRandom random(before); random.state() != w.random.state() && draws < 1000; ++draws)
        {
            random.draw(1);
        }

        most = draws > most ? draws : most;
    }

    player.id = 0;
    w.objects.clear();
    c.check();
    MESSAGE(failed, " hits failed a system, the most draws of one ", most);
    CHECK(failed > 10000);
    CHECK(most > 16);
}

// The pilots of a scene's movers (as an AI aircraft's destruction ejects them) and of the player: each seat made,
// stepped and moved to its end with the parachute it makes on the way, now and then thrown into another state.
TEST_CASE("original: the ejection seat and its parachute, made and stepped to their end")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    World& w = *o.world;
    Random r;
    Comparison c("scenes of ejections");

    o.put<uint32_t>(kViews, 0);

    int64_t parachutes = 0;
    int64_t steady = 0;
    int64_t aged = 0;
    int64_t landed = 0;
    int64_t steps = 0;

    for (int s = 0; s < 1500; ++s)
    {
        o.put<uint32_t>(kViewSubject, 0);

        Scene scene(o, r);

        c.where.clear();
        c.call();

        const bool own = r.chance(40);
        const size_t from = static_cast<size_t>(r.range(0, Scene::kMovers - 1));
        SimObject& source = own ? static_cast<SimObject&>(w.player) : scene.movers[from];
        const uint32_t theirSource = own ? scene.theirPlayer() : scene.theirMover(from);

        source.pose.position.y = r.chance(80) ? r.range(0, 30000) : r.range(0, 200000);
        writePose(theirSource + at::kPose, source.pose);

        const std::array<uint32_t, 2> args{theirSource, 0};

        c.same(0, o.image.callStack(kEject, args.data(), 2).exception, "an exception");
        ejectSeat(w, source);
        scene.compare(c);

        struct Pair
        {
            EjectionSeat* ours;
            uint32_t theirs;
            bool going;
        };

        std::vector<Pair> seats;

        const auto findNew = [&]
        {
            uint32_t theirs = o.get<uint32_t>(kObjectListHead);

            for (SimObject* object = w.objects.first(); object != nullptr && theirs != 0; object = object->next())
            {
                if (object->ejectionSeat() != nullptr)
                {
                    bool known = false;

                    for (const Pair& pair : seats)
                    {
                        known = known || pair.ours == object;
                    }

                    if (!known)
                    {
                        seats.push_back({static_cast<EjectionSeat*>(object), theirs, true});
                    }
                }

                theirs = read<uint32_t>(theirs + at::kNext);
            }
        };

        findNew();
        REQUIRE(seats.size() == 1);

        const bool thrown = r.chance(40);
        const bool fine = r.chance(50);

        for (int32_t step = 0; step < 1100; ++step)
        {
            c.where = text(", step %d", step);

            bool going = false;

            for (size_t i = 0; i < seats.size(); ++i)
            {
                Pair& pair = seats[i];

                if (!pair.going)
                {
                    continue;
                }

                EjectionSeat& seat = *pair.ours;

                if (thrown && r.chance(2))
                {
                    seat.phase = static_cast<uint8_t>(r.range(1, 5));
                    seat.age = r.chance(50) ? r.range(0x3B8, 0x3C4) : r.range(0, 0x3C0);
                    seat.pose.axes = r.chance(80) ? randomAxes(r, o.game)
                                                  : Axes{{{{anyShort(r), anyShort(r), anyShort(r)},
                                                           {anyShort(r), anyShort(r), anyShort(r)},
                                                           {anyShort(r), anyShort(r), anyShort(r)}}}};

                    const int32_t most = r.chance(70) ? 0x400000 : 0x10000000;

                    seat.velocityFine = {r.range(-most, most), r.range(-most, most), r.range(-most, most)};

                    if (r.chance(10))
                    {
                        seat.velocityFine = {0, 0, 0};
                    }

                    writePose(pair.theirs + at::kPose, seat.pose);
                    write<uint8_t>(pair.theirs + at::kSeatPhase, seat.phase);
                    write<int32_t>(pair.theirs + at::kSeatAge, seat.age);
                    writeVector(pair.theirs + at::kSeatFine, seat.velocityFine);
                }

                const OriginalResult result = o.image.callThis(kSeatStep, pair.theirs);

                c.same(0, result.exception, "an exception of the step");

                const StepResult ours = seat.step(w);

                ++steps;
                c.same(static_cast<int64_t>(ours), static_cast<int32_t>(result.eax), "the step's result");
                pair.going = ours == StepResult::Going;

                if (!pair.going)
                {
                    (seat.pose.position.y < EjectionSeat::kGroundHeight ? landed : aged) += 1;
                    continue;
                }

                going = true;
                steady += seat.phase == EjectionSeat::kSteady ? 1 : 0;

                for (int32_t n = 0; n < (fine ? 8 : 1); ++n)
                {
                    o.image.callThis(fine ? kMovingFineStep : kMovingOldStep, pair.theirs);
                    fine ? seat.flightModelStep(w) : seat.oldStep(w);
                }

                const size_t before = seats.size();

                findNew();
                parachutes += static_cast<int64_t>(seats.size() - before);
            }

            if (!going)
            {
                break;
            }

            scene.compareObjects(c);
        }

        scene.compare(c);
    }

    o.put<uint32_t>(kViewSubject, 0);
    c.where.clear();
    c.check();
    MESSAGE(steps, " steps, ", parachutes, " parachutes, ", steady, " steps steady, ", landed, " ends on the ground, ",
            aged, " by the age");
    CHECK(parachutes > 300);
    CHECK(steady > 1000);
    CHECK(landed > 300);
    CHECK(aged > 50);
    CHECK(w.seatsNotMade == 0);
}
