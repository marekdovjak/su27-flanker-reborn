// sim's trails against the original's own routines, run from the player's FSIM.LBB (Windows x86, with the game folder
// given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): a trail begun, its origin moved and its
// step over random states (.claude/docs/sim.md "Trails"). The original's routines take the trail as their object: the
// tests write the same state into an object of the original's layout (and the object it follows into another) and
// into this code's trail, run both and compare every field. A missile's trail (its kind's flag 1) is M6c's: left out.
#include "core/Pose.h"
#include "data/FsimTables.h"
#include "data/SimTables.h"
#include "sim/GameData.h"
#include "sim/Trail.h"
#include "sim/World.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdarg>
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
// The routines' places in SCE 1.5's FSIM.LBB (thiscall: the trail in ecx, no arguments).
constexpr uint32_t kTrailInit = 0x4012D0;
constexpr uint32_t kTrailMoveOrigin = 0x401370;
constexpr uint32_t kTrailStep = 0x4014C0;
// The player's two smoke trails (pointers): the step lets a cut one go there.
constexpr uint32_t kPlayerSmokeA = 0x4621A0;
constexpr uint32_t kPlayerSmokeB = 0x4621A4;

// The original's object and trail: their sizes and the fields' places.
constexpr size_t kObjectSize = 0xA2;
constexpr size_t kTrailSize = 0x29F;
constexpr size_t kOriginalPoints = 80; // its room; 40 used

namespace at
{
constexpr uint32_t kRefCount = 0x4;
constexpr uint32_t kPose = 0x13; // axes, then the position at +0x12
constexpr uint32_t kDrawn = 0x31;
constexpr uint32_t kPoseFine = 0x4F; // axes (36 bytes), then the position at +0x24
constexpr uint32_t kFlags = 0x87;
constexpr uint32_t kSpeed = 0x91;
constexpr uint32_t kVelocity = 0x95;
constexpr uint32_t kTrailFlags = 0xA2;
constexpr uint32_t kWidthShift = 0xA3;
constexpr uint32_t kColour = 0xA4;
constexpr uint32_t kOffset = 0xA5;
constexpr uint32_t kSteps = 0xAB;
constexpr uint32_t kAge = 0xAF;
constexpr uint32_t kWidth = 0xB3;
constexpr uint32_t kObject = 0xB7; // a pointer
constexpr uint32_t kHead = 0xBB;
constexpr uint32_t kTail = 0xBD;
constexpr uint32_t kPoints = 0xBF;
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
    uint32_t state_ = 0x3C6EF372u;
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
        MESSAGE(std::string(name_) << ": " << calls_ << " calls");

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

// The game's FSIM.LBB mapped once and a world made of its tables (the step reads the player's smoke from it).
struct Original
{
    OriginalImage image;
    GameData game;
    std::unique_ptr<World> world;
    std::string error;

    uint32_t word(uint32_t place)
    {
        uint32_t value = 0;

        std::memcpy(&value, image.bytesAt(place), sizeof value);

        return value;
    }

    void putWord(uint32_t place, uint32_t value)
    {
        std::memcpy(image.bytesAt(place), &value, sizeof value);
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

// An object a trail follows, this code's.
class Followed final : public SimObject
{
};

// The same state in the original's layout: the followed object and the trail.
class OriginalTrail
{
public:
    uint32_t self()
    {
        return address(trail_.data());
    }

    uint32_t followed()
    {
        return address(object_.data());
    }

    void from(const Trail& t, const SimObject& object)
    {
        object_.fill(0);
        put<int32_t>(object_, at::kRefCount, 1000); // never let go to 0 (its destructor would run)
        putPose(object_, at::kPose, object.pose);
        put<uint32_t>(object_, at::kFlags, object.flags);
        put<int32_t>(object_, at::kSpeed, object.speed);
        putVector(object_, at::kVelocity, object.velocity);

        trail_.fill(0);
        put<int32_t>(trail_, at::kRefCount, 1);
        putPose(trail_, at::kPose, t.pose);
        putPose(trail_, at::kDrawn, t.drawn);
        put<uint32_t>(trail_, at::kFlags, t.flags);
        put<uint8_t>(trail_, at::kTrailFlags, t.kindFlags);
        put<uint8_t>(trail_, at::kWidthShift, t.widthShift);
        put<uint8_t>(trail_, at::kColour, t.colour);
        putVector(trail_, at::kOffset, t.offset);
        put<uint32_t>(trail_, at::kSteps, t.steps);
        put<uint32_t>(trail_, at::kAge, t.age);
        put<int32_t>(trail_, at::kWidth, t.width);
        put<uint32_t>(trail_, at::kObject, t.followed != nullptr ? followed() : 0u);
        put<int16_t>(trail_, at::kHead, t.head);
        put<int16_t>(trail_, at::kTail, t.tail);

        for (size_t i = 0; i < t.points.size(); ++i)
        {
            putVector(trail_, at::kPoints + static_cast<uint32_t>(6 * i), t.points[i]);
        }

        // The room past the 40 used: a mark no routine may touch.
        for (size_t i = t.points.size(); i < kOriginalPoints; ++i)
        {
            putVector(trail_, at::kPoints + static_cast<uint32_t>(6 * i), {0x1234, -0x1234, 0x55});
        }
    }

    void compare(const Trail& t, Comparison& c, uint64_t call)
    {
        c.same(t.kindFlags, get<uint8_t>(trail_, at::kTrailFlags), "the kind's flags", call);
        c.same(t.widthShift, get<uint8_t>(trail_, at::kWidthShift), "the width's shift", call);
        c.same(t.colour, get<uint8_t>(trail_, at::kColour), "the colour", call);
        compareVector(t.offset, at::kOffset, "the offset", c, call);
        c.same(t.steps, get<uint32_t>(trail_, at::kSteps), "the steps", call);
        c.same(t.age, get<uint32_t>(trail_, at::kAge), "the age", call);
        c.same(t.width, get<int32_t>(trail_, at::kWidth), "the width", call);
        c.same(t.followed != nullptr ? followed() : 0u, get<uint32_t>(trail_, at::kObject), "the object", call);
        c.same(t.head, get<int16_t>(trail_, at::kHead), "the head", call);
        c.same(t.tail, get<int16_t>(trail_, at::kTail), "the tail", call);
        c.same(t.flags, get<uint32_t>(trail_, at::kFlags), "the object's flags", call);

        for (size_t i = 0; i < t.points.size(); ++i)
        {
            compareVector(t.points[i], at::kPoints + static_cast<uint32_t>(6 * i), "a point", c, call);
        }

        for (size_t i = t.points.size(); i < kOriginalPoints; ++i)
        {
            compareVector({0x1234, -0x1234, 0x55}, at::kPoints + static_cast<uint32_t>(6 * i), "the room past 40", c,
                          call);
        }

        comparePose(t.pose, at::kPose, "the pose", c, call);
        comparePose(t.drawn, at::kDrawn, "the drawn pose", c, call);
        c.same(t.poseFine.position.x, get<int32_t>(trail_, at::kPoseFine + 0x24), "the fine x", call);
        c.same(t.poseFine.position.y, get<int32_t>(trail_, at::kPoseFine + 0x28), "the fine y", call);
        c.same(t.poseFine.position.z, get<int32_t>(trail_, at::kPoseFine + 0x2C), "the fine z", call);
    }

private:
    template <typename T, size_t N>
    static void put(std::array<uint8_t, N>& bytes, uint32_t place, T value)
    {
        std::memcpy(bytes.data() + place, &value, sizeof value);
    }

    template <typename T, size_t N>
    static T get(const std::array<uint8_t, N>& bytes, uint32_t place)
    {
        T value{};

        std::memcpy(&value, bytes.data() + place, sizeof value);

        return value;
    }

    template <size_t N>
    static void putVector(std::array<uint8_t, N>& bytes, uint32_t place, const Vector3s& v)
    {
        put<int16_t>(bytes, place, v.x);
        put<int16_t>(bytes, place + 2, v.y);
        put<int16_t>(bytes, place + 4, v.z);
    }

    template <size_t N>
    static void putPose(std::array<uint8_t, N>& bytes, uint32_t place, const Pose& p)
    {
        for (size_t a = 0; a < 3; ++a)
        {
            putVector(bytes, place + static_cast<uint32_t>(6 * a), p.axes.axis[a]);
        }

        put<int32_t>(bytes, place + 0x12, p.position.x);
        put<int32_t>(bytes, place + 0x16, p.position.y);
        put<int32_t>(bytes, place + 0x1A, p.position.z);
    }

    void compareVector(const Vector3s& v, uint32_t place, const char* what, Comparison& c, uint64_t call)
    {
        c.same(v.x, get<int16_t>(trail_, place), what, call);
        c.same(v.y, get<int16_t>(trail_, place + 2), what, call);
        c.same(v.z, get<int16_t>(trail_, place + 4), what, call);
    }

    void comparePose(const Pose& p, uint32_t place, const char* what, Comparison& c, uint64_t call)
    {
        for (size_t a = 0; a < 3; ++a)
        {
            compareVector(p.axes.axis[a], place + static_cast<uint32_t>(6 * a), what, c, call);
        }

        c.same(p.position.x, get<int32_t>(trail_, place + 0x12), what, call);
        c.same(p.position.y, get<int32_t>(trail_, place + 0x16), what, call);
        c.same(p.position.z, get<int32_t>(trail_, place + 0x1A), what, call);
    }

    std::array<uint8_t, kObjectSize + 0x100> object_{};
    std::array<uint8_t, kTrailSize + 0x10> trail_{};
};

int16_t randomShort(Random& r)
{
    return static_cast<int16_t>(r.chance(70) ? r.range(-0x4000, 0x4000) : r.range(-0x8000, 0x7FFF));
}

int32_t randomPosition(Random& r)
{
    return r.chance(80) ? r.range(-0x1000000, 0x1000000) : static_cast<int32_t>(r.next());
}

Vector3s randomVector(Random& r)
{
    return {randomShort(r), randomShort(r), randomShort(r)};
}

// A random trail and the object it follows (a missile's trail left out: M6c).
void randomState(Random& r, Trail& t, Followed& object)
{
    for (Vector3s& axis : object.pose.axes.axis)
    {
        axis = randomVector(r);
    }

    object.pose.position = {randomPosition(r), randomPosition(r), randomPosition(r)};
    object.flags = r.chance(85) ? (kObjectAlive | kObjectSteps) : kObjectSteps;
    object.speed = r.chance(80) ? r.range(-20, 0x2C0) : static_cast<int32_t>(r.next());
    object.velocity = randomVector(r);

    for (Vector3s& axis : t.pose.axes.axis)
    {
        axis = randomVector(r);
    }

    t.pose.position = {randomPosition(r), randomPosition(r), randomPosition(r)};
    t.drawn = {};
    t.poseFine = {};
    t.flags = r.chance(50) ? (kObjectAlive | kObjectSteps) : r.next();
    t.kindFlags = static_cast<uint8_t>(r.range(0, 0xFF) & ~kTrailMissile);
    t.widthShift = static_cast<uint8_t>(r.range(0, 7));
    t.colour = static_cast<uint8_t>(r.range(0, 0xFF));
    t.offset = randomVector(r);
    t.steps = r.chance(20) ? Trail::kFirstSteps + static_cast<uint32_t>(r.range(-2, 6))
                           : (r.chance(70) ? static_cast<uint32_t>(r.range(0, 0x400)) : r.next());
    t.age = r.chance(30) ? static_cast<uint32_t>(r.range(0xE8, 0xF8)) : (r.chance(50) ? r.next() : r.next() % 0x100);
    t.width = static_cast<int32_t>(r.next());
    t.followed = r.chance(10) ? nullptr : &object;
    t.head = static_cast<int16_t>(r.chance(25) ? 0 : r.range(0, Trail::kLastPoint));
    t.tail = static_cast<int16_t>(r.chance(25) ? t.head : r.range(0, Trail::kLastPoint));

    for (Vector3s& p : t.points)
    {
        p = randomVector(r);
    }
}

constexpr uint64_t kCalls = 200000;

// One routine over random states: `ours` runs this code's on the trail.
template <typename Ours>
void compareRoutine(const char* name, uint32_t routine, Ours ours, bool compareResult, bool needsObject)
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    World& world = *o.world;
    Random random;
    Comparison comparison(name);
    auto trail = std::make_unique<Trail>();
    auto object = std::make_unique<Followed>();
    auto theirs = std::make_unique<OriginalTrail>();

    for (uint64_t call = 0; call < kCalls; ++call)
    {
        Trail& t = *trail;

        randomState(random, t, *object);

        if (needsObject && t.followed == nullptr)
        {
            t.followed = object.get();
        }

        theirs->from(t, *object);

        // The player's smoke: this trail now and then, else another (never written) or none.
        const std::array<uint32_t, 3> choices{theirs->self(), 0x12345678u, 0u};
        const uint32_t smokeA = choices[static_cast<size_t>(random.range(0, 2))];
        const uint32_t smokeB = choices[static_cast<size_t>(random.range(0, 2))];

        o.putWord(kPlayerSmokeA, smokeA);
        o.putWord(kPlayerSmokeB, smokeB);

        const auto ourSmoke = [&t](uint32_t smoke)
        { return smoke == 0 ? nullptr : (smoke == 0x12345678u ? reinterpret_cast<Trail*>(0x1000) : &t); };

        world.playerSmoke = {ourSmoke(smokeA), ourSmoke(smokeB)};

        comparison.call();

        const OriginalResult result = o.image.callThis(routine, theirs->self());
        const int32_t ourResult = ours(world, t);

        comparison.same(0, result.exception, "an exception", call);

        if (compareResult)
        {
            comparison.same(ourResult, static_cast<int32_t>(result.eax), "the result", call);
        }

        theirs->compare(t, comparison, call);

        const auto smokeOf = [&](const Trail* smoke)
        { return smoke == nullptr ? 0u : (smoke == &t ? theirs->self() : 0x12345678u); };

        comparison.same(smokeOf(world.playerSmoke[0]), o.word(kPlayerSmokeA), "the player's first smoke", call);
        comparison.same(smokeOf(world.playerSmoke[1]), o.word(kPlayerSmokeB), "the player's second smoke", call);
    }

    world.playerSmoke = {};
    comparison.check();
}
} // namespace

TEST_CASE("original: a trail begun")
{
    compareRoutine(
        "Trail::begin", kTrailInit,
        [](World&, Trail& t)
        {
            t.begin();
            return 0;
        },
        false, true);
}

TEST_CASE("original: a trail's origin moved")
{
    compareRoutine(
        "Trail::moveOrigin", kTrailMoveOrigin,
        [](World&, Trail& t)
        {
            t.moveOrigin();
            return 0;
        },
        false, true);
}

TEST_CASE("original: a trail's step")
{
    compareRoutine(
        "Trail::step", kTrailStep, [](World& world, Trail& t) { return static_cast<int32_t>(t.step(world)); }, true,
        false);
}
