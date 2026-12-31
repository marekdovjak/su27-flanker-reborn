// sim's sensors against the original's own routines, run from the player's FSIM.LBB (Windows x86, with the game folder
// given to CMake as REBORN_GAME_DIR; without it the case says so and passes): a radar's reach by the target's size,
// aspect and jamming over millions of targets (.claude/docs/sim.md "A sensor's search"); a unit's sensor made, by the
// file's version (.claude/docs/sim.md "Ground objects and units"); a unit's antenna turned for its model (scene's
// turnAntenna, scene.md "The model's state words"). The target is passed as the original's object: its kind at 0x7F,
// its axes at 0x13, its ECM at 0x8C; the kinds' half lengths in its table.
#include "scene/FrameSnapshot.h"
#include "sim/GroundObjects.h"
#include "sim/Sensors.h"
#include "sim/World.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>

using namespace reborn;
using namespace reborn::sim;
using core::fixed::Vector3s;
using reborn::test::OriginalImage;
using reborn::test::OriginalResult;

namespace
{
constexpr uint32_t kRadarRange = 0x445650;       // cdecl (target*, range, direction Vec3s*, ignore jamming)
constexpr uint32_t kKindHalfLength = 0x480330;   // the kinds' half lengths, 16 bits each
constexpr uint32_t kGroundSensorInit = 0x44A3E0; // thiscall (sensor, radar type*, its unit*)
constexpr uint32_t kRadarTypes = 0x467E48;       // 14 of 0x40 bytes, the search period at +0x26
constexpr uint32_t kRadarTypeSize = 0x40;
constexpr uint32_t kSearchPeriod = 0x26;
constexpr uint32_t kFormatVersion = 0x4643F8;
constexpr uint32_t kRandomSeed = 0x465768;
constexpr uint32_t kSimClock = 0x462B70;
constexpr std::array<uint32_t, 4> kVersions{0x30314D46, 0x31314D46, 0x32314D46, 0x35314D46}; // "FM10".."FM15"

struct Original
{
    OriginalImage image;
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

        if (!o->image.load(folder + "/FSIM.LBB"))
        {
            o->error = o->image.error();
        }

        return o;
    }();

    return *loaded;
}

uint32_t address(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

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

    int16_t anyShort()
    {
        const uint32_t pick = next() % 8;

        return pick == 0 ? int16_t{0} : (pick == 1 ? int16_t{-32768} : static_cast<int16_t>(next()));
    }

private:
    uint32_t state_ = 0x5E750125;
};

class Target final : public SimObject
{
};
} // namespace

TEST_CASE("original: a radar's reach by the target's size, aspect and jamming")
{
    if (!original().error.empty())
    {
        MESSAGE("skipped: " << original().error);
        return;
    }

    OriginalImage& image = original().image;
    auto game = std::make_unique<GameData>();
    auto world = std::make_unique<World>(*game);

    // The kinds' half lengths: every size's edges, then any.
    std::array<int16_t, data::kObjectKinds> saved{};

    std::memcpy(saved.data(), image.bytesAt(kKindHalfLength), sizeof saved);

    Random random;

    for (size_t k = 0; k < data::kObjectKinds; ++k)
    {
        const int16_t half =
            k < 64 ? static_cast<int16_t>(k * 32 - 64 + static_cast<int32_t>(random.next() % 64)) : random.anyShort();

        game->kinds[k].halfLength = half;
        std::memcpy(image.bytesAt(kKindHalfLength + 2 * static_cast<uint32_t>(k)), &half, 2);
    }

    std::array<uint8_t, 0x100> object{};
    Target target;
    uint64_t differences = 0;
    uint64_t calls = 0;

    for (int n = 0; n < 3000000; ++n)
    {
        target.kind = static_cast<int16_t>(random.next() % data::kObjectKinds);

        const bool unitAxis = n % 2 == 0;

        for (int16_t* v : {&target.pose.axes.axis[0].x, &target.pose.axes.axis[0].y, &target.pose.axes.axis[0].z})
        {
            *v = unitAxis ? static_cast<int16_t>(static_cast<int32_t>(random.next() % 0x8001) - 0x4000)
                          : random.anyShort();
        }

        target.ecm = static_cast<uint8_t>(random.next());

        Vector3s direction{};

        for (int16_t* v : {&direction.x, &direction.y, &direction.z})
        {
            *v = unitAxis ? static_cast<int16_t>(static_cast<int32_t>(random.next() % 0x8001) - 0x4000)
                          : random.anyShort();
        }

        const int32_t range =
            n % 4 == 0 ? static_cast<int32_t>(random.next()) : static_cast<int32_t>(random.next() % 20000000);
        const bool ignore = random.next() % 4 == 0;

        // The original's object: the kind (32 bits) at 0x7F, the first axis at 0x13, the ECM at 0x8C.
        object.fill(0);

        const uint32_t kind = static_cast<uint32_t>(target.kind);

        std::memcpy(object.data() + 0x7F, &kind, 4);
        std::memcpy(object.data() + 0x13, &target.pose.axes.axis[0], 6);
        object[0x8C] = target.ecm;

        const uint32_t args[4] = {address(object.data()), static_cast<uint32_t>(range), address(&direction),
                                  ignore ? 1u : 0u};
        const OriginalResult r = image.callStack(kRadarRange, args, 4);
        const int32_t ours = radarReach(*world, target, range, direction, ignore);

        ++calls;

        if (r.exception != 0 || static_cast<int32_t>(r.eax) != ours)
        {
            if (differences++ == 0)
            {
                MESSAGE("first difference: kind " << kind << " range " << range << " original "
                                                  << static_cast<int32_t>(r.eax) << " ours " << ours);
            }
        }
    }

    std::memcpy(image.bytesAt(kKindHalfLength), saved.data(), sizeof saved);
    MESSAGE("radar reach: " << calls << " calls, " << differences << " differences");
    CHECK(differences == 0);
}

TEST_CASE("original: a unit's sensor made, by the file's version")
{
    if (!original().error.empty())
    {
        MESSAGE("skipped: " << original().error);
        return;
    }

    OriginalImage& image = original().image;
    auto game = std::make_unique<GameData>();
    auto world = std::make_unique<World>(*game);
    std::array<uint8_t, data::kRadarTypes * kRadarTypeSize> saved{};

    std::memcpy(saved.data(), image.bytesAt(kRadarTypes), saved.size());

    const uint32_t savedVersion = *reinterpret_cast<const uint32_t*>(image.bytesAt(kFormatVersion));
    Random random;

    // The sensor as the original holds it (its unit, its antenna at +4, the countdown at +0xC, its type at +0x10).
    std::array<uint8_t, 0x14> sensor{};
    std::array<uint8_t, 0x100> unit{};
    uint64_t differences = 0;
    uint64_t calls = 0;

    for (int n = 0; n < 200000; ++n)
    {
        const size_t version = random.next() % 4;

        world->version = static_cast<data::MissionVersion>(version);
        std::memcpy(image.bytesAt(kFormatVersion), &kVersions[version], 4);

        const uint32_t seed = random.next();

        world->random.seed(seed);
        std::memcpy(image.bytesAt(kRandomSeed), &seed, 4);
        world->clock = random.next();
        std::memcpy(image.bytesAt(kSimClock), &world->clock, 4);

        const uint8_t type = static_cast<uint8_t>(random.next() % data::kRadarTypes);
        const uint32_t typeAt = kRadarTypes + type * kRadarTypeSize;
        int32_t period = 0;

        std::memcpy(&period, image.bytesAt(typeAt + kSearchPeriod), 4);

        if (n % 2 == 0)
        {
            period = random.next() % 4 == 0 ? static_cast<int32_t>(random.next())
                                            : static_cast<int32_t>(random.next() % 0x400);
            std::memcpy(image.bytesAt(typeAt + kSearchPeriod), &period, 4);
        }

        game->groundUnits.radarTypes[type].searchPeriod = period;
        sensor.fill(0xCC);

        const uint32_t args[2] = {address(image.bytesAt(typeAt)), address(unit.data())};
        const OriginalResult r = image.callThis(kGroundSensorInit, address(sensor.data()), args, 2);
        UnitSensor ours;

        ours.countdown = static_cast<int32_t>(0xCCCCCCCCu);
        initSensor(*world, ours, type);
        ++calls;

        int32_t countdown = 0;
        Antenna antenna;

        std::memcpy(&countdown, sensor.data() + 0xC, 4);
        std::memcpy(&antenna.bits, sensor.data() + 4, 2);
        std::memcpy(&antenna.heading, sensor.data() + 6, 2);
        std::memcpy(&antenna.pitch, sensor.data() + 8, 2);
        std::memcpy(&antenna.clock, sensor.data() + 10, 2);

        uint32_t seedAfter = 0;

        std::memcpy(&seedAfter, image.bytesAt(kRandomSeed), 4);

        if (r.exception != 0 || countdown != ours.countdown || antenna.bits != ours.antenna.bits ||
            antenna.heading != ours.antenna.heading || antenna.pitch != ours.antenna.pitch ||
            antenna.clock != ours.antenna.clock || seedAfter != world->random.state() || ours.type != type)
        {
            if (differences++ == 0)
            {
                MESSAGE("first difference: version " << version << " type " << int{type} << " countdown " << countdown
                                                     << " ours " << ours.countdown << " seed " << seedAfter << " ours "
                                                     << world->random.state());
            }
        }
    }

    std::memcpy(image.bytesAt(kRadarTypes), saved.data(), saved.size());
    std::memcpy(image.bytesAt(kFormatVersion), &savedVersion, 4);
    MESSAGE("sensors made: " << calls << " calls, " << differences << " differences");
    CHECK(differences == 0);
}

// A unit's antenna turned for its model (scene's turnAntenna against Antenna_turn): the antenna, its target's heading
// and pitch, on or off, the simulation's clock some steps on (wrapping at 16 bits); its three words in the item, the
// count moved on by 3, the antenna left turned with the gun's bit cleared, the same as ours.
TEST_CASE("original: a unit's antenna turned for its model")
{
    if (!original().error.empty())
    {
        MESSAGE("skipped: " << original().error);
        return;
    }

    constexpr uint32_t kAntennaTurn = 0x457800; // thiscall (item*, heading, pitch, on)
    constexpr size_t kItemStateCount = 0x28;
    constexpr size_t kItemStates = 0x2A;
    OriginalImage& image = original().image;
    Random random;
    uint64_t differences = 0;
    uint64_t calls = 0;

    for (int n = 0; n < 1000000; ++n)
    {
        sim::Antenna antenna;

        antenna.bits = static_cast<uint16_t>(random.next());
        antenna.heading = n % 3 == 0 ? static_cast<int16_t>(random.next() & 0x3FFF) : random.anyShort();
        antenna.pitch = n % 3 == 0 ? static_cast<int16_t>(random.next() % 0x800) : random.anyShort();
        antenna.clock = random.anyShort();

        const int32_t later = antenna.clock + static_cast<int32_t>(random.next() % 300);
        const uint32_t clock = n % 4 == 0 ? random.next() : static_cast<uint32_t>(later);
        const int16_t toHeading = n % 2 == 0 ? int16_t{0} : random.anyShort();
        const int16_t toPitch = n % 2 == 0 ? int16_t{0x1C7} : random.anyShort();
        const bool on = random.next() % 2 == 0;

        // The original's antenna and an item with some words already in it.
        alignas(8) std::array<uint8_t, 8> theirs{};
        std::memcpy(theirs.data(), &antenna.bits, 2);
        std::memcpy(theirs.data() + 2, &antenna.heading, 2);
        std::memcpy(theirs.data() + 4, &antenna.pitch, 2);
        std::memcpy(theirs.data() + 6, &antenna.clock, 2);
        alignas(8) std::array<uint8_t, kItemStates + 256> item{};

        const int16_t before = static_cast<int16_t>(random.next() % 40);

        std::memcpy(item.data() + kItemStateCount, &before, 2);

        const int32_t simClock = static_cast<int32_t>(clock);

        std::memcpy(image.bytesAt(kSimClock), &simClock, 4);

        const std::array<uint32_t, 4> args = {static_cast<uint32_t>(reinterpret_cast<uintptr_t>(item.data())),
                                              static_cast<uint32_t>(static_cast<int32_t>(toHeading)),
                                              static_cast<uint32_t>(static_cast<int32_t>(toPitch)), on ? 1u : 0u};
        const uint32_t self = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(theirs.data()));
        const OriginalResult result = image.callThis(kAntennaTurn, self, args.data(), 4);

        ++calls;

        sim::Antenna turned = antenna;
        const std::array<int16_t, 3> ours = scene::turnAntenna(clock, turned, toHeading, toPitch, on);
        int16_t count = 0;

        std::memcpy(&count, item.data() + kItemStateCount, 2);

        std::array<int16_t, 3> words{};

        std::memcpy(words.data(), item.data() + kItemStates + 2 * static_cast<size_t>(before), 6);

        uint16_t bitsAfter = 0;
        int16_t headingAfter = 0;
        int16_t pitchAfter = 0;
        int16_t clockAfter = 0;

        std::memcpy(&bitsAfter, theirs.data(), 2);
        std::memcpy(&headingAfter, theirs.data() + 2, 2);
        std::memcpy(&pitchAfter, theirs.data() + 4, 2);
        std::memcpy(&clockAfter, theirs.data() + 6, 2);

        const bool same = result.exception == 0 && words == ours && count == before + 3 && bitsAfter == turned.bits &&
                          headingAfter == turned.heading && pitchAfter == turned.pitch && clockAfter == turned.clock;

        if (!same)
        {
            if (differences == 0)
            {
                MESSAGE("first difference: call " << n << ", ours " << ours[0] << " " << ours[1] << " " << ours[2]
                                                  << ", the original's " << words[0] << " " << words[1] << " "
                                                  << words[2]);
            }

            ++differences;
        }
    }

    MESSAGE("antenna: " << calls << " calls, " << differences << " differences");
    CHECK(differences == 0);
}
