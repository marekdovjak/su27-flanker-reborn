// sim's flight model against the original's own routines, run from the player's FSIM.LBB (Windows x86, with the game
// folder given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): the atmosphere and the wind, the
// engines' three steps and their thrust and fuel, the controls with the autopilot, and the regimes' steps (the wheels,
// flight, slow and falling, the departure, the Cobra, destroyed) over random states (.claude/docs/flight-model.md
// "Tests"). The original's routines read the player's aircraft and the flight model's globals at their places in the
// image: the tests write the same state there and into this code's aircraft, run both and compare what they change.
#include "core/Pose.h"
#include "data/FsimTables.h"
#include "data/SimTables.h"
#include "sim/Airfields.h"
#include "sim/Atmosphere.h"
#include "sim/GameData.h"
#include "sim/World.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <float.h>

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
// The routines' places in SCE 1.5's FSIM.LBB (all thiscall).
constexpr uint32_t kAtmosphereAt = 0x414F00;  // this (atmosphere; short* mach, int* density, altitude, speed)
constexpr uint32_t kWindAt = 0x414F80;        // this (atmosphere; Vec3i* position, int* turbulence, Vec3s* wind)
constexpr uint32_t kEngineStopped = 0x4021D0; // this (flight data; engine)
constexpr uint32_t kEngineBurning = 0x402370;
constexpr uint32_t kEngineRun = 0x402410;
constexpr uint32_t kThrustAndFuel = 0x402650;  // this (flight data): the fuel burnt
constexpr uint32_t kControlsUpdate = 0x414DC0; // this (the controls)
constexpr uint32_t kRegimeGround = 0x405260;   // this (the player's aircraft): 0, or 2 the flight ends
constexpr uint32_t kRegimeFlight = 0x405650;
constexpr uint32_t kRegimeDeparture = 0x406460;
constexpr uint32_t kRegimeCobra = 0x4067A0;
constexpr uint32_t kRegimeDestroyed = 0x406980;

// The globals.
constexpr uint32_t kPlayer = 0x481D50;
constexpr uint32_t kFlightData = 0x463C50;
constexpr uint32_t kAtmosphere = 0x465770;
constexpr uint32_t kControls = 0x481B58;
constexpr uint32_t kPilotInput = 0x462A34; // pitch, roll, rudder, throttle, then the trims at +6.. (shorts)
constexpr uint32_t kStatusLamps = 0x481D34;
constexpr uint32_t kFailures = 0x4820E0;
constexpr uint32_t kSimClock = 0x462B70;
constexpr uint32_t kEngineSpinning = 0x4623E8;        // 2 shorts
constexpr uint32_t kEngineBurnt = 0x4623EC;           // 2 shorts
constexpr uint32_t kEngineFireTemperature = 0x47E8D8; // set by the start-up, 0 in the file
constexpr uint32_t kNavigationApproach = 0x482094;    // a pointer: the approach's entry point at +0x1C
constexpr uint32_t kSwitchDrag = 0x481D18;            // then the lift, the pitch moment, the wheel brakes
constexpr uint32_t kCobraRate = 0x46244C;
constexpr uint32_t kCobraPhase = 0x462450;
constexpr uint32_t kFormatVersion = 0x4643F8;
constexpr uint32_t kLenientLanding = 0x464400;
constexpr uint32_t kFlightEnd = 0x47BAC0;
constexpr uint32_t kFtolImport = 0x51C488;
constexpr uint32_t kFm10 = 0x30314D46; // "FM10"
constexpr uint32_t kFm15 = 0x35314D46;

// The player's aircraft's fields in the original's object.
namespace at
{
constexpr uint32_t kPose = 0x13; // axes, then the position at +0x12
constexpr uint32_t kPoseFine = 0x4F;
constexpr uint32_t kSpeed = 0x91;
constexpr uint32_t kVelocity = 0x95;
constexpr uint32_t kAlpha = 0xEB;
constexpr uint32_t kBeta = 0xED;
constexpr uint32_t kMach = 0xF1;
constexpr uint32_t kRates = 0xF3;
constexpr uint32_t kSwitchesOn = 0x107;
constexpr uint32_t kBank = 0x1B2;
constexpr uint32_t kPitch = 0x1B6;
constexpr uint32_t kRegime = 0x1D8;
constexpr uint32_t kAlphaTarget = 0x1DC;
constexpr uint32_t kBetaTarget = 0x1E0;
constexpr uint32_t kAirfield = 0x1E8;
constexpr uint32_t kAlphaRate = 0x1EC;
constexpr uint32_t kBetaDelta = 0x1F0;
constexpr uint32_t kSpeedFine = 0x1F4;
constexpr uint32_t kAirVelocity = 0x1F8;
constexpr uint32_t kOldPosition = 0x204;
constexpr uint32_t kFmPosition = 0x210;
constexpr uint32_t kFmPose = 0x21C;
constexpr uint32_t kPath = 0x23A;
constexpr uint32_t kFmPoseFine = 0x276;
constexpr uint32_t kPathFine = 0x2A6;
constexpr uint32_t kBodyAxes = 0x2D6;
constexpr uint32_t kAccel = 0x2F4;
constexpr uint32_t kAltitude = 0x300;
constexpr uint32_t kAirDensity = 0x304;
constexpr uint32_t kDynamicPressure = 0x308;
constexpr uint32_t kQScaled = 0x30C;
constexpr uint32_t kPressureControl = 0x310;
constexpr uint32_t kThrust = 0x314;
constexpr uint32_t kPerMass = 0x31C;
constexpr uint32_t kPerMass4 = 0x320;
constexpr uint32_t kEmptyMassRatio = 0x32C;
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
    uint32_t state_ = 0x2F6B1D3Bu;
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

    // A field compared: the first difference of a call is named, the call counted once.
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

    uint64_t calls() const
    {
        return calls_;
    }

    void check() const
    {
        MESSAGE(std::string(name_) << ": " << calls_ << " calls, " << skipped_ << " skipped (a division fault)");

        if (differences_ != 0)
        {
            MESSAGE(std::string(name_) << ": " << differences_ << " differ, the first: " << first_);
        }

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

    template <typename T>
    T get(uint32_t place)
    {
        T value{};

        std::memcpy(&value, image.bytesAt(place), sizeof(T));

        return value;
    }

    // The address the image's routines see for a place of the image.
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

        // What the original's start-up sets: the fire's temperature; the _ftol import, pointed at MSVCRT's own (the
        // fine normalisation of the falling regime calls it).
        o->put<int32_t>(kEngineFireTemperature, 0x337);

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

// The x87 FPU set as the original's start-up sets it for the time of a test: a double's precision, rounding to
// nearest (the fine normalisation's root).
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

// Random axes: the identity turned by three random angles.
Axes randomAxes(Random& random, const TrigTables& trig)
{
    Axes axes{};

    axes.axis[0] = {kOne14, 0, 0};
    axes.axis[1] = {0, kOne14, 0};
    axes.axis[2] = {0, 0, kOne14};
    turnHeading(trig, axes, static_cast<int16_t>(random.range(-0x8000, 0x7FFF)));
    turnPitch(trig, axes, static_cast<int16_t>(random.range(-0x4000, 0x4000)));
    turnRoll(trig, axes, static_cast<int16_t>(random.range(-0x8000, 0x7FFF)));

    return axes;
}

AxesFine fineAxes(const Axes& axes)
{
    AxesFine fine{};

    for (size_t i = 0; i < 3; ++i)
    {
        fine.axis[i] = toFine(axes.axis[i]);
    }

    return fine;
}

Vector3s randomShort(Random& random, int32_t limit)
{
    return {static_cast<int16_t>(random.range(-limit, limit)), static_cast<int16_t>(random.range(-limit, limit)),
            static_cast<int16_t>(random.range(-limit, limit))};
}

// The player's state the regimes read, made at random, written into this code's aircraft and the original's.
struct RegimeState
{
    int32_t regime = 0;
    Pose pose{};
    PoseFine poseFine{};
    Pose fmPose{};
    PoseFine fmPoseFine{};
    Axes path{};
    AxesFine pathFine{};
    Axes bodyAxes{};
    int32_t speed = 0;
    Vector3s velocity{};
    int16_t alpha = 0;
    int16_t beta = 0;
    int16_t mach = 0;
    Vector3s rates{};
    uint16_t switchesOn = 0;
    int32_t alphaTarget = 0;
    int32_t betaTarget = 0;
    int32_t airfield = 0;
    int32_t alphaRate = 0;
    int32_t betaDelta = 0;
    int32_t speedFine = 0;
    Vector3s airVelocity{};
    Vector3i oldPosition{};
    Vector3i fmPosition{};
    Vector3s accel{};
    int32_t airDensity = 0;
    int32_t dynamicPressure = 0;
    int32_t qScaled = 0;
    int32_t pressureControl = 0;
    int32_t thrust = 0;
    int32_t perMass = 0;
    int32_t perMass4 = 0;
    int32_t emptyMassRatio = 0;
    // The globals.
    Aerodynamics aero{};
    int32_t engineDragMean = 0;
    int32_t meanThrust = 0;
    SwitchEffects switchEffects{};
    int32_t wheelBrake = 0;
    Controls controls{};
    uint32_t lamps = 0;
    uint32_t failures = 0;
    int32_t cobraPhase = 0;
    int32_t cobraRate = 0;
    bool fm10 = false;
    uint16_t lenientLanding = 0;
};

RegimeState randomRegimeState(Random& random, const TrigTables& trig, const World& world, int32_t regime)
{
    RegimeState s;

    s.regime = regime;
    s.fmPose.axes = randomAxes(random, trig);
    s.path = transpose(s.fmPose.axes);
    s.fmPoseFine.axes = fineAxes(s.fmPose.axes);
    s.pathFine = transpose(s.fmPoseFine.axes);
    s.pose.axes = randomAxes(random, trig);
    s.poseFine.axes = fineAxes(s.pose.axes);
    s.bodyAxes = randomAxes(random, trig);

    // High above the ground: no touchdown, no crash.
    s.fmPose.position = {random.range(-2000000, 2000000), random.range(20000, 400000), random.range(-2000000, 2000000)};
    s.pose.position = s.fmPose.position;
    s.poseFine.position = {s.pose.position.x * 8, s.pose.position.y * 8, s.pose.position.z * 8};
    s.fmPoseFine.position = s.poseFine.position;
    s.speed = random.range(0, 900);
    s.velocity = randomShort(random, 2000);
    s.alpha = static_cast<int16_t>(random.chance(70) ? random.range(-0x600, 0x900) : random.range(-0x2000, 0x2000));
    s.beta = static_cast<int16_t>(random.chance(70) ? random.range(-0x300, 0x300) : random.range(-0x1000, 0x1000));
    s.mach = static_cast<int16_t>(random.range(0, 0x2400));
    s.rates = randomShort(random, 0x600);
    s.switchesOn = static_cast<uint16_t>(random.range(0, 0x3FF));
    s.alphaTarget = random.range(-0x1000, 0x1000);
    s.betaTarget = random.range(-0x800, 0x800);
    s.alphaRate = random.range(-0x400, 0x400);
    s.betaDelta = random.range(-0x40, 0x40);
    s.speedFine = random.chance(10) ? random.range(-0x1000, -1) : random.range(0, 900 << 14);
    s.airVelocity = randomShort(random, 1500);
    s.oldPosition = {random.range(-8000000, 8000000), random.range(0, 1600000), random.range(-8000000, 8000000)};
    s.fmPosition = {random.range(-60000000, 60000000), random.range(0, 12000000), random.range(-60000000, 60000000)};
    s.accel = randomShort(random, 0x400);
    s.airDensity = random.range(0x400, 0x1000);
    s.dynamicPressure = random.range(0, 400000);
    s.qScaled = random.chance(30) ? random.range(0, 0x200) : random.range(0, 0x3000);
    s.pressureControl = random.range(0, 0x3000);
    s.thrust = random.range(0, 0x200);
    s.perMass = random.range(1, 0x400);
    s.perMass4 = random.range(4, 0x1000);
    s.emptyMassRatio = random.range(0x2000, 0x4000);

    const data::FlightModelTables& tables = world.game.tables.flight;

    s.aero.betaSideForce = tables.betaSideForce;
    s.aero.rudderYaw = tables.rudderYaw;
    s.aero.pitchStabilityBase = tables.pitchStabilityBase;
    s.aero.pitchDamping = tables.pitchDamping;
    s.aero.groundLift = tables.groundLift;
    s.aero.groundPitch = tables.groundPitch;
    s.aero.zeroLiftDrag = random.range(0, 300);
    s.aero.inducedDrag = random.range(0, 0x3000);
    s.aero.liftSlopeBase = random.range(0x4000, 0x8000);
    s.aero.pitchMoment = random.range(-0x200, 0x400);
    s.aero.liftSlope = random.range(0x4000, 0x8000);
    s.aero.pitchStability = random.range(-0x8000, -0x2000);
    s.aero.zeroLiftAlpha = random.range(-0x80, 0x80);
    s.aero.storesDrag = random.range(0, 200);
    s.aero.rollGain = random.range(0x400, 0x1800);
    s.aero.alphaLimit = random.range(0x300, 0x900);
    s.engineDragMean = random.range(0, 100);
    s.meanThrust = random.range(0, 0x4000);
    s.switchEffects = {random.range(0, 500), random.range(0, 0x300), random.range(-0x300, 0x300)};
    s.wheelBrake = random.chance(50) ? 0x800 : 0;
    s.controls.pitch = static_cast<int16_t>(random.range(-0x1000, 0x800));
    s.controls.roll = static_cast<int16_t>(random.range(-0x1000, 0x1000));
    s.controls.rudder = static_cast<int16_t>(random.range(-0x11F8, 0x11F8));
    s.controls.throttle = static_cast<int16_t>(random.range(0, 0x1000));
    s.lamps = random.chance(20) ? static_cast<uint32_t>(random.range(0, 0x1FFF)) : 0;
    s.failures = random.chance(20) ? static_cast<uint32_t>(random.range(0, 0x1FFF)) : 0;
    s.cobraPhase = random.range(0, 2);
    s.cobraRate = random.range(0, 0x100);
    s.fm10 = random.chance(50);
    s.lenientLanding = static_cast<uint16_t>(random.range(0, 1));

    return s;
}

// A short pose into the original's layout (the position right after the axes).
void putPose(Original& o, uint32_t place, const Pose& pose)
{
    o.put(place, pose.axes);
    o.put(place + 0x12, pose.position);
}

Pose getPose(Original& o, uint32_t place)
{
    Pose pose{};

    pose.axes = o.get<Axes>(place);
    pose.position = o.get<Vector3i>(place + 0x12);

    return pose;
}

void writeOurs(World& world, const RegimeState& s)
{
    PlayerAircraft& p = world.player;

    p.regime = s.regime;
    p.pose = s.pose;
    p.poseFine = s.poseFine;
    p.fmPose = s.fmPose;
    p.fmPoseFine = s.fmPoseFine;
    p.path = s.path;
    p.pathFine = s.pathFine;
    p.bodyAxes = s.bodyAxes;
    p.speed = s.speed;
    p.velocity = s.velocity;
    p.alpha = s.alpha;
    p.beta = s.beta;
    p.mach = s.mach;
    p.rates = s.rates;
    p.switches.on = s.switchesOn;
    p.alphaTarget = s.alphaTarget;
    p.betaTarget = s.betaTarget;
    p.airfield = s.airfield;
    p.alphaRate = s.alphaRate;
    p.betaDelta = s.betaDelta;
    p.speedFine = s.speedFine;
    p.airVelocity = s.airVelocity;
    p.oldPosition = s.oldPosition;
    p.fmPosition = s.fmPosition;
    p.accel = s.accel;
    p.airDensity = s.airDensity;
    p.dynamicPressure = s.dynamicPressure;
    p.qScaled = s.qScaled;
    p.pressureControl = s.pressureControl;
    p.thrust = s.thrust;
    p.pressurePerMass = s.perMass;
    p.pressurePerMass4 = s.perMass4;
    p.emptyMassRatio = s.emptyMassRatio;
    p.aero = s.aero;
    p.engines.dragMean = s.engineDragMean;
    p.engines.meanThrust = s.meanThrust;
    p.switchEffects = s.switchEffects;
    p.wheelBrake = s.wheelBrake;
    p.controls = s.controls;
    p.lamps = s.lamps;
    p.failures = s.failures;
    p.cobraPhase = s.cobraPhase;
    p.cobraRate = s.cobraRate;
    world.version = s.fm10 ? data::MissionVersion::FM10 : data::MissionVersion::FM15;
    world.lenientLanding = s.lenientLanding;
    world.flightEnd = kFlightOn;
}

void writeTheirs(Original& o, const RegimeState& s)
{
    putPose(o, kPlayer + at::kPose, s.pose);
    o.put(kPlayer + at::kPoseFine, s.poseFine);
    putPose(o, kPlayer + at::kFmPose, s.fmPose);
    o.put(kPlayer + at::kFmPoseFine, s.fmPoseFine);
    o.put(kPlayer + at::kPath, s.path);
    o.put(kPlayer + at::kPathFine, s.pathFine);
    o.put(kPlayer + at::kBodyAxes, s.bodyAxes);
    o.put(kPlayer + at::kSpeed, s.speed);
    o.put(kPlayer + at::kVelocity, s.velocity);
    o.put(kPlayer + at::kAlpha, s.alpha);
    o.put(kPlayer + at::kBeta, s.beta);
    o.put(kPlayer + at::kMach, s.mach);
    o.put(kPlayer + at::kRates, s.rates);
    o.put(kPlayer + at::kSwitchesOn, s.switchesOn);
    o.put(kPlayer + at::kRegime, s.regime);
    o.put(kPlayer + at::kAlphaTarget, s.alphaTarget);
    o.put(kPlayer + at::kBetaTarget, s.betaTarget);

    // The airfield as the original holds it: its record's address, from the slots' table.
    o.put(kPlayer + at::kAirfield,
          o.get<uint32_t>(data::kAirfieldSlotsAddress + 4 * static_cast<uint32_t>(s.airfield)));
    o.put(kPlayer + at::kAlphaRate, s.alphaRate);
    o.put(kPlayer + at::kBetaDelta, s.betaDelta);
    o.put(kPlayer + at::kSpeedFine, s.speedFine);
    o.put(kPlayer + at::kAirVelocity, s.airVelocity);
    o.put(kPlayer + at::kOldPosition, s.oldPosition);
    o.put(kPlayer + at::kFmPosition, s.fmPosition);
    o.put(kPlayer + at::kAccel, s.accel);
    o.put(kPlayer + at::kAirDensity, s.airDensity);
    o.put(kPlayer + at::kDynamicPressure, s.dynamicPressure);
    o.put(kPlayer + at::kQScaled, s.qScaled);
    o.put(kPlayer + at::kPressureControl, s.pressureControl);
    o.put(kPlayer + at::kThrust, s.thrust);
    o.put(kPlayer + at::kPerMass, s.perMass);
    o.put(kPlayer + at::kPerMass4, s.perMass4);
    o.put(kPlayer + at::kEmptyMassRatio, s.emptyMassRatio);

    const std::array<int32_t, 10> aero{
        s.aero.zeroLiftDrag,   s.aero.inducedDrag,   s.aero.liftSlopeBase, s.aero.pitchMoment, s.aero.liftSlope,
        s.aero.pitchStability, s.aero.zeroLiftAlpha, s.aero.storesDrag,    s.aero.rollGain,    s.aero.alphaLimit};

    o.put(kFlightData + 0x74, aero);
    o.put(kFlightData + 0x20, s.engineDragMean);
    o.put(kFlightData + 0x2C, s.meanThrust);

    const std::array<int32_t, 4> switches{s.switchEffects.drag, s.switchEffects.lift, s.switchEffects.pitchMoment,
                                          s.wheelBrake};

    o.put(kSwitchDrag, switches);
    o.put(kControls + 0x18, s.controls.pitch);
    o.put(kControls + 0x1A, s.controls.roll);
    o.put(kControls + 0x1C, s.controls.rudder);
    o.put(kControls + 0x1E, s.controls.throttle);
    o.put(kStatusLamps, s.lamps);
    o.put(kFailures, s.failures);
    o.put(kCobraPhase, s.cobraPhase);
    o.put(kCobraRate, s.cobraRate);
    o.put(kFormatVersion, s.fm10 ? kFm10 : kFm15);
    o.put(kLenientLanding, s.lenientLanding);
    o.put(kFlightEnd, int32_t{0});
}

void compareVector(Comparison& c, const Vector3s& ours, const Vector3s& theirs, const char* field, uint64_t call)
{
    c.same(ours.x, theirs.x, field, call);
    c.same(ours.y, theirs.y, field, call);
    c.same(ours.z, theirs.z, field, call);
}

void compareVector(Comparison& c, const Vector3i& ours, const Vector3i& theirs, const char* field, uint64_t call)
{
    c.same(ours.x, theirs.x, field, call);
    c.same(ours.y, theirs.y, field, call);
    c.same(ours.z, theirs.z, field, call);
}

template <typename A>
void compareAxes(Comparison& c, const A& ours, const A& theirs, const char* field, uint64_t call)
{
    for (size_t i = 0; i < 3; ++i)
    {
        compareVector(c, ours.axis[i], theirs.axis[i], field, call);
    }
}

void compareRegime(Comparison& c, Original& o, const World& world, int32_t result, int32_t theirResult, uint64_t call)
{
    const PlayerAircraft& p = world.player;
    const uint32_t P = kPlayer;

    c.same(result, theirResult, "result", call);
    c.same(world.flightEnd, o.get<int32_t>(kFlightEnd), "flightEnd", call);

    if (result != 0)
    {
        return; // the flight ended: the rest is the step's (the outside view)
    }

    c.same(p.regime, o.get<int32_t>(P + at::kRegime), "regime", call);
    c.same(p.alpha, o.get<int16_t>(P + at::kAlpha), "alpha", call);
    c.same(p.beta, o.get<int16_t>(P + at::kBeta), "beta", call);
    compareVector(c, p.rates, o.get<Vector3s>(P + at::kRates), "rates", call);
    c.same(p.alphaTarget, o.get<int32_t>(P + at::kAlphaTarget), "alphaTarget", call);
    c.same(p.betaTarget, o.get<int32_t>(P + at::kBetaTarget), "betaTarget", call);
    c.same(p.alphaRate, o.get<int32_t>(P + at::kAlphaRate), "alphaRate", call);
    c.same(p.betaDelta, o.get<int32_t>(P + at::kBetaDelta), "betaDelta", call);
    c.same(p.speedFine, o.get<int32_t>(P + at::kSpeedFine), "speedFine", call);
    c.same(p.speed, o.get<int32_t>(P + at::kSpeed), "speed", call);
    c.same(p.pressurePerMass, o.get<int32_t>(P + at::kPerMass), "pressurePerMass", call);
    compareVector(c, p.accel, o.get<Vector3s>(P + at::kAccel), "accel", call);
    compareVector(c, p.airVelocity, o.get<Vector3s>(P + at::kAirVelocity), "airVelocity", call);
    compareVector(c, p.oldPosition, o.get<Vector3i>(P + at::kOldPosition), "oldPosition", call);
    compareVector(c, p.fmPosition, o.get<Vector3i>(P + at::kFmPosition), "fmPosition", call);
    compareAxes(c, p.path, o.get<Axes>(P + at::kPath), "path", call);
    compareAxes(c, p.pathFine, o.get<AxesFine>(P + at::kPathFine), "pathFine", call);

    const Pose fmPose = getPose(o, P + at::kFmPose);

    compareAxes(c, p.fmPose.axes, fmPose.axes, "fmPose.axes", call);
    compareVector(c, p.fmPose.position, fmPose.position, "fmPose.position", call);

    const PoseFine fmPoseFine = o.get<PoseFine>(P + at::kFmPoseFine);

    compareAxes(c, p.fmPoseFine.axes, fmPoseFine.axes, "fmPoseFine.axes", call);

    const Pose pose = getPose(o, P + at::kPose);

    compareAxes(c, p.pose.axes, pose.axes, "pose.axes", call);
    compareVector(c, p.pose.position, pose.position, "pose.position", call);

    const PoseFine poseFine = o.get<PoseFine>(P + at::kPoseFine);

    compareAxes(c, p.poseFine.axes, poseFine.axes, "poseFine.axes", call);
    compareVector(c, p.poseFine.position, poseFine.position, "poseFine.position", call);
    c.same(p.cobraPhase, o.get<int32_t>(kCobraPhase), "cobraPhase", call);
}

// One regime over many random states; `adjust` sets what the regime needs of the state.
template <typename Adjust>
void compareRegimes(const char* name, uint32_t routine, int32_t regime, uint64_t count, Adjust adjust)
{
    Original& o = original();
    World& world = *o.world;
    const TrigTables trig = o.game.trigTables();
    Random random;
    Comparison c(name);
    const FpuAsTheGame fpu;

    for (uint64_t call = 0; call < count; ++call)
    {
        RegimeState s = randomRegimeState(random, trig, world, regime);

        adjust(random, s);
        writeOurs(world, s);
        writeTheirs(o, s);

        const OriginalResult theirs = o.image.callThis(routine, o.mapped(kPlayer));

        if (theirs.exception != 0)
        {
            c.skip();
            continue;
        }

        c.call();

        const int32_t result = world.player.regimeStep(world);

        compareRegime(c, o, world, result, static_cast<int32_t>(theirs.eax), call);
    }

    c.check();
}
} // namespace

TEST_CASE("flight model (original): the atmosphere's Mach number and density, the wind and the turbulence")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Random random;
    Comparison air("Atmosphere_at");
    Comparison wind("Atmosphere_windAt");

    for (uint64_t call = 0; call < 2000000; ++call)
    {
        data::WeatherRecord record{};
        uint8_t* bytes = reinterpret_cast<uint8_t*>(&record);

        for (size_t i = 0; i < sizeof record; ++i)
        {
            bytes[i] = static_cast<uint8_t>(random.next());
        }

        record.soundSpeed = static_cast<int16_t>(random.range(0x2000, 0x6000));

        const int32_t altitude = random.chance(5) ? random.range(-30000, 60000) : random.range(1, 23000);
        const int32_t speed = random.range(0, 0x7FFF);
        int16_t mach = 0;
        int32_t density = 0;
        const uint32_t args[4] = {address(&mach), address(&density), static_cast<uint32_t>(altitude),
                                  static_cast<uint32_t>(speed)};
        const OriginalResult r = o.image.callThis(kAtmosphereAt, address(&record), args, 4);

        if (r.exception != 0)
        {
            air.skip();
        }
        else
        {
            air.call();

            const AirData ours = airAt(record, altitude, speed);

            air.same(ours.mach, mach, "mach", call);
            air.same(ours.density, density, "density", call);
        }

        const Vector3i position{random.range(-1000000, 1000000),
                                random.chance(50) ? random.range(-0x1000, 0x50000)
                                                  : random.range(-0x1000000, 0x1000000),
                                random.range(-1000000, 1000000)};
        int32_t turbulence = 0x5A5A5A5A;
        Vector3s theirWind{0x5A5, 0x5A5, 0x5A5};
        const uint32_t windArgs[3] = {address(&position), address(&turbulence), address(&theirWind)};
        const OriginalResult w = o.image.callThis(kWindAt, address(&record), windArgs, 3);

        if (w.exception != 0)
        {
            wind.skip();
            continue;
        }

        wind.call();

        const Wind ours = windAt(record, position.y);

        wind.same(ours.turbulence, turbulence, "turbulence", call);
        compareVector(wind, ours.wind, theirWind, "wind", call);
    }

    air.check();
    wind.check();
}

TEST_CASE("flight model (original): the engines' steps and their thrust and fuel")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    const data::FlightModelTables& tables = o.game.tables.flight;
    Random random;
    Comparison steps("Engine_run, Engine_burning, Engine_stopped");
    Comparison thrust("FlightData_thrustAndFuel");
    const std::array<uint32_t, 3> routines{kEngineRun, kEngineBurning, kEngineStopped};

    alignas(4) uint8_t approach[0x28]{};
    o.put(kNavigationApproach, address(approach));

    for (uint64_t call = 0; call < 2000000; ++call)
    {
        Engines e;

        e.start(tables);
        e.thrustRow = static_cast<size_t>(random.range(0, static_cast<int32_t>(data::kThrustRows) - 1));
        e.maxThrust = random.range(0, 0x8000);
        e.afterburnerThrust = random.range(0, 0x8000);

        for (size_t i = 0; i < 2; ++i)
        {
            e.drag[i] = random.range(0, 200);
            e.thrust[i] = random.range(0, 0x8000);
            e.rpm[i] = random.chance(80) ? random.range(0, 0x1400) : random.range(-0x100, 0x10000);
            e.temperature[i] = random.range(-400, 1000);
            e.state[i] = static_cast<EngineState>(random.range(0, 2));
            e.spinning[i] = static_cast<int16_t>(random.range(0, 1));
            e.burnt[i] = static_cast<int16_t>(random.range(0, 1));
        }

        e.dragMean = random.range(0, 200);
        e.meanThrust = random.range(0, 0x8000);
        e.fuel = random.chance(10) ? random.range(-0x1000, 0x1000) : random.range(0, 0x900000);

        const size_t engine = static_cast<size_t>(random.range(0, 1));
        uint32_t lamps = static_cast<uint32_t>(random.range(0, 0x1FFF));
        Engines::Inputs inputs;

        inputs.throttle = static_cast<int16_t>(random.range(0, 0x1000));
        inputs.clock = random.next();

        const Vector3i entry{random.range(-0x4000000, 0x4000000), random.range(-0x100000, 0x100000),
                             random.range(-0x4000000, 0x4000000)};
        const Vector3i position{random.range(-0x4000000, 0x4000000), random.range(0, 0x100000),
                                random.range(-0x4000000, 0x4000000)};

        inputs.approachDistance = roughDistance(position, entry);

        // The original's flight data and globals.
        auto writeEngines = [&](const Engines& from)
        {
            o.put(kFlightData + 0x0,
                  o.mapped(data::kThrustTableAddress + static_cast<uint32_t>(from.thrustRow) * 0x14));
            o.put(kFlightData + 0x4, from.afterburnerFuel);
            o.put(kFlightData + 0x8, from.fuelFlow);
            o.put(kFlightData + 0xC, from.deadEngineDrag);
            o.put(kFlightData + 0x10, from.maxThrust);
            o.put(kFlightData + 0x14, from.afterburnerThrust);
            o.put(kFlightData + 0x18, from.drag);
            o.put(kFlightData + 0x20, from.dragMean);
            o.put(kFlightData + 0x24, from.thrust);
            o.put(kFlightData + 0x2C, from.meanThrust);
            o.put(kFlightData + 0x30, from.fuel);
            o.put(kFlightData + 0x34, from.rpm);
            o.put(kFlightData + 0x3C, from.temperature);

            for (size_t i = 0; i < 2; ++i)
            {
                o.put(kFlightData + 0x44 + 4 * static_cast<uint32_t>(i),
                      address(o.image.at(routines[static_cast<size_t>(from.state[i])])));
            }

            o.put(kEngineSpinning, from.spinning);
            o.put(kEngineBurnt, from.burnt);
        };

        writeEngines(e);
        o.put(kControls + 0x1E, inputs.throttle);
        o.put(kStatusLamps, lamps);
        o.put(kSimClock, inputs.clock);
        std::memcpy(approach + 0x1C, &entry, sizeof entry);
        o.put(kPlayer + at::kPose + 0x12, position);

        const uint32_t engineArgument = static_cast<uint32_t>(engine);
        const OriginalResult r =
            o.image.callThis(routines[static_cast<size_t>(e.state[engine])], o.mapped(kFlightData), &engineArgument, 1);

        if (r.exception != 0)
        {
            steps.skip();
        }
        else
        {
            steps.call();

            Engines ours = e;

            ours.step(engine, inputs, lamps);
            steps.same(lamps, o.get<uint32_t>(kStatusLamps), "lamps", call);
            steps.same(ours.fuel, o.get<int32_t>(kFlightData + 0x30), "fuel", call);

            for (size_t i = 0; i < 2; ++i)
            {
                const uint32_t four = 4 * static_cast<uint32_t>(i);

                steps.same(ours.thrust[i], o.get<int32_t>(kFlightData + 0x24 + four), "thrust", call);
                steps.same(ours.rpm[i], o.get<int32_t>(kFlightData + 0x34 + four), "rpm", call);
                steps.same(ours.temperature[i], o.get<int32_t>(kFlightData + 0x3C + four), "temperature", call);
                steps.same(ours.drag[i], o.get<int32_t>(kFlightData + 0x18 + four), "drag", call);

                const uint32_t step = o.get<uint32_t>(kFlightData + 0x44 + four);

                steps.same(address(o.image.at(routines[static_cast<size_t>(ours.state[i])])), step, "state", call);
                steps.same(ours.spinning[i], o.get<int16_t>(kEngineSpinning + 2 * static_cast<uint32_t>(i)), "spinning",
                           call);
                steps.same(ours.burnt[i], o.get<int16_t>(kEngineBurnt + 2 * static_cast<uint32_t>(i)), "burnt", call);
            }
        }

        // The thrust and the fuel at a Mach number inside the table, at any height.
        data::WeatherRecord atmosphere = o.game.tables.atmosphere;

        atmosphere.fuelScale = static_cast<int16_t>(random.range(0x2000, 0x6000));
        atmosphere.thrustScale = static_cast<int16_t>(random.range(0x2000, 0x6000));

        const int16_t mach = static_cast<int16_t>(random.range(0, tables.thrustRows[data::kThrustRows - 1].mach - 1));
        const int32_t altitude = random.range(1, 23000);

        writeEngines(e);
        o.put(kAtmosphere, atmosphere);
        o.put(kPlayer + at::kMach, mach);
        o.put(kPlayer + at::kAltitude, altitude);

        const OriginalResult t = o.image.callThis(kThrustAndFuel, o.mapped(kFlightData));

        if (t.exception != 0)
        {
            thrust.skip();
            continue;
        }

        thrust.call();

        Engines ours = e;
        const int32_t burnt = ours.thrustAndFuel(tables, atmosphere, mach, altitude);

        thrust.same(burnt, static_cast<int32_t>(t.eax), "burnt", call);
        thrust.same(ours.fuel, o.get<int32_t>(kFlightData + 0x30), "fuel", call);
        thrust.same(ours.maxThrust, o.get<int32_t>(kFlightData + 0x10), "maxThrust", call);
        thrust.same(ours.afterburnerThrust, o.get<int32_t>(kFlightData + 0x14), "afterburnerThrust", call);

        const uint32_t row = o.get<uint32_t>(kFlightData);

        thrust.same(o.mapped(data::kThrustTableAddress + static_cast<uint32_t>(ours.thrustRow) * 0x14), row, "row",
                    call);
    }

    steps.check();
    thrust.check();
}

TEST_CASE("flight model (original): the controls and the autopilot")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    World& world = *o.world;
    const TrigTables trig = o.game.trigTables();
    Random random;
    Comparison c("Controls_update");

    for (uint64_t call = 0; call < 2000000; ++call)
    {
        PlayerAircraft& p = world.player;
        Autopilot& a = p.autopilot;

        a.modes = static_cast<uint16_t>(random.chance(70) ? 0x23 : random.range(0, 0x3F));
        a.active = static_cast<uint16_t>(random.chance(30) ? 0 : random.range(0, 0x3F));
        a.bankGain = static_cast<int16_t>(random.range(-8, 8));
        a.pitchGain = static_cast<int16_t>(random.range(-8, 8));
        a.targetPitch = static_cast<int16_t>(random.range(-0x8000, 0x7FFF));
        a.targetBank = static_cast<int16_t>(random.range(-0x8000, 0x7FFF));
        a.trimPitch =
            static_cast<int16_t>(random.chance(5) ? random.range(-0x8000, 0x7FFF) : random.range(-0x900, 0x900));
        a.trimRoll = static_cast<int16_t>(random.range(-0x900, 0x900));
        a.trimRudder = static_cast<int16_t>(random.range(-0x900, 0x900));
        a.trimThrottle = static_cast<int16_t>(random.range(-0x800, 0x800));
        a.targetAltitude = random.range(0, 0x80000);

        PlayerInput input;

        input.pitch = static_cast<int16_t>(random.range(-0x1400, 0x1400));
        input.roll = static_cast<int16_t>(random.range(-0x1400, 0x1400));
        input.rudder = static_cast<int16_t>(random.range(-0x1400, 0x1400));
        input.throttle = static_cast<int16_t>(random.range(-0x100, 0x1100));
        p.lamps = static_cast<uint32_t>(random.range(0, 0x1FF));
        p.failures = random.chance(70) ? 0 : static_cast<uint32_t>(random.range(0, 0xFFF));
        p.bank = random.chance(80) ? random.range(-0x8000, 0x7FFF) : static_cast<int32_t>(random.next());
        p.pitch = random.chance(80) ? random.range(-0x4000, 0x4000) : static_cast<int32_t>(random.next());
        p.rates = randomShort(random, 0x800);
        p.alphaRate = random.range(-0x800, 0x800);
        p.speedFine = random.range(-0x100000, 1000 << 14);
        p.fmPose.axes = randomAxes(random, trig);
        p.alpha = static_cast<int16_t>(random.range(-0x1000, 0x1000));
        p.speed = random.chance(5) ? random.range(-1000, 0) : random.range(0, 1200);
        p.pose.position = {random.range(-1000000, 1000000), random.range(0, 0x80000), random.range(-1000000, 1000000)};

        o.put(kControls + 0x0, a.modes);
        o.put(kControls + 0x2, a.active);
        o.put(kControls + 0x4, a.bankGain);
        o.put(kControls + 0x6, a.pitchGain);
        o.put(kControls + 0x8, a.targetPitch);
        o.put(kControls + 0xA, a.targetBank);
        o.put(kControls + 0x10, a.trimPitch);
        o.put(kControls + 0x12, a.trimRoll);
        o.put(kControls + 0x14, a.trimRudder);
        o.put(kControls + 0x16, a.trimThrottle);
        o.put(kControls + 0x20, a.targetAltitude);
        o.put(kPilotInput + 0, input.pitch);
        o.put(kPilotInput + 2, input.roll);
        o.put(kPilotInput + 4, input.rudder);
        o.put(kPilotInput + 6, input.throttle);
        o.put(kStatusLamps, p.lamps);
        o.put(kFailures, p.failures);
        o.put(kPlayer + at::kBank, p.bank);
        o.put(kPlayer + at::kPitch, p.pitch);
        o.put(kPlayer + at::kRates, p.rates);
        o.put(kPlayer + at::kAlphaRate, p.alphaRate);
        o.put(kPlayer + at::kSpeedFine, p.speedFine);
        o.put(kPlayer + at::kFmPose, p.fmPose.axes);
        o.put(kPlayer + at::kAlpha, p.alpha);
        o.put(kPlayer + at::kSpeed, p.speed);
        o.put(kPlayer + at::kPose + 0x12, p.pose.position);

        const OriginalResult r = o.image.callThis(kControlsUpdate, o.mapped(kControls));

        if (r.exception != 0)
        {
            c.skip();
            continue;
        }

        c.call();
        p.controls.update(p, input, trig);
        c.same(a.active, o.get<uint16_t>(kControls + 0x2), "active", call);
        c.same(a.targetPitch, o.get<int16_t>(kControls + 0x8), "targetPitch", call);
        c.same(a.trimPitch, o.get<int16_t>(kControls + 0x10), "trimPitch", call);
        c.same(a.trimRoll, o.get<int16_t>(kControls + 0x12), "trimRoll", call);
        c.same(a.trimRudder, o.get<int16_t>(kControls + 0x14), "trimRudder", call);
        c.same(a.trimThrottle, o.get<int16_t>(kControls + 0x16), "trimThrottle", call);
        c.same(a.targetAltitude, o.get<int32_t>(kControls + 0x20), "targetAltitude", call);
        c.same(p.controls.pitch, o.get<int16_t>(kControls + 0x18), "pitch", call);
        c.same(p.controls.roll, o.get<int16_t>(kControls + 0x1A), "roll", call);
        c.same(p.controls.rudder, o.get<int16_t>(kControls + 0x1C), "rudder", call);
        c.same(p.controls.throttle, o.get<int16_t>(kControls + 0x1E), "throttle", call);
        c.same(input.pitch, o.get<int16_t>(kPilotInput), "input.pitch", call);
    }

    c.check();
}

TEST_CASE("flight model (original): the regimes' steps")
{
    if (!available())
    {
        return;
    }

    constexpr uint64_t kCalls = 300000;

    // Flight, slow and falling (none touching down: the path stays high above the ground).
    compareRegimes("PlayerAircraft_fmFlight, regime 1", kRegimeFlight, PlayerAircraft::kRegimeFlight, kCalls,
                   [](Random&, RegimeState&) {});
    compareRegimes("PlayerAircraft_fmFlight, regime 2", kRegimeFlight, PlayerAircraft::kRegimeSlow, kCalls,
                   [](Random&, RegimeState&) {});

    compareRegimes("PlayerAircraft_fmFlight, regime 3", kRegimeFlight, PlayerAircraft::kRegimeFalling, kCalls,
                   [](Random& random, RegimeState& s)
                   {
                       if (random.chance(50))
                       {
                           s.speedFine = random.range(-0x10000, -1); // its first step
                       }
                   });

    compareRegimes("PlayerAircraft_fmDeparture", kRegimeDeparture, PlayerAircraft::kRegimeDeparture, kCalls,
                   [](Random&, RegimeState&) {});

    compareRegimes("PlayerAircraft_fmCobra", kRegimeCobra, PlayerAircraft::kRegimeCobra, kCalls,
                   [](Random& random, RegimeState& s)
                   {
                       s.alpha = static_cast<int16_t>(random.range(-0x400, 0x1400));
                       s.alphaRate = random.range(-0x200, 0x200);
                   });

    compareRegimes("PlayerAircraft_fmDestroyed", kRegimeDestroyed, PlayerAircraft::kRegimeDestroyed, kCalls,
                   [](Random&, RegimeState&) {});

    // Near the ground: the departure, the Cobra and destroyed end the flight below the gear's height.
    compareRegimes("PlayerAircraft_fmDestroyed at the ground", kRegimeDestroyed, PlayerAircraft::kRegimeDestroyed,
                   kCalls / 4,
                   [](Random& random, RegimeState& s) { s.fmPose.position.y = random.range(-0x200, 0x400); });
    compareRegimes("PlayerAircraft_fmDeparture at the ground", kRegimeDeparture, PlayerAircraft::kRegimeDeparture,
                   kCalls / 4,
                   [](Random& random, RegimeState& s) { s.fmPose.position.y = random.range(-0x200, 0x400); });
    compareRegimes("PlayerAircraft_fmCobra at the ground", kRegimeCobra, PlayerAircraft::kRegimeCobra, kCalls / 4,
                   [](Random& random, RegimeState& s) { s.fmPose.position.y = random.range(-0x200, 0x400); });
}

TEST_CASE("flight model (original): the wheels' step")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    const World& world = *o.world;

    // On the runway of one of the six airfields, rolling or lifting off; now and then 48 km and more away from it.
    compareRegimes("PlayerAircraft_fmGround", kRegimeGround, PlayerAircraft::kRegimeGround, 300000,
                   [&world](Random& random, RegimeState& s)
                   {
                       s.airfield = random.range(0, static_cast<int32_t>(data::kAirfieldSlots) - 1);
                       const Vector3i field = world.airfields.slot(static_cast<size_t>(s.airfield)).position;
                       const int32_t away = random.chance(10) ? 60000 : 3000;
                       s.pose.position = {field.x + random.range(-away, away), field.y,
                                          field.z + random.range(-away, away)};
                       s.poseFine.position = {s.pose.position.x * 8, s.pose.position.y * 8, s.pose.position.z * 8};
                       s.alpha = static_cast<int16_t>(random.range(-0x100, 0x300));
                       s.alphaRate = random.range(-0x200, 0x200);
                       s.speed = random.chance(10) ? 0 : random.range(0, 500);
                       s.thrust = random.range(0, 0x100);
                       s.perMass = random.range(0, 0x100);
                   });
}
