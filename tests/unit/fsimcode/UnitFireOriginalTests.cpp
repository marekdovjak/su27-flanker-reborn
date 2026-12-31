// sim's ground units that fire against the original's own routines, run from the player's FSIM.LBB (Windows x86, with
// the game folder given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): a fire channel's targets
// (a slot set and freed, the free place, the aim, the track, a contact engaged), a weapon mount (its target given, the
// gun's and the launcher's aim, the fire of both, the reload), a combat unit's and a SAM site's whole step with its
// scan (.claude/docs/ai.md "A ground unit's fire"). A scene is made twice from the same random numbers: in this code's
// world and in the original's layouts (its units, channels, slots, mounts, radar and mount types written by this test,
// the weapon types the file's own), over every version of the file; both run, and everything the routine changes is
// compared: its result, the channels, slots and mounts, the units' own fields, the counted references, the messages
// sent, the objects made (a guided body, its trail, a shell: by the original's own constructions), the events
// scheduled and the simulation's generator. What the original calls outside is led into this test: the terrain's line
// of sight (free: this code's world has no ground), the object found by its id, the objects added, the memory of the
// objects made; the messages are kept.
#include "core/Pose.h"
#include "data/FsimTables.h"
#include "data/GroundUnitTypes.h"
#include "data/SimTables.h"
#include "data/WeaponTables.h"
#include "scene/FrameSnapshot.h"
#include "sim/Aircraft.h"
#include "sim/GameData.h"
#include "sim/GroundObjects.h"
#include "sim/GuidedBody.h"
#include "sim/Sensors.h"
#include "sim/Shell.h"
#include "sim/SideContacts.h"
#include "sim/Trail.h"
#include "sim/UnitFire.h"
#include "sim/WeaponStore.h"
#include "sim/World.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace reborn;
using namespace reborn::core::fixed;
using namespace reborn::sim;
using reborn::test::OriginalImage;
using reborn::test::OriginalResult;
using Phase = ChannelTarget::Phase;

namespace
{
// The routines: thiscall on their object.
constexpr uint32_t kSlotSet = 0x44A700;       // the slot (target*, tracked, mount, timer, phase)
constexpr uint32_t kFreeSlot = 0x44A7D0;      // the channel: the free slot's number + 1, 0 none
constexpr uint32_t kChannelAim = 0x44A830;    // the channel (direction*)
constexpr uint32_t kChannelTrack = 0x44AA60;  // the channel
constexpr uint32_t kChannelEngage = 0x44AC20; // the channel (target*)
constexpr uint32_t kMountReloadRun = 0x4578F0;
constexpr uint32_t kMountSetTarget = 0x457990; // the mount (target*)
constexpr uint32_t kMountFire = 0x4579E0;      // the mount (shot**, launch delay*, guide*)
constexpr uint32_t kMountFireMissile = 0x457A60;
constexpr uint32_t kMountFireGun = 0x457DA0;
constexpr uint32_t kMountAimGun = 0x457F70;     // the mount (direction*, muzzle*)
constexpr uint32_t kMountAimMissile = 0x458150; // the mount (direction*)
constexpr uint32_t kCombatStep = 0x418960;
constexpr uint32_t kSamSiteStep = 0x4471E0;
// A unit's drawState by its class: thiscall on the unit (item*).
constexpr uint32_t kCombatDrawState = 0x418E30;
constexpr uint32_t kLauncherDrawState = 0x446190;
constexpr uint32_t kTrackRadarDrawState = 0x446420;
constexpr uint32_t kLauncherRadarDrawState = 0x4465B0;
constexpr uint32_t kSearchRadarDrawState = 0x446720;
constexpr uint32_t kSearchTrackRadarDrawState = 0x446960;
// A model's draw item: the count of its state words, the words.
constexpr uint32_t kItemSize = 0x12A;
constexpr uint32_t kItemStateCount = 0x28;
constexpr uint32_t kItemStates = 0x2A;
// What they call outside, led into this test.
constexpr uint32_t kLineOfSight = 0x4127A0;  // cdecl (from*, to*, hit*)
constexpr uint32_t kFindObject = 0x42E490;   // cdecl (id)
constexpr uint32_t kAddObject = 0x42E120;    // cdecl (object*)
constexpr uint32_t kSimObjectNew = 0x434D40; // cdecl (size)
constexpr uint32_t kObjectNew = 0x419E00;    // cdecl (size): a trail's
constexpr uint32_t kOperatorNew = 0x432030;  // cdecl (size): an event's
constexpr uint32_t kQueueMessage = 0x42E9E0; // cdecl (from, to, kind, argument)
// The memory.
constexpr uint32_t kClock = 0x462B70;
constexpr uint32_t kFormatVersion = 0x4643F8;
constexpr uint32_t kRandomSeed = 0x465768;
constexpr uint32_t kPlayer = 0x481D50;
constexpr uint32_t kObjectList = 0x482450;
constexpr uint32_t kEvents = 0x47E270;
constexpr uint32_t kSideContacts = 0x468FD0; // 8 tables' addresses
constexpr uint32_t kMountReloadClass = 0x45ECC8;
constexpr uint32_t kKindHalfLength = 0x480330; // 16 bits each
constexpr uint32_t kObjectKinds = 0x47E9A8;    // of 0x12 bytes: the flags at +0xA, the health at +0xC
constexpr uint32_t kObjectKindSize = 0x12;
constexpr std::array<uint32_t, 4> kVersions{0x30314D46, 0x31314D46, 0x32314D46, 0x35314D46}; // "FM10".."FM15"

// The class ids the original asks a unit for (GroundUnit_mount, GroundUnit_sensor).
constexpr uint32_t kPlainClass = 0x3000;
constexpr uint32_t kLauncherRadarClass = 0x3012;
constexpr uint32_t kSearchTrackRadarClass = 0x3014;

// An object's fields.
namespace at
{
constexpr uint32_t kHolds = 0x4;
constexpr uint32_t kNext = 0x8;
constexpr uint32_t kId = 0x10;
constexpr uint32_t kSide = 0x12;
constexpr uint32_t kPose = 0x13; // the axes, then the position at +0x12
constexpr uint32_t kDrawn = 0x31;
constexpr uint32_t kPoseFine = 0x4F; // the axes (36 bytes), then the position at +0x24
constexpr uint32_t kKind = 0x7F;
constexpr uint32_t kHealth = 0x83;
constexpr uint32_t kFlags = 0x87;
constexpr uint32_t kEcm = 0x8C;
constexpr uint32_t kHeading = 0x8D;
constexpr uint32_t kSpeed = 0x91;
constexpr uint32_t kVelocity = 0x95;
constexpr uint32_t kRates = 0xF3; // an aircraft's
// A ground unit's.
constexpr uint32_t kUnitType = 0xBF;
constexpr uint32_t kSkill = 0xC3;
constexpr uint32_t kSkillDelay = 0xC7;
constexpr uint32_t kOwnPart = 0xCB;     // a combat unit's sensor, a radar's channel, a launcher's mount, a site's own
constexpr uint32_t kSecondPart = 0x197; // a launcher radar's mount, a search and track radar's sensor
// A combat unit's.
constexpr uint32_t kMountCount = 0xDF;
constexpr uint32_t kMounts = 0xE3;
constexpr uint32_t kCombatLaunchDelay = 0xE7;
constexpr uint32_t kChannelCount = 0xEB;
constexpr uint32_t kChannels = 0xEF;
// A SAM site's.
constexpr uint32_t kLinked = 0xCB;
constexpr uint32_t kLauncherCount = 0xCF;
constexpr uint32_t kRadarCount = 0xD3;
constexpr uint32_t kSiteLaunchDelay = 0xD7;
constexpr uint32_t kSearchRadar = 0xDB;
constexpr uint32_t kRadars = 0xDF;    // 6
constexpr uint32_t kLaunchers = 0xF7; // 12
// A sensor's (0x14 bytes).
constexpr uint32_t kSensorAntenna = 0x4;
constexpr uint32_t kSensorCountdown = 0xC;
constexpr uint32_t kSensorType = 0x10;
// A fire channel's (0xCC bytes).
constexpr uint32_t kChannelSize = 0xCC;
constexpr uint32_t kChannelCountdown = 0x4;
constexpr uint32_t kChannelAntenna = 0x8;
constexpr uint32_t kChannelSlots = 0x10;
constexpr uint32_t kChannelSlot = 0x14; // 6 of 0x1E
constexpr uint32_t kSlotSize = 0x1E;
constexpr uint32_t kChannelType = 0xC8;
// A slot's.
constexpr uint32_t kSlotSeen = 0x0;
constexpr uint32_t kSlotTracked = 0x4;
constexpr uint32_t kSlotTarget = 0x8;
constexpr uint32_t kSlotShot = 0xC;
constexpr uint32_t kSlotMount = 0x10;
constexpr uint32_t kSlotMountOwner = 0x14;
constexpr uint32_t kSlotPhase = 0x16;
constexpr uint32_t kSlotTimer = 0x1A;
// A weapon mount's (0x38 bytes).
constexpr uint32_t kMountSize = 0x38;
constexpr uint32_t kMountTarget = 0x4;
constexpr uint32_t kMountAntenna = 0x8;
constexpr uint32_t kMountRounds = 0x10;
constexpr uint32_t kMountBurst = 0x14;
constexpr uint32_t kMountCountdown = 0x18;
constexpr uint32_t kMountDistance = 0x20;
constexpr uint32_t kMountEntry = 0x2C;
constexpr uint32_t kMountWait = 0x30;
constexpr uint32_t kMountFireRoutine = 0x34;
// The objects made.
constexpr uint32_t kGuidedAge = 0xA6;
constexpr uint32_t kGuidedTerrainIn = 0xAA;
constexpr uint32_t kGuidedState = 0xAE;
constexpr uint32_t kGuidedTarget = 0xB0;
constexpr uint32_t kGuidedOwner = 0xB4;
constexpr uint32_t kGuidedCollision = 0xC0;
constexpr uint32_t kGuidedWeapon = 0xC6;
constexpr uint32_t kGuidedMotor = 0xCA;
constexpr uint32_t kGuidedShooter = 0xCE;
constexpr uint32_t kShellLifetime = 0xA6;
constexpr uint32_t kShellVelocityFine = 0xAA;
constexpr uint32_t kShellWeapon = 0xB6;
constexpr uint32_t kShellCollision = 0xBA;
constexpr uint32_t kShellShooter = 0xC0;
constexpr uint32_t kTrailFlags = 0xA2;
constexpr uint32_t kTrailWidthShift = 0xA3;
constexpr uint32_t kTrailColour = 0xA4;
constexpr uint32_t kTrailWidth = 0xB3;
constexpr uint32_t kTrailObject = 0xB7;
// An event's (a mount's reload).
constexpr uint32_t kEventNext = 0x4;
constexpr uint32_t kEventDue = 0x8;
constexpr uint32_t kReloadUnit = 0xC;
constexpr uint32_t kReloadMount = 0xE;
} // namespace at

// The made objects' sizes as the original asks for them.
constexpr uint32_t kGuidedSize = 0xD0;
constexpr uint32_t kShellSize = 0xC2;
constexpr uint32_t kTrailSize = 0x29F;

class Random
{
public:
    explicit Random(uint32_t seed) : state_(seed) {}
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
    uint32_t state_;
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

    void same(int64_t ours, int64_t theirs, const char* field)
    {
        if (ours == theirs)
        {
            return;
        }

        if (calls_ != lastDifferent_)
        {
            lastDifferent_ = calls_;
            ++differences_;
        }

        if (first_.empty())
        {
            char buffer[256];

            std::snprintf(buffer, sizeof buffer, "call %llu, %s: ours %lld, the original's %lld",
                          static_cast<unsigned long long>(calls_), field, static_cast<long long>(ours),
                          static_cast<long long>(theirs));
            first_ = buffer;
        }
    }

    void check() const
    {
        MESSAGE(std::string(name_) << ": " << calls_ << " calls, " << reached_ << " that reached the case's part, "
                                   << skipped_ << " skipped (a fault in the original)");

        if (differences_ != 0)
        {
            MESSAGE(std::string(name_) << ": " << differences_ << " differ, the first: " << first_);
        }

        CHECK(calls_ > 0);
        CHECK(reached_ > 0);
        CHECK(skipped_ * 20 < calls_);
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

template <typename T>
void put(uint32_t place, const T& value)
{
    std::memcpy(reinterpret_cast<void*>(static_cast<uintptr_t>(place)), &value, sizeof(T));
}

template <typename T>
T get(uint32_t place)
{
    T value{};

    std::memcpy(&value, reinterpret_cast<const void*>(static_cast<uintptr_t>(place)), sizeof(T));

    return value;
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

// An object of the test's own: a target, a flying missile, the player's company. An aircraft, so that the gun's lead
// may read its turn's rates whenever its flags call it one.
class Mover final : public Aircraft
{
};

// What the original's routines called outside, and the memory they asked for.
struct Told
{
    static constexpr size_t kMade = 48;
    std::array<std::array<uint8_t, 0x2C0>, kMade> made{};
    std::array<uint32_t, kMade> madeSize{};
    size_t madeCount = 0;
    std::vector<Message> messages;
    std::vector<uint32_t> added;
    uint32_t deleted = 0;
    std::vector<std::pair<const SimObject*, uint32_t>>* known = nullptr;
    World* world = nullptr;
    bool outOfMemory = false;
};

Told& told()
{
    static Told* t = new Told;

    return *t;
}

void* madeBlock(uint32_t size)
{
    Told& t = told();

    if (t.madeCount == Told::kMade)
    {
        t.outOfMemory = true;
        return nullptr;
    }

    t.made[t.madeCount].fill(0);
    t.madeSize[t.madeCount] = size;

    return t.made[t.madeCount++].data();
}

void* __cdecl hookNew(uint32_t size)
{
    return madeBlock(size);
}

void __cdecl hookAddObject(const void* object)
{
    told().added.push_back(address(object));
}

int32_t __cdecl hookLineOfSight(const void*, const void*, void*)
{
    return 1;
}

uint32_t __cdecl hookFindObject(uint32_t id)
{
    Told& t = told();
    const SimObject* found = t.world->objects.find(static_cast<uint16_t>(id));

    for (const auto& [ours, theirs] : *t.known)
    {
        if (found != nullptr && ours == found)
        {
            return theirs;
        }
    }

    return 0;
}

void __cdecl hookQueueMessage(uint32_t from, uint32_t to, int32_t kind, uint32_t argument)
{
    told().messages.push_back({static_cast<uint16_t>(from), static_cast<uint16_t>(to), static_cast<int16_t>(kind),
                               static_cast<int16_t>(argument)});
}

// The test's objects' virtual routines: the deleting destructor (counted: a counted reference let its object go), the
// class id, what its radar guides.
void* __fastcall hookDeleting(void* self, void*, int32_t)
{
    ++told().deleted;
    return self;
}

uint32_t __fastcall plainClass(void*, void*)
{
    return kPlainClass;
}

uint32_t __fastcall launcherRadarClass(void*, void*)
{
    return kLauncherRadarClass;
}

uint32_t __fastcall searchTrackRadarClass(void*, void*)
{
    return kSearchTrackRadarClass;
}

uint32_t __fastcall radarTargetSelf(void* self, void*)
{
    return address(self);
}

struct Vtables
{
    std::array<const void*, 20> plain{};
    std::array<const void*, 20> launcherRadar{};
    std::array<const void*, 20> searchTrackRadar{};

    Vtables()
    {
        for (auto* table : {&plain, &launcherRadar, &searchTrackRadar})
        {
            (*table)[0] = reinterpret_cast<const void*>(&hookDeleting);
            (*table)[0x3C / 4] = reinterpret_cast<const void*>(&radarTargetSelf);
        }

        plain[1] = reinterpret_cast<const void*>(&plainClass);
        launcherRadar[1] = reinterpret_cast<const void*>(&launcherRadarClass);
        searchTrackRadar[1] = reinterpret_cast<const void*>(&searchTrackRadarClass);
    }
};

const Vtables& vtables()
{
    static const Vtables* v = new Vtables;

    return *v;
}

// The game's FSIM.LBB mapped once, its tables, the calls led here.
struct Original
{
    OriginalImage image;
    GameData game;
    std::string error;
    data::GroundUnitTables fileUnits; // the file's own types, now and then a scene's
    std::vector<uint8_t> guns;        // the weapon types a gun mount fires
    std::vector<uint8_t> missiles;    // a launcher's
    std::array<uint8_t, 0xA2> savedPlayer{};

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
        return get<uint32_t>(mapped(data::kWeaponTypesAddress + 4u * slot));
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
        const std::optional<data::GroundUnitTables> units = bytes ? data::readGroundUnitTables(*bytes) : std::nullopt;

        if (!trig || !tables || !weapons || !units)
        {
            o->error = path + ": the tables cannot be read";
            return o;
        }

        o->game.trig = *trig;
        o->game.tables = *tables;
        o->game.weapons = *weapons;
        o->fileUnits = *units;

        for (size_t i = 0; i < weapons->types.size(); ++i)
        {
            const data::WeaponType& type = weapons->types[i];

            if (!type.present)
            {
                continue;
            }

            if (type.category() == data::WeaponCategory::Gun)
            {
                o->guns.push_back(static_cast<uint8_t>(i));
            }

            if (type.category() == data::WeaponCategory::Missile)
            {
                o->missiles.push_back(static_cast<uint8_t>(i));
            }
        }

        if (o->guns.empty() || o->missiles.empty())
        {
            o->error = path + ": no gun or no missile among the weapon types";
            return o;
        }

        // Kinds of all sorts of flags, healths and sizes, the same on both sides: no program's start filled them.
        Random random(0x4B1D5u);

        for (uint32_t k = 0; k < data::kObjectKinds; ++k)
        {
            const uint16_t flags = static_cast<uint16_t>(random.next());
            const int16_t health = static_cast<int16_t>(random.next());
            const int16_t half = static_cast<int16_t>(random.next() % 1400);

            o->game.kinds[k].flags = flags;
            o->game.kinds[k].health = health;
            o->game.kinds[k].halfLength = half;
            put(o->mapped(kObjectKinds + k * kObjectKindSize + 0xA), flags);
            put(o->mapped(kObjectKinds + k * kObjectKindSize + 0xC), health);
            put(o->mapped(kKindHalfLength + 2 * k), half);
        }

        std::memcpy(o->savedPlayer.data(), o->image.bytesAt(kPlayer), o->savedPlayer.size());
        o->lead(kLineOfSight, reinterpret_cast<const void*>(&hookLineOfSight));
        o->lead(kFindObject, reinterpret_cast<const void*>(&hookFindObject));
        o->lead(kAddObject, reinterpret_cast<const void*>(&hookAddObject));
        o->lead(kSimObjectNew, reinterpret_cast<const void*>(&hookNew));
        o->lead(kObjectNew, reinterpret_cast<const void*>(&hookNew));
        o->lead(kOperatorNew, reinterpret_cast<const void*>(&hookNew));
        o->lead(kQueueMessage, reinterpret_cast<const void*>(&hookQueueMessage));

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

// A unit's axes: level by its heading, now and then tilted (a ship's).
Axes unitAxes(Random& r)
{
    Axes a{};

    a.axis[0] = {r.shortRange(-0x4000, 0x4000), 0, r.shortRange(-0x4000, 0x4000)};

    if (a.axis[0].x == 0 && a.axis[0].z == 0)
    {
        a.axis[0].x = 0x4000;
    }

    a.axis[1] = {0, 0x4000, 0};

    if (r.chance(15))
    {
        a.axis[0].y = r.shortRange(-0x800, 0x800);
        a.axis[1] = {r.shortRange(-0x800, 0x800), 0x3F00, r.shortRange(-0x800, 0x800)};
    }

    normalize(a.axis[0]);
    a.axis[2] = cross14(a.axis[0], a.axis[1]);
    normalize(a.axis[2]);
    a.axis[1] = cross14(a.axis[2], a.axis[0]);
    normalize(a.axis[1]);

    return a;
}

Axes anyAxes(Random& r)
{
    Axes a{};

    a.axis[0] = randomUnit(r);
    a.axis[1] = randomUnit(r);
    a.axis[2] = cross14(a.axis[0], a.axis[1]);

    if (a.axis[2].x == 0 && a.axis[2].y == 0 && a.axis[2].z == 0)
    {
        return unitAxes(r);
    }

    normalize(a.axis[2]);
    a.axis[1] = cross14(a.axis[2], a.axis[0]);
    normalize(a.axis[1]);

    return a;
}

Antenna randomAntenna(Random& r)
{
    Antenna a;

    a.bits = static_cast<uint16_t>(r.next());
    a.heading = static_cast<int16_t>(r.next());
    a.pitch = static_cast<int16_t>(r.next());
    a.clock = static_cast<int16_t>(r.next());

    return a;
}

// How the scene leans: what the routines under test should meet.
struct Leaning
{
    bool sam = false;
    int32_t channelsMost = 3; // a combat unit's
    int32_t mountsMost = 4;
    int32_t slotsUsed = 65; // the chance of a slot with a target
    bool near = false;      // the targets within a few km
};

// A scene in this code's world and the same in the original's layouts.
class Scene
{
public:
    static constexpr size_t kArena = 0x20000;
    static constexpr size_t kTypes = 4; // radar types of a scene: 0..3
    static constexpr size_t kMountTypes = 6;
    static constexpr size_t kEntries = 12; // mount entries of a scene
    static constexpr size_t kSiteType = 0; // the ground unit type of a SAM site

    explicit Scene(Original& o) : o_(o), world_(new World(o.game)), ground_(new GroundStore())
    {
        ground_->reset(nullptr, &o.game.kinds, 3);
        world_->groundStore = ground_.get();
        arena_.reset(new uint8_t[kArena]);
        told().world = world_.get();
        told().known = &known_;

        for (uint8_t side = 0; side < 5; ++side)
        {
            world_->contacts.forSide(*world_, side);
        }
    }

    ~Scene()
    {
        world_->objects.clear();
        std::memcpy(o_.image.bytesAt(kPlayer), o_.savedPlayer.data(), o_.savedPlayer.size());
        told().known = nullptr;
    }

    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    World& world()
    {
        return *world_;
    }

    // A new scene: nothing in the world, the tables, the clock, the version and the generator drawn.
    void begin(Random& r)
    {
        World& w = *world_;

        w.objects.clear();
        w.messages.clear();
        w.events.clear();

        if (madeAny_ || weapons_ == nullptr)
        {
            weapons_.reset(new WeaponStore());
            trails_.reset(new TrailStore());
            w.weaponStore = weapons_.get();
            w.trailStore = trails_.get();
            madeAny_ = false;
        }

        for (MountReload& reload : ground_->reloads)
        {
            reload.going = false;
        }

        for (size_t i = 0; i < channelsUsed_; ++i)
        {
            ground_->channels[i] = UnitChannel{};
        }

        for (size_t i = 0; i < mountsUsed_; ++i)
        {
            ground_->mounts[i] = UnitMount{};
        }

        channelsUsed_ = 0;
        mountsUsed_ = 0;
        units_.clear();
        movers_.clear();
        known_.clear();
        channelAt_.clear();
        mountAt_.clear();
        unitAt_.clear();
        arenaUsed_ = 0;
        std::memset(arena_.get(), 0xCD, kArena);
        version_ = static_cast<size_t>(r.range(0, 3));
        w.version = static_cast<data::MissionVersion>(version_);
        w.clock = r.chance(30) ? r.next() & ~0xFFu : (r.chance(40) ? r.next() & ~0xFu : r.next());
        w.random.seed(r.next());
        w.playerSide = static_cast<uint8_t>(r.range(0, 3));
        randomTables(r);

        // The original writes the later motor into its types at a flight's first making after FM12: here every scene
        // is a flight of its own.
        for (const uint8_t slot : o_.missiles)
        {
            const uint32_t motor = o_.mapped(data::kMotorTablesAddress) + o_.game.weapons.types[slot].motor;

            put(o_.weapon(slot) + static_cast<uint32_t>(offsetof(data::WeaponRecord, motor)), motor);
        }

        Told& t = told();

        t.madeCount = 0;
        t.messages.clear();
        t.added.clear();
        t.deleted = 0;
        t.outOfMemory = false;
    }

    // A target in the air (or on the ground), now and then the player.
    SimObject& mover(Random& r, const Vector3i& about, bool player = false, bool listed = true)
    {
        SimObject* object = nullptr;

        if (player)
        {
            object = &world_->player;
        }
        else
        {
            movers_.push_back(std::make_unique<Mover>());
            object = movers_.back().get();
        }

        SimObject& m = *object;

        m.side = static_cast<uint8_t>(r.range(0, 3));
        m.kind = static_cast<uint32_t>(r.range(1, static_cast<int32_t>(data::kObjectKinds) - 1));
        m.health = r.chance(90) ? r.range(1, 1000) : r.range(-5, 0);
        m.flags = kObjectMoving | kObjectSteps | 0x8u | 0x2u;

        for (uint32_t bit : {0x8u, 0x2u, static_cast<uint32_t>(kObjectMoving)})
        {
            m.flags = r.chance(8) ? m.flags & ~bit : m.flags;
        }

        m.flags |= r.chance(50) ? static_cast<uint32_t>(kObjectAircraft) : 0u;
        m.flags |= static_cast<uint32_t>(r.range(0, 0x7FF)) & ~0xAu & ~0x1u;
        m.ecm = r.chance(25) ? static_cast<uint8_t>(r.next()) : uint8_t{0};
        m.pose.axes = anyAxes(r);

        const int32_t reach = leaning_.near || r.chance(50) ? 200000 : 1300000;

        m.pose.position = {about.x + r.range(-reach, reach), r.chance(70) ? r.range(0, 0x40000) : r.range(-200, 34000),
                           about.z + r.range(-reach, reach)};
        m.poseFine = {toFine(m.pose.axes), positionToFine(m.pose.position)};
        m.drawn = m.pose;
        m.velocity = {r.shortRange(-700, 700), r.shortRange(-300, 300), r.shortRange(-700, 700)};
        m.speed = r.chance(10) ? r.range(-20, 20) : r.range(0, 3000);
        static_cast<Aircraft&>(m).rates = {r.shortRange(-0x400, 0x400), r.shortRange(-0x400, 0x400),
                                           r.shortRange(-0x400, 0x400)};

        if (listed)
        {
            world_->objects.add(m);
        }
        else
        {
            m.id = static_cast<uint16_t>(r.range(1, 0xFFF)); // (the player now and then out of the object list)
            m.flags |= kObjectAlive;
        }

        m.flags = r.chance(95) ? m.flags : m.flags & ~kObjectAlive;
        m.holds = 1;
        known_.push_back({&m, player ? o_.mapped(kPlayer) : alloc(0x100)});

        return m;
    }

    // A ground unit of a class, with its parts.
    GroundObject& unit(Random& r, GroundClass c, const Vector3i& at, uint8_t side)
    {
        units_.push_back(std::make_unique<GroundObject>());

        GroundObject& u = *units_.back();

        u.unitClass = c;
        u.side = side;
        u.kind = static_cast<uint32_t>(r.range(1, static_cast<int32_t>(data::kObjectKinds) - 1));
        u.health = r.chance(93) ? r.range(1, 500) : r.range(-3, 0);
        u.flags = static_cast<uint32_t>(r.range(0, 0x7FF)) | (r.chance(50) ? kObjectSteps : 0u);
        u.pose = {unitAxes(r), at};
        u.poseFine = {toFine(u.pose.axes), positionToFine(u.pose.position)};
        u.drawn = u.pose;
        u.heading = r.range(0, 0x3FFF);
        u.skill = r.range(0, 4);
        u.skillDelay = r.chance(80) ? u.skill << 5 : r.range(-10, 200);
        u.launchDelay = r.range(-2, 18);
        u.type = static_cast<uint8_t>(kSiteType);

        const bool sensor =
            c == GroundClass::Combat || c == GroundClass::SearchRadar || c == GroundClass::SearchTrackRadar;

        if (sensor)
        {
            u.sensor.type = scanType(r);
            u.sensor.countdown = r.chance(55) ? r.range(-2, 0) : r.range(1, 40);
            u.sensor.antenna = randomAntenna(r);
        }

        size_t channels = 0;
        size_t mounts = 0;

        switch (c)
        {
        case GroundClass::Combat:
            channels = static_cast<size_t>(r.range(1, leaning_.channelsMost));
            mounts = static_cast<size_t>(r.range(r.chance(10) ? 0 : 1, leaning_.mountsMost));
            break;

        case GroundClass::TrackRadar:
        case GroundClass::SearchTrackRadar:
            channels = 1;
            break;

        case GroundClass::LauncherRadar:
            channels = 1;
            mounts = 1;
            break;

        case GroundClass::Launcher:
            mounts = 1;
            break;

        default:
            break;
        }

        u.firstChannel = static_cast<uint16_t>(channelsUsed_);
        u.channelCount = static_cast<uint16_t>(channels);

        for (size_t i = 0; i < channels; ++i)
        {
            UnitChannel& channel = ground_->channels[channelsUsed_++];

            channel.type = static_cast<uint8_t>(r.range(0, static_cast<int32_t>(typesInUse_) - 1));
            channel.slots = o_.game.groundUnits.radarTypes[channel.type].targetSlots;
            channel.countdown = r.chance(50) ? r.range(-2, 1) : r.range(2, 0x21);
            channel.antenna = randomAntenna(r);
        }

        u.firstMount = static_cast<uint16_t>(mountsUsed_);
        u.mountCount = static_cast<uint16_t>(mounts);

        for (size_t i = 0; i < mounts; ++i)
        {
            UnitMount& mount = ground_->mounts[mountsUsed_++];

            // A launcher of a SAM site's: a missile's; a combat unit's: any.
            const bool samLauncher = c != GroundClass::Combat;
            size_t entry = 0;

            do
            {
                entry = static_cast<size_t>(r.range(0, static_cast<int32_t>(kEntries) - 1));
            } while (samLauncher && isGunEntry(entry));

            mount.mount = static_cast<uint16_t>(entry);

            const data::MountTypeData& type = mountTypeOf(entry);

            mount.rounds =
                r.chance(70) ? r.range(1, type.rounds > 1 ? type.rounds : 1) : (r.chance(50) ? 0 : r.range(-20, 40));
            mount.countdown = r.chance(50) ? r.range(-3, -1) : r.range(0, 0x18);
            mount.wait = r.range(0, 0x40);
            mount.burst = r.chance(70) ? r.range(0, 15) : 0;
            mount.distance = r.range(0, 3200000);
            mount.antenna = randomAntenna(r);
        }

        world_->objects.add(u);
        u.flags = r.chance(92) ? u.flags : u.flags & ~kObjectAlive;
        u.holds = 1;
        known_.push_back({&u, alloc(c == GroundClass::SamSite ? 0x130 : 0x1D0)});

        return u;
    }

    // A slot's random state: its target, now and then the player's or none.
    void randomSlot(Random& r, ChannelTarget& slot, const GroundObject& owner, int32_t mounts)
    {
        if (!r.chance(static_cast<uint32_t>(leaning_.slotsUsed)))
        {
            return;
        }

        slot.target.set(anyTarget(r));
        slot.tracked = r.chance(85);
        slot.seen = r.range(-0x40, 0x100);

        if (r.chance(30))
        {
            slot.shot.set(anyTarget(r));
        }

        slot.phase = static_cast<Phase>(r.range(0, 3));
        slot.timer = r.chance(15) ? r.range(-3, -1) : r.range(0, 0xA4);
        slot.mount = mounts > 0 && (slot.phase != Phase::Choose || r.chance(30)) ? r.range(0, mounts - 1) : -1;
        slot.mountOwner = r.chance(80) ? owner.id : static_cast<uint16_t>(r.chance(50) ? 0 : r.range(1, 0xFFF));
        slot.mountOwner = slot.mount < 0 && r.chance(60) ? uint16_t{0} : slot.mountOwner;
    }

    SimObject* anyTarget(Random& r)
    {
        std::vector<SimObject*> all;

        for (const auto& [object, theirs] : known_)
        {
            if (object->groundObject() == nullptr)
            {
                all.push_back(const_cast<SimObject*>(object));
            }
        }

        if (all.empty())
        {
            return nullptr;
        }

        return all[static_cast<size_t>(r.range(0, static_cast<int32_t>(all.size()) - 1))];
    }

    // A combat unit with targets around it, the player among them now and then; every slot and mount in a random state.
    GroundObject& combatScene(Random& r, const Leaning& leaning)
    {
        leaning_ = leaning;

        const Vector3i at{r.range(-3000000, 3000000), r.range(-50, 3000), r.range(-3000000, 3000000)};
        GroundObject& u = unit(r, GroundClass::Combat, at, static_cast<uint8_t>(r.range(0, 3)));
        const int32_t targets = r.range(0, 7);

        for (int32_t i = 0; i < targets; ++i)
        {
            mover(r, at);
        }

        mover(r, at, true, r.chance(50));

        for (size_t i = 0; i < u.channelCount; ++i)
        {
            for (ChannelTarget& slot : world_->unitChannel(u.firstChannel + i).targets)
            {
                if (&slot - world_->unitChannel(u.firstChannel + i).targets.data() <
                    world_->unitChannel(u.firstChannel + i).slots)
                {
                    randomSlot(r, slot, u, u.mountCount);
                }
            }
        }

        consistentMounts(r, u);

        return u;
    }

    // As the game leaves them: a mount serves one slot at most, a slot that fires has its mount, on its target (the
    // original reads through a mount without one), others now and then have their targets of their own.
    void consistentMounts(Random& r, GroundObject& u)
    {
        for (size_t m = 0; m < u.mountCount; ++m)
        {
            UnitMount& mount = world_->unitMount(u.firstMount + m);

            if (r.chance(30))
            {
                mount.target.set(anyTarget(r));
            }
        }

        std::array<bool, 16> taken{};

        for (size_t i = 0; i < u.channelCount; ++i)
        {
            for (ChannelTarget& slot : world_->unitChannel(u.firstChannel + i).targets)
            {
                if (!slot.used())
                {
                    continue;
                }

                if (slot.mount >= 0)
                {
                    const size_t m = static_cast<size_t>(slot.mount);

                    slot.mount = taken[m] ? -1 : slot.mount;
                    taken[m] = true;
                }

                if (slot.phase == Phase::Fire && slot.mount < 0)
                {
                    slot.phase = Phase::Wait;
                }

                if (slot.mount >= 0 && slot.phase != Phase::Choose && (slot.phase == Phase::Fire || r.chance(95)))
                {
                    world_->unitMount(u.firstMount + static_cast<size_t>(slot.mount)).target.set(slot.target.get());
                }
            }
        }
    }

    // A SAM site: its radars (a track radar, a launcher radar, a search and track radar), its launchers, its search
    // radar or its side's contacts; every slot and launcher in a random state.
    GroundObject& samScene(Random& r, const Leaning& leaning = Leaning{})
    {
        leaning_ = leaning;
        leaning_.sam = true;

        const Vector3i at{r.range(-3000000, 3000000), r.range(-50, 3000), r.range(-3000000, 3000000)};
        const uint8_t side = static_cast<uint8_t>(r.range(0, 3));
        const auto near = [&]
        { return Vector3i{at.x + r.range(-40000, 40000), at.y + r.range(-300, 300), at.z + r.range(-40000, 40000)}; };
        GroundObject& site = unit(r, GroundClass::SamSite, at, side);

        site.linked = true;

        const int32_t targets = r.range(0, 7);

        for (int32_t i = 0; i < targets; ++i)
        {
            mover(r, at);
        }

        mover(r, at, true, r.chance(50));
        site.radarCount = r.range(1, 5);

        for (int32_t i = 0; i < site.radarCount; ++i)
        {
            if (r.chance(8))
            {
                continue;
            }

            const int32_t pick = r.range(0, 9);
            const GroundClass c = pick < 6 ? GroundClass::TrackRadar
                                           : (pick < 9 ? GroundClass::LauncherRadar : GroundClass::SearchTrackRadar);

            site.radars[static_cast<size_t>(i)] = &unit(r, c, near(), side);
        }

        site.launcherCount = r.chance(4) ? 0 : r.range(1, 11);

        for (int32_t i = 0; i < site.launcherCount; ++i)
        {
            if (r.chance(8))
            {
                continue;
            }

            GroundObject* launcher = nullptr;

            for (int32_t n = 0; n < site.radarCount && launcher == nullptr; ++n)
            {
                GroundObject* radar = site.radars[static_cast<size_t>(n)];

                // (Each unit once, as the link finds it.)
                const bool listed =
                    std::find(site.launchers.begin(), site.launchers.end(), radar) != site.launchers.end();

                if (radar != nullptr && radar->unitClass == GroundClass::LauncherRadar && !listed && r.chance(30))
                {
                    launcher = radar;
                }
            }

            site.launchers[static_cast<size_t>(i)] =
                launcher != nullptr ? launcher : &unit(r, GroundClass::Launcher, near(), side);
        }

        if (r.chance(60))
        {
            GroundObject* search = nullptr;

            for (int32_t n = 0; n < site.radarCount && search == nullptr; ++n)
            {
                GroundObject* radar = site.radars[static_cast<size_t>(n)];

                search = radar != nullptr && radar->unitClass == GroundClass::SearchTrackRadar ? radar : nullptr;
            }

            site.searchRadar =
                search != nullptr && r.chance(70) ? search : &unit(r, GroundClass::SearchRadar, near(), side);
        }

        // The side's contacts.
        SideContacts& table = world_->contacts.forSide(*world_, side);

        world_->events.clear();
        table.made = true; // (the original reads a side's table without asking whether it has one)
        table.entries = {};
        table.count = 0;

        for (SideContact& entry : table.entries)
        {
            if (!r.chance(25))
            {
                continue;
            }

            const SimObject* object = r.chance(85) ? anyTarget(r) : nullptr;

            entry.id = object != nullptr ? object->id : static_cast<uint16_t>(r.range(1, 0xFFF));
            entry.position = object != nullptr && r.chance(70)
                                 ? object->pose.position
                                 : Vector3i{at.x + r.range(-1300000, 1300000), r.range(0, 0x40000),
                                            at.z + r.range(-1300000, 1300000)};
            entry.seen = r.next();
            ++table.count;
        }

        // The slots of the radars' channels (a launcher serves one at most), the launchers' targets.
        std::array<bool, 12> launcherTaken{};

        for (int32_t i = 0; i < site.radarCount; ++i)
        {
            const GroundObject* radar = site.radars[static_cast<size_t>(i)];

            if (radar == nullptr)
            {
                continue;
            }

            UnitChannel& channel = world_->unitChannel(radar->firstChannel);

            for (int32_t n = 0; n < channel.slots; ++n)
            {
                ChannelTarget& slot = channel.targets[static_cast<size_t>(n)];

                randomSlot(r, slot, site, site.launcherCount);

                if (slot.used() && slot.mount >= 0)
                {
                    const size_t m = static_cast<size_t>(slot.mount);

                    slot.mount = launcherTaken[m] ? -1 : slot.mount;
                    launcherTaken[m] = true;
                }

                if (slot.used() && slot.mount < 0 && (slot.phase == Phase::Fire || slot.phase == Phase::Flying))
                {
                    slot.phase = Phase::Wait;
                }

                // (The scan frees a slot whose time ran out through its launcher without asking whether the site still
                // has it: the original's fault. Such a slot has its launcher here.)
                if (slot.used() && slot.mount >= 0 && slot.timer < 0 &&
                    site.launchers[static_cast<size_t>(slot.mount)] == nullptr)
                {
                    slot.mount = -1;
                }

                // A slot that fires or waits on its launch has its launcher (the original reads through none).
                if (slot.used() && slot.mount >= 0 && (slot.phase == Phase::Fire || slot.phase == Phase::Flying) &&
                    site.launchers[static_cast<size_t>(slot.mount)] == nullptr)
                {
                    slot.phase = r.chance(50) ? Phase::Choose : Phase::Wait;
                }

                if (slot.used() && slot.mount >= 0 && slot.phase != Phase::Choose &&
                    (slot.phase == Phase::Fire || r.chance(95)) &&
                    site.launchers[static_cast<size_t>(slot.mount)] != nullptr)
                {
                    UnitMount& mount = world_->unitMount(site.launchers[static_cast<size_t>(slot.mount)]->firstMount);

                    mount.target.set(slot.target.get());
                }
            }
        }

        // A launcher a slot fires with or waits on is mostly still there: once let go by another slot's choice the
        // original reads through none.
        for (int32_t i = 0; i < site.radarCount; ++i)
        {
            const GroundObject* radar = site.radars[static_cast<size_t>(i)];

            for (int32_t n = 0; radar != nullptr && n < world_->unitChannel(radar->firstChannel).slots; ++n)
            {
                const ChannelTarget& slot = world_->unitChannel(radar->firstChannel).targets[static_cast<size_t>(n)];

                if (slot.used() && slot.mount >= 0 && (slot.phase == Phase::Fire || slot.phase == Phase::Flying) &&
                    r.chance(97))
                {
                    site.launchers[static_cast<size_t>(slot.mount)]->flags |= kObjectAlive;
                }
            }
        }

        for (int32_t i = 0; i < site.launcherCount; ++i)
        {
            const GroundObject* launcher = site.launchers[static_cast<size_t>(i)];

            if (launcher != nullptr && r.chance(15))
            {
                world_->unitMount(launcher->firstMount).target.set(anyTarget(r));
            }
        }

        return site;
    }

    // The original's memory written from this code's: the tables, the objects, the units, their channels, slots and
    // mounts, the object list, the side's contacts, the globals.
    void publish()
    {
        World& w = *world_;

        avoidDivisionFault();
        put(o_.mapped(kClock), w.clock);
        put(o_.mapped(kFormatVersion), kVersions[version_]);
        put(o_.mapped(kRandomSeed), w.random.state());
        put(o_.mapped(kEvents), uint32_t{0});

        // The parts' places first: the objects point at each other.
        for (const auto& [object, theirs] : known_)
        {
            if (const GroundObject* u = object->groundObject(); u != nullptr)
            {
                const uint32_t channels = u->unitClass == GroundClass::Combat ? alloc(at::kChannelSize * 3u) : 0;
                const uint32_t mounts = u->unitClass == GroundClass::Combat ? alloc(at::kMountSize * 4u) : 0;

                for (size_t i = 0; i < u->channelCount; ++i)
                {
                    channelAt_.push_back(
                        {u->firstChannel + i, channels != 0 ? channels + at::kChannelSize * i : theirs + at::kOwnPart});
                }

                for (size_t i = 0; i < u->mountCount; ++i)
                {
                    const uint32_t own = u->unitClass == GroundClass::LauncherRadar ? at::kSecondPart : at::kOwnPart;

                    mountAt_.push_back({u->firstMount + i, mounts != 0 ? mounts + at::kMountSize * i : theirs + own});
                }

                unitAt_.push_back({u, channels, mounts});
            }
        }

        for (const auto& [object, theirs] : known_)
        {
            putObject(*object, theirs);
        }

        for (const UnitPlaces& places : unitAt_)
        {
            putUnit(*places.unit, theirsOf(places.unit), places);
        }

        // The object list as this code's: its first object, each one's next.
        uint32_t last = o_.mapped(kObjectList);

        put(last, uint32_t{0});

        for (const SimObject* object = w.objects.first(); object != nullptr; object = object->next())
        {
            const uint32_t theirs = theirsOf(object);

            put(last == o_.mapped(kObjectList) ? last : last + at::kNext, theirs);
            put(theirs + at::kNext, uint32_t{0});
            last = theirs;
        }

        // The sides' contacts.
        for (uint8_t side = 0; side < 8; ++side)
        {
            const SideContacts* table = w.contacts.peek(side);
            uint32_t theirs = 0;

            if (table != nullptr)
            {
                theirs = alloc(5 + SideContacts::kEntries * 0x16);
                put(theirs + 1, table->count);

                for (size_t i = 0; i < SideContacts::kEntries; ++i)
                {
                    const SideContact& entry = table->entries[i];
                    const uint32_t place = theirs + 5 + static_cast<uint32_t>(i) * 0x16;

                    put(place, entry.id);
                    put(place + 2, entry.seen);
                    put(place + 6, entry.position);
                    put(place + 0x12, entry.marks);
                    put(place + 0x14, entry.heading);
                }
            }

            put(o_.mapped(kSideContacts) + 4u * side, theirs);
        }

        // The references the original counts and this code does not: a site's to its radars and launchers.
        for (const UnitPlaces& places : unitAt_)
        {
            if (places.unit->unitClass == GroundClass::SamSite)
            {
                for (const auto& [object, theirs] : known_)
                {
                    put(theirs + at::kHolds, get<int32_t>(theirs + at::kHolds) + siteHolds(*places.unit, object));
                }
            }
        }

        w.messages.clear();
    }

    // A launch's time of flight divides by the weapon's mean speed less the target's closing speed: where that is 0 the
    // original's division faults inside its own frame of exceptions, which the system refuses to unwind in a mapped
    // image (SafeSEH), and the process ends. Such a target is moved by a unit of speed.
    void avoidDivisionFault()
    {
        for (bool again = true; again;)
        {
            again = false;

            for (const auto& [object, theirs] : known_)
            {
                const GroundObject* u = object->groundObject();

                for (size_t i = 0; u != nullptr && i < u->mountCount; ++i)
                {
                    const UnitMount& mount = world_->unitMount(u->firstMount + i);
                    SimObject* target = mount.target.get();

                    if (target == nullptr || isGunEntry(mount.mount))
                    {
                        continue;
                    }

                    Vector3s line{};

                    directionTo(line, target->pose.position, u->pose.position);

                    const int32_t closing = dot14(target->velocity, line);
                    const data::WeaponType& weapon = o_.game.weapons.types[mountTypeOf(mount.mount).weaponType];

                    if (int32_t{weapon.meanSpeed()} - closing == 0)
                    {
                        target->velocity.x = static_cast<int16_t>(target->velocity.x + 1);
                        again = true;
                    }
                }
            }
        }
    }

    uint32_t theirsOf(const SimObject* object) const
    {
        if (object == nullptr)
        {
            return 0;
        }

        for (const auto& [ours, theirs] : known_)
        {
            if (ours == object)
            {
                return theirs;
            }
        }

        for (const auto& [ours, theirs] : made_)
        {
            if (ours == object)
            {
                return theirs;
            }
        }

        return 0xFFFFFFFFu; // (none of the scene's: a difference)
    }

    uint32_t channelAt(size_t index) const
    {
        for (const auto& [i, theirs] : channelAt_)
        {
            if (i == index)
            {
                return theirs;
            }
        }

        return 0;
    }

    uint32_t mountAt(size_t index) const
    {
        for (const auto& [i, theirs] : mountAt_)
        {
            if (i == index)
            {
                return theirs;
            }
        }

        return 0;
    }

    uint32_t combatLaunchDelay(const GroundObject& u) const
    {
        return theirsOf(&u) + at::kCombatLaunchDelay;
    }

    // After the call: the objects made on both sides paired, then everything compared.
    void compareAll(Comparison& c)
    {
        World& w = *world_;

        pairMade(c);

        for (const UnitPlaces& places : unitAt_)
        {
            compareUnit(*places.unit, theirsOf(places.unit), c);
        }

        for (const auto& [index, theirs] : channelAt_)
        {
            compareChannel(w.unitChannel(index), theirs, c);
        }

        for (const auto& [index, theirs] : mountAt_)
        {
            compareMount(w.unitMount(index), theirs, c);
        }

        compareHolds(c);
        compareMessages(c);
        compareEvents(c);
        c.same(w.random.state(), get<uint32_t>(o_.mapped(kRandomSeed)), "the generator");
        c.same(0, told().deleted, "objects let go by the original");
        c.same(0, told().outOfMemory ? 1 : 0, "the test's memory for the original's objects");
    }

    void compareChannel(const UnitChannel& ours, uint32_t theirs, Comparison& c) const
    {
        c.same(ours.countdown, get<int32_t>(theirs + at::kChannelCountdown), "a channel's countdown");
        compareAntenna(ours.antenna, theirs + at::kChannelAntenna, "a channel's antenna", c);
        c.same(ours.slots, get<int32_t>(theirs + at::kChannelSlots), "a channel's places");
        c.same(radarAt_[ours.type], get<uint32_t>(theirs + at::kChannelType), "a channel's type");

        for (int32_t i = 0; i < ours.slots && i < 6; ++i)
        {
            compareSlot(ours.targets[static_cast<size_t>(i)], theirs + at::kChannelSlot + at::kSlotSize * i, c);
        }
    }

    void compareSlot(const ChannelTarget& ours, uint32_t theirs, Comparison& c) const
    {
        c.same(ours.seen, get<int32_t>(theirs + at::kSlotSeen), "a slot's time seen");
        c.same(ours.tracked ? 1 : 0, get<int32_t>(theirs + at::kSlotTracked), "a slot tracked");
        c.same(theirsOf(ours.target.get()), get<uint32_t>(theirs + at::kSlotTarget), "a slot's target");
        c.same(theirsOf(ours.shot.get()), get<uint32_t>(theirs + at::kSlotShot), "a slot's shot");
        c.same(ours.mount, get<int32_t>(theirs + at::kSlotMount), "a slot's mount");
        c.same(static_cast<int16_t>(ours.mountOwner), get<int16_t>(theirs + at::kSlotMountOwner), "a slot's owner");
        c.same(static_cast<int32_t>(ours.phase), get<int32_t>(theirs + at::kSlotPhase), "a slot's phase");
        c.same(ours.timer, get<int32_t>(theirs + at::kSlotTimer), "a slot's timer");
    }

    void compareMount(const UnitMount& ours, uint32_t theirs, Comparison& c) const
    {
        c.same(theirsOf(ours.target.get()), get<uint32_t>(theirs + at::kMountTarget), "a mount's target");
        compareAntenna(ours.antenna, theirs + at::kMountAntenna, "a mount's antenna", c);
        c.same(ours.rounds, get<int32_t>(theirs + at::kMountRounds), "a mount's rounds");
        c.same(ours.burst, get<int32_t>(theirs + at::kMountBurst), "a mount's burst");
        c.same(ours.countdown, get<int32_t>(theirs + at::kMountCountdown), "a mount's countdown");
        c.same(ours.distance, get<int32_t>(theirs + at::kMountDistance), "a mount's distance");
        c.same(entryAt_[ours.mount], get<uint32_t>(theirs + at::kMountEntry), "a mount's entry");
        c.same(ours.wait, get<int32_t>(theirs + at::kMountWait), "a mount's wait");
    }

    void compareAntenna(const Antenna& ours, uint32_t theirs, const char* what, Comparison& c) const
    {
        c.same(ours.bits, get<uint16_t>(theirs), what);
        c.same(ours.heading, get<int16_t>(theirs + 2), what);
        c.same(ours.pitch, get<int16_t>(theirs + 4), what);
        c.same(ours.clock, get<int16_t>(theirs + 6), what);
    }

    void compareUnit(const GroundObject& u, uint32_t theirs, Comparison& c) const
    {
        c.same(u.health, get<int32_t>(theirs + at::kHealth), "a unit's health");
        c.same(u.flags, get<uint32_t>(theirs + at::kFlags), "a unit's flags");
        c.same(u.skill, get<int32_t>(theirs + at::kSkill), "a unit's skill");
        c.same(u.skillDelay, get<int32_t>(theirs + at::kSkillDelay), "a unit's skill's delay");

        uint32_t sensor = 0;

        switch (u.unitClass)
        {
        case GroundClass::Combat:
            sensor = theirs + at::kOwnPart;
            c.same(u.launchDelay, get<int32_t>(theirs + at::kCombatLaunchDelay), "a unit's launch delay");
            c.same(u.mountCount, get<int32_t>(theirs + at::kMountCount), "a unit's mounts");
            c.same(u.channelCount, get<int32_t>(theirs + at::kChannelCount), "a unit's channels");
            break;

        case GroundClass::SearchRadar:
            sensor = theirs + at::kOwnPart;
            break;

        case GroundClass::SearchTrackRadar:
            sensor = theirs + at::kSecondPart;
            break;

        case GroundClass::SamSite:
            c.same(u.linked ? 1 : 0, get<int32_t>(theirs + at::kLinked), "a site linked");
            c.same(u.launcherCount, get<int32_t>(theirs + at::kLauncherCount), "a site's launchers");
            c.same(u.radarCount, get<int32_t>(theirs + at::kRadarCount), "a site's radars");
            c.same(u.launchDelay, get<int32_t>(theirs + at::kSiteLaunchDelay), "a site's launch delay");
            c.same(theirsOf(u.searchRadar), get<uint32_t>(theirs + at::kSearchRadar), "a site's search radar");

            for (size_t i = 0; i < 5; ++i)
            {
                c.same(theirsOf(u.radars[i]), get<uint32_t>(theirs + at::kRadars + 4 * static_cast<uint32_t>(i)),
                       "a site's radar");
            }

            for (size_t i = 0; i < 11; ++i)
            {
                c.same(theirsOf(u.launchers[i]), get<uint32_t>(theirs + at::kLaunchers + 4 * static_cast<uint32_t>(i)),
                       "a site's launcher");
            }

            break;

        default:
            break;
        }

        if (sensor != 0)
        {
            c.same(u.sensor.countdown, get<int32_t>(sensor + at::kSensorCountdown), "a sensor's countdown");
            compareAntenna(u.sensor.antenna, sensor + at::kSensorAntenna, "a sensor's antenna", c);
        }
    }

    // The counted references: the original's, less a site's to its radars and launchers and the trails' to what they
    // follow (this code counts neither).
    void compareHolds(Comparison& c) const
    {
        for (const auto& [object, theirs] : known_)
        {
            int32_t site = 0;

            for (const UnitPlaces& places : unitAt_)
            {
                if (places.unit->unitClass == GroundClass::SamSite)
                {
                    site += siteHoldsTheirs(theirsOf(places.unit), theirs);
                }
            }

            c.same(object->holds, get<int32_t>(theirs + at::kHolds) - site, "an object's counted references");
        }

        for (const auto& [object, theirs] : made_)
        {
            int32_t trails = 0;

            for (const auto& [other, place] : made_)
            {
                trails += other->trail() != nullptr && get<uint32_t>(place + at::kTrailObject) == theirs ? 1 : 0;
            }

            // (The original's object made counts the object list's reference from the start; the adding, led here,
            // is this code's, which does not count it.)
            c.same(object->holds, get<int32_t>(theirs + at::kHolds) - 1 - trails, "a made object's counted references");
        }
    }

    void compareMessages(Comparison& c) const
    {
        std::vector<Message> ours;

        while (!world_->messages.empty())
        {
            ours.push_back(world_->messages.take());
        }

        std::reverse(ours.begin(), ours.end());

        const std::vector<Message>& theirs = told().messages;

        c.same(static_cast<int64_t>(ours.size()), static_cast<int64_t>(theirs.size()), "the messages sent");

        for (size_t i = 0; i < ours.size() && i < theirs.size(); ++i)
        {
            c.same(ours[i].from, theirs[i].from, "a message's sender");
            c.same(ours[i].to, theirs[i].to, "a message's object");
            c.same(ours[i].kind, theirs[i].kind, "a message's kind");
            c.same(ours[i].arg, theirs[i].arg, "a message's argument");
        }
    }

    void compareEvents(Comparison& c) const
    {
        const Event* ours = world_->events.first();
        uint32_t theirs = get<uint32_t>(o_.mapped(kEvents));

        while (ours != nullptr || theirs != 0)
        {
            c.same(ours != nullptr ? 1 : 0, theirs != 0 ? 1 : 0, "an event scheduled");

            if (ours == nullptr || theirs == 0)
            {
                return;
            }

            c.same(ours->due(), get<uint32_t>(theirs + at::kEventDue), "an event's time");
            c.same(o_.mapped(kMountReloadClass), get<uint32_t>(theirs), "an event's class");

            if (ours->type() == EventType::MountReload)
            {
                const auto* reload = static_cast<const MountReload*>(ours);

                c.same(static_cast<int16_t>(reload->unit), get<int16_t>(theirs + at::kReloadUnit), "a reload's unit");
                c.same(mountAt(reload->mount), get<uint32_t>(theirs + at::kReloadMount), "a reload's mount");
            }

            ours = EventList::next(*ours);
            theirs = get<uint32_t>(theirs + at::kEventNext);
        }
    }

    // The objects made: this code's (in neither list before, by their ids) and the original's (as added), one by one.
    void pairMade(Comparison& c)
    {
        made_.clear();

        std::vector<SimObject*> ours;

        for (SimObject* head : {world_->objects.first(), world_->objects.firstStill()})
        {
            for (SimObject* object = head; object != nullptr; object = object->next())
            {
                bool known = false;

                for (const auto& [k, theirs] : known_)
                {
                    known = known || k == object;
                }

                if (!known)
                {
                    ours.push_back(object);
                }
            }
        }

        std::sort(ours.begin(), ours.end(), [](const SimObject* a, const SimObject* b) { return a->id < b->id; });

        const std::vector<uint32_t>& theirs = told().added;

        c.same(static_cast<int64_t>(ours.size()), static_cast<int64_t>(theirs.size()), "the objects made");
        madeAny_ = madeAny_ || !ours.empty();

        for (size_t i = 0; i < ours.size() && i < theirs.size(); ++i)
        {
            made_.push_back({ours[i], theirs[i]});
        }

        for (const auto& [object, place] : made_)
        {
            compareMade(*object, place, c);
        }
    }

    void compareMade(const SimObject& ours, uint32_t theirs, Comparison& c) const
    {
        uint32_t size = 0;

        for (size_t i = 0; i < told().madeCount; ++i)
        {
            size = address(told().made[i].data()) == theirs ? told().madeSize[i] : size;
        }

        const Weapon* weapon = ours.weapon();
        const GuidedBody* guided = weapon != nullptr ? weapon->guidedBody() : nullptr;
        const Shell* shell = weapon != nullptr ? weapon->shell() : nullptr;
        const Trail* trail = ours.trail();

        c.same(guided != nullptr ? kGuidedSize : (shell != nullptr ? kShellSize : (trail != nullptr ? kTrailSize : 0)),
               size, "a made object's class");

        // The object's own fields (its id and its alive flag are the adding's).
        c.same(ours.side, get<uint8_t>(theirs + at::kSide), "a made object's side");
        compareVector(ours.pose.position, theirs + at::kPose + 0x12, "a made object's position", c);

        for (uint32_t a = 0; a < 3; ++a)
        {
            compareVector(ours.pose.axes.axis[a], theirs + at::kPose + 6 * a, "a made object's axis", c);
            compareVector(ours.poseFine.axes.axis[a], theirs + at::kPoseFine + 12 * a, "a made object's fine axis", c);
        }

        compareVector(ours.poseFine.position, theirs + at::kPoseFine + 0x24, "a made object's fine position", c);
        c.same(ours.kind, get<uint32_t>(theirs + at::kKind), "a made object's kind");
        c.same(ours.health, get<int32_t>(theirs + at::kHealth), "a made object's health");
        c.same(ours.flags & ~kObjectAlive, get<uint32_t>(theirs + at::kFlags) & ~kObjectAlive, "a made object's flags");
        c.same(ours.speed, get<int32_t>(theirs + at::kSpeed), "a made object's speed");
        compareVector(ours.velocity, theirs + at::kVelocity, "a made object's velocity", c);

        if (guided != nullptr)
        {
            c.same(guided->age, get<int32_t>(theirs + at::kGuidedAge), "a guided body's age");
            c.same(guided->terrainIn, get<int32_t>(theirs + at::kGuidedTerrainIn), "a guided body's terrain look");
            c.same(guided->state, get<uint16_t>(theirs + at::kGuidedState), "a guided body's state");
            c.same(theirsOf(guided->target.get()), get<uint32_t>(theirs + at::kGuidedTarget), "a guided body's target");
            c.same(theirsOf(guided->owner.get()), get<uint32_t>(theirs + at::kGuidedOwner), "a guided body's guide");
            c.same(o_.weapon(guided->weaponType), get<uint32_t>(theirs + at::kGuidedWeapon), "a guided body's weapon");
            c.same(o_.mapped(data::kMotorTablesAddress) + static_cast<uint32_t>(guided->motor),
                   get<uint32_t>(theirs + at::kGuidedMotor), "a guided body's motor");
            c.same(guided->shooterId, get<uint16_t>(theirs + at::kGuidedShooter), "a guided body's shooter");
            compareCollision(guided->collision, theirs + at::kGuidedCollision, c);
        }

        if (shell != nullptr)
        {
            c.same(shell->lifetime, get<int32_t>(theirs + at::kShellLifetime), "a shell's life");
            compareVector(shell->velocityFine, theirs + at::kShellVelocityFine, "a shell's fine velocity", c);
            c.same(o_.weapon(shell->weaponType), get<uint32_t>(theirs + at::kShellWeapon), "a shell's weapon");
            c.same(shell->shooterId, get<uint16_t>(theirs + at::kShellShooter), "a shell's shooter");
            compareCollision(shell->collision, theirs + at::kShellCollision, c);
        }

        if (trail != nullptr)
        {
            c.same(trail->kindFlags, get<uint8_t>(theirs + at::kTrailFlags), "a trail's flags");
            c.same(trail->widthShift, get<uint8_t>(theirs + at::kTrailWidthShift), "a trail's width's shift");
            c.same(trail->colour, get<uint8_t>(theirs + at::kTrailColour), "a trail's colour");
            c.same(trail->width, get<int32_t>(theirs + at::kTrailWidth), "a trail's width");
            c.same(theirsOf(trail->followed), get<uint32_t>(theirs + at::kTrailObject), "a trail's object");
        }
    }

    void compareCollision(const Collision& ours, uint32_t theirs, Comparison& c) const
    {
        c.same(ours.countdown, get<int16_t>(theirs), "a collision's countdown");
        c.same(ours.flags, get<uint8_t>(theirs + 2), "a collision's flags");
        c.same(ours.groundIn, get<uint8_t>(theirs + 3), "a collision's ground look");
        c.same(ours.cellObjectsIn, get<uint8_t>(theirs + 4), "a collision's cells' look");
        c.same(ours.objectsIn, get<uint8_t>(theirs + 5), "a collision's objects' look");
    }

    static void compareVector(const Vector3s& v, uint32_t place, const char* what, Comparison& c)
    {
        c.same(v.x, get<int16_t>(place), what);
        c.same(v.y, get<int16_t>(place + 2), what);
        c.same(v.z, get<int16_t>(place + 4), what);
    }

    static void compareVector(const Vector3i& v, uint32_t place, const char* what, Comparison& c)
    {
        c.same(v.x, get<int32_t>(place), what);
        c.same(v.y, get<int32_t>(place + 4), what);
        c.same(v.z, get<int32_t>(place + 8), what);
    }

    uint32_t alloc(size_t size)
    {
        arenaUsed_ = (arenaUsed_ + 15) & ~size_t{15};
        REQUIRE(arenaUsed_ + size <= kArena);

        const uint32_t place = address(arena_.get() + arenaUsed_);

        std::memset(arena_.get() + arenaUsed_, 0, size);
        arenaUsed_ += size;

        return place;
    }

    Original& original()
    {
        return o_;
    }

private:
    struct UnitPlaces
    {
        const GroundObject* unit = nullptr;
        uint32_t channels = 0; // a combat unit's lists (0: its parts are in its own block)
        uint32_t mounts = 0;
    };

    const data::MountTypeData& mountTypeOf(size_t entry) const
    {
        return o_.game.groundUnits.mountTypes[o_.game.groundUnits.mounts[entry].mountType];
    }

    bool isGunEntry(size_t entry) const
    {
        return (mountTypeOf(entry).reach & data::kMountGun) != 0;
    }

    // A sensor's type: one of the scene's (no early-warning radar: its reports are the side's contacts', elsewhere).
    uint8_t scanType(Random& r) const
    {
        return static_cast<uint8_t>(r.range(0, static_cast<int32_t>(typesInUse_) - 1));
    }

    // The scene's tables, the file's own now and then, in both layouts.
    void randomTables(Random& r)
    {
        data::GroundUnitTables& t = o_.game.groundUnits;
        const data::GroundUnitTables& file = o_.fileUnits;

        typesInUse_ = static_cast<size_t>(r.range(1, static_cast<int32_t>(kTypes)));

        for (size_t i = 0; i < kTypes; ++i)
        {
            data::RadarTypeData& radar = t.radarTypes[i];
            const data::RadarTypeData& real =
                file.radarTypes[static_cast<size_t>(r.range(0, static_cast<int32_t>(data::kRadarTypes) - 1))];
            const bool fileOwn = r.chance(40) && (real.flags & (data::kRadarEmits | 0x20)) != 0 &&
                                 (real.flags & data::kRadarEarlyWarning) == 0 && real.targetSlots > 0;

            if (fileOwn)
            {
                radar = real;
            }
            else
            {
                radar.flags = static_cast<uint16_t>((r.chance(75) ? data::kRadarEmits : 0x20) | (r.next() & 0xF) |
                                                    (r.chance(10) ? 0x200 : 0));
                radar.targetSlots = r.range(1, 6);
                radar.searchRange = r.range(0, 1600000);
                radar.searchMinimum = r.chance(50) ? 0 : r.range(0, 20000);
                radar.highest = r.range(0, 640000);
                radar.lowest = r.range(-1000, 3000);
                radar.trackRange = r.range(0, 1600000);
                radar.trackMinimum = r.chance(50) ? 0 : r.range(0, 20000);
                radar.fastest = r.range(300, 3000);
                radar.slowest = r.chance(50) ? 0 : r.range(0, 60);
                radar.searchPeriod = r.range(0, 100);
                radar.holdTime = r.range(0, 0x100);
                radar.beamCosine = r.chance(80) ? r.range(0x2000, 0x4000) : r.range(-0x4000, 0x4000);
                radar.elevationSine = r.range(0, 0x4000);
                radar.handOffRange = r.range(0, 100);
            }

            const uint32_t b = alloc(0x40);

            radarAt_[i] = b;
            put(b, radar.flags);
            put(b + 0x2, radar.targetSlots);
            put(b + 0x6, radar.searchRange);
            put(b + 0xA, radar.searchMinimum);
            put(b + 0xE, radar.highest);
            put(b + 0x12, radar.lowest);
            put(b + 0x16, radar.trackRange);
            put(b + 0x1A, radar.trackMinimum);
            put(b + 0x1E, radar.fastest);
            put(b + 0x22, radar.slowest);
            put(b + 0x26, radar.searchPeriod);
            put(b + 0x2A, radar.holdTime);
            put(b + 0x2E, radar.beamCosine);
            put(b + 0x32, radar.elevationSine);
            put(b + 0x36, radar.handOffRange);
        }

        for (size_t i = 0; i < kMountTypes; ++i)
        {
            data::MountTypeData& type = t.mountTypes[i];
            const bool gun = i < 2 || (i < 4 && r.chance(50));
            const std::vector<uint8_t>& weapons = gun ? o_.guns : o_.missiles;

            type.weaponType = weapons[static_cast<size_t>(r.range(0, static_cast<int32_t>(weapons.size()) - 1))];

            const data::MountTypeData& real =
                file.mountTypes[static_cast<size_t>(r.range(0, static_cast<int32_t>(data::kMountTypes) - 1))];

            if (r.chance(40) && ((real.reach & data::kMountGun) != 0) == gun && real.reach > 1)
            {
                type = real;
            }
            else
            {
                type.reach = (r.chance(50) ? r.range(0, 120) : r.range(0, 20)) & ~1;
                type.reach |= gun ? data::kMountGun : 0;
                type.rounds = r.range(1, 40);
                type.delay = r.range(0, 120);
                type.highestSine = r.chance(80) ? r.range(0x2000, 0x4000) : r.range(-0x1000, 0x4000);
                type.lowestSine = r.chance(80) ? r.range(-0x800, 0x800) : r.range(-0x4000, 0x4000);
                type.reloadTime = r.range(0, 600);
                type.muzzle = r.shortRange(0, 400);
            }

            const uint32_t b = alloc(0x28);

            mountTypeAt_[i] = b;
            put(b, type.reach);
            put(b + 0x4, o_.weapon(type.weaponType));
            put(b + 0x8, type.rounds);
            put(b + 0xC, type.delay);
            put(b + 0x10, type.highestSine);
            put(b + 0x14, type.lowestSine);
            put(b + 0x18, type.reloadTime);
            put(b + 0x1C, type.muzzle);
        }

        // The entries: several of one reach in a row now and then, as the original's lists hold them.
        for (size_t i = 0; i < kEntries; ++i)
        {
            data::UnitMountData& entry = t.mounts[i];

            // (The last one a launcher's: a SAM site's launcher finds one.)
            entry.mountType = static_cast<uint8_t>(i + 1 == kEntries ? int32_t{kMountTypes - 1}
                                                                     : (i > 0 && r.chance(30)
                                                                            ? int32_t{t.mounts[i - 1].mountType}
                                                                            : r.range(0, int32_t{kMountTypes} - 1)));
            entry.place = {r.shortRange(-800, 800), r.shortRange(-100, 400), r.shortRange(-800, 800)};
            entry.coneCosine = r.chance(50) ? int16_t{0} : r.shortRange(-0x4000, 0x4000);
            entry.side = r.chance(50) ? int16_t{0} : r.shortRange(-3, 3);
            entry.radarType = r.chance(95) ? static_cast<uint8_t>(r.range(0, static_cast<int32_t>(typesInUse_) - 1))
                                           : data::kNoRadarType;

            const uint32_t b = alloc(0x12);

            entryAt_[i] = b;
            put(b, mountTypeAt_[entry.mountType]);
            put(b + 0x4, entry.place);
            put(b + 0xA, entry.coneCosine);
            put(b + 0xC, entry.side);
            put(b + 0xE, entry.radarType < kTypes ? radarAt_[entry.radarType] : 0u);
        }

        // A SAM site's type: its sensor's radar type.
        t.types[kSiteType].sensor = static_cast<uint8_t>(r.range(0, static_cast<int32_t>(typesInUse_) - 1));
        siteTypeAt_ = alloc(0x24);
        put(siteTypeAt_ + 0x14, radarAt_[t.types[kSiteType].sensor]);
    }

    void putObject(const SimObject& object, uint32_t theirs)
    {
        const GroundObject* u = object.groundObject();
        const Vtables& v = vtables();
        const void* table = v.plain.data();

        if (u != nullptr && u->unitClass == GroundClass::LauncherRadar)
        {
            table = v.launcherRadar.data();
        }

        if (u != nullptr && u->unitClass == GroundClass::SearchTrackRadar)
        {
            table = v.searchTrackRadar.data();
        }

        put(theirs, address(table));
        put(theirs + at::kHolds, int32_t{object.holds});
        put(theirs + at::kNext, uint32_t{0});
        put(theirs + 0xC, uint32_t{0});
        put(theirs + at::kId, object.id);
        put(theirs + at::kSide, object.side);
        put(theirs + at::kPose, object.pose.axes);
        put(theirs + at::kPose + 0x12, object.pose.position);
        put(theirs + at::kDrawn, object.drawn.axes);
        put(theirs + at::kDrawn + 0x12, object.drawn.position);
        put(theirs + at::kPoseFine, object.poseFine.axes);
        put(theirs + at::kPoseFine + 0x24, object.poseFine.position);
        put(theirs + at::kKind, object.kind);
        put(theirs + at::kHealth, object.health);
        put(theirs + at::kFlags, object.flags);
        put(theirs + at::kEcm, object.ecm);
        put(theirs + at::kHeading, u != nullptr ? u->heading : 0);
        put(theirs + at::kSpeed, object.speed);
        put(theirs + at::kVelocity, object.velocity);

        if (u == nullptr)
        {
            put(theirs + at::kRates, static_cast<const Aircraft&>(object).rates);
        }
    }

    void putSensor(const UnitSensor& sensor, uint32_t place, uint32_t owner)
    {
        put(place, owner);
        putAntenna(sensor.antenna, place + at::kSensorAntenna);
        put(place + at::kSensorCountdown, sensor.countdown);
        put(place + at::kSensorType, sensor.type < kTypes ? radarAt_[sensor.type] : 0u);
    }

    static void putAntenna(const Antenna& antenna, uint32_t place)
    {
        put(place, antenna.bits);
        put(place + 2, antenna.heading);
        put(place + 4, antenna.pitch);
        put(place + 6, antenna.clock);
    }

    void putChannel(const UnitChannel& channel, uint32_t place, uint32_t owner)
    {
        put(place, owner);
        put(place + at::kChannelCountdown, channel.countdown);
        putAntenna(channel.antenna, place + at::kChannelAntenna);
        put(place + at::kChannelSlots, channel.slots);
        put(place + at::kChannelType, radarAt_[channel.type]);

        for (size_t i = 0; i < UnitChannel::kMostTargets; ++i)
        {
            const ChannelTarget& slot = channel.targets[i];
            const uint32_t s = place + at::kChannelSlot + at::kSlotSize * static_cast<uint32_t>(i);

            put(s + at::kSlotSeen, slot.seen);
            put(s + at::kSlotTracked, int32_t{slot.tracked ? 1 : 0});
            put(s + at::kSlotTarget, theirsOf(slot.target.get()));
            put(s + at::kSlotShot, theirsOf(slot.shot.get()));
            put(s + at::kSlotMount, slot.mount);
            put(s + at::kSlotMountOwner, slot.mountOwner);
            put(s + at::kSlotPhase, static_cast<int32_t>(slot.phase));
            put(s + at::kSlotTimer, slot.timer);
        }
    }

    void putMount(const UnitMount& mount, uint32_t place, uint32_t owner)
    {
        const bool gun = isGunEntry(mount.mount);

        put(place, owner);
        put(place + at::kMountTarget, theirsOf(mount.target.get()));
        putAntenna(mount.antenna, place + at::kMountAntenna);
        put(place + at::kMountRounds, mount.rounds);
        put(place + at::kMountBurst, mount.burst);
        put(place + at::kMountCountdown, mount.countdown);
        put(place + 0x1C, int32_t{0});
        put(place + at::kMountDistance, mount.distance);
        put(place + 0x24, int32_t{0x7EADBEEF}); // closing and aspect: written by every try before they are read
        put(place + 0x28, int32_t{0x7EADBEEF});
        put(place + at::kMountEntry, entryAt_[mount.mount]);
        put(place + at::kMountWait, mount.wait);
        put(place + at::kMountFireRoutine, o_.mapped(gun ? kMountFireGun : kMountFireMissile));
    }

    void putUnit(const GroundObject& u, uint32_t theirs, const UnitPlaces& places)
    {
        put(theirs + at::kUnitType, u.unitClass == GroundClass::SamSite ? siteTypeAt_ : 0u);
        put(theirs + at::kSkill, u.skill);
        put(theirs + at::kSkillDelay, u.skillDelay);

        for (size_t i = 0; i < u.channelCount; ++i)
        {
            putChannel(world_->unitChannel(u.firstChannel + i), channelAt(u.firstChannel + i), theirs);
        }

        for (size_t i = 0; i < u.mountCount; ++i)
        {
            putMount(world_->unitMount(u.firstMount + i), mountAt(u.firstMount + i), theirs);
        }

        switch (u.unitClass)
        {
        case GroundClass::Combat:
            putSensor(u.sensor, theirs + at::kOwnPart, theirs);
            put(theirs + at::kMountCount, int32_t{u.mountCount});
            put(theirs + at::kMounts, places.mounts);
            put(theirs + at::kCombatLaunchDelay, u.launchDelay);
            put(theirs + at::kChannelCount, int32_t{u.channelCount});
            put(theirs + at::kChannels, places.channels);
            put(theirs + 0xF3, int32_t{0x7EAD});
            put(theirs + 0xF7, int32_t{0x7EAD});
            break;

        case GroundClass::SearchRadar:
            putSensor(u.sensor, theirs + at::kOwnPart, theirs);
            break;

        case GroundClass::SearchTrackRadar:
            putSensor(u.sensor, theirs + at::kSecondPart, theirs);
            break;

        case GroundClass::SamSite:
            put(theirs + at::kLinked, int32_t{u.linked ? 1 : 0});
            put(theirs + at::kLauncherCount, u.launcherCount);
            put(theirs + at::kRadarCount, u.radarCount);
            put(theirs + at::kSiteLaunchDelay, u.launchDelay);
            put(theirs + at::kSearchRadar, theirsOf(u.searchRadar));

            for (size_t i = 0; i < 6; ++i)
            {
                put(theirs + at::kRadars + 4 * static_cast<uint32_t>(i), theirsOf(u.radars[i]));
            }

            for (size_t i = 0; i < 12; ++i)
            {
                put(theirs + at::kLaunchers + 4 * static_cast<uint32_t>(i), theirsOf(u.launchers[i]));
            }

            break;

        default:
            break;
        }
    }

    static int32_t siteHolds(const GroundObject& site, const SimObject* object)
    {
        int32_t n = site.searchRadar == object ? 1 : 0;

        for (const GroundObject* radar : site.radars)
        {
            n += radar == object && object != nullptr ? 1 : 0;
        }

        for (const GroundObject* launcher : site.launchers)
        {
            n += launcher == object && object != nullptr ? 1 : 0;
        }

        return n;
    }

    static int32_t siteHoldsTheirs(uint32_t site, uint32_t object)
    {
        int32_t n = get<uint32_t>(site + at::kSearchRadar) == object ? 1 : 0;

        for (uint32_t i = 0; i < 6; ++i)
        {
            n += get<uint32_t>(site + at::kRadars + 4 * i) == object ? 1 : 0;
        }

        for (uint32_t i = 0; i < 12; ++i)
        {
            n += get<uint32_t>(site + at::kLaunchers + 4 * i) == object ? 1 : 0;
        }

        return n;
    }

    Original& o_;
    std::unique_ptr<World> world_;
    std::unique_ptr<GroundStore> ground_;
    std::unique_ptr<WeaponStore> weapons_;
    std::unique_ptr<TrailStore> trails_;
    std::unique_ptr<uint8_t[]> arena_;
    size_t arenaUsed_ = 0;
    size_t version_ = 0;
    size_t typesInUse_ = 1;
    bool madeAny_ = false;
    Leaning leaning_{};
    size_t channelsUsed_ = 0;
    size_t mountsUsed_ = 0;
    std::vector<std::unique_ptr<Mover>> movers_;
    std::vector<std::unique_ptr<GroundObject>> units_;
    std::vector<std::pair<const SimObject*, uint32_t>> known_;
    std::vector<std::pair<const SimObject*, uint32_t>> made_;
    std::vector<std::pair<size_t, uint32_t>> channelAt_;
    std::vector<std::pair<size_t, uint32_t>> mountAt_;
    std::vector<UnitPlaces> unitAt_;
    std::array<uint32_t, kTypes> radarAt_{};
    std::array<uint32_t, kMountTypes> mountTypeAt_{};
    std::array<uint32_t, kEntries> entryAt_{};
    uint32_t siteTypeAt_ = 0;
};

// A scene with its world on the heap (both are large).
std::unique_ptr<Scene> makeScene()
{
    return std::make_unique<Scene>(original());
}

uint32_t call(Scene& scene, uint32_t routine, uint32_t self, std::initializer_list<uint32_t> args, Comparison& c,
              bool& fault)
{
    const std::vector<uint32_t> list(args);
    const OriginalResult result =
        scene.original().image.callThis(routine, self, list.data(), static_cast<uint32_t>(list.size()));

    fault = result.exception != 0;

    if (fault)
    {
        c.skip();
    }

    return result.eax;
}

constexpr int kScenes = 6000;
} // namespace

// ---- 1. A fire channel's targets ----

TEST_CASE("unit fire, the original's: a channel's slot set to a target and freed")
{
    if (!available())
    {
        return;
    }

    auto scene = makeScene();
    Random r(0x51071u);
    Comparison c("a slot set and freed");

    for (int n = 0; n < kScenes; ++n)
    {
        scene->begin(r);

        GroundObject& u = scene->combatScene(r, Leaning{});
        World& w = scene->world();
        const size_t index = u.firstChannel + static_cast<size_t>(r.range(0, u.channelCount - 1));
        UnitChannel& channel = w.unitChannel(index);
        ChannelTarget& slot = channel.targets[static_cast<size_t>(r.range(0, channel.slots - 1))];
        SimObject* target = r.chance(60) ? scene->anyTarget(r) : nullptr;

        scene->publish();

        const uint32_t theirSlot = scene->channelAt(index) + at::kChannelSlot +
                                   at::kSlotSize * static_cast<uint32_t>(&slot - channel.targets.data());

        c.call();

        bool fault = false;

        call(*scene, kSlotSet, theirSlot, {scene->theirsOf(target), target != nullptr ? 1u : 0u, 0xFFFFFFFFu, 0u, 0u},
             c, fault);

        if (fault)
        {
            continue;
        }

        if (slot.shot.get() != nullptr)
        {
            c.reached();
        }

        if (target != nullptr)
        {
            slot.take(w, *target);
        }
        else
        {
            slot.clear(w);
        }

        scene->compareAll(c);
    }

    c.check();
}

TEST_CASE("unit fire, the original's: a channel's free place and aim")
{
    if (!available())
    {
        return;
    }

    auto scene = makeScene();
    Random r(0xA1A1u);
    Comparison c("a channel's free place and aim");

    for (int n = 0; n < kScenes; ++n)
    {
        scene->begin(r);

        GroundObject& u = scene->combatScene(r, Leaning{});
        World& w = scene->world();
        const size_t index = u.firstChannel + static_cast<size_t>(r.range(0, u.channelCount - 1));
        UnitChannel& channel = w.unitChannel(index);

        scene->publish();

        const uint32_t theirs = scene->channelAt(index);

        c.call();

        bool fault = false;
        const uint32_t free = call(*scene, kFreeSlot, theirs, {}, c, fault);

        if (fault)
        {
            continue;
        }

        const ChannelTarget* place = channel.freePlace();

        c.same(place != nullptr ? place - channel.targets.data() + 1 : 0, free, "the free place");

        std::array<int16_t, 3> direction{0x1111, 0x2222, 0x3333};
        const uint32_t aimed = call(*scene, kChannelAim, theirs, {address(direction.data())}, c, fault);

        if (fault)
        {
            continue;
        }

        Vector3s ours{0x1111, 0x2222, 0x3333};
        const bool has = channel.aim(u, ours);

        c.same(has ? 1 : 0, aimed, "an aim");

        if (has)
        {
            c.reached();
            c.same(ours.x, direction[0], "the aim");
            c.same(ours.y, direction[1], "the aim");
            c.same(ours.z, direction[2], "the aim");
        }

        scene->compareAll(c);
    }

    c.check();
}

TEST_CASE("unit fire, the original's: a channel's track")
{
    if (!available())
    {
        return;
    }

    auto scene = makeScene();
    Random r(0x7EAC4u);
    Comparison c("a channel's track");

    for (int n = 0; n < kScenes * 2; ++n)
    {
        scene->begin(r);

        GroundObject& u = scene->combatScene(r, Leaning{});
        World& w = scene->world();
        const size_t index = u.firstChannel + static_cast<size_t>(r.range(0, u.channelCount - 1));
        UnitChannel& channel = w.unitChannel(index);

        // The player near and in the beam now and then.
        if (r.chance(40))
        {
            Vector3s beam{};

            if (channel.aim(u, beam))
            {
                const int64_t away = r.range(1000, 300000);

                w.player.pose.position = {u.pose.position.x + static_cast<int32_t>(beam.x * away >> 14),
                                          u.pose.position.y + static_cast<int32_t>(beam.y * away >> 14),
                                          u.pose.position.z + static_cast<int32_t>(beam.z * away >> 14)};
            }
        }

        scene->publish();
        c.call();

        bool fault = false;

        call(*scene, kChannelTrack, scene->channelAt(index), {}, c, fault);

        if (fault)
        {
            continue;
        }

        const int32_t before = channel.countdown;

        channel.track(w, u);

        if (before <= 1 && !w.messages.empty())
        {
            c.reached();
        }

        scene->compareAll(c);
    }

    c.check();
}

TEST_CASE("unit fire, the original's: a contact engaged by a channel")
{
    if (!available())
    {
        return;
    }

    auto scene = makeScene();
    Random r(0xE9A6Eu);
    Comparison c("a contact engaged");

    for (int n = 0; n < kScenes * 2; ++n)
    {
        scene->begin(r);

        GroundObject& u = scene->combatScene(r, Leaning{});
        World& w = scene->world();
        const size_t index = u.firstChannel + static_cast<size_t>(r.range(0, u.channelCount - 1));
        UnitChannel& channel = w.unitChannel(index);
        SimObject* target = scene->anyTarget(r);

        if (target == nullptr)
        {
            continue;
        }

        scene->publish();
        c.call();

        bool fault = false;
        const uint32_t taken =
            call(*scene, kChannelEngage, scene->channelAt(index), {scene->theirsOf(target)}, c, fault);

        if (fault)
        {
            continue;
        }

        const bool ours = channel.engage(w, u, *target);

        c.same(ours ? 1 : 0, taken, "taken");

        if (ours)
        {
            c.reached();
        }

        scene->compareAll(c);
    }

    c.check();
}

// ---- 2. A weapon mount ----

namespace
{
// A mount of the scene with its unit, the launch delay it shares and its guide: a combat unit's own (guided by
// itself), or now and then a SAM site's launcher (guided by one of the site's radars).
struct MountPick
{
    GroundObject* owner = nullptr;
    UnitMount* mount = nullptr;
    size_t index = 0;
    int32_t* launchDelay = nullptr;
    uint32_t theirLaunchDelay = 0;
    SimObject* guide = nullptr;
};

MountPick pickMount(Random& r, Scene& scene, bool sam)
{
    World& w = scene.world();
    MountPick pick;

    if (!sam)
    {
        GroundObject& u = scene.combatScene(r, Leaning{});

        if (u.mountCount == 0)
        {
            return pick;
        }

        pick.owner = &u;
        pick.index = u.firstMount + static_cast<size_t>(r.range(0, u.mountCount - 1));
        pick.launchDelay = &u.launchDelay;
        pick.theirLaunchDelay = scene.theirsOf(&u) + at::kCombatLaunchDelay;
    }
    else
    {
        GroundObject& site = scene.samScene(r);
        std::vector<GroundObject*> launchers;

        for (int32_t i = 0; i < site.launcherCount; ++i)
        {
            if (site.launchers[static_cast<size_t>(i)] != nullptr)
            {
                launchers.push_back(site.launchers[static_cast<size_t>(i)]);
            }
        }

        if (launchers.empty())
        {
            return pick;
        }

        pick.owner = launchers[static_cast<size_t>(r.range(0, static_cast<int32_t>(launchers.size()) - 1))];
        pick.index = pick.owner->firstMount;
        pick.launchDelay = &site.launchDelay;
        pick.theirLaunchDelay = scene.theirsOf(&site) + at::kSiteLaunchDelay;

        for (int32_t i = 0; i < site.radarCount && pick.guide == nullptr; ++i)
        {
            pick.guide = r.chance(70) ? site.radars[static_cast<size_t>(i)] : nullptr;
        }
    }

    pick.mount = &w.unitMount(pick.index);

    return pick;
}
} // namespace

TEST_CASE("unit fire, the original's: a mount given a target and none")
{
    if (!available())
    {
        return;
    }

    auto scene = makeScene();
    Random r(0x6173u);
    Comparison c("a mount's target given");

    for (int n = 0; n < kScenes; ++n)
    {
        scene->begin(r);

        const MountPick pick = pickMount(r, *scene, r.chance(30));

        if (pick.mount == nullptr)
        {
            continue;
        }

        SimObject* target = r.chance(70) ? scene->anyTarget(r) : nullptr;

        scene->publish();
        c.call();

        bool fault = false;

        call(*scene, kMountSetTarget, scene->mountAt(pick.index), {scene->theirsOf(target)}, c, fault);

        if (fault)
        {
            continue;
        }

        c.reached();
        pick.mount->giveTarget(target);
        scene->compareAll(c);
    }

    c.check();
}

TEST_CASE("unit fire, the original's: a gun's and a launcher's aim")
{
    if (!available())
    {
        return;
    }

    auto scene = makeScene();
    Random r(0xA1F00u);
    Comparison gun("a gun's aim");
    Comparison launcher("a launcher's aim");

    for (int n = 0; n < kScenes * 3; ++n)
    {
        scene->begin(r);

        const MountPick pick = pickMount(r, *scene, r.chance(25));

        if (pick.mount == nullptr)
        {
            continue;
        }

        World& w = scene->world();
        SimObject* target = scene->anyTarget(r);

        if (target == nullptr)
        {
            continue;
        }

        pick.mount->target.set(target);
        scene->publish();

        const uint32_t theirs = scene->mountAt(pick.index);
        bool fault = false;

        if (pick.mount->isGun(w))
        {
            gun.call();

            std::array<int16_t, 4> direction{0x1111, 0x2222, 0x3333, 0};
            std::array<int32_t, 3> muzzle{0x11111, 0x22222, 0x33333};
            const uint32_t life =
                call(*scene, kMountAimGun, theirs, {address(direction.data()), address(muzzle.data())}, gun, fault);

            if (fault)
            {
                continue;
            }

            Vector3s ours{0x1111, 0x2222, 0x3333};
            Vector3i place{0x11111, 0x22222, 0x33333};
            const int32_t lead = pick.mount->aimGun(w, *pick.owner, ours, place);

            gun.same(lead, static_cast<int32_t>(life), "the shell's life");

            if (lead != 0)
            {
                gun.reached();
            }

            gun.same(ours.x, direction[0], "the gun's aim");
            gun.same(ours.y, direction[1], "the gun's aim");
            gun.same(ours.z, direction[2], "the gun's aim");
            gun.same(place.x, muzzle[0], "the muzzle");
            gun.same(place.y, muzzle[1], "the muzzle");
            gun.same(place.z, muzzle[2], "the muzzle");
            scene->compareAll(gun);
        }
        else
        {
            launcher.call();

            std::array<int16_t, 4> direction{0x1111, 0x2222, 0x3333, 0};
            const uint32_t lead = call(*scene, kMountAimMissile, theirs, {address(direction.data())}, launcher, fault);

            if (fault)
            {
                continue;
            }

            Vector3s ours{0x1111, 0x2222, 0x3333};
            const int32_t steps = pick.mount->aimLauncher(w, *pick.owner, ours);

            launcher.same(steps, static_cast<int32_t>(lead), "the lead");

            if (steps != 0)
            {
                launcher.reached();
            }

            launcher.same(ours.x, direction[0], "the launcher's aim");
            launcher.same(ours.y, direction[1], "the launcher's aim");
            launcher.same(ours.z, direction[2], "the launcher's aim");
            scene->compareAll(launcher);
        }
    }

    gun.check();
    launcher.check();
}

TEST_CASE("unit fire, the original's: a gun's and a launcher's fire")
{
    if (!available())
    {
        return;
    }

    auto scene = makeScene();
    Random r(0xF14Eu);
    Comparison gun("a gun's fire");
    Comparison launcher("a launcher's fire");
    uint64_t launches = 0;
    uint64_t shells = 0;
    uint64_t reloads = 0;

    for (int n = 0; n < kScenes * 6; ++n)
    {
        scene->begin(r);

        World& w = scene->world();

        // A launch only at a clock whose low 4 bits are 0: mostly such a clock.
        if (r.chance(80))
        {
            w.clock &= ~0xFu;
        }

        const MountPick pick = pickMount(r, *scene, r.chance(35));

        if (pick.mount == nullptr)
        {
            continue;
        }

        SimObject* target = scene->anyTarget(r);

        if (target == nullptr)
        {
            continue;
        }

        UnitMount& mount = *pick.mount;

        mount.target.set(target);

        if (r.chance(70))
        {
            mount.countdown = r.range(-3, 0);
            *pick.launchDelay = r.range(-2, 0);
        }

        if (r.chance(30))
        {
            mount.rounds = 1; // the last round: the reload
        }

        if (r.chance(60))
        {
            // Within a few km.
            target->pose.position = {pick.owner->pose.position.x + r.range(-160000, 160000),
                                     pick.owner->pose.position.y + r.range(0, 60000),
                                     pick.owner->pose.position.z + r.range(-160000, 160000)};
            target->poseFine.position = positionToFine(target->pose.position);
        }

        scene->publish();

        Comparison& c = mount.isGun(w) ? gun : launcher;

        c.call();

        uint32_t theirShot = 0xFEEDu;
        bool fault = false;
        const uint32_t wait = call(*scene, kMountFire, scene->mountAt(pick.index),
                                   {address(&theirShot), pick.theirLaunchDelay, scene->theirsOf(pick.guide)}, c, fault);

        if (fault)
        {
            continue;
        }

        SimObject* shot = reinterpret_cast<SimObject*>(uintptr_t{0xFEED});
        const int32_t ours = mount.fire(w, *pick.owner, *pick.launchDelay, pick.guide, shot);

        c.same(ours, static_cast<int32_t>(wait), "the wait");

        const bool made = !told().added.empty();

        if (made || ours != 0)
        {
            c.reached();
            launches += mount.isGun(w) ? 0 : 1;
            shells += mount.isGun(w) ? 1 : 0;
            reloads += w.events.first() != nullptr ? 1 : 0;
        }

        scene->compareAll(c);
        c.same(shot == reinterpret_cast<SimObject*>(uintptr_t{0xFEED}) ? 0xFEEDu : scene->theirsOf(shot), theirShot,
               "the shot");
    }

    MESSAGE("fire: " << launches << " launches, " << shells << " shells or bursts, " << reloads << " reloads asked");
    gun.check();
    launcher.check();
    CHECK(launches > 0);
    CHECK(reloads > 0);
}

TEST_CASE("unit fire, the original's: a mount's reload")
{
    if (!available())
    {
        return;
    }

    auto scene = makeScene();
    Random r(0x4E10Au);
    Comparison c("a mount's reload");

    for (int n = 0; n < kScenes; ++n)
    {
        scene->begin(r);

        const MountPick pick = pickMount(r, *scene, r.chance(30));

        if (pick.mount == nullptr)
        {
            continue;
        }

        World& w = scene->world();
        MountReload reload;

        reload.unit = r.chance(80) ? pick.owner->id : static_cast<uint16_t>(r.range(0x900, 0xFFF));
        reload.mount = pick.index;
        reload.going = true;
        scene->publish();

        const uint32_t theirs = scene->alloc(0x12);

        put(theirs, scene->original().mapped(kMountReloadClass));
        put(theirs + at::kReloadUnit, reload.unit);
        put(theirs + at::kReloadMount, scene->mountAt(pick.index));
        c.call();

        bool fault = false;
        const uint32_t again = call(*scene, kMountReloadRun, theirs, {}, c, fault);

        if (fault)
        {
            continue;
        }

        const uint32_t ours = reload.run(w);

        c.same(ours, again, "run again");
        c.same(0, reload.going ? 1 : 0, "the reload's slot free");

        if (w.objects.find(reload.unit) != nullptr)
        {
            c.reached();
        }

        scene->compareAll(c);
    }

    c.check();
}

// ---- 3. A unit's step ----

namespace
{
// What a step did, counted over the scenes: each part some times at least.
struct StepParts
{
    uint64_t taken = 0;   // a contact taken into a slot
    uint64_t chosen = 0;  // a mount or launcher chosen
    uint64_t fired = 0;   // an object made
    uint64_t reloads = 0; // a reload asked for
    uint64_t freed = 0;   // a slot freed
    uint64_t given = 0;   // a slot gave up its tries (phase Wait)

    void count(const std::vector<std::pair<const SimObject*, Phase>>& before, const std::vector<ChannelTarget*>& slots,
               const World& w)
    {
        for (size_t i = 0; i < slots.size(); ++i)
        {
            const ChannelTarget& slot = *slots[i];

            taken += before[i].first == nullptr && slot.used() ? 1 : 0;
            freed += before[i].first != nullptr && !slot.used() ? 1 : 0;
            chosen +=
                before[i].first != nullptr && before[i].second == Phase::Choose && slot.phase == Phase::Fire ? 1 : 0;
            given += before[i].second == Phase::Fire && slot.phase == Phase::Wait ? 1 : 0;
        }

        fired += told().added.empty() ? 0 : 1;
        reloads += w.events.first() != nullptr ? 1 : 0;
    }

    void check(const char* name) const
    {
        MESSAGE(std::string(name) << ": " << taken << " contacts taken, " << chosen << " mounts chosen, " << fired
                                  << " shots, " << reloads << " reloads, " << freed << " slots freed, " << given
                                  << " tries given up");
        CHECK(taken > 0);
        CHECK(chosen > 0);
        CHECK(fired > 0);
        CHECK(reloads > 0);
        CHECK(freed > 0);
    }
};

std::vector<ChannelTarget*> slotsOf(World& w, const std::vector<GroundObject*>& units)
{
    std::vector<ChannelTarget*> all;

    for (const GroundObject* u : units)
    {
        for (size_t i = 0; u != nullptr && i < u->channelCount; ++i)
        {
            for (ChannelTarget& slot : w.unitChannel(u->firstChannel + i).targets)
            {
                all.push_back(&slot);
            }
        }
    }

    return all;
}

std::vector<std::pair<const SimObject*, Phase>> stateOf(const std::vector<ChannelTarget*>& slots)
{
    std::vector<std::pair<const SimObject*, Phase>> state;

    for (const ChannelTarget* slot : slots)
    {
        state.push_back({slot->target.get(), slot->phase});
    }

    return state;
}
} // namespace

TEST_CASE("unit fire, the original's: a combat unit's step")
{
    if (!available())
    {
        return;
    }

    auto scene = makeScene();
    Random r(0xC0B47u);
    Comparison c("a combat unit's step");
    StepParts parts;

    for (int n = 0; n < kScenes * 5; ++n)
    {
        scene->begin(r);

        World& w = scene->world();

        if (r.chance(50))
        {
            w.clock &= ~0xFu;
        }

        Leaning leaning;

        leaning.channelsMost = r.chance(50) ? 1 : 3;
        leaning.mountsMost = r.chance(30) ? 1 : 4;
        leaning.slotsUsed = r.chance(50) ? 20 : 65;
        leaning.near = r.chance(50);

        GroundObject& u = scene->combatScene(r, leaning);

        if (r.chance(50))
        {
            u.launchDelay = r.range(-1, 0);
        }

        const std::vector<ChannelTarget*> slots = slotsOf(w, {&u});
        const auto before = stateOf(slots);

        scene->publish();
        c.call();

        bool fault = false;
        const uint32_t result = call(*scene, kCombatStep, scene->theirsOf(&u), {}, c, fault);

        if (fault)
        {
            continue;
        }

        const StepResult ours = u.step(w);

        c.same(static_cast<int32_t>(ours), static_cast<int32_t>(result), "the step's result");
        parts.count(before, slots, w);

        if (!w.messages.empty() || !told().added.empty())
        {
            c.reached();
        }

        scene->compareAll(c);
    }

    c.check();
    parts.check("a combat unit's step");
}

TEST_CASE("unit fire, the original's: a SAM site's step")
{
    if (!available())
    {
        return;
    }

    auto scene = makeScene();
    Random r(0x5A3517u);
    Comparison c("a SAM site's step");
    StepParts parts;

    for (int n = 0; n < kScenes * 5; ++n)
    {
        scene->begin(r);

        World& w = scene->world();

        if (r.chance(50))
        {
            w.clock &= r.chance(30) ? ~0x7Fu : ~0xFu;
        }

        Leaning leaning;

        leaning.slotsUsed = r.chance(50) ? 20 : 65;
        leaning.near = r.chance(50);

        GroundObject& site = scene->samScene(r, leaning);

        if (r.chance(50))
        {
            site.launchDelay = r.range(-1, 0);
        }

        std::vector<GroundObject*> radars(site.radars.begin(), site.radars.end());
        const std::vector<ChannelTarget*> slots = slotsOf(w, radars);
        const auto before = stateOf(slots);

        scene->publish();
        c.call();

        bool fault = false;
        const uint32_t result = call(*scene, kSamSiteStep, scene->theirsOf(&site), {}, c, fault);

        if (fault)
        {
            continue;
        }

        const StepResult ours = site.step(w);

        c.same(static_cast<int32_t>(ours), static_cast<int32_t>(result), "the step's result");
        parts.count(before, slots, w);

        if (!w.messages.empty() || !told().added.empty())
        {
            c.reached();
        }

        scene->compareAll(c);
    }

    c.check();
    parts.check("a SAM site's step");
}

// ---- 3. The picture ----

namespace
{
uint32_t drawStateOf(GroundClass c)
{
    switch (c)
    {
    case GroundClass::Combat:
        return kCombatDrawState;
    case GroundClass::Launcher:
        return kLauncherDrawState;
    case GroundClass::TrackRadar:
        return kTrackRadarDrawState;
    case GroundClass::LauncherRadar:
        return kLauncherRadarDrawState;
    case GroundClass::SearchRadar:
    case GroundClass::EarlyWarningRadar:
        return kSearchRadarDrawState;
    case GroundClass::SearchTrackRadar:
        return kSearchTrackRadarDrawState;
    default:
        return 0;
    }
}

// Now and then an antenna that last turned a few steps ago (its turn then limited), else long ago.
void turnedLately(Random& r, World& w, Antenna& antenna)
{
    if (r.chance(50))
    {
        antenna.clock = static_cast<int16_t>(w.clock - static_cast<uint32_t>(r.range(0, 6)));
    }
}
} // namespace

// A unit's state words (scene's unitStateWords against its class's drawState): every antenna turned towards where
// it looks (a mount at its gun's or its launcher's aim, a channel at its targets'), its words and its side's in the
// item, the antennae left turned in the unit.
TEST_CASE("unit fire, the original's: a unit's state words drawn")
{
    if (!available())
    {
        return;
    }

    auto scene = makeScene();
    Random r(0xD8A3Au);
    Comparison c("a unit's state words");

    for (int n = 0; n < kScenes * 2; ++n)
    {
        scene->begin(r);

        World& w = scene->world();
        GroundObject* u = nullptr;

        if (r.chance(50))
        {
            u = &scene->combatScene(r, Leaning{});
        }
        else
        {
            GroundObject& site = scene->samScene(r);
            std::vector<GroundObject*> units;

            for (GroundObject* radar : site.radars)
            {
                units.push_back(radar);
            }

            for (GroundObject* launcher : site.launchers)
            {
                units.push_back(launcher);
            }

            units.push_back(site.searchRadar);
            units.erase(std::remove(units.begin(), units.end(), nullptr), units.end());

            if (units.empty())
            {
                continue;
            }

            u = units[static_cast<size_t>(r.range(0, static_cast<int32_t>(units.size()) - 1))];
        }

        bool aimed = false;

        turnedLately(r, w, u->sensor.antenna);

        for (size_t i = 0; i < u->channelCount; ++i)
        {
            UnitChannel& channel = w.unitChannel(u->firstChannel + i);

            turnedLately(r, w, channel.antenna);

            Vector3s direction{};

            aimed = aimed || channel.aim(*u, direction);
        }

        for (size_t i = 0; i < u->mountCount; ++i)
        {
            UnitMount& mount = w.unitMount(u->firstMount + i);

            turnedLately(r, w, mount.antenna);
            aimed = aimed || mount.target.get() != nullptr;
        }

        scene->publish();
        alignas(8) std::array<uint8_t, kItemSize> item{};
        c.call();

        bool fault = false;

        call(*scene, drawStateOf(u->unitClass), scene->theirsOf(u), {address(item.data())}, c, fault);

        if (fault)
        {
            continue;
        }

        std::array<int16_t, 64> ours{};
        const size_t count = scene::unitStateWords(w, *u, ours);
        int16_t theirCount = 0;

        std::memcpy(&theirCount, item.data() + kItemStateCount, 2);
        c.same(static_cast<int64_t>(count), theirCount, "the words' count");

        for (size_t i = 0; i < count && i < ours.size(); ++i)
        {
            int16_t word = 0;

            std::memcpy(&word, item.data() + kItemStates + 2 * i, 2);
            c.same(ours[i], word, "a state word");
        }

        if (aimed)
        {
            c.reached();
        }

        scene->compareAll(c);
    }

    c.check();
}
