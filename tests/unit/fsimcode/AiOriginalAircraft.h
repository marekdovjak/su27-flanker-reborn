// What the comparisons of sim's AI aircraft with the original's own routines share (AiOriginalTests.cpp,
// AiCombatOriginalTests.cpp; Windows x86 only): the places of the original's AI aircraft's fields with this code's
// value of each, random numbers, the comparison's count and the FPU as the game sets it.
#pragma once

#include "sim/AiAircraft.h"

#include <doctest/doctest.h>

#include <float.h>

#include <array>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

namespace reborn::test::aicode
{

using core::fixed::Vector3i;
using core::fixed::Vector3s;
using sim::AiAircraft;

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
constexpr uint32_t kHolds = 0x4;
constexpr uint32_t kNext = 0x8;
constexpr uint32_t kId = 0x10;
constexpr uint32_t kSide = 0x12;
constexpr uint32_t kHealth = 0x83;
constexpr uint32_t kReportedTo = 0x8B;
constexpr uint32_t kNumber = 0xEA;
constexpr uint32_t kModelFlags = 0xF9;
constexpr uint32_t kSwitchesMoving = 0x109;
constexpr uint32_t kSwitchesClock = 0x10B;
constexpr uint32_t kSwitchesTravel = 0x10F;
constexpr uint32_t kStations = 0x11D;        // emptied (16 bits)
constexpr uint32_t kSelectedWeapon = 0x11F;  // an address
constexpr uint32_t kSelectedStation = 0x123; // 16 bits
constexpr uint32_t kStationsLayout = 0x125;
constexpr uint32_t kStation = 0x129; // 12 of {count 16 bits, weapon's address}
constexpr uint32_t kTargetId = 0x179;
constexpr uint32_t kDecoyIn = 0x21A;
constexpr uint32_t kRadarMode = 0x232; // an address
constexpr uint32_t kShots = 0x236;
constexpr uint32_t kTargetFlags = 0x23A;
constexpr uint32_t kTaskMask = 0x23E;
constexpr uint32_t kTarget = 0x24A; // addresses
constexpr uint32_t kTarget2 = 0x24E;
constexpr uint32_t kThreat = 0x252;
} // namespace at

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

inline std::string text(const char* format, ...)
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

inline uint32_t address(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

inline std::optional<std::vector<uint8_t>> readWhole(const std::string& path)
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
    const char* name;
    const char* part; // of a vector: ".x"; else ""
    uint32_t place;
    uint32_t size; // 1, 2 or 4
    int64_t value;
};

inline void addVector(std::vector<Field>& out, const char* name, uint32_t place, const Vector3s& v)
{
    out.push_back({name, ".x", place, 2, v.x});
    out.push_back({name, ".y", place + 2, 2, v.y});
    out.push_back({name, ".z", place + 4, 2, v.z});
}

inline void addVector(std::vector<Field>& out, const char* name, uint32_t place, const Vector3i& v)
{
    out.push_back({name, ".x", place, 4, v.x});
    out.push_back({name, ".y", place + 4, 4, v.y});
    out.push_back({name, ".z", place + 8, 4, v.z});
}

// Every field the routines read or write.
inline std::vector<Field> fieldsOf(const AiAircraft& a)
{
    std::vector<Field> f;

    f.reserve(128);

    static constexpr std::array<const char*, 3> kAxes{"pose.axis0", "pose.axis1", "pose.axis2"};
    static constexpr std::array<const char*, 3> kFineAxes{"fine.axis0", "fine.axis1", "fine.axis2"};

    for (uint32_t i = 0; i < 3; ++i)
    {
        addVector(f, kAxes[i], at::kPose + 6 * i, a.pose.axes.axis[i]);
        addVector(f, kFineAxes[i], at::kPoseFine + 12 * i, a.poseFine.axes.axis[i]);
    }

    addVector(f, "pose.position", at::kPose + 0x12, a.pose.position);
    addVector(f, "fine.position", at::kPoseFine + 0x24, a.poseFine.position);
    f.push_back({"flags", "", at::kFlags, 4, static_cast<int32_t>(a.flags)});
    f.push_back({"speed", "", at::kSpeed, 4, a.speed});
    addVector(f, "velocity", at::kVelocity, a.velocity);
    addVector(f, "aircraftVelocity", at::kAircraftVelocity, a.aircraftVelocity);
    f.push_back({"alpha", "", at::kAlpha, 2, a.alpha});
    f.push_back({"beta", "", at::kBeta, 2, a.beta});
    f.push_back({"indicatedSpeed", "", at::kIndicatedSpeed, 2, a.indicatedSpeed});
    f.push_back({"mach", "", at::kMach, 2, a.mach});
    addVector(f, "rates", at::kRates, a.rates);
    f.push_back({"waypoint", "", at::kWaypoint, 2, a.waypoint});
    f.push_back({"waypointCount", "", at::kWaypointCount, 2, a.waypointCount});
    f.push_back({"switches.on", "", at::kSwitchesOn, 2, a.switches.on});
    f.push_back({"joinId", "", at::kJoinId, 2, a.joinId});
    f.push_back({"tailId", "", at::kTailId, 2, a.tailId});
    f.push_back({"flightFlags", "", at::kFlightFlags, 2, a.flightFlags});
    f.push_back({"collision.countdown", "", at::kCollision, 2, a.collision.countdown});
    f.push_back({"collision.flags", "", at::kCollision + 2, 1, a.collision.flags});
    f.push_back({"collision.groundIn", "", at::kCollision + 3, 1, a.collision.groundIn});
    f.push_back({"collision.cellObjectsIn", "", at::kCollision + 4, 1, a.collision.cellObjectsIn});
    f.push_back({"collision.objectsIn", "", at::kCollision + 5, 1, a.collision.objectsIn});
    f.push_back({"skillShift", "", at::kSkillShift, 4, a.skillShift});
    f.push_back({"reactionTime", "", at::kReactionTime, 4, a.reactionTime});
    f.push_back({"pitchLimitBase", "", at::kPitchLimitBase, 4, a.pitchLimitBase});
    f.push_back({"reaimIn", "", at::kReaimIn, 4, a.reaimIn});
    f.push_back({"manoeuvreTime", "", at::kManoeuvreTime, 4, a.manoeuvreTime});
    f.push_back({"fuel", "", at::kFuel, 4, a.fuel});
    f.push_back({"terrainIn", "", at::kTerrainIn, 4, a.terrainIn});
    f.push_back({"wantedHeight", "", at::kWantedHeight, 4, a.wantedHeight});
    f.push_back({"targetRange", "", at::kTargetRange, 4, a.targetRange});
    f.push_back({"rangeRate", "", at::kRangeRate, 4, a.rangeRate});
    f.push_back({"targetCos", "", at::kTargetCos, 4, a.targetCos});
    f.push_back({"aspectCos", "", at::kAspectCos, 4, a.aspectCos});
    addVector(f, "toPoint", at::kToPoint, a.toPoint);
    addVector(f, "wantedUp", at::kWantedUp, a.wantedUp);
    f.push_back({"wantedSpeed", "", at::kWantedSpeed, 4, a.wantedSpeed});
    f.push_back({"pitchLimit", "", at::kPitchLimit, 4, a.pitchLimit});
    f.push_back({"minSpeed", "", at::kMinSpeed, 4, a.minSpeed});
    f.push_back({"maxSpeed", "", at::kMaxSpeed, 4, a.maxSpeed});
    f.push_back({"modeStep", "", at::kModeStep, 4, a.modeStep});
    f.push_back({"nearPoint", "", at::kNearPoint, 4, a.nearPoint});
    f.push_back({"manoeuvre", "", at::kManoeuvre, 4, a.manoeuvre});
    f.push_back({"phase", "", at::kPhase, 4, a.phase});
    f.push_back({"turnStep", "", at::kTurnStep, 4, a.turnStep});
    f.push_back({"slowIn", "", at::kSlowIn, 4, a.slowIn});
    f.push_back({"accel", "", at::kAccel, 4, a.accel});
    f.push_back({"trimAlpha", "", at::kTrimAlpha, 4, a.trimAlpha});
    addVector(f, "wantedRates", at::kWantedRates, a.wantedRates);
    f.push_back({"targetDistance", "", at::kTargetDistance, 4, a.targetDistance});
    f.push_back({"startHeight", "", at::kStartHeight, 4, a.startHeight});
    addVector(f, "aimPoint", at::kAimPoint, a.aimPoint);
    f.push_back({"finalDistance", "", at::kFinalDistance, 4, a.finalDistance});
    f.push_back({"aiFlags", "", at::kAiFlags, 4, static_cast<int32_t>(a.aiFlags)});
    f.push_back({"searchIn", "", at::kSearchIn, 4, a.searchIn});
    f.push_back({"radarIn", "", at::kRadarIn, 4, a.radarIn});
    f.push_back({"lockTime", "", at::kLockTime, 4, a.lockTime});
    f.push_back({"missileTime", "", at::kMissileTime, 4, a.missileTime});
    f.push_back({"mode", "", at::kMode, 4, a.mode});
    f.push_back({"targetId", "", at::kTargetId, 2, a.targetId});
    f.push_back({"decoyIn", "", at::kDecoyIn, 4, a.decoyIn});
    f.push_back({"shots", "", at::kShots, 4, a.shots});
    f.push_back({"targetFlags", "", at::kTargetFlags, 4, static_cast<int32_t>(a.targetFlags)});
    f.push_back({"taskMask", "", at::kTaskMask, 4, static_cast<int32_t>(a.taskMask)});

    return f;
}

inline int64_t readField(const uint8_t* object, const Field& field)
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

// A field's value against the original's.
inline void compareField(const Field& field, const uint8_t* object, const std::string& whose, Comparison& c,
                         uint64_t call)
{
    const int64_t theirs = readField(object, field);

    if (field.value != theirs)
    {
        c.same(field.value, theirs, (whose + field.name + field.part).c_str(), call);
    }
}

inline void writeField(uint8_t* object, const Field& field)
{
    const int32_t v = static_cast<int32_t>(field.value);

    std::memcpy(object + field.place, &v, field.size);
}

} // namespace reborn::test::aicode
