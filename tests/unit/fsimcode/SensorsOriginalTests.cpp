// sim's sensors against the original's own routines, run from the player's FSIM.LBB (Windows x86, with the game folder
// given to CMake as REBORN_GAME_DIR; without it the case says so and passes): a radar's reach by the target's size,
// aspect and jamming over millions of targets (.claude/docs/sim.md "A sensor's search"). The target is passed as the
// original's object: its kind at 0x7F, its axes at 0x13, its ECM at 0x8C; the kinds' half lengths in its table.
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
constexpr uint32_t kRadarRange = 0x445650;     // cdecl (target*, range, direction Vec3s*, ignore jamming)
constexpr uint32_t kKindHalfLength = 0x480330; // the kinds' half lengths, 16 bits each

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
