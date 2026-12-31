// core's random generators and pose math against the original's own routines, run from the player's FSIM.LBB
// (Windows x86, with the game folder given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): the
// generators over the start of their sequences, the pose math over millions of arguments (.claude/docs/core.md "The
// random generators", "The pose math"). The original's records are passed as its layouts: a short axes 18 bytes, a
// short pose 0x1E (the position at 0x12), the fine ones 36 and 0x30.
#include "core/Pose.h"
#include "core/Random.h"
#include "data/FsimTables.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <float.h>

#include <array>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

using namespace reborn::core;
using namespace reborn::core::fixed;
using reborn::core::random::CloudRandom;
using reborn::core::random::SimRandom;
using reborn::core::x86::DivisionFault;
using reborn::test::OriginalImage;
using reborn::test::OriginalResult;

static_assert(sizeof(Vector3s) == 6 && sizeof(Vector3i) == 12);
static_assert(sizeof(Axes) == 18 && sizeof(AxesFine) == 36 && sizeof(PoseFine) == 0x30);

namespace
{
// The routines' places in SCE 1.5's FSIM.LBB. "cdecl": the arguments on the stack, the caller removes them; "this":
// the object in ecx, the arguments on the stack, removed by the routine.
constexpr uint32_t kSimSeed = 0x465768;   // the simulation generator's state
constexpr uint32_t kCloudSeed = 0x47BAA0; // the clouds' generator's state
constexpr uint32_t kSetSeed = 0x445610;   // cdecl (seed)
constexpr uint32_t kDraw = 0x445620;      // cdecl (range): the number
constexpr uint32_t kNextCloud = 0x452760; // no arguments: the new state

constexpr uint32_t kCross14 = 0x40474E;         // cdecl (out, a, b)
constexpr uint32_t kAxesOuterShort = 0x4047CF;  // cdecl (out Vec3s, axes, v Vec3s)
constexpr uint32_t kPoseOuterShort = 0x404877;  // cdecl (out Vec3i, pose, v Vec3s)
constexpr uint32_t kPoseOuter = 0x404921;       // cdecl (out Vec3i, pose, v Vec3i)
constexpr uint32_t kAxesOuter = 0x4049E6;       // cdecl (out Vec3i, axes, v Vec3i)
constexpr uint32_t kAxesInner = 0x404AA2;       // cdecl (out Vec3s, axes, v Vec3s)
constexpr uint32_t kSetAngles = 0x417300;       // this (object; heading, pitch, roll)
constexpr uint32_t kTurnRoll = 0x458470;        // this (axes; angle)
constexpr uint32_t kTurnHeading = 0x458540;     // this (axes; angle)
constexpr uint32_t kTurnPitch = 0x458610;       // this (axes; angle)
constexpr uint32_t kTranspose = 0x4586E0;       // cdecl (out, axes)
constexpr uint32_t kInvertRigid = 0x458740;     // cdecl (out, pose)
constexpr uint32_t kCompose = 0x458860;         // cdecl (out, outer, inner)
constexpr uint32_t kReorthogonalize = 0x458BE0; // this (axes)
constexpr uint32_t kBitLength = 0x458D70;       // cdecl (v Vec3i*)
constexpr uint32_t kScaleTo14 = 0x458DD0;       // cdecl (out Vec3s, v Vec3i)
constexpr uint32_t kOrthonormalize = 0x458E60;  // cdecl (axes)

constexpr uint32_t kDivShift17 = 0x449760;          // cdecl (a, b)
constexpr uint32_t kMulShift17 = 0x449790;          // cdecl (a, b)
constexpr uint32_t kNormalizeFine = 0x4497E0;       // this (v)
constexpr uint32_t kAddTo = 0x449840;               // cdecl (out, acc, b): acc += b, out = acc
constexpr uint32_t kDifference = 0x449880;          // cdecl (out, a, b): out = a - b
constexpr uint32_t kSubValue = 0x4498E0;            // cdecl (out, v, x, y, z): v -= (x, y, z), out = v
constexpr uint32_t kScaleFine = 0x449920;           // cdecl (out, s, v)
constexpr uint32_t kDotFine = 0x449980;             // cdecl (a, b)
constexpr uint32_t kShiftRight = 0x4499D0;          // cdecl (out, x, y, z, count)
constexpr uint32_t kCrossFine = 0x449A20;           // cdecl (out, a, b)
constexpr uint32_t kCrossFineShort = 0x449AB0;      // cdecl (out, a, b Vec3s)
constexpr uint32_t kAddScaledFine = 0x449B40;       // cdecl (acc, s, v)
constexpr uint32_t kFromFine = 0x449B90;            // cdecl (out Vec3s, v Vec3i)
constexpr uint32_t kToFine = 0x449BC0;              // cdecl (out Vec3i, v Vec3s)
constexpr uint32_t kAxesFromFine = 0x449BF0;        // cdecl (out, axes)
constexpr uint32_t kPositionFromFine = 0x449C60;    // cdecl (out, v)
constexpr uint32_t kAxesToFine = 0x449C90;          // cdecl (out, axes)
constexpr uint32_t kPositionToFine = 0x449D00;      // cdecl (out, v)
constexpr uint32_t kTransposeFine = 0x449D30;       // cdecl (out, axes)
constexpr uint32_t kReorthogonalizeFine = 0x449D80; // this (axes)
constexpr uint32_t kOrthonormalizeFine = 0x449EA0;  // this (axes)
constexpr uint32_t kTurnRollFine = 0x449EF0;        // this (axes; angle)
constexpr uint32_t kTurnHeadingFine = 0x44A020;     // this (axes; angle)
constexpr uint32_t kTurnPitchFine = 0x44A150;       // this (axes; angle)
constexpr uint32_t kIdentityFine = 0x44A280;        // this (pose)

constexpr uint32_t kFtolImport = 0x51C488; // the import address of MSVCRT's _ftol, which the fine normalisation calls

class Random
{
public:
    explicit Random(uint32_t seed = 0x2545F491u) : state_(seed) {}

    uint32_t next()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;

        return state_;
    }

    // Random bits, often cut to a random width so that small values come up as often as large ones.
    uint32_t value()
    {
        const uint32_t bits = next();
        const uint32_t width = next() % 33;
        const uint32_t masked = width == 32 ? bits : bits & ((1u << width) - 1);

        return (next() & 1) != 0 ? masked : static_cast<uint32_t>(-static_cast<int32_t>(masked));
    }

    int32_t wide()
    {
        return static_cast<int32_t>(value());
    }

    int16_t component()
    {
        return static_cast<int16_t>(value());
    }

    // A value within +-limit.
    int32_t around(int32_t limit)
    {
        return static_cast<int32_t>(next() % static_cast<uint32_t>(2 * limit + 1)) - limit;
    }

private:
    uint32_t state_;
};

DivisionFault faultOf(uint32_t exception)
{
    switch (exception)
    {
    case 0:
        return DivisionFault::None;
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
        return DivisionFault::DivideByZero;
    case EXCEPTION_INT_OVERFLOW:
        return DivisionFault::QuotientTooLarge;
    default:
        return static_cast<DivisionFault>(0xFF); // anything else is a failure
    }
}

// The comparison of many calls: counts them and the differences, keeps the first difference's description.
class Comparison
{
public:
    explicit Comparison(const char* name) : name_(name) {}

    // Counts a call; describe() is asked for the text of the first difference only.
    template <typename Describe>
    void same(bool equal, Describe describe)
    {
        ++calls_;

        if (!equal && differences_++ == 0)
        {
            first_ = describe();
        }
    }

    void check() const
    {
        MESSAGE(std::string(name_) << ": " << calls_ << " calls");

        if (differences_ != 0)
        {
            MESSAGE(std::string(name_) << ": " << differences_ << " differences, the first: " << first_);
        }

        CHECK(differences_ == 0);
    }

private:
    const char* name_;
    uint64_t calls_ = 0;
    uint64_t differences_ = 0;
    std::string first_;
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

std::string text(const Vector3s& v)
{
    return text("(%d, %d, %d)", v.x, v.y, v.z);
}

std::string text(const Vector3i& v)
{
    return text("(%d, %d, %d)", v.x, v.y, v.z);
}

std::string text(const Axes& a)
{
    return text(a.axis[0]) + " " + text(a.axis[1]) + " " + text(a.axis[2]);
}

std::string text(const AxesFine& a)
{
    return text(a.axis[0]) + " " + text(a.axis[1]) + " " + text(a.axis[2]);
}

template <typename T>
bool sameBytes(const T& a, const T& b)
{
    return std::memcmp(&a, &b, sizeof(T)) == 0;
}

uint32_t address(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

uint32_t u(int32_t value)
{
    return static_cast<uint32_t>(value);
}

// A short pose in the original's layout: the axes, then the position at 0x12 (no padding).
struct RawPose
{
    uint8_t bytes[0x1E];

    explicit RawPose(const Pose& p = {})
    {
        std::memcpy(bytes, &p.axes, sizeof(Axes));
        std::memcpy(bytes + 0x12, &p.position, sizeof(Vector3i));
    }

    Pose pose() const
    {
        Pose p{};

        std::memcpy(&p.axes, bytes, sizeof(Axes));
        std::memcpy(&p.position, bytes + 0x12, sizeof(Vector3i));

        return p;
    }
};

// The game's FSIM.LBB mapped once (the _ftol import pointed at MSVCRT's own), and its tables as data reads them.
struct Original
{
    OriginalImage image;
    std::optional<reborn::data::TrigTableData> tables;
    void* ftol = nullptr;
    std::string error;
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

        std::vector<uint8_t> bytes;
        std::FILE* file = nullptr;

        if (fopen_s(&file, path.c_str(), "rb") == 0 && file != nullptr)
        {
            uint8_t buffer[65536];
            size_t got = 0;

            while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
            {
                bytes.insert(bytes.end(), buffer, buffer + got);
            }

            std::fclose(file);
        }

        o->tables = reborn::data::readTrigTables(bytes);

        if (!o->tables)
        {
            o->error = path + ": the tables cannot be read";
            return o;
        }

        const HMODULE msvcrt = LoadLibraryA("msvcrt.dll");

        o->ftol = msvcrt != nullptr ? reinterpret_cast<void*>(GetProcAddress(msvcrt, "_ftol")) : nullptr;

        if (o->ftol == nullptr)
        {
            o->error = "msvcrt.dll's _ftol not found";
            return o;
        }

        const uint32_t ftol = address(o->ftol);

        std::memcpy(o->image.bytesAt(kFtolImport), &ftol, 4);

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
// nearest.
class FpuAsTheGame
{
public:
    explicit FpuAsTheGame(unsigned int precision = _PC_53)
    {
        _controlfp_s(&saved_, 0, 0);

        unsigned int unused = 0;

        _controlfp_s(&unused, precision | _RC_NEAR, _MCW_PC | _MCW_RC);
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

// The FPU's own length of a vector, its instructions in the order the original's fine normalisation runs them
// (core.md "The pose math"), the root truncated by MSVCRT's _ftol: the reference for fpuLength beyond what the
// normalisation's quotients show.
int32_t fpuLengthOnCpu(int32_t x, int32_t y, int32_t z, void* ftol)
{
    int32_t result = 0;

    __asm {
        fild dword ptr z
        fild dword ptr y
        fild dword ptr x
        fxch st(1)
        fmul st(0), st(0)
        fxch st(2)
        fmul st(0), st(0)
        faddp st(2), st(0)
        fmul st(0), st(0)
        faddp st(1), st(0)
        fsqrt
        mov eax, ftol
        call eax
        mov result, eax
    }
    return result;
}

Axes randomAxes(Random& random)
{
    Axes a{};

    for (Vector3s& v : a.axis)
    {
        v = {random.component(), random.component(), random.component()};
    }

    return a;
}

// Axes of length about 1, as a turn leaves them: made from random angles, each component moved by up to +-spread.
Axes nearUnitAxes(Random& random, const TrigTables& tables, int32_t spread)
{
    Axes a = axesFromAngles(tables, static_cast<int32_t>(random.next()), static_cast<int32_t>(random.next()),
                            static_cast<int32_t>(random.next()));

    for (Vector3s& v : a.axis)
    {
        v.x = static_cast<int16_t>(v.x + random.around(spread));
        v.y = static_cast<int16_t>(v.y + random.around(spread));
        v.z = static_cast<int16_t>(v.z + random.around(spread));
    }

    return a;
}

AxesFine randomAxesFine(Random& random)
{
    AxesFine a{};

    for (Vector3i& v : a.axis)
    {
        v = {random.wide(), random.wide(), random.wide()};
    }

    return a;
}

AxesFine nearUnitAxesFine(Random& random, const TrigTables& tables, int32_t spread)
{
    AxesFine a = axesFineFromAngles(tables, static_cast<int32_t>(random.next()), static_cast<int32_t>(random.next()),
                                    static_cast<int32_t>(random.next()));

    for (Vector3i& v : a.axis)
    {
        v.x += random.around(spread);
        v.y += random.around(spread);
        v.z += random.around(spread);
    }

    return a;
}

Vector3i randomVector(Random& random)
{
    return {random.wide(), random.wide(), random.wide()};
}

Vector3s randomShort(Random& random)
{
    return {random.component(), random.component(), random.component()};
}
} // namespace

TEST_CASE("original: the simulation's generator and its draw, over the start of its sequences")
{
    if (!available())
    {
        return;
    }

    OriginalImage& image = original().image;
    Comparison draws("draw"), states("the simulation's state");
    Random random(0x51AB);

    auto sequence = [&](uint32_t seed, int steps)
    {
        image.callStack(kSetSeed, &seed, 1);

        SimRandom ours(seed);

        for (int i = 0; i < steps; ++i)
        {
            // Ranges of every size, the low 16 bits only counting: small ones, the edges, any 32-bit value.
            const uint32_t pick = random.next();
            const uint32_t range = (pick & 3) == 0   ? random.next() % 16
                                   : (pick & 3) == 1 ? random.value()
                                                     : random.next();
            const uint32_t theirs = image.callStack(kDraw, &range, 1).eax;
            const int32_t mine = ours.draw(static_cast<int32_t>(range));
            uint32_t theirState = 0;

            std::memcpy(&theirState, image.bytesAt(kSimSeed), 4);
            draws.same(
                theirs == u(mine),
                [&] { return text("seed %08X step %d range %08X: %08X, ours %08X", seed, i, range, theirs, u(mine)); });
            states.same(theirState == ours.state(),
                        [&] { return text("seed %08X step %d: %08X, ours %08X", seed, i, theirState, ours.state()); });
        }
    };

    for (const uint32_t seed : {0u, 1u, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu})
    {
        sequence(seed, 1000000);
    }

    for (int i = 0; i < 2000; ++i)
    {
        sequence(random.next(), 1000);
    }

    draws.check();
    states.check();
}

TEST_CASE("original: the clouds' generator, over the start of its sequences")
{
    if (!available())
    {
        return;
    }

    OriginalImage& image = original().image;
    Comparison clouds("the clouds' generator");
    Random random(0xC10D);

    auto sequence = [&](uint32_t seed, int steps)
    {
        std::memcpy(image.bytesAt(kCloudSeed), &seed, 4);

        CloudRandom ours(seed);

        for (int i = 0; i < steps; ++i)
        {
            const uint32_t theirs = image.callStack(kNextCloud, nullptr, 0).eax;
            uint32_t theirState = 0;

            std::memcpy(&theirState, image.bytesAt(kCloudSeed), 4);

            const uint32_t mine = ours.next();

            clouds.same(
                theirs == mine && theirState == mine, [&]
                { return text("seed %08X step %d: %08X (state %08X), ours %08X", seed, i, theirs, theirState, mine); });
        }
    };

    for (const uint32_t seed : {0u, 1u, 0xFFFFFFFFu})
    {
        sequence(seed, 1000000);
    }

    for (int i = 0; i < 1000; ++i)
    {
        sequence(random.next(), 1000);
    }

    clouds.check();
}

TEST_CASE("original: the short axes turned, and the axes of an object from its angles")
{
    if (!available())
    {
        return;
    }

    const OriginalImage& image = original().image;
    const TrigTables tables = original().tables->tables();
    Comparison heading("turnHeading"), pitch("turnPitch"), roll("turnRoll"), angles("axesFromAngles");
    Comparison headingFine("turnHeading (fine)"), pitchFine("turnPitch (fine)"), rollFine("turnRoll (fine)"),
        anglesFine("axesFineFromAngles");
    Random random(0x7A11);

    struct Turn
    {
        uint32_t address;
        uint32_t fineAddress;
        void (*ours)(const TrigTables&, Axes&, int32_t);
        void (*oursFine)(const TrigTables&, AxesFine&, int32_t);
        Comparison* comparison;
        Comparison* fineComparison;
    };

    const Turn turns[] = {
        {kTurnHeading, kTurnHeadingFine, &turnHeading, &turnHeading, &heading, &headingFine},
        {kTurnPitch, kTurnPitchFine, &turnPitch, &turnPitch, &pitch, &pitchFine},
        {kTurnRoll, kTurnRollFine, &turnRoll, &turnRoll, &roll, &rollFine},
    };

    for (int i = 0; i < 1000000; ++i)
    {
        // Any 16-bit components half the time, axes of length about 1 the other half; any angle.
        const Axes start = (i & 1) != 0 ? randomAxes(random) : nearUnitAxes(random, tables, 64);
        const AxesFine startFine = (i & 1) != 0 ? randomAxesFine(random) : nearUnitAxesFine(random, tables, 4096);
        const uint32_t angle = (i & 2) != 0 ? random.next() : random.value();

        for (const Turn& turn : turns)
        {
            Axes theirs = start;
            Axes mine = start;
            const OriginalResult o = image.callThis(turn.address, address(&theirs), &angle, 1);

            turn.ours(tables, mine, static_cast<int32_t>(angle));
            turn.comparison->same(
                o.exception == 0 && sameBytes(theirs, mine), [&]
                { return text("%s by %08X: ", text(start).c_str(), angle) + text(theirs) + ", ours " + text(mine); });

            AxesFine theirsFine = startFine;
            AxesFine mineFine = startFine;
            const OriginalResult f = image.callThis(turn.fineAddress, address(&theirsFine), &angle, 1);

            turn.oursFine(tables, mineFine, static_cast<int32_t>(angle));

            turn.fineComparison->same(f.exception == 0 && sameBytes(theirsFine, mineFine),
                                      [&]
                                      {
                                          return text("%s by %08X: ", text(startFine).c_str(), angle) +
                                                 text(theirsFine) + ", ours " + text(mineFine);
                                      });
        }
    }

    // The original's own placing of an object: its axes, the fine ones and the copies, from heading, pitch, roll.
    for (int i = 0; i < 1000000; ++i)
    {
        alignas(4) uint8_t object[0x80] = {};

        const uint32_t args[3] = {random.next(), random.next(), random.next()};
        const OriginalResult o = image.callThis(kSetAngles, address(object), args, 3);
        Axes theirs{};
        AxesFine theirsFine{};

        std::memcpy(&theirs, object + 0x13, sizeof theirs);
        std::memcpy(&theirsFine, object + 0x4F, sizeof theirsFine);

        const Axes mine = axesFromAngles(tables, static_cast<int32_t>(args[0]), static_cast<int32_t>(args[1]),
                                         static_cast<int32_t>(args[2]));
        const AxesFine mineFine = axesFineFromAngles(tables, static_cast<int32_t>(args[0]),
                                                     static_cast<int32_t>(args[1]), static_cast<int32_t>(args[2]));

        angles.same(o.exception == 0 && sameBytes(theirs, mine),
                    [&]
                    {
                        return text("(%08X, %08X, %08X): ", args[0], args[1], args[2]) + text(theirs) + ", ours " +
                               text(mine);
                    });

        anglesFine.same(o.exception == 0 && sameBytes(theirsFine, mineFine),
                        [&]
                        {
                            return text("(%08X, %08X, %08X): ", args[0], args[1], args[2]) + text(theirsFine) +
                                   ", ours " + text(mineFine);
                        });
    }

    for (const Comparison* c : {&heading, &pitch, &roll, &angles, &headingFine, &pitchFine, &rollFine, &anglesFine})
    {
        c->check();
    }
}

TEST_CASE("original: short vectors and poses multiplied, composed, inverted")
{
    if (!available())
    {
        return;
    }

    const OriginalImage& image = original().image;
    const TrigTables tables = original().tables->tables();
    Comparison cross("cross14"), outerShort("toOuter(axes, Vector3s)"), inner("toInner"),
        outerWide("toOuter(axes, Vector3i)"), poseShort("toOuter(pose, Vector3s)"), poseWide("toOuter(pose, Vector3i)"),
        transposed("transpose"), composed("compose"), inverted("invertRigid"), bits("bitLength"), scaled("scaleTo14");
    Random random(0x9053);

    for (int i = 0; i < 1000000; ++i)
    {
        const Axes axes = (i & 1) != 0 ? randomAxes(random) : nearUnitAxes(random, tables, 64);
        const Vector3s a = randomShort(random);
        const Vector3s b = randomShort(random);
        const Vector3i v = randomVector(random);
        const Pose pose{axes, randomVector(random)};
        const RawPose raw(pose);

        Vector3s s{};
        uint32_t args[5] = {address(&s), address(&a), address(&b)};

        image.callStack(kCross14, args, 3);
        cross.same(sameBytes(s, cross14(a, b)), [&] { return text(a) + " x " + text(b) + ": " + text(s); });

        args[1] = address(&axes);
        args[2] = address(&a);
        image.callStack(kAxesOuterShort, args, 3);
        outerShort.same(sameBytes(s, toOuter(axes, a)), [&]
                        { return text(axes) + " " + text(a) + ": " + text(s) + ", ours " + text(toOuter(axes, a)); });
        image.callStack(kAxesInner, args, 3);
        inner.same(sameBytes(s, toInner(axes, a)),
                   [&] { return text(axes) + " " + text(a) + ": " + text(s) + ", ours " + text(toInner(axes, a)); });

        Vector3i w{};

        args[0] = address(&w);
        args[2] = address(&v);
        image.callStack(kAxesOuter, args, 3);
        outerWide.same(sameBytes(w, toOuter(axes, v)), [&]
                       { return text(axes) + " " + text(v) + ": " + text(w) + ", ours " + text(toOuter(axes, v)); });
        args[1] = address(raw.bytes);
        image.callStack(kPoseOuter, args, 3);
        poseWide.same(sameBytes(w, toOuter(pose, v)), [&] { return text(v) + ": " + text(w); });
        args[2] = address(&a);
        image.callStack(kPoseOuterShort, args, 3);
        poseShort.same(sameBytes(w, toOuter(pose, a)), [&] { return text(a) + ": " + text(w); });

        Axes t{};

        args[0] = address(&t);
        args[1] = address(&axes);
        image.callStack(kTranspose, args, 2);
        transposed.same(sameBytes(t, transpose(axes)), [&] { return text(axes) + ": " + text(t); });

        // Composed with a second pose; inverted (meant for square axes of length 1, given any).
        const Pose second{(i & 2) != 0 ? randomAxes(random) : nearUnitAxes(random, tables, 64), randomVector(random)};
        const RawPose rawSecond(second);
        RawPose out;

        args[0] = address(out.bytes);
        args[1] = address(raw.bytes);
        args[2] = address(rawSecond.bytes);
        image.callStack(kCompose, args, 3);

        const RawPose composedOurs(compose(pose, second));

        composed.same(std::memcmp(out.bytes, composedOurs.bytes, sizeof out.bytes) == 0,
                      [&]
                      {
                          return text(axes) + " with " + text(second.axes) + ": " + text(out.pose().axes) +
                                 text(out.pose().position);
                      });

        image.callStack(kInvertRigid, args, 2);

        const RawPose invertedOurs(invertRigid(pose));

        inverted.same(
            std::memcmp(out.bytes, invertedOurs.bytes, sizeof out.bytes) == 0, [&]
            { return text(axes) + text(pose.position) + ": " + text(out.pose().axes) + text(out.pose().position); });

        // The bits of a 32-bit vector, and the vector brought to 14 bits.
        const uint32_t vector = address(&v);
        const OriginalResult o = image.callStack(kBitLength, &vector, 1);

        bits.same(o.eax == u(bitLength(v)), [&] { return text(v) + text(": %d, ours %d", o.eax, bitLength(v)); });

        Vector3s fitted{};
        Vector3s mine{};

        args[0] = address(&fitted);
        args[1] = vector;

        const OriginalResult f = image.callStack(kScaleTo14, args, 2);
        const int32_t shift = scaleTo14(v, mine);

        scaled.same(f.eax == u(shift) && sameBytes(fitted, mine), [&]
                    { return text(v) + text(": %d ", f.eax) + text(fitted) + text(", ours %d ", shift) + text(mine); });
    }

    for (const Comparison* c : {&cross, &outerShort, &inner, &outerWide, &poseShort, &poseWide, &transposed, &composed,
                                &inverted, &bits, &scaled})
    {
        c->check();
    }
}

TEST_CASE("original: the short axes made square again")
{
    if (!available())
    {
        return;
    }

    const OriginalImage& image = original().image;
    const TrigTables tables = original().tables->tables();
    Comparison ortho("orthonormalize"), reortho("reorthogonalize");
    Random random(0x0A7E);

    for (int i = 0; i < 2000000; ++i)
    {
        // Mostly axes of length about 1, a turn's or several turns' drift; any 16-bit axes too.
        const int32_t spread = (i & 3) == 0 ? 2000 : (i & 3) == 1 ? 200 : 16;
        const Axes start = (i & 7) == 7 ? randomAxes(random) : nearUnitAxes(random, tables, spread);

        Axes theirs = start;
        Axes mine = start;
        const uint32_t axes = address(&theirs);
        OriginalResult o = image.callStack(kOrthonormalize, &axes, 1);

        orthonormalize(mine);
        ortho.same(o.exception == 0 && sameBytes(theirs, mine), [&]
                   { return text(start) + ": " + text(theirs) + text(" (%08X), ours ", o.exception) + text(mine); });

        theirs = start;
        mine = start;
        o = image.callThis(kReorthogonalize, address(&theirs));

        const DivisionFault fault = reorthogonalize(mine);

        reortho.same(faultOf(o.exception) == fault && sameBytes(theirs, mine),
                     [&]
                     {
                         return text(start) + ": " + text(theirs) + text(" (%08X), ours ", o.exception) + text(mine) +
                                text(" (%d)", static_cast<int>(fault));
                     });
    }

    ortho.check();
    reortho.check();
}

TEST_CASE("original: fine products and vectors")
{
    if (!available())
    {
        return;
    }

    const OriginalImage& image = original().image;
    Comparison mul("mulShift17Wide"), div("divShift17Wide"), added("add"), difference("sub"),
        subValue("sub (in place)"), shifted("sar"), scale("scaleFine"), addScaled("addScaledFine"), dot("dotFine"),
        cross("crossFine"), crossShort("crossFine (short b)");
    Random random(0xF14E);

    for (int i = 0; i < 2000000; ++i)
    {
        const uint32_t pair[2] = {random.value(), random.value()};
        const int32_t a = static_cast<int32_t>(pair[0]);
        const int32_t b = static_cast<int32_t>(pair[1]);
        OriginalResult o = image.callStack(kMulShift17, pair, 2);

        mul.same(o.exception == 0 && o.eax == u(mulShift17Wide(a, b)), [&]
                 { return text("(%08X, %08X): %08X, ours %08X", pair[0], pair[1], o.eax, u(mulShift17Wide(a, b))); });
        o = image.callStack(kDivShift17, pair, 2);

        const Quotient q = divShift17Wide(a, b);

        div.same(
            faultOf(o.exception) == q.fault && (q.faulted() || o.eax == u(q.value)), [&]
            { return text("(%08X, %08X): %08X (%08X), ours %08X", pair[0], pair[1], o.eax, o.exception, u(q.value)); });
    }

    for (int i = 0; i < 1000000; ++i)
    {
        const Vector3i a = randomVector(random);
        const Vector3i b = randomVector(random);
        const Vector3s c = randomShort(random);
        const int32_t s = random.wide();
        Vector3i out{};
        Vector3i acc = a;
        uint32_t args[5] = {address(&out), address(&acc), address(&b)};

        image.callStack(kAddTo, args, 3);
        added.same(sameBytes(out, add(a, b)) && sameBytes(acc, add(a, b)), [&] { return text(a) + " + " + text(b); });
        args[1] = address(&a);
        image.callStack(kDifference, args, 3);
        difference.same(sameBytes(out, sub(a, b)), [&] { return text(a) + " - " + text(b); });
        acc = a;

        const uint32_t byValue[5] = {address(&out), address(&acc), u(b.x), u(b.y), u(b.z)};

        image.callStack(kSubValue, byValue, 5);
        subValue.same(sameBytes(out, sub(a, b)) && sameBytes(acc, sub(a, b)),
                      [&] { return text(a) + " - " + text(b); });

        const uint32_t count = random.next() % 40;
        const uint32_t shift[5] = {address(&out), u(a.x), u(a.y), u(a.z), count};

        image.callStack(kShiftRight, shift, 5);
        shifted.same(sameBytes(out, sar(a, static_cast<int32_t>(count))),
                     [&] { return text(a) + text(" >> %u", count); });

        args[1] = u(s);
        args[2] = address(&b);
        image.callStack(kScaleFine, args, 3);
        scale.same(sameBytes(out, scaleFine(s, b)), [&] { return text("%d * ", s) + text(b); });
        acc = a;

        Vector3i mine = a;

        args[0] = address(&acc);
        image.callStack(kAddScaledFine, args, 3);
        addScaledFine(mine, s, b);
        addScaled.same(sameBytes(acc, mine), [&] { return text(a) + text(" + %d * ", s) + text(b); });

        args[0] = address(&a);
        args[1] = address(&b);

        const OriginalResult o = image.callStack(kDotFine, args, 2);

        dot.same(o.eax == u(dotFine(a, b)), [&] { return text(a) + " . " + text(b); });
        args[0] = address(&out);
        args[1] = address(&a);
        args[2] = address(&b);
        image.callStack(kCrossFine, args, 3);
        cross.same(sameBytes(out, crossFine(a, b)), [&] { return text(a) + " x " + text(b) + ": " + text(out); });
        args[2] = address(&c);
        image.callStack(kCrossFineShort, args, 3);
        crossShort.same(sameBytes(out, crossFine(a, c)), [&] { return text(a) + " x " + text(c) + ": " + text(out); });
    }

    for (const Comparison* c :
         {&mul, &div, &added, &difference, &subValue, &shifted, &scale, &addScaled, &dot, &cross, &crossShort})
    {
        c->check();
    }
}

TEST_CASE("original: the FPU's length and the fine normalisation")
{
    if (!available())
    {
        return;
    }

    const OriginalImage& image = original().image;
    void* ftol = original().ftol;
    Comparison cpu("fpuLength (the FPU)"), normal("normalizeFine");
    Random random(0x5047);

    // Vectors whose length lies just below an integer, where the double's rounding decides: (r, y, z) with y^2 + z^2
    // a little below 2r + 1, so the sum is a little below (r + 1)^2.
    auto nearSquare = [&]() -> Vector3i
    {
        const int32_t r = static_cast<int32_t>(random.next() >> 1);
        const uint64_t target = 2 * static_cast<uint64_t>(r) + 1 - (random.next() % 4096);
        const uint64_t y = detail::squareRoot64(target);
        const uint64_t z = detail::squareRoot64(target - y * y);

        return {(random.next() & 1) != 0 ? r : -r, static_cast<int32_t>(y), static_cast<int32_t>(z)};
    };

    {
        FpuAsTheGame fpu;

        for (int i = 0; i < 10000000; ++i)
        {
            const Vector3i v = (i & 1) != 0 ? randomVector(random) : nearSquare();
            const int32_t theirs = fpuLengthOnCpu(v.x, v.y, v.z, ftol);

            cpu.same(theirs == fpuLength(v), [&] { return text(v) + text(": %d, ours %d", theirs, fpuLength(v)); });
        }

        for (int i = 0; i < 2000000; ++i)
        {
            // Small vectors too, where the quotients show the length to the unit.
            Vector3i start = (i & 3) == 0 ? nearSquare() : randomVector(random);

            if ((i & 3) == 1)
            {
                start = sar(start, static_cast<int32_t>(random.next() % 24));
            }

            Vector3i theirs = start;
            Vector3i mine = start;
            const OriginalResult r = image.callThis(kNormalizeFine, address(&theirs));
            const DivisionFault fault = normalizeFine(mine);

            normal.same(
                faultOf(r.exception) == fault && sameBytes(theirs, mine),
                [&] { return text(start) + ": " + text(theirs) + text(" (%08X), ours ", r.exception) + text(mine); });
        }
    }

    cpu.check();
    normal.check();

    // Under the FPU's full 64-bit precision the same length would differ now and then: why the precision is part of
    // the routine (a message, not a check).
    FpuAsTheGame extended(_PC_64);
    uint64_t differences = 0;

    for (int i = 0; i < 1000000; ++i)
    {
        const Vector3i v = nearSquare();

        differences += fpuLengthOnCpu(v.x, v.y, v.z, ftol) != fpuLength(v) ? 1 : 0;
    }

    MESSAGE("with 64-bit precision " << differences << " of 1000000 lengths near a square differ");
}

TEST_CASE("original: the fine axes turned square again, and the conversions")
{
    if (!available())
    {
        return;
    }

    const OriginalImage& image = original().image;
    const TrigTables tables = original().tables->tables();
    Comparison ortho("orthonormalizeFine"), reortho("reorthogonalizeFine"), identity("identityPoseFine"),
        transposed("transpose (fine)"), toFineShort("toFine"), fromFineShort("fromFine"), axesTo("toFine (axes)"),
        axesFrom("fromFine (axes)"), positionTo("positionToFine"), positionFrom("positionFromFine");
    Random random(0xF1E5);
    FpuAsTheGame fpu;

    for (int i = 0; i < 2000000; ++i)
    {
        const int32_t spread = (i & 3) == 0 ? 0x8000 : (i & 3) == 1 ? 0x400 : 16;
        const AxesFine start = (i & 7) == 7 ? randomAxesFine(random) : nearUnitAxesFine(random, tables, spread);

        AxesFine theirs = start;
        AxesFine mine = start;
        OriginalResult o = image.callThis(kOrthonormalizeFine, address(&theirs));
        DivisionFault fault = orthonormalizeFine(mine);

        ortho.same(faultOf(o.exception) == fault && sameBytes(theirs, mine), [&]
                   { return text(start) + ": " + text(theirs) + text(" (%08X), ours ", o.exception) + text(mine); });

        theirs = start;
        mine = start;
        o = image.callThis(kReorthogonalizeFine, address(&theirs));
        fault = reorthogonalizeFine(mine);
        reortho.same(faultOf(o.exception) == fault && sameBytes(theirs, mine), [&]
                     { return text(start) + ": " + text(theirs) + text(" (%08X), ours ", o.exception) + text(mine); });
    }

    for (int i = 0; i < 1000000; ++i)
    {
        PoseFine pose{randomAxesFine(random), randomVector(random)};

        image.callThis(kIdentityFine, address(&pose));

        const PoseFine mineIdentity = identityPoseFine();

        identity.same(sameBytes(pose, mineIdentity), [&] { return text(pose.axes); });

        const AxesFine fine = randomAxesFine(random);
        const Axes axes = randomAxes(random);
        const Vector3i v = randomVector(random);
        const Vector3s s = randomShort(random);
        AxesFine fineOut{};
        Axes axesOut{};
        Vector3i vOut{};
        Vector3s sOut{};
        uint32_t args[2] = {address(&fineOut), address(&fine)};

        image.callStack(kTransposeFine, args, 2);
        transposed.same(sameBytes(fineOut, transpose(fine)), [&] { return text(fine); });
        args[1] = address(&axes);
        image.callStack(kAxesToFine, args, 2);
        axesTo.same(sameBytes(fineOut, toFine(axes)), [&] { return text(axes); });
        args[0] = address(&axesOut);
        args[1] = address(&fine);
        image.callStack(kAxesFromFine, args, 2);
        axesFrom.same(sameBytes(axesOut, fromFine(fine)), [&] { return text(fine); });
        args[0] = address(&vOut);
        args[1] = address(&s);
        image.callStack(kToFine, args, 2);
        toFineShort.same(sameBytes(vOut, toFine(s)), [&] { return text(s); });
        args[1] = address(&v);
        image.callStack(kPositionToFine, args, 2);
        positionTo.same(sameBytes(vOut, positionToFine(v)), [&] { return text(v); });
        image.callStack(kPositionFromFine, args, 2);
        positionFrom.same(sameBytes(vOut, positionFromFine(v)), [&] { return text(v); });
        args[0] = address(&sOut);
        image.callStack(kFromFine, args, 2);
        fromFineShort.same(sameBytes(sOut, fromFine(v)), [&] { return text(v); });
    }

    for (const Comparison* c : {&ortho, &reortho, &identity, &transposed, &toFineShort, &fromFineShort, &axesTo,
                                &axesFrom, &positionTo, &positionFrom})
    {
        c->check();
    }
}
