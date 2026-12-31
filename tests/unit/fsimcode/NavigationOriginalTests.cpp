// sim's navigation against the original's own routines, run from the player's FSIM.LBB (Windows x86, with the game
// folder given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): the altitude held, the course held,
// the runway lined up and the course and distance to a point, each over random states of the player's aircraft and the
// navigation (.claude/docs/avionics.md "The navigation"). The original's navigation is one block of the image (its
// fields at their places below), its approach a block it points to (its side axis at 0x68), the autopilot's controls
// another (the targets at 8 and 0xA, the rudder's trim at 0x14).
#include "core/Pose.h"
#include "core/X86.h"
#include "data/FsimTables.h"
#include "data/SimTables.h"
#include "sim/GameData.h"
#include "sim/Navigation.h"
#include "sim/PlayerAircraft.h"
#include "sim/World.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <windows.h>

#include <float.h>

#include <array>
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
// The routines: thiscall on the navigation's block.
constexpr uint32_t kHoldAltitude = 0x4165C0;
constexpr uint32_t kHoldCourse = 0x416720;
constexpr uint32_t kAlignRunway = 0x416860;
constexpr uint32_t kToPoint = 0x416950; // (Vector3i* point)

constexpr uint32_t kNavigation = 0x482090;
constexpr uint32_t kNavigationMode = 0x481D28;
constexpr uint32_t kControls = 0x481B58;
constexpr uint32_t kStatusLamps = 0x481D34;
constexpr uint32_t kPlayer = 0x481D50;

// The navigation's block.
namespace nav
{
constexpr uint32_t kApproach = 0x4; // a pointer
constexpr uint32_t kLandingPhase = 0xC;
constexpr uint32_t kWantedCourse = 0x15;
constexpr uint32_t kWantedAltitude = 0x17;
constexpr uint32_t kAltitudeError = 0x1B;
constexpr uint32_t kDistance = 0x1F;
constexpr uint32_t kCourseError = 0x23;
constexpr uint32_t kLateral = 0x43;
} // namespace nav

constexpr uint32_t kApproachAcross = 0x68;
constexpr size_t kApproachSize = 0x70;

// The player's aircraft.
namespace at
{
constexpr uint32_t kPosition = 0x13 + 0x12;
constexpr uint32_t kSpeed = 0x91;
constexpr uint32_t kAlpha = 0xEB;
constexpr uint32_t kBeta = 0xED;
constexpr uint32_t kRates = 0xF3;
constexpr uint32_t kBank = 0x1B2;
constexpr uint32_t kBetaDelta = 0x1F0;
constexpr uint32_t kSpeedFine = 0x1F4;
constexpr uint32_t kFmStep = 0x1FE;
constexpr uint32_t kFmPose = 0x21C;
constexpr uint32_t kPressureControl = 0x310;
constexpr uint32_t kWind = 0x330;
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
    uint32_t state_ = 0x4E417631u;
};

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
            char buffer[256];

            std::snprintf(buffer, sizeof buffer, "call %llu, %s: ours %lld, the original's %lld",
                          static_cast<unsigned long long>(call), field, static_cast<long long>(ours),
                          static_cast<long long>(theirs));
            first_ = buffer;
        }
    }

    void check() const
    {
        MESSAGE(std::string(name_) << ": " << calls_ << " calls, " << skipped_ << " skipped (a division fault)");

        if (differences_ != 0)
        {
            MESSAGE(std::string(name_) << ": " << differences_ << " differ, the first: " << first_);
        }

        CHECK(calls_ > 0);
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

// The game's FSIM.LBB mapped once and its trigonometric tables.
struct Original
{
    OriginalImage image;
    GameData game;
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

        if (!trig)
        {
            o->error = path + ": the tables cannot be read";
            return o;
        }

        o->game.trig = *trig;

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
    Vector3s v{static_cast<int16_t>(random.range(-0x4000, 0x4000)), static_cast<int16_t>(random.range(-0x4000, 0x4000)),
               static_cast<int16_t>(random.range(-0x4000, 0x4000))};

    if (v.x == 0 && v.y == 0 && v.z == 0)
    {
        v.x = 0x4000;
    }

    normalize(v);

    return v;
}

// A random state of the player's aircraft and the navigation, written into both.
struct State
{
    std::unique_ptr<PlayerAircraft> player = std::make_unique<PlayerAircraft>();
    Navigation navigation;
    int32_t mode = 0;
    alignas(4) std::array<uint8_t, kApproachSize> approach{};

    void make(Random& random)
    {
        PlayerAircraft& p = *player;

        p.pose.position = {random.range(-4000000, 4000000), random.range(-0x2000, 0x80000),
                           random.range(-4000000, 4000000)};
        p.speed = random.chance(5) ? random.range(-100, 0) : random.range(0, 1400);
        p.alpha = static_cast<int16_t>(random.range(-0x1000, 0x1000));
        p.beta = static_cast<int16_t>(random.range(-0x800, 0x800));
        p.rates = {static_cast<int16_t>(random.range(-0x800, 0x800)), static_cast<int16_t>(random.range(-0x800, 0x800)),
                   static_cast<int16_t>(random.range(-0x800, 0x800))};
        p.bank = random.chance(90) ? random.range(-0x8000, 0x7FFF) : static_cast<int32_t>(random.next());
        p.betaDelta = random.range(-0x800, 0x800);
        p.speedFine = random.chance(5) ? static_cast<int32_t>(random.next()) : random.range(-0x100000, 1400 << 14);
        p.fmStep = {static_cast<int16_t>(random.range(-0x2000, 0x2000)),
                    static_cast<int16_t>(random.range(-0x2000, 0x2000)),
                    static_cast<int16_t>(random.range(-0x2000, 0x2000))};

        if (random.chance(2))
        {
            p.fmStep.x = 0;
            p.fmStep.z = 0;
        }

        p.fmPose.axes.axis[0] = randomUnit(random);
        p.pressureControl = random.chance(30) ? random.range(0, 1200) : random.range(0, 0x10000);
        p.wind = {static_cast<int16_t>(random.range(-0x400, 0x400)), static_cast<int16_t>(random.range(-0x100, 0x100)),
                  static_cast<int16_t>(random.range(-0x400, 0x400))};
        p.lamps = random.chance(50) ? kLampAuto : static_cast<uint32_t>(random.range(0, 0x1FF));
        p.autopilot.trimRudder = static_cast<int16_t>(random.range(-0x700, 0x700));
        p.autopilot.targetBank = static_cast<int16_t>(random.range(-0x1000, 0x1000));
        p.autopilot.targetPitch = static_cast<int16_t>(random.range(-0x1000, 0x1000));

        Navigation& n = navigation;

        mode = static_cast<int32_t>(random.range(0, 3));
        n.mode = mode;
        n.landingPhase = static_cast<uint8_t>(random.range(1, 3));
        n.wantedAltitude = random.chance(50) ? x86::add(p.pose.position.y, random.range(-0x800, 0x800))
                                             : random.range(-0x2000, 0x80000);
        n.altitudeError = random.range(-16000, 16000);
        n.courseError = static_cast<int16_t>(random.next());
        n.lateral = random.chance(10) ? static_cast<int32_t>(random.next()) : random.range(-40000, 40000);
        n.approach.across = randomUnit(random);
        n.approach.across.y = 0;

        approach.fill(0);
        std::memcpy(approach.data() + kApproachAcross, &n.approach.across, sizeof(Vector3s));
    }

    void put(Original& o) const
    {
        const PlayerAircraft& p = *player;

        o.put(kPlayer + at::kPosition, p.pose.position);
        o.put(kPlayer + at::kSpeed, p.speed);
        o.put(kPlayer + at::kAlpha, p.alpha);
        o.put(kPlayer + at::kBeta, p.beta);
        o.put(kPlayer + at::kRates, p.rates);
        o.put(kPlayer + at::kBank, p.bank);
        o.put(kPlayer + at::kBetaDelta, p.betaDelta);
        o.put(kPlayer + at::kSpeedFine, p.speedFine);
        o.put(kPlayer + at::kFmStep, p.fmStep);
        o.put(kPlayer + at::kFmPose, p.fmPose.axes.axis[0]);
        o.put(kPlayer + at::kPressureControl, p.pressureControl);
        o.put(kPlayer + at::kWind, p.wind);
        o.put(kStatusLamps, p.lamps);
        o.put(kControls + 0x8, p.autopilot.targetPitch);
        o.put(kControls + 0xA, p.autopilot.targetBank);
        o.put(kControls + 0x14, p.autopilot.trimRudder);
        o.put(kNavigationMode, mode);

        const Navigation& n = navigation;

        o.put(kNavigation + nav::kApproach, address(approach.data()));
        o.put(kNavigation + nav::kLandingPhase, n.landingPhase);
        o.put(kNavigation + nav::kWantedAltitude, n.wantedAltitude);
        o.put(kNavigation + nav::kAltitudeError, n.altitudeError);
        o.put(kNavigation + nav::kCourseError, n.courseError);
        o.put(kNavigation + nav::kLateral, n.lateral);
    }
};
} // namespace

TEST_CASE("navigation (original): the altitude held")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    const TrigTables trig = o.game.trigTables();
    Random random;
    State s;
    Comparison c("Navigation_holdAltitude");

    for (uint64_t call = 0; call < 2000000; ++call)
    {
        s.make(random);
        s.put(o);

        const OriginalResult r = o.image.callThis(kHoldAltitude, o.mapped(kNavigation));

        if (r.exception != 0)
        {
            c.skip();
            continue;
        }

        c.call();
        s.navigation.holdAltitude(*s.player, trig);
        c.same(s.player->autopilot.targetPitch, o.get<int16_t>(kControls + 0x8), "targetPitch", call);
        c.same(s.navigation.altitudeError, o.get<int32_t>(kNavigation + nav::kAltitudeError), "altitudeError", call);
    }

    c.check();
}

TEST_CASE("navigation (original): the course held")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Random random;
    State s;
    Comparison c("Navigation_holdCourse");

    for (uint64_t call = 0; call < 2000000; ++call)
    {
        s.make(random);

        if (random.chance(50))
        {
            // Nearly on course: the rudder's trim.
            s.navigation.courseError =
                static_cast<int16_t>(x86::add(int32_t{s.player->beta}, random.range(-0x80, 0x80)));
        }

        s.put(o);

        const OriginalResult r = o.image.callThis(kHoldCourse, o.mapped(kNavigation));

        if (r.exception != 0)
        {
            c.skip();
            continue;
        }

        c.call();
        s.navigation.holdCourse(*s.player);
        c.same(s.navigation.courseError, o.get<int16_t>(kNavigation + nav::kCourseError), "courseError", call);
        c.same(s.player->autopilot.targetBank, o.get<int16_t>(kControls + 0xA), "targetBank", call);
        c.same(s.player->autopilot.trimRudder, o.get<int16_t>(kControls + 0x14), "trimRudder", call);
    }

    c.check();
}

TEST_CASE("navigation (original): the runway lined up")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    FpuAsTheGame fpu;
    Random random;
    State s;
    Comparison c("Navigation_alignRunway");

    for (uint64_t call = 0; call < 2000000; ++call)
    {
        s.make(random);
        s.put(o);

        const OriginalResult r = o.image.callThis(kAlignRunway, o.mapped(kNavigation));

        if (r.exception != 0)
        {
            c.skip();
            continue;
        }

        c.call();
        s.navigation.alignRunway(*s.player);
        c.same(s.player->autopilot.targetBank, o.get<int16_t>(kControls + 0xA), "targetBank", call);
    }

    c.check();
}

TEST_CASE("navigation (original): to a point")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    const TrigTables trig = o.game.trigTables();
    Random random;
    State s;
    Comparison c("Navigation_toPoint");

    for (uint64_t call = 0; call < 2000000; ++call)
    {
        s.make(random);

        const Vector3i& at = s.player->pose.position;
        Vector3i point =
            random.chance(90)
                ? Vector3i{x86::add(at.x, random.range(-3000000, 3000000)), random.range(0, 0x40000),
                           x86::add(at.z, random.range(-3000000, 3000000))}
                : Vector3i{x86::add(at.x, random.range(-64, 64)), at.y, x86::add(at.z, random.range(-64, 64))};

        s.put(o);

        const uint32_t args[1] = {address(&point)};
        const OriginalResult r = o.image.callThis(kToPoint, o.mapped(kNavigation), args, 1);

        if (r.exception != 0)
        {
            c.skip();
            continue;
        }

        c.call();
        s.navigation.toPoint(*s.player, trig, point);
        c.same(s.navigation.courseError, o.get<int16_t>(kNavigation + nav::kCourseError), "courseError", call);
        c.same(s.navigation.wantedCourse, o.get<uint16_t>(kNavigation + nav::kWantedCourse), "wantedCourse", call);
        c.same(s.navigation.distance, o.get<int32_t>(kNavigation + nav::kDistance), "distance", call);
    }

    c.check();
}
