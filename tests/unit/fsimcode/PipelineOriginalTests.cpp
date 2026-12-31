// render/classic's camera, transforms, vertex functions, clipper and draw list, and core's camera inverse, against
// the original's own routines run from the player's FSIM.LBB (Windows x86, with the game folder given to CMake as
// REBORN_GAME_DIR; without it the cases say so and pass): .claude/docs/render-classic.md "Tests". The original's
// records are passed in its layouts: a camera of 0x105 bytes, a transform of 0x79, corners of 8 bytes, points of 4,
// the draw list's entries of 8. The comparisons of the routines that keep no global state run on several threads.
#include "core/Pose.h"
#include "data/FsimTables.h"
#include "render/classic/Camera.h"
#include "render/classic/Clipper.h"
#include "render/classic/DrawList.h"
#include "render/classic/WorldDraw.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <malloc.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

using namespace reborn::core;
using namespace reborn::core::fixed;
using namespace reborn::render::classic;
using reborn::core::x86::DivisionFault;
using reborn::test::OriginalImage;
using reborn::test::OriginalResult;

namespace
{
// The routines' places in SCE 1.5's FSIM.LBB. "cdecl": the arguments on the stack, the caller removes them; "this":
// the object in ecx, the arguments on the stack, removed by the routine.
constexpr uint32_t kCameraConstruct = 0x402B20;      // this (camera)
constexpr uint32_t kCameraInit = 0x402C20;           // this (camera)
constexpr uint32_t kCameraPrepare = 0x402D20;        // this (camera)
constexpr uint32_t kCameraSetCorners = 0x402E70;     // this (camera; left, top, right, bottom, distance)
constexpr uint32_t kCameraSetPose = 0x402ED0;        // this (camera; pos*, axis2*, axis1*, axis0*)
constexpr uint32_t kCameraLookAlong = 0x402F70;      // this (camera; pos*, forward*, up*, flags)
constexpr uint32_t kCameraSetViewRect = 0x403080;    // this (camera; left, top, width, height)
constexpr uint32_t kPoseInverse = 0x4588C0;          // this (pose; out*)
constexpr uint32_t kPrepareTransform = 0x427220;     // this (transform; shift)
constexpr uint32_t kProjectToPixels = 0x427480;      // this (transform)
constexpr uint32_t kTerrainPolygon = 0x427530;       // this (transform; out*, count*, vertices*, count, closed)
constexpr uint32_t kTransformDistance = 0x4275E0;    // this (transform; point*)
constexpr uint32_t kCameraDistance = 0x4276A0;       // this (camera; point*)
constexpr uint32_t kSphereInView = 0x427730;         // cdecl (x, y, z, radius, scale)
constexpr uint32_t kCameraSphereInView = 0x4277B0;   // this (camera; out*, centre*, radius)
constexpr uint32_t kTerrainOutcode = 0x442B30;       // cdecl (point*), the camera in kTerrainCamera
constexpr uint32_t kTerrainCamera = 0x465740;        // the tile tree's camera (DrawTerrain sets it)
constexpr uint32_t kSphereVisible = 0x427840;        // this (camera; centre*, radius)
constexpr uint32_t kFacing = 0x4278F0;               // this (transform; point*, normal*)
constexpr uint32_t kVertices2 = 0x44ADD1;            // cdecl (out*, applied*, vertices*, count)
constexpr uint32_t kPoints2 = 0x44AEEB;              // cdecl (out*, applied*, vertices*, count)
constexpr uint32_t kVertices3 = 0x44B000;            // cdecl (out*, applied*, vertices*, count)
constexpr uint32_t kPoints3 = 0x44B137;              // cdecl (out*, applied*, vertices*, count)
constexpr uint32_t kClipAndProject = 0x410FF9;       // cdecl (camera*, out*, count*, corners*, count, closed)
constexpr uint32_t kPolygonFromVertices = 0x4110AC;  // cdecl (transform*, out*, count*, vertices*, indices*, n, closed)
constexpr uint32_t kTransformConstruct = 0x4509F0;   // this (transform; camera*, pose*, shift)
constexpr uint32_t kTransformFromCurrent = 0x4500D0; // this (transform; camera*)
constexpr uint32_t kTransformUnlink = 0x4030C0;      // this (transform)
constexpr uint32_t kSortDrawList = 0x450335;         // cdecl (list*, first, last)
constexpr uint32_t kAddDrawItem = 0x450445;          // this (camera; item*, depth)
constexpr uint32_t kPoolBegin = 0x458ED0;            // cdecl (pool*, bytes)
constexpr uint32_t kPoolEnd = 0x458EF0;              // cdecl ()
constexpr uint32_t kPoolAlloc = 0x458F20;            // cdecl (bytes): the place or 0

constexpr uint32_t kAspectX = 0x47E29A; // the screen's aspect and the software target's size (shorts)
constexpr uint32_t kAspectY = 0x47E29C;
constexpr uint32_t kTargetWidth = 0x47E29E;
constexpr uint32_t kTargetHeight = 0x47E2A0;
constexpr uint32_t kDrawPool = 0x468FC8; // the pool's start (a pointer)
constexpr uint32_t kPoolNext = 0x47E274;
constexpr uint32_t kPoolLeft = 0x47E278;

// The draw items' tables of routines (their first: the item's size).
constexpr uint32_t kPolygonItemTable = 0x45E158;
constexpr uint32_t kPointsItemTable = 0x45E160;
constexpr uint32_t kGlyphItemTable = 0x45E170;
constexpr uint32_t kPixelItemTable = 0x45E178;
constexpr uint32_t kModelItemTable = 0x45E180;
constexpr uint32_t kSmokeItemTable = 0x45ECA8;

constexpr int16_t kOne = 0x4000;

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

    int32_t around(int32_t limit)
    {
        return static_cast<int32_t>(next() % static_cast<uint32_t>(2 * limit + 1)) - limit;
    }

    bool chance(uint32_t inHundred)
    {
        return next() % 100 < inHundred;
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

std::string text(const char* format, ...)
{
    char buffer[1024];
    va_list arguments;

    va_start(arguments, format);
    std::vsnprintf(buffer, sizeof buffer, format, arguments);
    va_end(arguments);

    return buffer;
}

// The comparison of many calls, from one thread or several: counts them, the differences and the cases left out,
// keeps the first difference's description.
class Comparison
{
public:
    explicit Comparison(const char* name) : name_(name) {}

    template <typename Describe>
    void same(bool equal, Describe describe)
    {
        std::lock_guard<std::mutex> lock(mutex_);

        ++calls_;

        if (!equal && differences_++ == 0)
        {
            first_ = describe();
        }
    }

    // Adds a thread's counts at once (the calls are many: a lock per call would cost more than the call).
    void merge(uint64_t calls, uint64_t differences, const std::string& first, uint64_t skipped)
    {
        std::lock_guard<std::mutex> lock(mutex_);

        calls_ += calls;

        if (differences != 0 && differences_ == 0)
        {
            first_ = first;
        }

        differences_ += differences;
        skipped_ += skipped;
    }

    void check() const
    {
        MESSAGE(std::string(name_) << ": " << calls_ << " calls"
                                   << (skipped_ != 0 ? text(", %llu left out", skipped_) : std::string()));

        if (differences_ != 0)
        {
            MESSAGE(std::string(name_) << ": " << differences_ << " differences, the first: " << first_);
        }

        CHECK(differences_ == 0);
    }

private:
    const char* name_;
    std::mutex mutex_;
    uint64_t calls_ = 0;
    uint64_t differences_ = 0;
    uint64_t skipped_ = 0;
    std::string first_;
};

// One thread's counts.
struct Tally
{
    uint64_t calls = 0;
    uint64_t differences = 0;
    uint64_t skipped = 0;
    std::string first;

    template <typename Describe>
    void same(bool equal, Describe describe)
    {
        ++calls;

        if (!equal && differences++ == 0)
        {
            first = describe();
        }
    }
};

// Runs work(random, tally) `count` times over the machine's threads, each with a random sequence of its own.
void parallel(Comparison& comparison, uint64_t count, uint32_t seed, const std::function<void(Random&, Tally&)>& work)
{
    const uint32_t threads = std::max(1u, std::min(8u, std::thread::hardware_concurrency()));
    std::vector<std::thread> pool;

    for (uint32_t t = 0; t < threads; ++t)
    {
        pool.emplace_back(
            [&, t]
            {
                Random random(seed ^ (0x9E3779B9u * (t + 1)));
                Tally tally;
                const uint64_t share = count / threads + (t < count % threads ? 1 : 0);
                for (uint64_t i = 0; i < share; ++i)
                {
                    work(random, tally);
                }
                comparison.merge(tally.calls, tally.differences, tally.first, tally.skipped);
            });
    }

    for (std::thread& thread : pool)
    {
        thread.join();
    }
}

uint32_t address(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

uint32_t u(int32_t value)
{
    return static_cast<uint32_t>(value);
}

// ---- the game's FSIM.LBB ----

struct Original
{
    OriginalImage image;
    std::optional<reborn::data::TrigTableData> tables;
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

OriginalImage& image()
{
    return original().image;
}

TrigTables tables()
{
    return original().tables->tables();
}

// ---- the original's records ----

template <typename T>
void put(uint8_t* bytes, size_t at, const T& value)
{
    std::memcpy(bytes + at, &value, sizeof(T));
}

template <typename T>
T get(const uint8_t* bytes, size_t at)
{
    T value{};

    std::memcpy(&value, bytes + at, sizeof(T));

    return value;
}

void putPose(uint8_t* bytes, size_t at, const Pose& p)
{
    std::memcpy(bytes + at, &p.axes, sizeof(Axes));
    std::memcpy(bytes + at + 0x12, &p.position, sizeof(Vector3i));
}

Pose getPose(const uint8_t* bytes, size_t at)
{
    Pose p{};

    std::memcpy(&p.axes, bytes + at, sizeof(Axes));
    std::memcpy(&p.position, bytes + at + 0x12, sizeof(Vector3i));

    return p;
}

bool samePose(const Pose& a, const Pose& b)
{
    return std::memcmp(&a.axes, &b.axes, sizeof(Axes)) == 0 && a.position.x == b.position.x &&
           a.position.y == b.position.y && a.position.z == b.position.z;
}

bool sameShort(const Vector3s& a, const Vector3s& b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

std::string text(const Pose& p)
{
    return text("((%d %d %d) (%d %d %d) (%d %d %d) | %d %d %d)", p.axes.axis[0].x, p.axes.axis[0].y, p.axes.axis[0].z,
                p.axes.axis[1].x, p.axes.axis[1].y, p.axes.axis[1].z, p.axes.axis[2].x, p.axes.axis[2].y,
                p.axes.axis[2].z, p.position.x, p.position.y, p.position.z);
}

// A camera in the original's layout (0x105 bytes, a little more room).
struct RawCamera
{
    alignas(4) uint8_t bytes[0x110] = {};

    uint32_t self() const
    {
        return address(bytes);
    }

    // The fields this program keeps, written from a camera of this program.
    void from(const Camera& c)
    {
        put(bytes, 0x04, c.view);
        put(bytes, 0x14, c.flags);
        put(bytes, 0x16, c.unknown16);
        put(bytes, 0x18, c.distanceShift);
        put(bytes, 0x1A, c.scale);
        put(bytes, 0x20, c.halfWidth);
        put(bytes, 0x22, c.halfHeight);
        putPose(bytes, 0x28, c.own.pose);
        putPose(bytes, 0xA1, c.pose);
        putPose(bytes, 0xBF, c.flattened);
        put(bytes, 0xE1, c.corners);
        put(bytes, 0xF5, c.sunDir);
    }

    // The differences of the fields this program keeps from a camera of this program, "" when none.
    std::string differs(const Camera& c) const
    {
        std::string d;
        const ScreenView view = get<ScreenView>(bytes, 0x04);

        if (std::memcmp(&view, &c.view, sizeof view) != 0)
        {
            d +=
                text(" view (%d %d %d %d %d %d %d %d) / (%d %d %d %d %d %d %d %d)", view.originX, view.originY,
                     view.width, view.height, view.left, view.top, view.right, view.bottom, c.view.originX,
                     c.view.originY, c.view.width, c.view.height, c.view.left, c.view.top, c.view.right, c.view.bottom);
        }

        if (get<int16_t>(bytes, 0x14) != c.flags || get<int16_t>(bytes, 0x16) != c.unknown16 ||
            get<int16_t>(bytes, 0x18) != c.distanceShift)
        {
            d += " flags";
        }

        const Vector3s scale = get<Vector3s>(bytes, 0x1A);

        if (!sameShort(scale, c.scale))
        {
            d += text(" scale (%d %d %d) / (%d %d %d)", scale.x, scale.y, scale.z, c.scale.x, c.scale.y, c.scale.z);
        }

        if (get<int16_t>(bytes, 0x20) != c.halfWidth || get<int16_t>(bytes, 0x22) != c.halfHeight)
        {
            d += text(" half sizes %d %d / %d %d", get<int16_t>(bytes, 0x20), get<int16_t>(bytes, 0x22), c.halfWidth,
                      c.halfHeight);
        }

        if (!samePose(getPose(bytes, 0x28), c.own.pose))
        {
            d += " own " + text(getPose(bytes, 0x28)) + " / " + text(c.own.pose);
        }

        if (!samePose(getPose(bytes, 0xA1), c.pose))
        {
            d += " pose " + text(getPose(bytes, 0xA1)) + " / " + text(c.pose);
        }

        const ViewCorners corners = get<ViewCorners>(bytes, 0xE1);

        if (std::memcmp(&corners, &c.corners, sizeof corners) != 0)
        {
            d += text(" corners (%d %d %d %d %d) / (%d %d %d %d %d)", corners.left, corners.top, corners.right,
                      corners.bottom, corners.distance, c.corners.left, c.corners.top, c.corners.right,
                      c.corners.bottom, c.corners.distance);
        }

        const bool currentIsOwn = get<uint32_t>(bytes, 0x24) == self() + 0x28;

        if (currentIsOwn != (c.current == &c.own))
        {
            d += " current";
        }

        return d;
    }
};

// A transform in the original's layout (0x79 bytes).
struct RawTransform
{
    alignas(4) uint8_t bytes[0x80] = {};

    uint32_t self() const
    {
        return address(bytes);
    }

    void from(const Transform& t, uint32_t camera)
    {
        putPose(bytes, 0x00, t.pose);
        put(bytes, 0x1E, uint32_t{t.projected ? 1u : 0u});
        put(bytes, 0x22, t.clip);
        put(bytes, 0x24, camera);
        putPose(bytes, 0x2C, t.scaled);
        putPose(bytes, 0x4A, t.applied);
        bytes[0x68] = t.shift;
        bytes[0x69] = t.unit;
        bytes[0x6A] = t.extraShift;
        put(bytes, 0x6B, t.eye);

        // The vertex functions the original's own code calls through.
        put(bytes, 0x71, address(original().image.at(t.projected ? kPoints2 : kVertices2)));
        put(bytes, 0x75, address(original().image.at(t.projected ? kPoints3 : kVertices3)));
    }

    std::string differs(const Transform& t) const
    {
        std::string d;

        if (!samePose(getPose(bytes, 0), t.pose))
        {
            d += " pose";
        }

        if (get<uint32_t>(bytes, 0x1E) != (t.projected ? 1u : 0u))
        {
            d += " projected";
        }

        if (get<int16_t>(bytes, 0x22) != t.clip)
        {
            d += " clip";
        }

        if (!samePose(getPose(bytes, 0x2C), t.scaled))
        {
            d += " scaled " + text(getPose(bytes, 0x2C)) + " / " + text(t.scaled);
        }

        if (!samePose(getPose(bytes, 0x4A), t.applied))
        {
            d += " applied " + text(getPose(bytes, 0x4A)) + " / " + text(t.applied);
        }

        if (bytes[0x68] != t.shift || bytes[0x69] != t.unit || bytes[0x6A] != t.extraShift)
        {
            d += text(" shifts %d %d %d / %d %d %d", bytes[0x68], bytes[0x69], bytes[0x6A], t.shift, t.unit,
                      t.extraShift);
        }

        const Vector3s eye = get<Vector3s>(bytes, 0x6B);

        if (!sameShort(eye, t.eye))
        {
            d += text(" eye (%d %d %d) / (%d %d %d)", eye.x, eye.y, eye.z, t.eye.x, t.eye.y, t.eye.z);
        }

        return d;
    }
};

// ---- random inputs ----

Vector3s randomShort(Random& random)
{
    return {random.component(), random.component(), random.component()};
}

Vector3i randomWide(Random& random)
{
    return {random.wide(), random.wide(), random.wide()};
}

// Axes of any kind, or of length about 1 as the game's poses (a turn and a few units of drift).
Axes randomAxes(Random& random)
{
    if (random.chance(30))
    {
        Axes a{};

        for (Vector3s& v : a.axis)
        {
            v = randomShort(random);
        }

        return a;
    }

    Axes a = axesFromAngles(tables(), static_cast<int32_t>(random.next()), static_cast<int32_t>(random.next()),
                            static_cast<int32_t>(random.next()));
    const int32_t spread = random.chance(50) ? 0 : random.chance(50) ? 4 : 300;

    for (Vector3s& v : a.axis)
    {
        v.x = static_cast<int16_t>(v.x + random.around(spread));
        v.y = static_cast<int16_t>(v.y + random.around(spread));
        v.z = static_cast<int16_t>(v.z + random.around(spread));
    }

    return a;
}

// A position: anywhere, or within a range of a typical size (the world in 1/32 m, a model's few metres).
int32_t randomPlace(Random& random)
{
    switch (random.next() % 4)
    {
    case 0:
        return random.wide();
    case 1:
        return random.around(0x200000);
    case 2:
        return random.around(20000);
    default:
        return random.around(300);
    }
}

Pose randomPose(Random& random)
{
    return {randomAxes(random), {randomPlace(random), randomPlace(random), randomPlace(random)}};
}

// A short value of a chosen magnitude (small, middle, near the 16-bit edges).
int16_t randomShortOf(Random& random, int32_t limit)
{
    return static_cast<int16_t>(random.around(limit));
}

} // namespace

// ---- the camera ----

TEST_CASE("original: the camera's inverse of its pose")
{
    if (!available())
    {
        return;
    }

    Comparison comparison("Pose_inverse");

    parallel(comparison, 3000000, 0x1234567u,
             [](Random& random, Tally& tally)
             {
                 const Pose p = randomPose(random);
                 uint8_t in[0x20] = {};
                 uint8_t out[0x20] = {};
                 putPose(in, 0, p);
                 std::memset(out, 0x5A, sizeof out);
                 const uint32_t args[] = {address(out)};
                 const OriginalResult r = image().callThis(kPoseInverse, address(in), args, 1);
                 const InvertedPose mine = invert(p);
                 const DivisionFault fault = faultOf(r.exception);
                 bool equal = fault == mine.fault;
                 if (equal && fault == DivisionFault::None)
                 {
                     equal = samePose(getPose(out, 0), mine.pose);
                 }
                 tally.same(equal,
                            [&]
                            {
                                return text("%s: original %s fault %d, here %s fault %d", text(p).c_str(),
                                            text(getPose(out, 0)).c_str(), static_cast<int>(fault),
                                            text(mine.pose).c_str(), static_cast<int>(mine.fault));
                            });
             });

    comparison.check();
}

TEST_CASE("original: the camera made, initialised, prepared, its corners and its view")
{
    if (!available())
    {
        return;
    }

    OriginalImage& o = image();
    Random random(0x51ED270Bu);
    Comparison constructed("Camera_construct and Camera_init");
    Comparison prepared("Camera_prepare");
    Comparison corners("Camera_setCorners");
    Comparison viewRect("Camera_setViewRect");

    const auto sizeOf = [&random]() -> int16_t
    {
        switch (random.next() % 4)
        {
        case 0:
            return static_cast<int16_t>(random.next() % 1000);
        case 1:
            return static_cast<int16_t>(random.next() % 4 == 0 ? 0 : 640 - random.next() % 64);
        case 2:
            return random.component();
        default:
            return static_cast<int16_t>(random.around(10));
        }
    };

    for (int i = 0; i < 400000; ++i)
    {
        // Made and initialised for a target and an aspect (the original's globals).
        const int16_t width = sizeOf();
        const int16_t height = sizeOf();
        const int16_t aspectX = random.chance(50) ? int16_t{4} : sizeOf();
        const int16_t aspectY = random.chance(50) ? int16_t{3} : sizeOf();

        put(o.bytesAt(kTargetWidth), 0, width);
        put(o.bytesAt(kTargetHeight), 0, height);
        put(o.bytesAt(kAspectX), 0, aspectX);
        put(o.bytesAt(kAspectY), 0, aspectY);

        RawCamera raw;
        Camera mine(width, height, aspectX, aspectY);
        const DivisionFault initFault = mine.init(aspectX, aspectY);

        if (initFault == DivisionFault::None)
        {
            // Made (the constructor's own frame of exception handlers is left out of a fault: never one here).
            const OriginalResult made = o.callThis(kCameraConstruct, raw.self());

            constructed.same(
                made.exception == 0 && raw.differs(mine).empty(), [&]
                { return text("target %d x %d, aspect %d:%d:", width, height, aspectX, aspectY) + raw.differs(mine); });
        }
        else
        {
            // Camera_init alone, its fault compared.
            RawCamera again;

            again.from(mine);

            const OriginalResult r = o.callThis(kCameraInit, again.self());
            const DivisionFault fault = mine.init(aspectX, aspectY);

            constructed.same(faultOf(r.exception) == fault && again.differs(mine).empty(),
                             [&]
                             {
                                 return text("init, target %d x %d, aspect %d:%d: fault %d / %d", width, height,
                                             aspectX, aspectY, static_cast<int>(faultOf(r.exception)),
                                             static_cast<int>(fault)) +
                                        again.differs(mine);
                             });

            continue;
        }

        // Prepared again from random corners, a random view and pose.
        mine.corners = {randomShortOf(random, random.chance(50) ? 20000 : 32767),
                        randomShortOf(random, random.chance(50) ? 20000 : 32767),
                        randomShortOf(random, random.chance(50) ? 20000 : 32767),
                        randomShortOf(random, random.chance(50) ? 20000 : 32767),
                        random.chance(5) ? int16_t{0} : randomShortOf(random, 32767)};

        if (random.chance(5))
        {
            mine.corners.left = mine.corners.right = 0;
        }

        if (random.chance(5))
        {
            mine.corners = {0, 0, 0, 0, mine.corners.distance};
        }

        mine.view = {random.component(), random.component(), sizeOf(),           sizeOf(),
                     random.component(), random.component(), random.component(), random.component()};
        mine.pose = randomPose(random);
        raw.from(mine);

        DivisionFault fault = mine.prepare();
        OriginalResult r = o.callThis(kCameraPrepare, raw.self());

        prepared.same(
            faultOf(r.exception) == fault && raw.differs(mine).empty(), [&]
            { return text("fault %d / %d", static_cast<int>(faultOf(r.exception)), int(fault)) + raw.differs(mine); });

        // The corners and the view set (each then prepared).
        const int16_t l = randomShortOf(random, 20000);
        const int16_t t = randomShortOf(random, 20000);
        const int16_t rr = randomShortOf(random, 20000);
        const int16_t b = randomShortOf(random, 20000);
        const int32_t distance = random.chance(10)  ? random.around(3)
                                 : random.chance(5) ? random.wide()
                                                    : random.around(40000);

        raw.from(mine);
        fault = mine.setCorners(l, t, rr, b, distance);

        const uint32_t cornerArgs[] = {u(l), u(t), u(rr), u(b), u(distance)};

        r = o.callThis(kCameraSetCorners, raw.self(), cornerArgs, 5);
        corners.same(
            faultOf(r.exception) == fault && raw.differs(mine).empty(), [&]
            { return text("fault %d / %d", static_cast<int>(faultOf(r.exception)), int(fault)) + raw.differs(mine); });

        const int16_t left = random.component();
        const int16_t top = random.component();
        const int16_t w = sizeOf();
        const int16_t h = sizeOf();

        raw.from(mine);
        fault = mine.setViewRect(left, top, w, h);

        const uint32_t viewArgs[] = {u(left), u(top), u(w), u(h)};

        r = o.callThis(kCameraSetViewRect, raw.self(), viewArgs, 4);
        viewRect.same(
            faultOf(r.exception) == fault && raw.differs(mine).empty(), [&]
            { return text("fault %d / %d", static_cast<int>(faultOf(r.exception)), int(fault)) + raw.differs(mine); });
    }

    constructed.check();
    prepared.check();
    corners.check();
    viewRect.check();
}

TEST_CASE("original: the camera placed and looking along, its distance and sphere tests")
{
    if (!available())
    {
        return;
    }

    Comparison placed("Camera_setPose");
    Comparison looking("Camera_lookAlong");
    Comparison distance("Camera_distanceTo");
    Comparison visible("Camera_sphereVisible");
    Comparison inView("SphereInView");
    Comparison cameraInView("Camera_sphereInView");

    parallel(placed, 1000000, 0x77AA1234u,
             [&](Random& random, Tally& tally)
             {
                 Camera mine(640, 480, 4, 3);
                 mine.pose = randomPose(random);
                 RawCamera raw;
                 raw.from(mine);
                 raw.bytes[0x24] = 0;
                 const Vector3i position = randomWide(random);
                 const std::array<Vector3s, 3> axes = {randomShort(random), randomShort(random), randomShort(random)};
                 const uint32_t args[] = {address(&position), address(&axes[2]), address(&axes[1]), address(&axes[0])};
                 image().callThis(kCameraSetPose, raw.self(), args, 4);
                 mine.setPose(position, axes[2], axes[1], axes[0]);
                 const std::string d = raw.differs(mine);
                 tally.same(d.find("own") == std::string::npos && d.find("pose") == std::string::npos,
                            [&] { return d; });

                 // Looking along a direction, with each of the flags.
                 const Vector3s forward = random.chance(10) ? Vector3s{0, 0, 0} : randomShort(random);
                 const Vector3s up = random.chance(10) ? forward : randomShort(random);
                 const uint32_t flags = random.next() % 4;
                 raw.from(mine);
                 const uint32_t lookArgs[] = {address(&position), address(&forward), address(&up), flags};
                 image().callThis(kCameraLookAlong, raw.self(), lookArgs, 4);
                 mine.lookAlong(position, forward, up, flags);
                 const std::string e = raw.differs(mine);
                 looking.same(e.find("own") == std::string::npos && e.find("pose") == std::string::npos,
                              [&] { return text("flags %u:", flags) + e; });
             });

    parallel(distance, 4000000, 0x31415926u,
             [&](Random& random, Tally& tally)
             {
                 Camera mine(640, 480, 4, 3);
                 mine.pose.position = randomWide(random);
                 mine.distanceShift = static_cast<int16_t>(random.chance(80) ? 5 : random.next() % 40);
                 mine.scale = {randomShortOf(random, random.chance(80) ? 0x4000 : 32767),
                               randomShortOf(random, random.chance(80) ? 0x4000 : 32767),
                               randomShortOf(random, random.chance(80) ? 0x4000 : 32767)};
                 if (random.chance(2))
                 {
                     mine.scale.x = 0;
                 }
                 RawCamera raw;
                 raw.from(mine);
                 const Vector3i point = random.chance(50) ? randomWide(random)
                                                          : Vector3i{mine.pose.position.x + random.around(400000),
                                                                     mine.pose.position.y + random.around(40000),
                                                                     mine.pose.position.z + random.around(400000)};
                 const uint32_t args[] = {address(&point)};
                 const OriginalResult r = image().callThis(kCameraDistance, raw.self(), args, 1);
                 const int32_t here = mine.distanceTo(point);
                 tally.same(static_cast<int32_t>(r.eax) == here,
                            [&] { return text("distance %d / %d", static_cast<int32_t>(r.eax), here); });

                 const int32_t limit = random.chance(50) ? 3000 : 32767;
                 const Vector3s centre = {randomShortOf(random, limit), randomShortOf(random, limit),
                                          randomShortOf(random, limit)};
                 const int32_t radius = random.chance(70) ? random.around(2000) : random.wide();
                 const uint32_t sphereArgs[] = {address(&centre), u(radius)};
                 const OriginalResult s = image().callThis(kSphereVisible, raw.self(), sphereArgs, 2);
                 const Quotient v = mine.sphereVisible(centre, radius);
                 const DivisionFault fault = faultOf(s.exception);
                 visible.same(fault == v.fault &&
                                  (fault != DivisionFault::None || static_cast<int32_t>(s.eax) == v.value),
                              [&]
                              {
                                  return text("(%d %d %d) r %d scale (%d %d %d): %d fault %d / %d fault %d", centre.x,
                                              centre.y, centre.z, radius, mine.scale.x, mine.scale.y, mine.scale.z,
                                              static_cast<int32_t>(s.eax), int(fault), v.value, int(v.fault));
                              });

                 const int32_t x = random.chance(50) ? random.around(40000) : random.wide();
                 const int32_t y = random.chance(50) ? random.around(40000) : random.wide();
                 const int32_t z = random.chance(50) ? random.around(40000) : random.wide();
                 const int32_t scale = random.chance(50) ? random.around(0x4000) : random.wide();
                 const uint32_t inArgs[] = {u(x), u(y), u(z), u(radius), u(scale)};
                 const OriginalResult q = image().callStack(kSphereInView, inArgs, 5);
                 const int32_t mineIn = sphereInView(x, y, z, radius, scale);
                 inView.same(static_cast<int32_t>(q.eax) == mineIn,
                             [&]
                             {
                                 return text("(%d %d %d) r %d scale %d: %d / %d", x, y, z, radius, scale,
                                             static_cast<int32_t>(q.eax), mineIn);
                             });

                 // Through the current transform.
                 Transform current;
                 current.scaled = Pose{randomAxes(random), randomWide(random)};
                 current.extraShift = static_cast<uint8_t>(random.chance(50) ? 0 : random.next() % 40);
                 RawTransform rawCurrent;
                 rawCurrent.from(current, raw.self());
                 put(raw.bytes, 0x24, rawCurrent.self());
                 mine.current = &current;
                 Vector3s originalOut{};
                 Vector3s mineOut{};
                 const uint32_t cameraArgs[] = {address(&originalOut), address(&centre), u(radius)};
                 const OriginalResult c = image().callThis(kCameraSphereInView, raw.self(), cameraArgs, 3);
                 const int32_t mineCamera = mine.sphereInView(mineOut, centre, radius);
                 cameraInView.same(static_cast<int32_t>(c.eax) == mineCamera && sameShort(originalOut, mineOut),
                                   [&]
                                   {
                                       return text("%d (%d %d %d) / %d (%d %d %d)", static_cast<int32_t>(c.eax),
                                                   originalOut.x, originalOut.y, originalOut.z, mineCamera, mineOut.x,
                                                   mineOut.y, mineOut.z);
                                   });
                 mine.current = &mine.own;
             });

    placed.check();
    looking.check();
    distance.check();
    visible.check();
    inView.check();
    cameraInView.check();
}

// ---- the transforms ----

TEST_CASE("original: a transform prepared, projected, linked, its distance and facing")
{
    if (!available())
    {
        return;
    }

    Comparison prepared("PrepareTransform");
    Comparison projected("Transform_projectToPixels");
    Comparison distance("Transform_distanceTo");
    Comparison facing("Transform_facing");

    parallel(prepared, 3000000, 0xC0FFEE11u,
             [&](Random& random, Tally& tally)
             {
                 Camera camera(640, 480, 4, 3);
                 camera.scale = random.chance(60) ? Vector3s{12288, kOne, 7094}
                                                  : Vector3s{randomShortOf(random, random.chance(50) ? 0x4000 : 32767),
                                                             randomShortOf(random, random.chance(50) ? 0x4000 : 32767),
                                                             randomShortOf(random, random.chance(50) ? 0x4000 : 32767)};
                 camera.halfWidth = random.chance(60) ? int16_t{321} : random.component();
                 camera.halfHeight = random.chance(60) ? int16_t{241} : random.component();
                 camera.distanceShift = static_cast<int16_t>(random.chance(80) ? 5 : random.around(40));
                 RawCamera rawCamera;
                 rawCamera.from(camera);
                 Transform mine;
                 mine.camera = &camera;
                 mine.pose = randomPose(random);
                 const uint8_t shift = static_cast<uint8_t>(random.chance(90) ? random.next() % 10 : random.next());
                 RawTransform raw;
                 raw.from(mine, rawCamera.self());
                 const uint32_t args[] = {shift};
                 image().callThis(kPrepareTransform, raw.self(), args, 1);
                 mine.prepare(shift);
                 const std::string d = raw.differs(mine);
                 tally.same(d.empty(), [&] { return text("shift %d, pose %s:", shift, text(mine.pose).c_str()) + d; });

                 image().callThis(kProjectToPixels, raw.self());
                 mine.projectToPixels();
                 const std::string e = raw.differs(mine);
                 projected.same(e.empty(), [&] { return e; });

                 // The distance and the facing from random eyes and shifts.
                 mine.eye = randomShort(random);
                 mine.extraShift = static_cast<uint8_t>(random.chance(50) ? 0 : random.next() % 40);
                 mine.shift = static_cast<uint8_t>(random.chance(80) ? random.next() % 10 : random.next());
                 const bool noCamera = random.chance(20);
                 mine.camera = noCamera ? nullptr : &camera;
                 raw.from(mine, noCamera ? 0 : rawCamera.self());
                 const Vector3s point = randomShort(random);
                 const Vector3s normal = randomShort(random);
                 const uint32_t pointArgs[] = {address(&point)};
                 const OriginalResult r = image().callThis(kTransformDistance, raw.self(), pointArgs, 1);
                 const int32_t here = mine.distanceTo(point);
                 distance.same(static_cast<int32_t>(r.eax) == here,
                               [&]
                               {
                                   return text("eye (%d %d %d) point (%d %d %d) shifts %d %d: %d / %d", mine.eye.x,
                                               mine.eye.y, mine.eye.z, point.x, point.y, point.z, mine.shift,
                                               mine.extraShift, static_cast<int32_t>(r.eax), here);
                               });
                 const uint32_t facingArgs[] = {address(&point), address(&normal)};
                 const OriginalResult f = image().callThis(kFacing, raw.self(), facingArgs, 2);
                 const int32_t faces = mine.facing(point, normal);
                 facing.same(static_cast<int32_t>(f.eax) == faces,
                             [&] { return text("%d / %d", static_cast<int32_t>(f.eax), faces); });
             });

    prepared.check();
    projected.check();
    distance.check();
    facing.check();
}

TEST_CASE("original: transforms linked into their camera")
{
    if (!available())
    {
        return;
    }

    Comparison linked("Transform_construct, _constructFromCurrent, _unlink");
    Random random(0xABCDEF01u);

    for (int i = 0; i < 100000; ++i)
    {
        Camera camera(640, 480, 4, 3);
        RawCamera rawCamera;

        rawCamera.from(camera);
        put(rawCamera.bytes, 0x24, rawCamera.self() + 0x28);

        const Pose pose = randomPose(random);
        const uint8_t shift = static_cast<uint8_t>(random.next() % 10);
        RawTransform first;
        RawTransform second;
        uint8_t poseBytes[0x20] = {};

        putPose(poseBytes, 0, pose);

        const uint32_t constructArgs[] = {rawCamera.self(), address(poseBytes), shift};

        image().callThis(kTransformConstruct, first.self(), constructArgs, 3);

        Transform mineFirst;

        mineFirst.begin(camera, pose, shift);

        const int16_t clip = random.chance(50) ? int16_t{0x1F} : int16_t{0};

        put(first.bytes, 0x22, clip);
        mineFirst.clip = clip;

        const uint32_t currentArgs[] = {rawCamera.self()};

        image().callThis(kTransformFromCurrent, second.self(), currentArgs, 1);

        Transform mineSecond;

        mineSecond.beginFromCurrent(camera);

        bool equal = first.differs(mineFirst).empty() && samePose(getPose(second.bytes, 0), mineSecond.pose) &&
                     get<int16_t>(second.bytes, 0x22) == mineSecond.clip;

        equal = equal && get<uint32_t>(rawCamera.bytes, 0x24) == second.self() && camera.current == &mineSecond &&
                get<uint32_t>(second.bytes, 0x28) == first.self() && mineSecond.saved == &mineFirst &&
                get<uint32_t>(first.bytes, 0x28) == rawCamera.self() + 0x28 && mineFirst.saved == &camera.own;
        image().callThis(kTransformUnlink, second.self());
        image().callThis(kTransformUnlink, first.self());
        mineSecond.unlink();
        mineFirst.unlink();
        equal = equal && get<uint32_t>(rawCamera.bytes, 0x24) == rawCamera.self() + 0x28 &&
                camera.current == &camera.own && get<uint32_t>(first.bytes, 0x24) == 0 && mineFirst.camera == nullptr;
        linked.same(equal, [&] { return first.differs(mineFirst); });
    }

    linked.check();
}

// ---- the vertex functions ----

TEST_CASE("original: the vertex functions, into corners and projected")
{
    if (!available())
    {
        return;
    }

    Comparison corners2("TransformVertices2");
    Comparison corners3("TransformVertices3");
    Comparison points2("the projected TransformVertices2");
    Comparison points3("the projected TransformVertices3");

    parallel(
        corners2, 2000000, 0x600DF00Du,
        [&](Random& random, Tally& tally)
        {
            // An applied pose as a prepared transform leaves it, or any.
            Camera camera(640, 480, 4, 3);
            Transform t;
            t.camera = &camera;
            t.pose = randomPose(random);
            t.prepare(static_cast<uint8_t>(random.next() % 8));
            if (random.chance(20))
            {
                t.applied = Pose{randomAxes(random), randomWide(random)};
            }
            const int count = 1 + static_cast<int>(random.next() % 24);
            const int32_t limit = random.chance(50) ? 2000 : 32767;
            std::array<Vertex2, 24> v2{};
            std::array<Vector3s, 24> v3{};
            for (int i = 0; i < count; ++i)
            {
                v2[i] = {randomShortOf(random, limit), randomShortOf(random, limit)};
                v3[i] = {randomShortOf(random, limit), randomShortOf(random, limit), randomShortOf(random, limit)};
            }
            uint8_t applied[0x20] = {};
            putPose(applied, 0, t.applied);
            std::array<ClipCorner, 24> originalCorners{};
            std::array<ClipCorner, 24> mineCorners{};
            std::memset(originalCorners.data(), 0x5A, sizeof originalCorners);
            std::memset(mineCorners.data(), 0x5A, sizeof mineCorners);
            const uint32_t args2[] = {address(originalCorners.data()), address(applied), address(v2.data()), u(count)};
            OriginalResult r = image().callStack(kVertices2, args2, 4);
            uint16_t here = cornersThrough(t.applied, std::span<ClipCorner>(mineCorners.data(), count),
                                           std::span<const Vertex2>(v2.data(), count));
            tally.same(static_cast<uint16_t>(r.eax) == here &&
                           std::memcmp(originalCorners.data(), mineCorners.data(), sizeof mineCorners) == 0,
                       [&] { return text("result %04X / %04X", r.eax & 0xFFFF, here); });

            std::memset(originalCorners.data(), 0x5A, sizeof originalCorners);
            std::memset(mineCorners.data(), 0x5A, sizeof mineCorners);
            const uint32_t args3[] = {address(originalCorners.data()), address(applied), address(v3.data()), u(count)};
            r = image().callStack(kVertices3, args3, 4);
            here = cornersThrough(t.applied, std::span<ClipCorner>(mineCorners.data(), count),
                                  std::span<const Vector3s>(v3.data(), count));
            corners3.same(static_cast<uint16_t>(r.eax) == here &&
                              std::memcmp(originalCorners.data(), mineCorners.data(), sizeof mineCorners) == 0,
                          [&] { return text("result %04X / %04X", r.eax & 0xFFFF, here); });

            // Projected: the half sizes in the applied pose.
            camera.halfWidth = random.chance(70) ? int16_t{321} : random.component();
            camera.halfHeight = random.chance(70) ? int16_t{241} : random.component();
            t.projectToPixels();
            putPose(applied, 0, t.applied);
            std::array<ScreenPoint, 24> originalPoints{};
            std::array<ScreenPoint, 24> minePoints{};
            std::memset(originalPoints.data(), 0x5A, sizeof originalPoints);
            std::memset(minePoints.data(), 0x5A, sizeof minePoints);
            const uint32_t pargs2[] = {address(originalPoints.data()), address(applied), address(v2.data()), u(count)};
            r = image().callStack(kPoints2, pargs2, 4);
            DivisionFault fault = pointsThrough(t.applied, std::span<ScreenPoint>(minePoints.data(), count),
                                                std::span<const Vertex2>(v2.data(), count));
            points2.same(faultOf(r.exception) == fault &&
                             std::memcmp(originalPoints.data(), minePoints.data(), sizeof minePoints) == 0,
                         [&] { return text("fault %d / %d", int(faultOf(r.exception)), int(fault)); });

            std::memset(originalPoints.data(), 0x5A, sizeof originalPoints);
            std::memset(minePoints.data(), 0x5A, sizeof minePoints);
            const uint32_t pargs3[] = {address(originalPoints.data()), address(applied), address(v3.data()), u(count)};
            r = image().callStack(kPoints3, pargs3, 4);
            fault = pointsThrough(t.applied, std::span<ScreenPoint>(minePoints.data(), count),
                                  std::span<const Vector3s>(v3.data(), count));
            points3.same(faultOf(r.exception) == fault &&
                             std::memcmp(originalPoints.data(), minePoints.data(), sizeof minePoints) == 0,
                         [&] { return text("fault %d / %d", int(faultOf(r.exception)), int(fault)); });
        });

    corners2.check();
    corners3.check();
    points2.check();
    points3.check();
}

// ---- the clipper ----

namespace
{
// A corner as a vertex function makes it, from a point in camera space.
ClipCorner cornerOf(int16_t x, int16_t y, int16_t z)
{
    ClipCorner c{x, y, z, 0};
    const Pose identity{identityAxes(), {0, 0, 0}};
    const Vector3s v{x, y, z};
    std::array<ClipCorner, 1> out{};

    cornersThrough(identity, out, std::span<const Vector3s>(&v, 1));
    c.code = out[0].code;

    return c;
}

// A random polygon in camera space: corners around a centre (in front, across the view, behind), of a size up to
// the 16-bit sums' overflow and sometimes past it.
std::vector<ClipCorner> randomPolygon(Random& random, int count)
{
    const int32_t size = random.chance(40) ? 300 : random.chance(60) ? 4000 : random.chance(70) ? 8000 : 20000;
    const int32_t cx = random.around(size);
    const int32_t cy = random.around(size);
    const int32_t cz =
        random.chance(70) ? static_cast<int32_t>(random.next() % static_cast<uint32_t>(size + 1)) : random.around(size);
    const int32_t spread = 1 + static_cast<int32_t>(random.next() % static_cast<uint32_t>(size));
    std::vector<ClipCorner> corners;

    for (int i = 0; i < count; ++i)
    {
        const auto clamp = [](int32_t v) { return static_cast<int16_t>(v < -32768 ? -32768 : v > 32767 ? 32767 : v); };

        corners.push_back(cornerOf(clamp(cx + random.around(spread)), clamp(cy + random.around(spread)),
                                   clamp(cz + random.around(spread))));
    }

    return corners;
}

// A call of the original on a thread of its own, given up (the thread ended by force) when it has not returned within
// the time: the clipper's endless loops. Nothing is open in the original's routines while they loop.
std::optional<OriginalResult> callWithin(const std::function<OriginalResult()>& call, DWORD milliseconds)
{
    struct Job
    {
        const std::function<OriginalResult()>* call;
        OriginalResult result;
    } job{&call, {}};

    HANDLE thread = CreateThread(
        nullptr, 0,
        [](void* p) -> DWORD
        {
            Job* j = static_cast<Job*>(p);
            j->result = (*j->call)();
            return 0;
        },
        &job, 0, nullptr);

    REQUIRE(thread != nullptr);

    const bool returned = WaitForSingleObject(thread, milliseconds) == WAIT_OBJECT_0;

    if (!returned)
    {
        TerminateThread(thread, 1);
        WaitForSingleObject(thread, INFINITE);
    }

    CloseHandle(thread);

    return returned ? std::optional<OriginalResult>(job.result) : std::nullopt;
}

// The polygons the clipper here says the original loops on: the original run with a time limit; it must not return.
struct EndlessCheck
{
    std::atomic<uint64_t> confirmed{0};
    std::atomic<uint64_t> returned{0};
    std::mutex mutex;
    std::string first;

    void check(const std::function<OriginalResult()>& call, const std::function<std::string()>& describe)
    {
        if (callWithin(call, 3000))
        {
            if (returned++ == 0)
            {
                std::lock_guard<std::mutex> lock(mutex);

                first = describe();
            }
        }
        else
        {
            ++confirmed;
        }
    }

    void report(const char* name)
    {
        MESSAGE(std::string(name) << ": the original loops for ever on " << confirmed.load()
                                  << " polygons as here, returns on " << returned.load()
                                  << (returned != 0 ? ", the first: " + first : std::string()));
        CHECK(returned.load() == 0);
    }
};

bool skipped(ClipStatus status)
{
    // The original works past its memory: not run (its endless loops are run with a time limit).
    return status == ClipStatus::SideCodesOverrun || status == ClipStatus::OutputFull ||
           status == ClipStatus::ReadPastEnd || status == ClipStatus::Uninitialised ||
           status == ClipStatus::InputTooLong;
}

constexpr size_t kOutPoints = 2048;
} // namespace

TEST_CASE("original: the clipper and the projection, plain and indexed")
{
    if (!available())
    {
        return;
    }

    Comparison plain("ClipAndProject");
    Comparison indexed("PolygonFromVertices");
    EndlessCheck endless;
    EndlessCheck endlessIndexed;
    std::array<std::atomic<uint64_t>, 8> statuses{};

    parallel(plain, 3000000, 0xD15EA5E5u,
             [&](Random& random, Tally& tally)
             {
                 const int count = random.chance(10)
                                       ? 1 + static_cast<int>(random.next() % 3)
                                       : 3 + static_cast<int>(random.next() % (random.chance(90) ? 10 : 60));
                 const std::vector<ClipCorner> corners = randomPolygon(random, count);
                 const bool closed = random.chance(90);
                 const int16_t halfWidth = random.chance(80) ? int16_t{321} : random.component();
                 const int16_t halfHeight = random.chance(80) ? int16_t{241} : random.component();
                 std::vector<ScreenPoint> mine(kOutPoints, ScreenPoint{0x5A5A, 0x5A5A});
                 const ClipResult here = clipAndProject(halfWidth, halfHeight, mine, corners, closed);
                 ++statuses[static_cast<size_t>(here.status)];
                 const auto describe = [&]
                 {
                     std::string d =
                         text("%d corners%s, half %d %d:", count, closed ? " closed" : "", halfWidth, halfHeight);
                     for (const ClipCorner& c : corners)
                     {
                         d += text(" (%d %d %d %X)", c.x, c.y, c.z, c.code);
                     }
                     return d;
                 };
                 if (here.status == ClipStatus::LoopsForEver)
                 {
                     ++tally.skipped;
                     RawCamera camera;
                     put(camera.bytes, 0x20, halfWidth);
                     put(camera.bytes, 0x22, halfHeight);
                     std::vector<ScreenPoint> theirs(kOutPoints, ScreenPoint{0x5A5A, 0x5A5A});
                     int16_t theirCount = 0x5A5A;
                     const uint32_t args[] = {
                         camera.self(), address(theirs.data()), address(&theirCount), address(corners.data()),
                         u(count),      closed ? 1u : 0u};
                     endless.check([&] { return image().callStack(kClipAndProject, args, 6); }, describe);
                 }
                 else if (skipped(here.status))
                 {
                     ++tally.skipped;
                 }
                 else
                 {
                     RawCamera camera;
                     put(camera.bytes, 0x20, halfWidth);
                     put(camera.bytes, 0x22, halfHeight);
                     std::vector<ScreenPoint> theirs(kOutPoints, ScreenPoint{0x5A5A, 0x5A5A});
                     int16_t theirCount = 0x5A5A;
                     const uint32_t args[] = {
                         camera.self(), address(theirs.data()), address(&theirCount), address(corners.data()),
                         u(count),      closed ? 1u : 0u};
                     const OriginalResult r = image().callStack(kClipAndProject, args, 6);
                     const DivisionFault fault = faultOf(r.exception);
                     bool equal = std::memcmp(theirs.data(), mine.data(), kOutPoints * sizeof(ScreenPoint)) == 0;
                     if (here.status == ClipStatus::DivisionFault)
                     {
                         equal = equal && fault == here.fault;
                     }
                     else
                     {
                         equal = equal && fault == DivisionFault::None && theirCount == here.count &&
                                 static_cast<int16_t>(r.eax) == here.count;
                     }
                     tally.same(equal,
                                [&]
                                {
                                    std::string d =
                                        text("%d corners%s, half %d %d: count %d fault %d / %d status %d fault %d;",
                                             count, closed ? " closed" : "", halfWidth, halfHeight, theirCount,
                                             int(fault), here.count, int(here.status), int(here.fault));
                                    for (const ClipCorner& c : corners)
                                    {
                                        d += text(" (%d %d %d %X)", c.x, c.y, c.z, c.code);
                                    }
                                    return d;
                                });
                 }

                 // The same corners through indices (a random order, some twice).
                 const int n = 2 + static_cast<int>(random.next() % 12);
                 std::vector<uint16_t> order(static_cast<size_t>(n));
                 for (uint16_t& index : order)
                 {
                     index = static_cast<uint16_t>(random.next() % static_cast<uint32_t>(count));
                 }
                 std::vector<ScreenPoint> mineIndexed(kOutPoints, ScreenPoint{0x5A5A, 0x5A5A});
                 Camera owner(640, 480, 4, 3);
                 owner.halfWidth = halfWidth;
                 owner.halfHeight = halfHeight;
                 Transform t;
                 t.camera = &owner;
                 const ClipResult hereIndexed = t.polygonFromVertices(mineIndexed, corners, {}, order, closed);
                 if (skipped(hereIndexed.status))
                 {
                     return;
                 }
                 const bool loops = hereIndexed.status == ClipStatus::LoopsForEver;
                 RawCamera camera;
                 put(camera.bytes, 0x20, halfWidth);
                 put(camera.bytes, 0x22, halfHeight);
                 RawTransform transform;
                 put(transform.bytes, 0x24, camera.self());
                 std::vector<ScreenPoint> theirs(kOutPoints, ScreenPoint{0x5A5A, 0x5A5A});
                 int16_t theirCount = 0x5A5A;
                 const uint32_t args[] = {transform.self(),        address(theirs.data()), address(&theirCount),
                                          address(corners.data()), address(order.data()),  u(n),
                                          closed ? 1u : 0u};
                 if (loops)
                 {
                     endlessIndexed.check([&] { return image().callStack(kPolygonFromVertices, args, 7); },
                                          [&] { return text("%d indices", n); });
                     return;
                 }
                 const OriginalResult r = image().callStack(kPolygonFromVertices, args, 7);
                 const DivisionFault fault = faultOf(r.exception);
                 bool equal = std::memcmp(theirs.data(), mineIndexed.data(), kOutPoints * sizeof(ScreenPoint)) == 0;
                 equal = equal && (hereIndexed.status == ClipStatus::DivisionFault
                                       ? fault == hereIndexed.fault
                                       : fault == DivisionFault::None && theirCount == hereIndexed.count);
                 indexed.same(equal,
                              [&]
                              {
                                  return text("%d indices: count %d fault %d / %d status %d", n, theirCount, int(fault),
                                              hereIndexed.count, int(hereIndexed.status));
                              });
             });

    const char* names[] = {"done",        "division fault",    "loops for ever", "side codes overrun",
                           "output full", "read past the end", "input too long", "uninitialised"};
    std::string counts;

    for (size_t i = 0; i < statuses.size(); ++i)
    {
        counts += text(" %s %llu", names[i], static_cast<unsigned long long>(statuses[i].load()));
    }

    MESSAGE("ClipAndProject here:" << counts);
    plain.check();
    indexed.check();
    endless.report("ClipAndProject");
    endlessIndexed.report("PolygonFromVertices");
}

TEST_CASE("original: a tile's polygon drawn and a projected polygon from its vertices")
{
    if (!available())
    {
        return;
    }

    Comparison terrain("DrawTerrainPolygon");
    Comparison copied("PolygonFromVertices, projected");

    parallel(terrain, 1000000, 0x7E77A1Au,
             [&](Random& random, Tally& tally)
             {
                 Camera camera(640, 480, 4, 3);
                 (void)camera.setCorners(-10000, -7500, 10000, 7500, 17320);
                 camera.setPose(Vector3i{random.around(0x200000), random.around(40000), random.around(0x200000)},
                                Vector3s{0, 0, kOne}, Vector3s{0, kOne, 0}, Vector3s{kOne, 0, 0});
                 camera.lookAlong(camera.pose.position, randomShort(random), Vector3s{0, kOne, 0}, 3);
                 // A tile's frame: the map's axes (z, x, y) of the camera's own pose, at a level's shift.
                 Transform t;
                 Pose tile = camera.own.pose;
                 tile.position = {random.around(0x40000), random.around(20000), random.around(0x40000)};
                 const uint8_t shift = static_cast<uint8_t>(random.chance(50) ? 3 : random.next() % 8);
                 t.begin(camera, tile, shift);
                 const bool project = random.chance(25);
                 if (project)
                 {
                     t.projectToPixels();
                 }
                 RawCamera rawCamera;
                 rawCamera.from(camera);
                 RawTransform raw;
                 raw.from(t, rawCamera.self());
                 const int count = 3 + static_cast<int>(random.next() % (random.chance(95) ? 12 : 80));
                 const int32_t limit = random.chance(50) ? 600 : 6000;
                 std::vector<Vertex2> vertices(static_cast<size_t>(count));
                 const int32_t cx = random.around(limit);
                 const int32_t cy = random.around(limit);
                 for (Vertex2& v : vertices)
                 {
                     v = {static_cast<int16_t>(cx + random.around(limit / 4)),
                          static_cast<int16_t>(cy + random.around(limit / 4))};
                 }
                 const bool closed = random.chance(90);
                 std::vector<ScreenPoint> mine(kOutPoints, ScreenPoint{0x5A5A, 0x5A5A});
                 const ClipResult here = t.terrainPolygon(mine, vertices, closed);
                 t.unlink();
                 if (skipped(here.status))
                 {
                     ++tally.skipped;
                     return;
                 }
                 std::vector<ScreenPoint> theirs(kOutPoints, ScreenPoint{0x5A5A, 0x5A5A});
                 int16_t theirCount = 0x5A5A;
                 const uint32_t args[] = {address(theirs.data()), address(&theirCount), address(vertices.data()),
                                          u(count), closed ? 1u : 0u};
                 const OriginalResult r = image().callThis(kTerrainPolygon, raw.self(), args, 5);
                 const DivisionFault fault = faultOf(r.exception);
                 bool equal = std::memcmp(theirs.data(), mine.data(), kOutPoints * sizeof(ScreenPoint)) == 0;
                 equal = equal && (here.status == ClipStatus::DivisionFault
                                       ? fault == here.fault
                                       : fault == DivisionFault::None && static_cast<int16_t>(r.eax) == here.count);
                 tally.same(equal,
                            [&]
                            {
                                return text("%d vertices%s: %d fault %d / %d status %d", count,
                                            project ? " projected" : "", static_cast<int16_t>(r.eax), int(fault),
                                            here.count, int(here.status));
                            });

                 // The projected copy of PolygonFromVertices.
                 std::vector<ScreenPoint> points(16);
                 for (ScreenPoint& p : points)
                 {
                     p = {random.component(), random.component()};
                 }
                 const int n = static_cast<int>(random.next() % 16);
                 std::vector<uint16_t> order(static_cast<size_t>(n) + 1);
                 for (uint16_t& index : order)
                 {
                     index = static_cast<uint16_t>(random.next() % 16);
                 }
                 t.projected = true;
                 std::vector<ScreenPoint> mineCopy(kOutPoints, ScreenPoint{0x5A5A, 0x5A5A});
                 const ClipResult c =
                     t.polygonFromVertices(mineCopy, {}, points, std::span<const uint16_t>(order.data(), n), closed);
                 RawTransform rawProjected;
                 put(rawProjected.bytes, 0x1E, uint32_t{1});
                 std::vector<ScreenPoint> theirCopy(kOutPoints, ScreenPoint{0x5A5A, 0x5A5A});
                 int16_t copiedCount = 0x5A5A;
                 const uint32_t copyArgs[] = {rawProjected.self(),    address(theirCopy.data()), address(&copiedCount),
                                              address(points.data()), address(order.data()),     u(n),
                                              closed ? 1u : 0u};
                 const OriginalResult q = image().callStack(kPolygonFromVertices, copyArgs, 7);
                 copied.same(copiedCount == c.count && static_cast<int16_t>(q.eax) == c.count &&
                                 std::memcmp(theirCopy.data(), mineCopy.data(), kOutPoints * sizeof(ScreenPoint)) == 0,
                             [&] { return text("%d: %d / %d", n, copiedCount, c.count); });
             });

    terrain.check();
    copied.check();
}

// ---- the draw list ----

TEST_CASE("original: the draw list sorted far to near")
{
    if (!available())
    {
        return;
    }

    Comparison sorted("DrawList_sort");

    parallel(sorted, 200000, 0x50E7ED11u,
             [&](Random& random, Tally& tally)
             {
                 const int count = random.chance(80) ? 1 + static_cast<int>(random.next() % 60)
                                                     : 1 + static_cast<int>(random.next() % kDrawListLength);
                 const uint32_t kind = random.next() % 4;
                 // Guards around the list: a scan that runs past it stops there, as it does here at the part's end.
                 std::vector<DrawEntry> theirs(static_cast<size_t>(count) + 2);
                 theirs.front() = {0xFFFFFFFFu, INT32_MAX};
                 theirs.back() = {0xFFFFFFFFu, INT32_MIN};
                 for (int i = 0; i < count; ++i)
                 {
                     int32_t depth = 0;
                     switch (kind)
                     {
                     case 0:
                         depth = static_cast<int32_t>(random.next() % 8); // many equal
                         break;
                     case 1:
                         depth = random.around(0x7FFF);
                         break;
                     case 2:
                         depth = random.chance(50) ? 0x7FFE : static_cast<int32_t>(random.next() % 0x7FFF);
                         break;
                     default:
                         depth = random.wide(); // past 16 bits
                         break;
                     }
                     theirs[static_cast<size_t>(i) + 1] = {static_cast<uint32_t>(i), depth};
                 }
                 std::vector<DrawEntry> mine(theirs.begin() + 1, theirs.end() - 1);
                 std::vector<DrawRange> pending(static_cast<size_t>(count));
                 const bool mineEndless = sortDrawList(mine, 0, count - 1, pending) == SortResult::Endless;
                 // The original's endless recursion ends in the overflow of this thread's stack, which the call
                 // catches; the stack's guard page is then put back for the next one.
                 const uint32_t args[] = {address(theirs.data() + 1), 0, u(count - 1)};
                 const OriginalResult r = image().callStack(kSortDrawList, args, 3);
                 const bool theirEndless = r.exception == EXCEPTION_STACK_OVERFLOW;
                 if (theirEndless)
                 {
                     REQUIRE(_resetstkoflw() != 0);
                 }
                 if (mineEndless)
                 {
                     ++tally.skipped;
                 }
                 bool equal = mineEndless == theirEndless && (theirEndless || r.exception == 0);
                 for (int i = 0; i < count && equal && !mineEndless; ++i)
                 {
                     const DrawEntry& a = theirs[static_cast<size_t>(i) + 1];
                     equal =
                         a.item == mine[static_cast<size_t>(i)].item && a.depth == mine[static_cast<size_t>(i)].depth;
                 }
                 tally.same(equal,
                            [&]
                            {
                                std::string d = text("%d entries of kind %u, endless %d / %d, exception %08X:", count,
                                                     kind, theirEndless, mineEndless, r.exception);
                                for (int i = 0; i < count && i < 24; ++i)
                                {
                                    d += text(" %u:%d/%u:%d", theirs[static_cast<size_t>(i) + 1].item,
                                              theirs[static_cast<size_t>(i) + 1].depth,
                                              mine[static_cast<size_t>(i)].item, mine[static_cast<size_t>(i)].depth);
                                }
                                return d;
                            });
             });

    sorted.check();
}

TEST_CASE("original: draw items allocated and put on the list, the pool's and the list's limits")
{
    if (!available())
    {
        return;
    }

    OriginalImage& o = image();
    Comparison added("DrawPool_alloc, Camera_addDrawItem");
    Random random(0xADD17E35u);
    std::vector<uint8_t> pool(kDrawPoolBytes + 0x2000);
    std::vector<DrawEntry> theirList(kDrawListLength + 1);

    struct Kind
    {
        DrawItemKind kind;
        uint32_t table;
        uint32_t asked;
    };

    const Kind kinds[] = {
        {DrawItemKind::Polygon, kPolygonItemTable, 0x100D}, {DrawItemKind::Points, kPointsItemTable, 0x100B},
        {DrawItemKind::Glyph, kGlyphItemTable, 0xD},        {DrawItemKind::Pixel, kPixelItemTable, 9},
        {DrawItemKind::Model, kModelItemTable, 0x62},       {DrawItemKind::Smoke, kSmokeItemTable, 0xE}};

    for (int scene = 0; scene < 300; ++scene)
    {
        put(o.bytesAt(kDrawPool), 0, address(pool.data()));

        const uint32_t bytes = random.chance(70) ? uint32_t{kDrawPoolBytes} : random.next() % 30000;
        const uint32_t beginArgs[] = {address(pool.data()), bytes};

        o.callStack(kPoolBegin, beginArgs, 2);

        RawCamera camera;

        put(camera.bytes, 0xFF, address(theirList.data()));
        put(camera.bytes, 0x103, int16_t{0});

        DrawList mine;

        mine.begin();

        DrawPool minePool;

        minePool.begin(static_cast<int32_t>(bytes));

        // The list's own pool counts the bytes too; this test follows the pool of the given size.
        const int items = static_cast<int>(random.next() % 2600);
        bool equal = true;

        for (int i = 0; i < items && equal; ++i)
        {
            const Kind& k = kinds[random.chance(70) ? 3 : random.next() % 6];
            const uint32_t allocArgs[] = {k.asked};
            const uint32_t place = o.callStack(kPoolAlloc, allocArgs, 1).eax;
            const std::optional<uint32_t> here = minePool.allocate(k.asked);

            equal = (place != 0) == here.has_value() && (place == 0 || place - address(pool.data()) == *here);

            if (place == 0)
            {
                const uint32_t addArgs[] = {0, 0};

                o.callThis(kAddDrawItem, camera.self(), addArgs, 2); // a NULL item: nothing

                continue;
            }

            // The item: its table, its count of points or words.
            const int16_t count = static_cast<int16_t>(random.next() % (k.kind == DrawItemKind::Model ? 0x1D : 0x400));
            const uint8_t extra = static_cast<uint8_t>(random.chance(90) ? 0 : 1);
            uint8_t* item = pool.data() + (place - address(pool.data()));

            put(item, 0, address(o.at(k.table)));
            put(item, 0x0A, count);
            item[0x0C] = extra;

            if (k.kind == DrawItemKind::Points)
            {
                put(item, 0x09, count);
            }

            if (k.kind == DrawItemKind::Model)
            {
                put(item, 0x28, count);
            }

            const int32_t depth = random.chance(50) ? random.around(0x7FFF) : random.wide();
            const uint32_t addArgs[] = {place, u(depth)};

            o.callThis(kAddDrawItem, camera.self(), addArgs, 2);

            const int32_t size = drawItemBytes(k.kind, count, k.kind == DrawItemKind::Polygon ? extra : 0);
            const std::optional<uint32_t> number = mine.add(size, depth);

            if (number)
            {
                minePool.commit(static_cast<uint32_t>(size));
            }

            const int16_t theirCount = get<int16_t>(camera.bytes, 0x103);

            equal = equal && theirCount == mine.count();

            if (equal && number)
            {
                const DrawEntry& e = theirList[static_cast<size_t>(*number)];

                equal = e.item == *here && e.depth == depth;
            }

            equal = equal && get<uint32_t>(o.bytesAt(kPoolNext), 0) - address(pool.data()) == minePool.next() &&
                    get<uint32_t>(o.bytesAt(kPoolLeft), 0) == minePool.left();
        }

        added.same(equal, [&] { return text("scene %d", scene); });
        o.callStack(kPoolEnd, nullptr, 0);
    }

    added.check();
}

// ---- the tile tree ----

TEST_CASE("original: a tile's corner against the view (TerrainOutcode)")
{
    if (!available())
    {
        return;
    }

    // The routine reads the camera through a global: one thread.
    Comparison outcode("TerrainOutcode");
    OriginalImage& o = image();
    std::array<uint8_t, 0x105> camera{};

    put(o.bytesAt(kTerrainCamera), 0, address(camera.data()));

    Random random(0x0C0DE5u);

    for (int i = 0; i < 1000000; ++i)
    {
        const Vector3s scale = random.chance(50) ? Vector3s{12288, 16384, 7094}
                                                 : Vector3s{random.component(), random.component(), random.component()};

        put(camera.data(), 0x1A, scale.x);
        put(camera.data(), 0x1C, scale.y);
        put(camera.data(), 0x1E, scale.z);

        const int32_t limit = random.chance(50) ? 3000 : 0x7FFF;
        const Vector3s point = {static_cast<int16_t>(random.around(limit)), static_cast<int16_t>(random.around(limit)),
                                static_cast<int16_t>(random.around(limit))};
        const uint32_t args[] = {address(&point)};
        const OriginalResult r = o.callStack(kTerrainOutcode, args, 1);
        const uint32_t mine = terrainOutcode(scale, point);

        outcode.same(r.eax == mine,
                     [&]
                     {
                         return text("(%d, %d, %d) scale (%d, %d, %d): %u / %u", point.x, point.y, point.z, scale.x,
                                     scale.y, scale.z, r.eax, mine);
                     });
    }

    put(o.bytesAt(kTerrainCamera), 0, uint32_t{0});
    outcode.check();
}
