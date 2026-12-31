#include "sim/BombFall.h"

#include "core/X86.h"

#include <array>

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;
using x86::add;
using x86::mul;
using x86::sar;
using x86::shl;
using x86::sub;

namespace
{
constexpr int32_t kFallingPull = 0x4E7A; // the vertical speed's change a step << 14 while it falls faster and faster
constexpr int32_t kBrakingPull = -0x9D0; // and while it falls faster than its fastest fall
constexpr int32_t kFastestFall = -100;
constexpr int32_t kFastestParachuteFall = -0x46;
constexpr int32_t kEjectorPush = 2; // the pylon pushes every bomb but the guided one down

constexpr int32_t kLeastDrag = 0x9CF; // the level speed's loss a step << 14
constexpr int32_t kGuidedMostDrag = 0x1A28;
constexpr int32_t kParachuteDrag = 0x139E8;
constexpr int32_t kRocketDrag = 0x9CF4;
constexpr int32_t kRocketLevelSpeed = 0x5A; // the BetAB's rocket carries it on by (this less its level speed) * 16

int32_t divide(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

// v * factor >> 14 in 16 bits.
int32_t part14(int16_t v, int32_t factor)
{
    return static_cast<int16_t>(sar(mul(int32_t{v}, factor), 14));
}

// a * b read as unsigned, shifted right.
int32_t productShifted(int32_t a, int32_t b, int32_t count)
{
    return static_cast<int32_t>(static_cast<uint32_t>(mul(a, b)) >> count);
}
} // namespace

BombFall bombFall(uint32_t kind, const Vector3i& position, const Vector3s& velocity)
{
    const int32_t level = static_cast<int32_t>(length2(velocity.x, velocity.z));
    const int32_t down = kind == kBombGuided ? int32_t{velocity.y} : int32_t{velocity.y} - kEjectorPush;
    int32_t fastest = kFastestFall;
    std::array<int32_t, 2> drags{kLeastDrag, kLeastDrag};

    if (kind == kBombParachute || kind == kBombRocket)
    {
        fastest = kFastestParachuteFall;

        const int32_t drag = kind == kBombRocket ? kRocketDrag : kParachuteDrag;

        drags = {drag, drag};
    }
    else if (kind == kBombGuided)
    {
        drags[1] = kGuidedMostDrag;
    }

    // Until the fastest fall is reached, and how high it is then.
    const int32_t change = shl(sub(down, fastest), 14);
    const int32_t pull = change > 0 ? kFallingPull : kBrakingPull;
    const int32_t changeTime = divide(change, pull);
    const int32_t heightThen =
        add(sub(mul(down, changeTime), sar(mul(sar(mul(pull, changeTime), 4), changeTime), 11)), position.y);

    BombFall fall;

    if (heightThen > 0)
    {
        fall.time = sub(changeTime, divide(heightThen, fastest));
    }
    else
    {
        const int32_t lead = divide(shl(down, 14), pull);
        int32_t root = static_cast<int32_t>(
            squareRoot(static_cast<uint32_t>(add(divide(shl(position.y, 9), sar(pull, 6)), mul(lead, lead)))));

        if (pull < 0)
        {
            root = x86::neg(root);
        }

        fall.time = add(root, lead);
    }

    Vector3s along{velocity.x, 0, velocity.z};

    normalize(along);

    const size_t ends = drags[0] == drags[1] ? 1 : 2;

    for (size_t i = 0; i < ends; ++i)
    {
        const int32_t drag = drags[i];

        // The level speed at the end; braked to nothing before it, it goes no further.
        int32_t levelAtEnd = sub(level, productShifted(sar(drag, 3), fall.time, 11));
        int32_t moving = fall.time;

        if (levelAtEnd < 0)
        {
            levelAtEnd = 0;
            moving = divide(shl(level, 14), drag);
        }

        const int32_t lost = productShifted(productShifted(drag, moving, 4), moving, 11);
        Vector3i& end = i == 0 ? fall.impact : fall.nearest;

        end = {add(sub(mul(int32_t{velocity.x}, moving), mulShift14Wide(lost, along.x)), position.x), 0,
               add(sub(mul(int32_t{velocity.z}, moving), mulShift14Wide(lost, along.z)), position.z)};

        if (i == 0 && kind == kBombRocket)
        {
            const int32_t carried = static_cast<int16_t>(shl(sub(kRocketLevelSpeed, levelAtEnd), 4));

            end.x = add(end.x, part14(along.x, carried));
            end.z = add(end.z, part14(along.z, carried));
        }
    }

    return fall;
}

} // namespace reborn::sim
