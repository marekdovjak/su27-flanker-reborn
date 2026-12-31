// sim's effects against the original's own routines, run from the player's FSIM.LBB (Windows x86, with the game folder
// given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): an effect made along a direction, moving
// with a velocity and still, its step and its two moves, over random states (.claude/docs/weapons.md "Effects"). The
// original's routines take the effect as their object: the tests write the same state into an object of the original's
// layout and into this code's effect (the makings into a zeroed object, as the original's allocation gives one), run
// both and compare every field. The makers that allocate (the drag chute, the decoys, the jettison) are the flights'.
#include "core/Pose.h"
#include "data/FsimTables.h"
#include "data/SimTables.h"
#include "scene/FrameSnapshot.h"
#include "sim/DropBody.h"
#include "sim/Effect.h"
#include "sim/EjectionSeat.h"
#include "sim/GameData.h"
#include "sim/GuidedBody.h"
#include "sim/Shell.h"
#include "sim/World.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

using namespace reborn;
using namespace reborn::core::fixed;
using namespace reborn::sim;
using reborn::test::OriginalImage;
using reborn::test::OriginalResult;

namespace
{
// The routines' places in SCE 1.5's FSIM.LBB (thiscall: the effect in ecx).
constexpr uint32_t kMakeAlong = 0x4325E0;  // (kind, position*, speed, direction*, lifetime, drag)
constexpr uint32_t kMakeMoving = 0x4327B0; // (kind, position*, velocity*, lifetime, drag, scale)
constexpr uint32_t kMakeStill = 0x4329F0;  // (kind, position*, lifetime, scale)
constexpr uint32_t kStep = 0x432B70;
constexpr uint32_t kOldStep = 0x434CD0;
constexpr uint32_t kFlightModelStep = 0x434D00;
// The globals the makings read.
constexpr uint32_t kSimClock = 0x462B70;
constexpr uint32_t kFormatVersion = 0x4643F8;
constexpr uint32_t kSimRandom = 0x465768;
constexpr uint32_t kObjectKinds = 0x47E9A8; // 363 kinds of 0x12 bytes: the flags at +0xA, the health at +0xC
constexpr uint32_t kObjectKindSize = 0x12;
constexpr std::array<uint32_t, 4> kVersions{0x30314D46, 0x31314D46, 0x32314D46, 0x35314D46}; // "FM10".."FM15"

// The original's effect: its size and the fields' places.
constexpr size_t kEffectSize = 0xC2;

namespace at
{
constexpr uint32_t kId = 0x10;
constexpr uint32_t kSide = 0x12;
constexpr uint32_t kPose = 0x13; // axes, then the position at +0x12
constexpr uint32_t kDrawn = 0x31;
constexpr uint32_t kPoseFine = 0x4F; // axes (36 bytes), then the position at +0x24
constexpr uint32_t kKind = 0x7F;
constexpr uint32_t kHealth = 0x83;
constexpr uint32_t kFlags = 0x87;
constexpr uint32_t kReportedTo = 0x8B;
constexpr uint32_t kEcm = 0x8C;
constexpr uint32_t kSpeed = 0x91;
constexpr uint32_t kVelocity = 0x95;
constexpr uint32_t kCreated = 0xA2;
constexpr uint32_t kAge = 0xA6;
constexpr uint32_t kLifetime = 0xAA;
constexpr uint32_t kScale = 0xAE;
constexpr uint32_t kDrag = 0xB2;
constexpr uint32_t kVelocityFine = 0xB6;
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
    uint32_t state_ = 0x9E3779B9u;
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

struct Original
{
    OriginalImage image;
    GameData game;
    std::unique_ptr<World> world;
    std::string error;

    template <typename T>
    void put(uint32_t place, T value)
    {
        std::memcpy(image.bytesAt(place), &value, sizeof value);
    }

    template <typename T>
    T get(uint32_t place)
    {
        T value{};

        std::memcpy(&value, image.bytesAt(place), sizeof value);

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

// The same effect in the original's layout.
class OriginalEffect
{
public:
    uint32_t self()
    {
        return address(bytes_.data());
    }

    void clear()
    {
        bytes_.fill(0);
    }

    void from(const Effect& e)
    {
        clear();
        put<uint16_t>(at::kId, e.id);
        put<uint8_t>(at::kSide, e.side);
        putPose(at::kPose, e.pose);
        putPose(at::kDrawn, e.drawn);

        for (size_t a = 0; a < 3; ++a)
        {
            putVectorI(at::kPoseFine + static_cast<uint32_t>(12 * a), e.poseFine.axes.axis[a]);
        }

        putVectorI(at::kPoseFine + 0x24, e.poseFine.position);
        put<uint32_t>(at::kKind, e.kind);
        put<int32_t>(at::kHealth, e.health);
        put<uint32_t>(at::kFlags, e.flags);
        put<int32_t>(at::kSpeed, e.speed);
        putVectorS(at::kVelocity, e.velocity);
        put<uint32_t>(at::kCreated, e.created);
        put<int32_t>(at::kAge, e.age);
        put<int32_t>(at::kLifetime, e.lifetime);
        put<int32_t>(at::kScale, e.scale);
        put<int32_t>(at::kDrag, e.drag);
        putVectorI(at::kVelocityFine, e.velocityFine);
    }

    // `still`: the fine velocity is not compared (the original leaves what its memory held).
    void compare(const Effect& e, Comparison& c, uint64_t call, bool still = false)
    {
        c.same(e.id, get<uint16_t>(at::kId), "the id", call);
        c.same(e.side, get<uint8_t>(at::kSide), "the side", call);
        comparePose(e.pose, at::kPose, "the pose", c, call);
        comparePose(e.drawn, at::kDrawn, "the drawn pose", c, call);

        for (size_t a = 0; a < 3; ++a)
        {
            compareVectorI(e.poseFine.axes.axis[a], at::kPoseFine + static_cast<uint32_t>(12 * a), "the fine axes", c,
                           call);
        }

        compareVectorI(e.poseFine.position, at::kPoseFine + 0x24, "the fine position", c, call);
        c.same(e.kind, get<uint32_t>(at::kKind), "the kind", call);
        c.same(e.health, get<int32_t>(at::kHealth), "the health", call);
        c.same(e.flags, get<uint32_t>(at::kFlags), "the flags", call);
        c.same(e.reportedTo, get<uint8_t>(at::kReportedTo), "the sides reported to", call);
        c.same(e.ecm, get<uint8_t>(at::kEcm), "the ECM", call);
        c.same(e.speed, get<int32_t>(at::kSpeed), "the speed", call);
        compareVectorS(e.velocity, at::kVelocity, "the velocity", c, call);
        c.same(e.created, get<uint32_t>(at::kCreated), "the clock made at", call);
        c.same(e.age, get<int32_t>(at::kAge), "the age", call);
        c.same(e.lifetime, get<int32_t>(at::kLifetime), "the lifetime", call);
        c.same(e.scale, get<int32_t>(at::kScale), "the scale", call);
        c.same(e.drag, get<int32_t>(at::kDrag), "the drag", call);

        if (!still)
        {
            compareVectorI(e.velocityFine, at::kVelocityFine, "the fine velocity", c, call);
        }
    }

private:
    template <typename T>
    void put(uint32_t place, T value)
    {
        std::memcpy(bytes_.data() + place, &value, sizeof value);
    }

    template <typename T>
    T get(uint32_t place) const
    {
        T value{};

        std::memcpy(&value, bytes_.data() + place, sizeof value);

        return value;
    }

    void putVectorS(uint32_t place, const Vector3s& v)
    {
        put<int16_t>(place, v.x);
        put<int16_t>(place + 2, v.y);
        put<int16_t>(place + 4, v.z);
    }

    void putVectorI(uint32_t place, const Vector3i& v)
    {
        put<int32_t>(place, v.x);
        put<int32_t>(place + 4, v.y);
        put<int32_t>(place + 8, v.z);
    }

    void putPose(uint32_t place, const Pose& p)
    {
        for (size_t a = 0; a < 3; ++a)
        {
            putVectorS(place + static_cast<uint32_t>(6 * a), p.axes.axis[a]);
        }

        putVectorI(place + 0x12, p.position);
    }

    void compareVectorS(const Vector3s& v, uint32_t place, const char* what, Comparison& c, uint64_t call)
    {
        c.same(v.x, get<int16_t>(place), what, call);
        c.same(v.y, get<int16_t>(place + 2), what, call);
        c.same(v.z, get<int16_t>(place + 4), what, call);
    }

    void compareVectorI(const Vector3i& v, uint32_t place, const char* what, Comparison& c, uint64_t call)
    {
        c.same(v.x, get<int32_t>(place), what, call);
        c.same(v.y, get<int32_t>(place + 4), what, call);
        c.same(v.z, get<int32_t>(place + 8), what, call);
    }

    void comparePose(const Pose& p, uint32_t place, const char* what, Comparison& c, uint64_t call)
    {
        for (size_t a = 0; a < 3; ++a)
        {
            compareVectorS(p.axes.axis[a], place + static_cast<uint32_t>(6 * a), what, c, call);
        }

        compareVectorI(p.position, place + 0x12, what, c, call);
    }

    std::array<uint8_t, kEffectSize + 0x10> bytes_{};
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
    // Now and then a vertical or a zero direction (the makings' special cases).
    if (r.chance(5))
    {
        return {0, static_cast<int16_t>(r.chance(50) ? r.range(-0x4000, 0x4000) : 0), 0};
    }

    return {randomShort(r), randomShort(r), randomShort(r)};
}

Vector3i randomVectorI(Random& r)
{
    return {randomPosition(r), randomPosition(r), randomPosition(r)};
}

// A kind of random flags and health, the same in the original's table and in this code's.
uint32_t randomKind(Random& r, Original& o)
{
    const uint32_t index = static_cast<uint32_t>(r.range(1, 362));
    const uint16_t flags = static_cast<uint16_t>(r.chance(50) ? r.range(0, 7) : r.next());
    const int16_t health = static_cast<int16_t>(r.next());

    o.game.kinds[index].flags = flags;
    o.game.kinds[index].health = health;
    o.put<uint16_t>(kObjectKinds + index * kObjectKindSize + 0xA, flags);
    o.put<int16_t>(kObjectKinds + index * kObjectKindSize + 0xC, health);

    // Now and then the kind with high bits (the original reads its low 9 for the table).
    return r.chance(10) ? (index | (r.next() & 0xFFFFFE00u)) : index;
}

// The flight's state the makings read: its clock, version and generator.
void randomFlight(Random& r, Original& o, World& world)
{
    world.clock = r.next();
    world.version = static_cast<data::MissionVersion>(r.range(0, 3));
    world.random.seed(r.next());
    o.put<uint32_t>(kSimClock, world.clock);
    o.put<uint32_t>(kFormatVersion, kVersions[static_cast<size_t>(world.version)]);
    o.put<uint32_t>(kSimRandom, world.random.state());
}

constexpr uint64_t kCalls = 200000;

// A random effect, as the step finds one.
void randomEffect(Random& r, Effect& e)
{
    for (Vector3s& axis : e.pose.axes.axis)
    {
        axis = randomShort(r) == 0 ? Vector3s{0, 0, 0} : Vector3s{randomShort(r), randomShort(r), randomShort(r)};
    }

    e.pose.position = randomVectorI(r);

    if (r.chance(20))
    {
        e.pose.position.y = r.range(-3, 3);
    }

    e.drawn = {};

    for (Vector3i& axis : e.poseFine.axes.axis)
    {
        axis = randomVectorI(r);
    }

    e.poseFine.position = randomVectorI(r);
    e.id = static_cast<uint16_t>(r.next());
    e.side = static_cast<uint8_t>(r.range(0, 4));
    e.kind = r.next() & 0x1FF;
    e.health = static_cast<int32_t>(r.next());
    e.flags = r.chance(50) ? (0xF000u | static_cast<uint32_t>(r.range(0, 0x1FF))) : r.next();
    e.speed = r.chance(30) ? 0 : (r.chance(80) ? r.range(-5, 0x400) : static_cast<int32_t>(r.next()));
    e.velocity = {randomShort(r), randomShort(r), randomShort(r)};
    e.created = r.next();
    e.age = r.chance(30) ? r.range(0x4E, 0x62) : (r.chance(50) ? r.range(-2, 0x300) : static_cast<int32_t>(r.next()));
    e.lifetime = r.chance(70) ? r.range(0, 0x300) : static_cast<int32_t>(r.next());
    e.scale = r.chance(50) ? 0 : static_cast<int32_t>(r.next());
    e.drag = r.chance(20) ? r.range(-2, 0) : (r.chance(70) ? r.range(0, 0x400) : static_cast<int32_t>(r.next()));
    e.velocityFine = r.chance(70) ? Vector3i{r.range(-0x4000000, 0x4000000), r.range(-0x4000000, 0x4000000),
                                             r.range(-0x4000000, 0x4000000)}
                                  : randomVectorI(r);
}

// One step-like routine over random states: `ours` runs this code's on the effect.
template <typename Ours>
void compareStep(const char* name, uint32_t routine, Ours ours, bool compareResult)
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    World& world = *o.world;
    Random random;
    Comparison comparison(name);
    auto effect = std::make_unique<Effect>();
    auto theirs = std::make_unique<OriginalEffect>();

    for (uint64_t call = 0; call < kCalls; ++call)
    {
        Effect& e = *effect;

        randomEffect(random, e);
        theirs->from(e);
        comparison.call();

        const OriginalResult result = o.image.callThis(routine, theirs->self());
        const int32_t ourResult = ours(world, e);

        comparison.same(0, result.exception, "an exception", call);

        if (compareResult)
        {
            comparison.same(ourResult, static_cast<int32_t>(result.eax), "the result", call);
        }

        theirs->compare(e, comparison, call);
    }

    comparison.check();
}

// One making over random arguments: `ours` makes this code's effect, `call` the original's into a zeroed object.
template <typename Ours, typename Theirs>
void compareMaking(const char* name, Ours ours, Theirs theirsCall, bool still)
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    World& world = *o.world;
    Random random;
    Comparison comparison(name);
    auto effect = std::make_unique<Effect>();
    auto theirs = std::make_unique<OriginalEffect>();

    for (uint64_t call = 0; call < kCalls; ++call)
    {
        randomFlight(random, o, world);

        const uint32_t kind = randomKind(random, o);

        theirs->clear();
        comparison.call();

        const OriginalResult result = theirsCall(random, o, *theirs, kind);

        ours(world, *effect, kind);
        comparison.same(0, result.exception, "an exception", call);
        comparison.same(world.random.state(), o.get<uint32_t>(kSimRandom), "the generator", call);
        theirs->compare(*effect, comparison, call, still);
    }

    comparison.check();
}
} // namespace

TEST_CASE("original: an effect's step")
{
    compareStep(
        "Effect::step", kStep, [](World& world, Effect& e) { return static_cast<int32_t>(e.step(world)); }, true);
}

TEST_CASE("original: an effect's older move and its 128 Hz move")
{
    compareStep(
        "Effect::oldStep", kOldStep,
        [](World& world, Effect& e)
        {
            e.oldStep(world);
            return 0;
        },
        false);

    compareStep(
        "Effect::flightModelStep", kFlightModelStep,
        [](World& world, Effect& e)
        {
            e.flightModelStep(world);
            return 0;
        },
        false);
}

namespace
{
// The arguments of a making drawn once and given to both.
struct Arguments
{
    Vector3i position{};
    Vector3s direction{};
    int32_t speed = 0;
    int32_t lifetime = 0;
    int32_t drag = 0;
    int32_t scale = 0;
};

Arguments& arguments()
{
    static Arguments a;

    return a;
}

void drawArguments(Random& r)
{
    Arguments& a = arguments();

    a.position = randomVectorI(r);
    a.direction = randomVector(r);
    a.speed = r.chance(50) ? r.range(-0x400, 0x400) : static_cast<int32_t>(r.next());
    a.lifetime = r.chance(70) ? r.range(0, 0x400) : static_cast<int32_t>(r.next());
    a.drag = r.chance(20) ? -1 : (r.chance(70) ? r.range(0, 0x3000) : static_cast<int32_t>(r.next()));
    a.scale = r.chance(50) ? 0 : (r.chance(50) ? r.range(0, 0x8000) : static_cast<int32_t>(r.next()));
}
} // namespace

TEST_CASE("original: an effect made along a direction")
{
    compareMaking(
        "Effect::makeAlong",
        [](World& world, Effect& e, uint32_t kind)
        {
            const Arguments& a = arguments();
            e.makeAlong(world, kind, a.position, a.speed, a.direction, a.lifetime, a.drag);
        },
        [](Random& r, Original& o, OriginalEffect& theirs, uint32_t kind)
        {
            drawArguments(r);
            Arguments& a = arguments();
            const std::array<uint32_t, 6> args{kind,
                                               address(&a.position),
                                               static_cast<uint32_t>(a.speed),
                                               address(&a.direction),
                                               static_cast<uint32_t>(a.lifetime),
                                               static_cast<uint32_t>(a.drag)};
            return o.image.callThis(kMakeAlong, theirs.self(), args.data(), static_cast<uint32_t>(args.size()));
        },
        false);
}

TEST_CASE("original: an effect made moving (the decoys' chances by the version)")
{
    compareMaking(
        "Effect::makeMoving",
        [](World& world, Effect& e, uint32_t kind)
        {
            const Arguments& a = arguments();
            e.makeMoving(world, kind, a.position, a.direction, a.lifetime, a.drag, a.scale);
        },
        [](Random& r, Original& o, OriginalEffect& theirs, uint32_t kind)
        {
            drawArguments(r);
            Arguments& a = arguments();
            const std::array<uint32_t, 6> args{kind,
                                               address(&a.position),
                                               address(&a.direction),
                                               static_cast<uint32_t>(a.lifetime),
                                               static_cast<uint32_t>(a.drag),
                                               static_cast<uint32_t>(a.scale)};
            return o.image.callThis(kMakeMoving, theirs.self(), args.data(), static_cast<uint32_t>(args.size()));
        },
        false);
}

TEST_CASE("original: an effect made still")
{
    compareMaking(
        "Effect::makeStill",
        [](World& world, Effect& e, uint32_t kind)
        {
            const Arguments& a = arguments();
            e.makeStill(world, kind, a.position, a.lifetime, a.scale);
        },
        [](Random& r, Original& o, OriginalEffect& theirs, uint32_t kind)
        {
            drawArguments(r);
            Arguments& a = arguments();
            const std::array<uint32_t, 4> args{kind, address(&a.position), static_cast<uint32_t>(a.lifetime),
                                               static_cast<uint32_t>(a.scale)};
            return o.image.callThis(kMakeStill, theirs.self(), args.data(), static_cast<uint32_t>(args.size()));
        },
        true);
}

TEST_CASE("original: the state words the drawing reads of every body in the air")
{
    if (!available())
    {
        return;
    }

    // The routines (thiscall: the body in ecx; the drawn model's item: its axes, the words' count, the words).
    constexpr uint32_t kDropBodyWords = 0x414310;
    constexpr uint32_t kGuidedBodyWords = 0x4200F0;
    constexpr uint32_t kEffectWords = 0x432CF0;
    constexpr uint32_t kStoreWords = 0x432E10;
    constexpr uint32_t kSeatWords = 0x441160;
    constexpr uint32_t kShellWords = 0x451190;
    constexpr size_t kItemAxes = 0xA;
    constexpr size_t kItemCount = 0x28;
    constexpr size_t kItemWords = 0x2A;
    constexpr uint32_t kDropBodyState = 0xA6;
    constexpr uint32_t kGuidedBodyAge = 0xA6;
    constexpr uint32_t kSeatState = 0xA6;
    constexpr uint32_t kSeatAge = 0xA9;
    Original& o = original();
    World& world = *o.world;
    Random r;
    Comparison c("the bodies' state words");
    const auto drop = std::make_unique<DropBody>();
    const auto guided = std::make_unique<GuidedBody>();
    const auto shell = std::make_unique<Shell>();
    const auto effect = std::make_unique<Effect>();
    const auto seat = std::make_unique<EjectionSeat>();

    for (uint64_t call = 0; call < 60000; ++call)
    {
        std::array<uint8_t, 0x120> theirs{};
        std::array<uint8_t, 0x60> item{};
        const auto write = [](std::span<uint8_t> bytes, size_t place, auto value)
        { std::memcpy(bytes.data() + place, &value, sizeof value); };

        const auto readShort = [&item](size_t place)
        {
            int16_t value = 0;

            std::memcpy(&value, item.data() + place, sizeof value);

            return value;
        };

        core::fixed::Axes axes{};

        for (size_t a = 0; a < 3; ++a)
        {
            axes.axis[a] = {static_cast<int16_t>(r.range(-0x4000, 0x4000)),
                            static_cast<int16_t>(r.range(-0x4000, 0x4000)),
                            static_cast<int16_t>(r.range(-0x4000, 0x4000))};
        }

        write(item, kItemAxes, axes);

        const int32_t age = static_cast<int32_t>(r.next());

        world.clock = r.next();
        o.put<uint32_t>(kSimClock, world.clock);

        const SimObject* body = nullptr;
        uint32_t routine = 0;

        switch (call % 6)
        {
        case 0:
            drop->state = static_cast<int16_t>(r.next());
            write(theirs, kDropBodyState, drop->state);
            body = drop.get();
            routine = kDropBodyWords;
            break;

        case 1:
            guided->age = age;
            write(theirs, kGuidedBodyAge, age);
            body = guided.get();
            routine = kGuidedBodyWords;
            break;

        case 2:
        case 3:
            effect->droppedStore = call % 6 == 3;
            effect->age = age;
            effect->scale = r.range(0, 2) == 0 ? 0 : r.range(1, 0x7FFF);
            write(theirs, at::kAge, age);
            write(theirs, at::kScale, effect->scale);
            body = effect.get();
            routine = effect->droppedStore ? kStoreWords : kEffectWords;
            break;

        case 4:
            seat->parachuteToCome = r.range(0, 1) != 0;
            seat->age = age;
            seat->pose.axes = axes;
            seat->velocity = {static_cast<int16_t>(r.range(-0x1000, 0x1000)),
                              static_cast<int16_t>(r.range(-0x1000, 0x1000)),
                              static_cast<int16_t>(r.range(-0x1000, 0x1000))};
            write(theirs, at::kPose, axes);
            write(theirs, at::kVelocity, seat->velocity);
            write(theirs, kSeatState, static_cast<uint16_t>(seat->parachuteToCome ? 1 : 0));
            write(theirs, kSeatAge, age);
            body = seat.get();
            routine = kSeatWords;
            break;

        default:
            shell->created = r.next();
            write(theirs, at::kCreated, shell->created);
            body = shell.get();
            routine = kShellWords;
            break;
        }

        scene::DrawnObject ours{};

        REQUIRE(scene::bodyStateWords(world, *body, ours));

        const uint32_t argument = address(item.data());
        const OriginalResult result = o.image.callThis(routine, address(theirs.data()), &argument, 1);

        c.call();
        c.same(0, result.exception, "a fault", call);
        c.same(ours.stateCount, readShort(kItemCount), "the words' count", call);

        for (size_t i = 0; i < static_cast<size_t>(ours.stateCount); ++i)
        {
            c.same(ours.states[i], readShort(kItemWords + 2 * i), "a word", call);
        }

        for (size_t i = 0; i < 9; ++i)
        {
            const Vector3s& axis = axes.axis[i / 3];
            const int16_t was = i % 3 == 0 ? axis.x : i % 3 == 1 ? axis.y : axis.z;
            const int16_t scaled =
                ours.modelScale == 0
                    ? was
                    : static_cast<int16_t>(core::fixed::mulShift14(int32_t{was}, int32_t{ours.modelScale}));

            c.same(scaled, readShort(kItemAxes + 2 * i), "an axis scaled", call);
        }
    }

    c.check();
}
