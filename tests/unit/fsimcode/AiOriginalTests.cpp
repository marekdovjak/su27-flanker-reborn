// sim's AI aircraft against the original's own routines, run from the player's FSIM.LBB (Windows x86, with the game
// folder given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): the two moves (the older one and the
// 128 Hz one), the flying's building blocks (level the wings, roll to the wanted up, climb to a height, turn to a
// point, fly to a point), the route, the pursuit and the modes (the take-off, the landing and its final approach, the
// formation, ...) over random states of the four versions (.claude/docs/sim.md "AI aircraft", "Live flight's
// branches"); the picture's state words of an AI aircraft (scene's aiStateWords, scene.md "The model's state
// words"). The original's routines take the aircraft as their object: the tests write the same state into an object
// of the original's layout and into this code's aircraft, run both and compare every field.
#include "core/Pose.h"
#include "data/FsimTables.h"
#include "data/SimTables.h"
#include "scene/FrameSnapshot.h"
#include "sim/AiAircraft.h"
#include "sim/Airfields.h"
#include "sim/GameData.h"
#include "sim/World.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <float.h>

#include <array>
#include <cstdarg>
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
// The routines' places in SCE 1.5's FSIM.LBB (all thiscall: the aircraft in ecx).
constexpr uint32_t kOldStep = 0x4340E0;
constexpr uint32_t kFlightModelStep = 0x434240;
constexpr uint32_t kLevelOff = 0x4440D0;
constexpr uint32_t kRollToWantedUp = 0x4442B0;
constexpr uint32_t kClimbTo = 0x4443C0; // (height, pitch)
constexpr uint32_t kTurnTo = 0x444750;  // (Vec3i* point)
constexpr uint32_t kFlyTo = 0x444C70;   // (Vec3i* point)
constexpr uint32_t kModeRoute = 0x4430F0;
constexpr uint32_t kPursue = 0x436860;        // (object*)
constexpr uint32_t kMeasureAspect = 0x436990; // (object*)
constexpr uint32_t kEngage = 0x436BE0;        // (object*)
constexpr uint32_t kFlyManoeuvre = 0x437320;  // (object*)
constexpr uint32_t kLowPullUp = 0x437B30;     // (ground)
constexpr uint32_t kClimbOut = 0x437C20;
constexpr uint32_t kModeTakeOff = 0x443200;
constexpr uint32_t kFlyFinal = 0x443460;
constexpr uint32_t kModeLanding = 0x443750;
constexpr uint32_t kModeDestroyed = 0x443F80;
constexpr uint32_t kModeWingmenOff = 0x444010;
constexpr uint32_t kModeFormation = 0x451430;

// The globals.
constexpr uint32_t kAiAircraftVtable = 0x45E710;
constexpr uint32_t kAircraftTypes = 0x4663E0; // 14 of 0x63 bytes
constexpr uint32_t kAircraftTypeSize = 0x63;
constexpr uint32_t kFormatVersion = 0x4643F8;
constexpr uint32_t kFtolImport = 0x51C488;
constexpr std::array<uint32_t, 4> kVersions{0x30314D46, 0x31314D46, 0x32314D46, 0x35314D46}; // "FM10".."FM15"

// The original's AI aircraft: its size and the fields' places.
constexpr size_t kObjectSize = 0x256;
namespace at
{
constexpr uint32_t kVtable = 0x0;
constexpr uint32_t kRefCount = 0x4;
constexpr uint32_t kPose = 0x13; // axes, then the position at +0x12
constexpr uint32_t kPoseFine = 0x4F;
constexpr uint32_t kFlags = 0x87;
constexpr uint32_t kSpeed = 0x91;
constexpr uint32_t kVelocity = 0x95;
constexpr uint32_t kAircraftVelocity = 0x9B;
constexpr uint32_t kAlpha = 0xEB;
constexpr uint32_t kBeta = 0xED;
constexpr uint32_t kIndicatedSpeed = 0xEF;
constexpr uint32_t kMach = 0xF1;
constexpr uint32_t kRates = 0xF3;
constexpr uint32_t kType = 0xFB; // a pointer
constexpr uint32_t kWaypoint = 0xFF;
constexpr uint32_t kWaypointCount = 0x101;
constexpr uint32_t kRoute = 0x103; // a pointer
constexpr uint32_t kSwitchesOn = 0x107;
constexpr uint32_t kLeader = 0x171; // a pointer
constexpr uint32_t kJoinId = 0x175;
constexpr uint32_t kTailId = 0x177;
constexpr uint32_t kFlightFlags = 0x17B;
constexpr uint32_t kCollision = 0x182; // countdown, then flags, ground, cell objects, objects (bytes)
constexpr uint32_t kSkillShift = 0x188;
constexpr uint32_t kReactionTime = 0x18C;
constexpr uint32_t kPitchLimitBase = 0x190;
constexpr uint32_t kReaimIn = 0x194;
constexpr uint32_t kManoeuvreTime = 0x198;
constexpr uint32_t kFuel = 0x19C;
constexpr uint32_t kTerrainIn = 0x1A0;
constexpr uint32_t kWantedHeight = 0x1A4;
constexpr uint32_t kApproach = 0x1A8; // a pointer: the approach it lands on
constexpr uint32_t kTargetRange = 0x1AC;
constexpr uint32_t kRangeRate = 0x1B0;
constexpr uint32_t kTargetCos = 0x1B4;
constexpr uint32_t kAspectCos = 0x1B8;
constexpr uint32_t kToPoint = 0x1BC;
constexpr uint32_t kWantedUp = 0x1C2;
constexpr uint32_t kWantedSpeed = 0x1C8;
constexpr uint32_t kPitchLimit = 0x1CC;
constexpr uint32_t kMinSpeed = 0x1D0;
constexpr uint32_t kMaxSpeed = 0x1D4;
constexpr uint32_t kModeStep = 0x1D8;
constexpr uint32_t kNearPoint = 0x1DC;
constexpr uint32_t kManoeuvre = 0x1E0;
constexpr uint32_t kPhase = 0x1E4;
constexpr uint32_t kTurnStep = 0x1E8;
constexpr uint32_t kSlowIn = 0x1EC;
constexpr uint32_t kAccel = 0x1F0;
constexpr uint32_t kTrimAlpha = 0x1F4;
constexpr uint32_t kWantedRates = 0x1F8;
constexpr uint32_t kTargetDistance = 0x1FE;
constexpr uint32_t kStartHeight = 0x202;
constexpr uint32_t kAimPoint = 0x206;
constexpr uint32_t kFinalDistance = 0x212;
constexpr uint32_t kAiFlags = 0x216;
constexpr uint32_t kSearchIn = 0x21E;
constexpr uint32_t kRadarIn = 0x226;
constexpr uint32_t kLockTime = 0x22A;
constexpr uint32_t kMissileTime = 0x22E;
constexpr uint32_t kMode = 0x242;
} // namespace at

// The original's approach of an airfield (a part of its airfield's record): the places the landing and its final read.
namespace approachAt
{
constexpr size_t kSize = 0x70;
constexpr uint32_t kEntry = 0x1C;     // 3 x 32 bits
constexpr uint32_t kThreshold = 0x2C; // 3 x 32 bits
constexpr uint32_t kTouchdown = 0x56; // 3 x 32 bits
constexpr uint32_t kAlong = 0x62;     // 3 x 16 bits
constexpr uint32_t kAcross = 0x68;    // 3 x 16 bits
} // namespace approachAt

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
    uint32_t state_ = 0x6A09E667u;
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

// The comparison of many calls: counts them and the differences, keeps the first difference's description.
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
            first_ = text("call %llu, %s: ours %lld, the original's %lld", static_cast<unsigned long long>(call), field,
                          static_cast<long long>(ours), static_cast<long long>(theirs));
        }
    }

    void check() const
    {
        MESSAGE(std::string(name_) << ": " << calls_ << " calls, " << skipped_ << " skipped (a division fault)");
        if (differences_ != 0)
        {
            MESSAGE(std::string(name_) << ": " << differences_ << " differ, the first: " << first_);
        }
        CHECK(calls_ > skipped_);
        CHECK(differences_ == 0);
    }

private:
    const char* name_;
    uint64_t calls_ = 0;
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

// The game's FSIM.LBB mapped once, its tables as data reads them, and a world made of them.
struct Original
{
    OriginalImage image;
    GameData game;
    std::unique_ptr<World> world;
    std::string error;

    template <typename T>
    void put(uint32_t place, const T& value)
    {
        std::memcpy(image.bytesAt(place), &value, sizeof(T));
    }
    uint32_t mapped(uint32_t place)
    {
        return address(image.bytesAt(place));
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
        if (!trig || !tables)
        {
            o->error = path + ": the tables cannot be read";
            return o;
        }
        o->game.trig = *trig;
        o->game.tables = *tables;
        o->world = std::make_unique<World>(o->game);
        // The fine axes' orthonormalisation calls the _ftol import: MSVCRT's own.
        const HMODULE msvcrt = LoadLibraryA("msvcrt.dll");
        void* ftol = msvcrt != nullptr ? reinterpret_cast<void*>(GetProcAddress(msvcrt, "_ftol")) : nullptr;
        if (ftol == nullptr)
        {
            o->error = "msvcrt.dll's _ftol not found";
            return o;
        }
        o->put<uint32_t>(kFtolImport, address(ftol));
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

// The x87 FPU as the original's start-up sets it for the time of a test: a double's precision, rounding to nearest.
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

// One field of the aircraft as the original holds it: its name, place, size in bytes, and this code's value.
struct Field
{
    std::string name;
    uint32_t place;
    uint32_t size; // 1, 2 or 4
    int64_t value;
};

void addVector(std::vector<Field>& out, const char* name, uint32_t place, const Vector3s& v)
{
    out.push_back({std::string(name) + ".x", place, 2, v.x});
    out.push_back({std::string(name) + ".y", place + 2, 2, v.y});
    out.push_back({std::string(name) + ".z", place + 4, 2, v.z});
}

void addVector(std::vector<Field>& out, const char* name, uint32_t place, const Vector3i& v)
{
    out.push_back({std::string(name) + ".x", place, 4, v.x});
    out.push_back({std::string(name) + ".y", place + 4, 4, v.y});
    out.push_back({std::string(name) + ".z", place + 8, 4, v.z});
}

// Every field the routines read or write.
std::vector<Field> fieldsOf(const AiAircraft& a)
{
    std::vector<Field> f;
    for (uint32_t i = 0; i < 3; ++i)
    {
        addVector(f, ("pose.axis" + std::to_string(i)).c_str(), at::kPose + 6 * i, a.pose.axes.axis[i]);
        addVector(f, ("fine.axis" + std::to_string(i)).c_str(), at::kPoseFine + 12 * i, a.poseFine.axes.axis[i]);
    }
    addVector(f, "pose.position", at::kPose + 0x12, a.pose.position);
    addVector(f, "fine.position", at::kPoseFine + 0x24, a.poseFine.position);
    f.push_back({"flags", at::kFlags, 4, static_cast<int32_t>(a.flags)});
    f.push_back({"speed", at::kSpeed, 4, a.speed});
    addVector(f, "velocity", at::kVelocity, a.velocity);
    addVector(f, "aircraftVelocity", at::kAircraftVelocity, a.aircraftVelocity);
    f.push_back({"alpha", at::kAlpha, 2, a.alpha});
    f.push_back({"beta", at::kBeta, 2, a.beta});
    f.push_back({"indicatedSpeed", at::kIndicatedSpeed, 2, a.indicatedSpeed});
    f.push_back({"mach", at::kMach, 2, a.mach});
    addVector(f, "rates", at::kRates, a.rates);
    f.push_back({"waypoint", at::kWaypoint, 2, a.waypoint});
    f.push_back({"waypointCount", at::kWaypointCount, 2, a.waypointCount});
    f.push_back({"switches.on", at::kSwitchesOn, 2, a.switches.on});
    f.push_back({"joinId", at::kJoinId, 2, a.joinId});
    f.push_back({"tailId", at::kTailId, 2, a.tailId});
    f.push_back({"flightFlags", at::kFlightFlags, 2, a.flightFlags});
    f.push_back({"collision.countdown", at::kCollision, 2, a.collision.countdown});
    f.push_back({"collision.flags", at::kCollision + 2, 1, a.collision.flags});
    f.push_back({"collision.groundIn", at::kCollision + 3, 1, a.collision.groundIn});
    f.push_back({"collision.cellObjectsIn", at::kCollision + 4, 1, a.collision.cellObjectsIn});
    f.push_back({"collision.objectsIn", at::kCollision + 5, 1, a.collision.objectsIn});
    f.push_back({"skillShift", at::kSkillShift, 4, a.skillShift});
    f.push_back({"reactionTime", at::kReactionTime, 4, a.reactionTime});
    f.push_back({"pitchLimitBase", at::kPitchLimitBase, 4, a.pitchLimitBase});
    f.push_back({"reaimIn", at::kReaimIn, 4, a.reaimIn});
    f.push_back({"manoeuvreTime", at::kManoeuvreTime, 4, a.manoeuvreTime});
    f.push_back({"fuel", at::kFuel, 4, a.fuel});
    f.push_back({"terrainIn", at::kTerrainIn, 4, a.terrainIn});
    f.push_back({"wantedHeight", at::kWantedHeight, 4, a.wantedHeight});
    f.push_back({"targetRange", at::kTargetRange, 4, a.targetRange});
    f.push_back({"rangeRate", at::kRangeRate, 4, a.rangeRate});
    f.push_back({"targetCos", at::kTargetCos, 4, a.targetCos});
    f.push_back({"aspectCos", at::kAspectCos, 4, a.aspectCos});
    addVector(f, "toPoint", at::kToPoint, a.toPoint);
    addVector(f, "wantedUp", at::kWantedUp, a.wantedUp);
    f.push_back({"wantedSpeed", at::kWantedSpeed, 4, a.wantedSpeed});
    f.push_back({"pitchLimit", at::kPitchLimit, 4, a.pitchLimit});
    f.push_back({"minSpeed", at::kMinSpeed, 4, a.minSpeed});
    f.push_back({"maxSpeed", at::kMaxSpeed, 4, a.maxSpeed});
    f.push_back({"modeStep", at::kModeStep, 4, a.modeStep});
    f.push_back({"nearPoint", at::kNearPoint, 4, a.nearPoint});
    f.push_back({"manoeuvre", at::kManoeuvre, 4, a.manoeuvre});
    f.push_back({"phase", at::kPhase, 4, a.phase});
    f.push_back({"turnStep", at::kTurnStep, 4, a.turnStep});
    f.push_back({"slowIn", at::kSlowIn, 4, a.slowIn});
    f.push_back({"accel", at::kAccel, 4, a.accel});
    f.push_back({"trimAlpha", at::kTrimAlpha, 4, a.trimAlpha});
    addVector(f, "wantedRates", at::kWantedRates, a.wantedRates);
    f.push_back({"targetDistance", at::kTargetDistance, 4, a.targetDistance});
    f.push_back({"startHeight", at::kStartHeight, 4, a.startHeight});
    addVector(f, "aimPoint", at::kAimPoint, a.aimPoint);
    f.push_back({"finalDistance", at::kFinalDistance, 4, a.finalDistance});
    f.push_back({"aiFlags", at::kAiFlags, 4, static_cast<int32_t>(a.aiFlags)});
    f.push_back({"searchIn", at::kSearchIn, 4, a.searchIn});
    f.push_back({"radarIn", at::kRadarIn, 4, a.radarIn});
    f.push_back({"lockTime", at::kLockTime, 4, a.lockTime});
    f.push_back({"missileTime", at::kMissileTime, 4, a.missileTime});
    f.push_back({"mode", at::kMode, 4, a.mode});
    return f;
}

int64_t readField(const uint8_t* object, const Field& field)
{
    switch (field.size)
    {
    case 1:
        return static_cast<int8_t>(object[field.place]);
    case 2:
    {
        int16_t v = 0;
        std::memcpy(&v, object + field.place, 2);
        return v;
    }
    default:
    {
        int32_t v = 0;
        std::memcpy(&v, object + field.place, 4);
        return v;
    }
    }
}

void writeField(uint8_t* object, const Field& field)
{
    const int32_t v = static_cast<int32_t>(field.value);
    std::memcpy(object + field.place, &v, field.size);
}

// The original's own object of this code's aircraft: its fields, its type and route as pointers.
struct OriginalAircraft
{
    // The approach of an aircraft that lands (approachSlot not -1), as the original's airfield holds it.
    alignas(8) std::array<uint8_t, approachAt::kSize> approach{};
    alignas(8) std::array<uint8_t, kObjectSize + 16> bytes{};

    void from(const AiAircraft& a, size_t type, const void* route)
    {
        bytes.fill(0);
        Original& o = original();
        const uint32_t vtable = o.mapped(kAiAircraftVtable);
        std::memcpy(bytes.data() + at::kVtable, &vtable, 4);
        const uint32_t one = 1;
        std::memcpy(bytes.data() + at::kRefCount, &one, 4);
        const uint32_t typeAt = o.mapped(kAircraftTypes + static_cast<uint32_t>(type) * kAircraftTypeSize);
        std::memcpy(bytes.data() + at::kType, &typeAt, 4);
        const uint32_t routeAt = address(route);
        std::memcpy(bytes.data() + at::kRoute, &routeAt, 4);
        for (const Field& field : fieldsOf(a))
        {
            writeField(bytes.data(), field);
        }
        if (a.approachSlot >= 0)
        {
            const Approach ap =
                o.world->airfields.approach(static_cast<size_t>(a.approachSlot), o.world->game.trigTables());
            approach.fill(0);
            const auto put = [this](uint32_t place, const auto& v)
            {
                const auto x = v.x;
                const auto y = v.y;
                const auto z = v.z;
                std::memcpy(approach.data() + place, &x, sizeof x);
                std::memcpy(approach.data() + place + sizeof x, &y, sizeof y);
                std::memcpy(approach.data() + place + 2 * sizeof x, &z, sizeof z);
            };
            put(approachAt::kEntry, ap.entry);
            put(approachAt::kThreshold, ap.threshold);
            put(approachAt::kTouchdown, ap.touchdown);
            put(approachAt::kAlong, ap.along);
            put(approachAt::kAcross, ap.across);
            const uint32_t approachAddress = address(approach.data());
            std::memcpy(bytes.data() + at::kApproach, &approachAddress, 4);
        }
    }
    uint32_t self() const
    {
        return address(bytes.data());
    }
    // Every field against this code's aircraft.
    void compare(const AiAircraft& a, Comparison& comparison, uint64_t call) const
    {
        for (const Field& field : fieldsOf(a))
        {
            comparison.same(field.value, readField(bytes.data(), field), field.name.c_str(), call);
        }
    }
};

// The original's waypoints' layout: the position, the speed, the kind, the count (0x12 bytes).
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

Axes randomAxes(Random& random, const TrigTables& trig)
{
    Axes axes = identityAxes();
    turnHeading(trig, axes, static_cast<int16_t>(random.range(-0x8000, 0x7FFF)));
    if (random.chance(80))
    {
        turnPitch(trig, axes, static_cast<int16_t>(random.chance(20) ? 0 : random.range(-0x1000, 0x1000)));
        turnRoll(trig, axes, static_cast<int16_t>(random.chance(20) ? 0 : random.range(-0x6000, 0x6000)));
    }
    else if (random.chance(30))
    {
        // The nose straight up or down.
        turnPitch(trig, axes, random.chance(50) ? 0x1000 : -0x1000);
    }
    return axes;
}

Vector3s randomShort(Random& random, int32_t limit)
{
    return {static_cast<int16_t>(random.range(-limit, limit)), static_cast<int16_t>(random.range(-limit, limit)),
            static_cast<int16_t>(random.range(-limit, limit))};
}

Vector3s randomUnit(Random& random)
{
    Vector3s v = randomShort(random, 0x4000);
    if (v.x == 0 && v.y == 0 && v.z == 0)
    {
        v.y = 0x4000;
    }
    normalize(v);
    return v;
}

// A random state of this code's aircraft (its version and type set into the world and the original).
struct State
{
    size_t version = 0;
    size_t type = 0;
};

State randomState(Random& random, AiAircraft& a)
{
    Original& o = original();
    World& world = *o.world;
    const TrigTables& trig = world.game.trigTables();
    State s;
    s.version = static_cast<size_t>(random.range(0, 3));
    s.type = static_cast<size_t>(random.range(0, 13));
    world.version = static_cast<data::MissionVersion>(s.version);
    o.put<uint32_t>(kFormatVersion, kVersions[s.version]);
    a.typeIndex = s.type;
    a.pose.axes = randomAxes(random, trig);
    for (size_t i = 0; i < 3; ++i)
    {
        a.poseFine.axes.axis[i] = toFine(a.pose.axes.axis[i]);
        if (random.chance(30))
        {
            a.poseFine.axes.axis[i].x += random.range(-7, 7);
            a.poseFine.axes.axis[i].z += random.range(-7, 7);
        }
    }
    a.pose.position = {random.range(-0x400000, 0x400000), random.range(0, 20000), random.range(-0x400000, 0x400000)};
    a.poseFine.position = positionToFine(a.pose.position);
    a.poseFine.position.x += random.range(0, 7);
    a.speed = random.chance(3) ? random.range(-1, 1) : random.range(60, 1200);
    a.velocity = randomShort(random, 400);
    a.aircraftVelocity = randomShort(random, 1000);
    a.alpha = static_cast<int16_t>(random.range(-40, 120));
    a.beta = static_cast<int16_t>(random.range(-10, 10));
    a.indicatedSpeed = static_cast<int16_t>(random.range(0, 1000));
    a.mach = static_cast<int16_t>(random.range(0, 5000));
    a.rates = randomShort(random, random.chance(50) ? 0x40 : 0x400);
    a.wantedRates = randomShort(random, random.chance(50) ? 0x40 : 0x400);
    a.toPoint = randomUnit(random);
    a.wantedUp = random.chance(30) ? Vector3s{0, 0x4000, 0} : randomUnit(random);
    a.turnStep = random.chance(5) ? random.range(0, 5) : random.range(1, 4);
    a.manoeuvre = random.chance(5) ? random.range(0, 5) : random.range(0, 3);
    a.manoeuvreTime = random.range(-3, 20);
    a.nearPoint = random.range(0, 2);
    a.pitchLimit = random.range(30, 400);
    a.slowIn = random.chance(50) ? 0 : random.range(1, 15);
    a.aiFlags = static_cast<uint32_t>(random.range(0, 0x3FF));
    a.wantedHeight = random.range(0, 16000);
    a.trimAlpha = random.range(-100, 200);
    a.modeStep = random.range(0, 3);
    a.startHeight = random.range(0, 16000);
    a.collision.flags = static_cast<uint8_t>(random.range(0, 15));
    return s;
}

Vector3i randomPoint(Random& random, const AiAircraft& a)
{
    const int32_t reach = random.chance(30) ? 3000 : 200000;
    return {a.pose.position.x + random.range(-reach, reach), random.range(0, 16000),
            a.pose.position.z + random.range(-reach, reach)};
}

constexpr uint64_t kCalls = 200000;

// Runs one routine over random states: `ours` runs this code's, `args` gives the original's arguments.
template <typename Ours, typename Args>
void compareRoutine(const char* name, uint32_t routine, Ours ours, Args args, bool compareResult = true)
{
    if (!available())
    {
        return;
    }
    FpuAsTheGame fpu;
    Original& o = original();
    Random random;
    Comparison comparison(name);
    auto aircraft = std::make_unique<AiAircraft>();
    OriginalAircraft theirs;
    std::array<Waypoint, 2> route{};
    std::array<OriginalWaypoint, 2> theirRoute{};
    for (uint64_t call = 0; call < kCalls; ++call)
    {
        AiAircraft& a = *aircraft;
        const State s = randomState(random, a);
        Vector3i point = randomPoint(random, a);
        for (size_t i = 0; i < route.size(); ++i)
        {
            route[i].position = randomPoint(random, a);
            route[i].kind = static_cast<int16_t>(random.chance(50) ? random.range(0xB, 0xC) : random.range(0, 0xF));
            theirRoute[i] = {route[i].position.x, route[i].position.y, route[i].position.z, 0, route[i].kind, 0};
        }
        a.route = route.data();
        a.waypoint = static_cast<int16_t>(random.range(0, 1));
        theirs.from(a, s.type, theirRoute.data());
        std::array<uint32_t, 2> stack{};
        const uint32_t count = args(a, point, stack);
        comparison.call();
        const OriginalResult result = o.image.callThis(routine, theirs.self(), stack.data(), count);
        const int32_t ourResult = ours(*o.world, a, point);
        if (result.exception != 0)
        {
            comparison.skip();
            continue;
        }
        if (compareResult)
        {
            comparison.same(ourResult, static_cast<int32_t>(result.eax), "the result", call);
        }
        theirs.compare(a, comparison, call);
    }
    comparison.check();
}

uint32_t noArguments(const AiAircraft&, const Vector3i&, std::array<uint32_t, 2>&)
{
    return 0;
}

uint32_t pointArgument(const AiAircraft&, const Vector3i& point, std::array<uint32_t, 2>& stack)
{
    stack[0] = address(&point);
    return 1;
}

// The fields the modes and the pursuit read beside randomState's: the switches from rest (the clock 0 in both), the
// mode, the flight's fields, the timers and the target's measures.
void randomModeState(Random& random, AiAircraft& a)
{
    a.switches = Switches{};
    a.switches.on = static_cast<uint16_t>(random.range(0, 0x7F));
    // (Not the landing: the original's measure reads its approach then.)
    a.mode = random.chance(50) ? kAiFormation : (random.chance(50) ? kAiAirCombat : kAiRoute);
    a.modeStep = random.range(1, 5);
    a.phase = random.range(1, 5);
    a.turnStep = random.range(1, 4);
    a.manoeuvre = random.chance(20) ? 0 : random.range(1, 0x15);
    a.manoeuvreTime = random.chance(30) ? 0 : random.range(-3, 0x80);
    a.reaimIn = random.chance(50) ? 0 : random.range(1, 20);
    a.reactionTime = random.range(0x10, 0x80);
    a.skillShift = random.range(0, 3);
    a.maxSpeed = random.range(300, 1500);
    a.minSpeed = random.range(100, 400);
    a.wantedSpeed = random.range(0, 1200);
    a.joinId = 0;
    a.tailId = static_cast<uint16_t>(random.chance(50) ? 0 : random.range(1, 100));
    a.flightFlags = static_cast<uint16_t>(random.range(0, 0x7F) & ~(kFlightCanLead | kFlightOrderRoute));
    // An aircraft in the world; now and then one that does not move.
    a.flags = kObjectMovingParts | kObjectAlive | kObjectAircraft;
    if (random.chance(10))
    {
        a.flags &= ~kObjectMoving;
    }
    a.targetRange = random.range(1, 0x1000);
    a.rangeRate = random.range(-400, 400);
    a.targetCos = random.range(-0x4000, 0x4000);
    a.aspectCos = random.range(-0x4000, 0x4000);
    a.searchIn = random.range(-2, 0x90);
    a.radarIn = random.range(0, 20);
    a.lockTime = random.range(0, 20);
    a.missileTime = random.chance(50) ? 0 : random.range(1, 20);
    a.waypointCount = 2;
    a.leader = nullptr;
    a.approachSlot = -1;
}

// The map's region is not in the original's image here (its call faults past the guard): the states keep away from
// it. The engagement's break under a target out of air combat asks it only within 0x3E00 in height: the other one
// farther above or below.
void awayFromTheGroundInEngage(Random& random, AiAircraft& a, AiAircraft& b)
{
    if (a.mode != kAiFormation)
    {
        const int32_t apart = random.range(0x3E00, 0xC000);
        b.pose.position.y = random.chance(50) ? x86::add(a.pose.position.y, apart) : x86::sub(a.pose.position.y, apart);
        b.poseFine.position = positionToFine(b.pose.position);
    }
}

// The manoeuvre's climb from the ground asks it below the type's ceiling: above it; the climb-out's step 3 asks it:
// its other steps.
void aboveTheCeiling(Random& random, AiAircraft& a, AiAircraft& b)
{
    if (a.turnStep == 3)
    {
        a.turnStep = 4;
    }
    const int32_t ceiling = original().game.tables.aircraftTypes[a.typeIndex].ai.ceiling;
    a.pose.position.y = x86::add(x86::mul(ceiling, int32_t{0xC0}), random.range(0, 20000));
    a.poseFine.position = positionToFine(a.pose.position);
    awayFromTheGroundInEngage(random, a, b);
}

// The manoeuvre flown: the climb-out and the level-off are the pursuit's own, never flown by it.
void flownManoeuvre(Random& random, AiAircraft& a, AiAircraft& b)
{
    if (a.manoeuvre == kManoeuvreClimbOut || a.manoeuvre == kManoeuvreLevelOff)
    {
        a.manoeuvre = kManoeuvrePursuit;
    }
    aboveTheCeiling(random, a, b);
}

// The formation's glued phase asks it every step: the other phases; in formation, no attack ordered (M6b's).
void notGlued(Random& random, AiAircraft& a, AiAircraft& b)
{
    if (a.phase == 3)
    {
        a.phase = random.chance(50) ? 2 : 5;
    }
    a.mode = kAiFormation;
    a.flightFlags = static_cast<uint16_t>(a.flightFlags & ~kFlightOrderAttack);
    // Now and then a flight the player leads (the player's flag, set in the files above FM12 only).
    if (random.chance(30))
    {
        b.flags |= kObjectPlayer;
    }
    aboveTheCeiling(random, a, b);
}

// The landing's steps that need neither the map's region (2, the turn to the entry; 11, the runway claimed and the
// go-around's height), the airfields' table (1, the nearest approach), the object list (11) nor its flight left (16):
// the aircraft on an approach of one of FSIM.LBB's airfields, near its runway, now and then lined up with it.
void onApproach(Random& random, AiAircraft& a, AiAircraft&)
{
    static constexpr std::array<int32_t, 13> kSteps{3, 4, 5, 6, 7, 8, 9, 10, 12, 13, 14, 15, 0x11};
    Original& o = original();
    World& world = *o.world;
    const TrigTables& trig = world.game.trigTables();
    const data::AircraftTypeData& type = world.game.tables.aircraftTypes[a.typeIndex];
    a.mode = kAiLanding;
    a.modeStep = kSteps[static_cast<size_t>(random.range(0, static_cast<int32_t>(kSteps.size()) - 1))];
    a.approachSlot = random.range(0, 5);
    const Approach ap = world.airfields.approach(static_cast<size_t>(a.approachSlot), trig);
    // Short of the touchdown (or a little past it) along the runway's line, off it to either side.
    const int64_t back = random.chance(20) ? random.range(-3000, 0x9600) : random.range(-3000, 800000);
    const int64_t aside = random.chance(30) ? random.range(-400, 400) : random.range(-40000, 40000);
    a.pose.position.x =
        static_cast<int32_t>(ap.touchdown.x - ((ap.along.x * back) >> 14) + ((ap.across.x * aside) >> 14));
    a.pose.position.z =
        static_cast<int32_t>(ap.touchdown.z - ((ap.along.z * back) >> 14) + ((ap.across.z * aside) >> 14));
    a.pose.position.y = random.chance(30) ? type.groundHeight + random.range(-40, 40) : random.range(0, 0x9000);
    if (random.chance(50))
    {
        // Lined up with the runway, a little off its heading.
        a.pose.axes = identityAxes();
        turnHeading(trig, a.pose.axes,
                    -world.airfields.slot(static_cast<size_t>(a.approachSlot)).heading + random.range(-0x300, 0x300));
        turnPitch(trig, a.pose.axes, random.range(-0x200, 0x100));
        turnRoll(trig, a.pose.axes, random.range(-0x800, 0x800));
        for (size_t i = 0; i < 3; ++i)
        {
            a.poseFine.axes.axis[i] = toFine(a.pose.axes.axis[i]);
        }
    }
    a.poseFine.position = positionToFine(a.pose.position);
    if (random.chance(10))
    {
        a.speed = random.chance(50) ? 0 : random.range(1, 0x40);
    }
    // (The chute dropped on the runway is an effect, M6d's: the flare and the roll-out run on into its step.)
    if (a.modeStep >= 12 && a.modeStep <= 14 && (type.flags & 0x80) != 0 && a.speed < 0x28)
    {
        a.speed = 0x28;
    }
}

// Runs one routine that takes another aircraft (or none) over random states: the other one random too, in
// formation this one's leader.
template <typename Ours>
void compareWithOther(const char* name, uint32_t routine, Ours ours, bool passOther, bool compareResult,
                      void (*prepare)(Random&, AiAircraft&, AiAircraft&) = nullptr)
{
    if (!available())
    {
        return;
    }
    FpuAsTheGame fpu;
    Original& o = original();
    World& world = *o.world;
    world.clock = 0;
    Random random;
    Comparison comparison(name);
    auto aircraft = std::make_unique<AiAircraft>();
    auto other = std::make_unique<AiAircraft>();
    OriginalAircraft theirs;
    OriginalAircraft theirOther;
    std::array<Waypoint, 2> route{};
    std::array<OriginalWaypoint, 2> theirRoute{};
    for (uint64_t call = 0; call < kCalls; ++call)
    {
        AiAircraft& b = *other;
        const State os = randomState(random, b);
        randomModeState(random, b);
        AiAircraft& a = *aircraft;
        const State s = randomState(random, a);
        randomModeState(random, a);
        // The other one near, now and then very near.
        const int32_t reach = random.chance(50) ? 0x1000 : 0x40000;
        b.pose.position = {a.pose.position.x + random.range(-reach, reach),
                           a.pose.position.y + random.range(-reach >> 2, reach >> 2),
                           a.pose.position.z + random.range(-reach, reach)};
        b.poseFine.position = positionToFine(b.pose.position);
        for (size_t i = 0; i < route.size(); ++i)
        {
            route[i].position = randomPoint(random, a);
            route[i].kind = static_cast<int16_t>(random.range(0, 0xF));
            theirRoute[i] = {route[i].position.x, route[i].position.y, route[i].position.z, 0, route[i].kind, 0};
        }
        a.route = route.data();
        a.waypoint = static_cast<int16_t>(random.range(0, 1));
        b.route = route.data();
        if (prepare != nullptr)
        {
            prepare(random, a, b);
        }
        theirOther.from(b, os.type, theirRoute.data());
        theirs.from(a, s.type, theirRoute.data());
        if (a.mode == kAiFormation || !passOther)
        {
            a.leader = &b;
            const uint32_t leaderAt = theirOther.self();
            std::memcpy(theirs.bytes.data() + at::kLeader, &leaderAt, 4);
        }
        std::array<uint32_t, 1> stack{theirOther.self()};
        comparison.call();
        const OriginalResult result =
            o.image.callThis(routine, theirs.self(), passOther ? stack.data() : nullptr, passOther ? 1u : 0u);
        const int32_t ourResult = ours(world, a, b);
        if (result.exception != 0)
        {
            comparison.skip();
            continue;
        }
        if (compareResult)
        {
            comparison.same(ourResult, static_cast<int32_t>(result.eax), "the result", call);
        }
        theirs.compare(a, comparison, call);
        theirOther.compare(b, comparison, call);
    }
    comparison.check();
}
} // namespace

TEST_CASE("original: the AI aircraft's older move")
{
    compareRoutine(
        "oldStep", kOldStep,
        [](World& world, AiAircraft& a, const Vector3i&)
        {
            a.oldStep(world);
            return 0;
        },
        noArguments, false);
}

TEST_CASE("original: the AI aircraft's 128 Hz move")
{
    compareRoutine(
        "flightModelStep", kFlightModelStep,
        [](World& world, AiAircraft& a, const Vector3i&)
        {
            a.flightModelStep(world);
            return 0;
        },
        noArguments, false);
}

TEST_CASE("original: the AI aircraft levels its wings and rolls to the wanted up")
{
    compareRoutine(
        "levelOff", kLevelOff, [](World& world, AiAircraft& a, const Vector3i&) { return a.levelOff(world); },
        noArguments);
    compareRoutine(
        "rollToWantedUp", kRollToWantedUp,
        [](World& world, AiAircraft& a, const Vector3i&) { return a.rollToWantedUp(world); }, noArguments);
}

TEST_CASE("original: the AI aircraft climbs to a height")
{
    // The pitch: 0 (the type's climb), or one of its own.
    static int32_t pitch = 0;
    static Random choice;
    compareRoutine(
        "climbTo", kClimbTo,
        [](World& world, AiAircraft& a, const Vector3i& point) { return a.climbTo(world, point.y, pitch); },
        [](const AiAircraft&, const Vector3i& point, std::array<uint32_t, 2>& stack)
        {
            pitch = choice.chance(50) ? 0 : choice.range(-0x2000, 0x2000);
            stack[0] = static_cast<uint32_t>(point.y);
            stack[1] = static_cast<uint32_t>(pitch);
            return 2u;
        });
}

TEST_CASE("original: the AI aircraft turns to a point and flies to it")
{
    compareRoutine(
        "turnTo", kTurnTo, [](World& world, AiAircraft& a, const Vector3i& point) { return a.turnTo(world, point); },
        pointArgument);
    compareRoutine(
        "flyTo", kFlyTo, [](World& world, AiAircraft& a, const Vector3i& point) { return a.flyTo(world, point); },
        pointArgument);
}

TEST_CASE("original: the AI aircraft's route")
{
    compareRoutine(
        "modeRoute", kModeRoute, [](World& world, AiAircraft& a, const Vector3i&) { return a.modeRoute(world); },
        noArguments);
}

TEST_CASE("original: the AI aircraft measures another and chooses its manoeuvre")
{
    compareWithOther(
        "measureAspect", kMeasureAspect,
        [](World&, AiAircraft& a, const AiAircraft& other) { return a.measureAspect(other); }, true, true);
    compareWithOther(
        "engage", kEngage,
        [](World& world, AiAircraft& a, const AiAircraft& other)
        {
            a.engage(world, other);
            return 0;
        },
        true, false, awayFromTheGroundInEngage);
}

TEST_CASE("original: the AI aircraft flies its manoeuvre and pursues")
{
    compareWithOther(
        "flyManoeuvre", kFlyManoeuvre,
        [](World& world, AiAircraft& a, const AiAircraft& other)
        {
            a.flyManoeuvre(world, other);
            return 0;
        },
        true, false, flownManoeuvre);
    compareWithOther(
        "pursue", kPursue, [](World& world, AiAircraft& a, const AiAircraft& other) { return a.pursue(world, other); },
        true, true, aboveTheCeiling);
}

TEST_CASE("original: the AI aircraft pulls out near the ground and climbs out")
{
    static int32_t ground = 0;
    static Random choice;
    compareRoutine(
        "lowPullUp", kLowPullUp,
        [](World& world, AiAircraft& a, const Vector3i&) { return a.lowPullUp(world, ground); },
        [](const AiAircraft& a, const Vector3i&, std::array<uint32_t, 2>& stack)
        {
            ground = a.pose.position.y - choice.range(0, 0x8000);
            stack[0] = static_cast<uint32_t>(ground);
            return 1u;
        });
    // The climb-out's step 3 asks the map's region (none here): steps 1, 2 and 4.
    compareWithOther(
        "climbOut", kClimbOut, [](World& world, AiAircraft& a, const AiAircraft&) { return a.climbOut(world); }, false,
        true,
        [](Random&, AiAircraft& a, AiAircraft&)
        {
            if (a.turnStep == 3)
            {
                a.turnStep = 4;
            }
        });
}

TEST_CASE("original: the AI aircraft's take-off, destroyed dive and wingmen let go")
{
    compareWithOther(
        "modeTakeOff", kModeTakeOff,
        [](World& world, AiAircraft& a, const AiAircraft&) { return a.modeTakeOff(world); }, false, true);
    compareWithOther(
        "modeDestroyed", kModeDestroyed,
        [](World& world, AiAircraft& a, const AiAircraft&) { return a.modeDestroyed(world); }, false, true);
    compareWithOther(
        "modeWingmenOff", kModeWingmenOff,
        [](World& world, AiAircraft& a, const AiAircraft&) { return a.modeWingmenOff(world); }, false, true);
}

TEST_CASE("original: the AI aircraft's formation")
{
    compareWithOther(
        "modeFormation", kModeFormation,
        [](World& world, AiAircraft& a, const AiAircraft&) { return a.modeFormation(world); }, false, true, notGlued);
}

TEST_CASE("original: the AI aircraft's landing and its final approach")
{
    compareWithOther(
        "flyFinal", kFlyFinal,
        [](World& world, AiAircraft& a, const AiAircraft&)
        {
            a.flyFinal(world);
            return 0;
        },
        false, false, onApproach);
    compareWithOther(
        "modeLanding", kModeLanding,
        [](World& world, AiAircraft& a, const AiAircraft&) { return a.modeLanding(world); }, false, true, onApproach);
}

// ---- the picture's state words (scene's aiStateWords against AiAircraft_drawState) ----

namespace
{
constexpr uint32_t kDrawState = 0x449580; // thiscall (item*)
constexpr uint32_t kSimClock = 0x462B70;
constexpr uint32_t kWeaponTypeTable = 0x467D30; // 70 addresses (0: none)
constexpr uint32_t kTypeStationLayout = 0x5B;    // in a type's record: the stations' layout's address
constexpr size_t kWeaponTypeCount = 70;
namespace at
{
constexpr uint32_t kSide = 0x12;
constexpr uint32_t kNumber = 0xEA;
constexpr uint32_t kModelFlags = 0xF9;
constexpr uint32_t kSwitchesMoving = 0x109;
constexpr uint32_t kSwitchesClock = 0x10B;
constexpr uint32_t kSwitchesTravel = 0x10F;
constexpr uint32_t kStationsLayout = 0x125; // the stations (0x11D) + 8
constexpr uint32_t kStation = 0x129;        // the stations + 0xC: 12 of {count 16 bits, weapon's address}
} // namespace at
// The original's model item: its pose at 0xA (axes, then the position), its count of state words at 0x28, the words
// from 0x2A (room for 128).
constexpr size_t kItemPose = 0xA;
constexpr size_t kItemStateCount = 0x28;
constexpr size_t kItemStates = 0x2A;
constexpr size_t kItemSize = kItemStates + 2 * 128;
} // namespace

TEST_CASE("original: the AI aircraft's state words for its model")
{
    if (!available())
    {
        return;
    }
    FpuAsTheGame fpu;
    Original& o = original();
    World& world = *o.world;
    const TrigTables& trig = world.game.trigTables();
    const data::SimTables& tables = world.game.tables;
    Random random;
    Comparison comparison("drawState");
    auto aircraft = std::make_unique<AiAircraft>();
    OriginalAircraft theirs;
    std::array<Waypoint, 1> route{};
    std::array<OriginalWaypoint, 1> theirRoute{};
    auto drawn = std::make_unique<scene::DrawnObject>();
    for (uint64_t call = 0; call < kCalls; ++call)
    {
        AiAircraft& a = *aircraft;
        const State s = randomState(random, a);
        a.route = route.data();
        a.number = static_cast<uint8_t>(random.range(0, 255));
        a.side = static_cast<uint8_t>(random.range(0, 7));
        a.flags = random.chance(70) ? (a.flags | kObjectTarget) : (a.flags & ~uint32_t{kObjectTarget});
        if (random.chance(10))
        {
            a.speed = 0;
        }
        // The switches somewhere on their way, the clock some ticks on.
        Switches& sw = a.switches;
        sw.on = static_cast<uint16_t>(random.range(0, 0x7F) | (random.chance(20) ? 0x100 : 0));
        sw.moving = static_cast<uint16_t>(random.chance(30) ? 0 : random.range(0, 0x7F));
        sw.clock = random.range(0, 100000);
        for (size_t i = 0; i < sw.travel.size(); ++i)
        {
            sw.travel[i] = static_cast<int16_t>(random.range(0, tables.switchTravel[i]));
        }
        const int32_t ticks = random.chance(5) ? random.range(-3, 0) : random.range(0, 0x60);
        world.clock = static_cast<uint32_t>(sw.clock + ticks);
        // The stores: some stations empty, others a weapon type of the table.
        for (size_t n = 0; n < a.stations.station.size(); ++n)
        {
            Station& station = a.stations.station[n];
            station.weapon = -1;
            station.count = static_cast<int16_t>(random.range(0, 4));
            if (random.chance(60))
            {
                const int32_t weapon = random.range(0, static_cast<int32_t>(kWeaponTypeCount) - 1);
                if (tables.weaponTypes[static_cast<size_t>(weapon)].present)
                {
                    station.weapon = weapon;
                }
            }
        }
        theirs.from(a, s.type, theirRoute.data());
        uint8_t* object = theirs.bytes.data();
        object[at::kSide] = a.side;
        object[at::kNumber] = a.number;
        object[at::kModelFlags] = 0;
        object[at::kModelFlags + 1] = 0;
        std::memcpy(object + at::kSwitchesMoving, &sw.moving, 2);
        std::memcpy(object + at::kSwitchesClock, &sw.clock, 4);
        std::memcpy(object + at::kSwitchesTravel, sw.travel.data(), 14);
        uint32_t layout = 0;
        std::memcpy(&layout, o.image.bytesAt(kAircraftTypes + static_cast<uint32_t>(s.type) * kAircraftTypeSize +
                                             kTypeStationLayout),
                    4);
        std::memcpy(object + at::kStationsLayout, &layout, 4);
        for (size_t n = 0; n < a.stations.station.size(); ++n)
        {
            const Station& station = a.stations.station[n];
            uint32_t weapon = 0;
            if (station.weapon >= 0)
            {
                std::memcpy(&weapon, o.image.bytesAt(kWeaponTypeTable + 4 * static_cast<uint32_t>(station.weapon)), 4);
            }
            std::memcpy(object + at::kStation + 6 * n, &station.count, 2);
            std::memcpy(object + at::kStation + 6 * n + 2, &weapon, 4);
        }
        o.put<int32_t>(kSimClock, static_cast<int32_t>(world.clock));
        // The item: the composed pose's axes some turn, no words yet.
        alignas(8) std::array<uint8_t, kItemSize> item{};
        const Axes axes = randomAxes(random, trig);
        std::memcpy(item.data() + kItemPose, &axes, sizeof(Axes));
        const uint32_t itemAt = address(item.data());

        comparison.call();
        const OriginalResult result = o.image.callThis(kDrawState, theirs.self(), &itemAt, 1);
        if (result.exception != 0)
        {
            comparison.skip();
            continue;
        }
        *drawn = scene::DrawnObject{};
        scene::aiStateWords(world, a, *drawn);
        int16_t count = 0;
        std::memcpy(&count, item.data() + kItemStateCount, 2);
        comparison.same(drawn->stateCount, count, "the words' count", call);
        for (size_t i = 0; i < scene::kModelStateWords; ++i)
        {
            int16_t word = 0;
            std::memcpy(&word, item.data() + kItemStates + 2 * i, 2);
            comparison.same(drawn->states[i], word, ("word " + std::to_string(i)).c_str(), call);
        }
        // The model's turn.
        Axes turned = axes;
        CHECK(drawn->modelTurned);
        turnHeading(trig, turned, drawn->turnHeading);
        turnPitch(trig, turned, drawn->turnPitch);
        Axes theirAxes{};
        std::memcpy(&theirAxes, item.data() + kItemPose, sizeof(Axes));
        for (size_t k = 0; k < 3; ++k)
        {
            comparison.same(turned.axis[k].x, theirAxes.axis[k].x, "the item's axes", call);
            comparison.same(turned.axis[k].y, theirAxes.axis[k].y, "the item's axes", call);
            comparison.same(turned.axis[k].z, theirAxes.axis[k].z, "the item's axes", call);
        }
        // What the drawing wrote into the aircraft: its switches moved on as sim's Switches::advance moves them.
        Switches advanced = sw;
        advanced.advance(world.clock, tables.switchTravel);
        uint16_t theirMoving = 0;
        int32_t theirClock = 0;
        std::array<int16_t, 7> theirTravel{};
        std::memcpy(&theirMoving, object + at::kSwitchesMoving, 2);
        std::memcpy(&theirClock, object + at::kSwitchesClock, 4);
        std::memcpy(theirTravel.data(), object + at::kSwitchesTravel, 14);
        comparison.same(advanced.moving, theirMoving, "switches.moving", call);
        comparison.same(advanced.clock, theirClock, "switches.clock", call);
        for (size_t i = 0; i < theirTravel.size(); ++i)
        {
            comparison.same(advanced.travel[i], theirTravel[i], "switches.travel", call);
        }
    }
    comparison.check();
}
