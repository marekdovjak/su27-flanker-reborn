#include "sim/GunLead.h"

#include "core/Pose.h"
#include "core/X86.h"
#include "sim/Aircraft.h"
#include "sim/Sensors.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;
using x86::mul;
using x86::sar;
using x86::shl;

namespace
{
constexpr int16_t kSlowestClosing = 200;
constexpr int32_t kGravity = 0x4E7A;

int32_t divide(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

int16_t part14(int16_t v, int32_t factor)
{
    return static_cast<int16_t>(sar(mul(int32_t{v}, factor), 14));
}
} // namespace

int16_t gunLead(Vector3s& direction, const Vector3i& gun, int16_t muzzleSpeed, const SimObject& target,
                const SimObject& shooter)
{
    const int32_t distance = directionTo(direction, target.pose.position, gun);
    Vector3s relative{static_cast<int16_t>(shooter.velocity.x - target.velocity.x),
                      static_cast<int16_t>(shooter.velocity.y - target.velocity.y),
                      static_cast<int16_t>(shooter.velocity.z - target.velocity.z)};

    if ((target.flags & kObjectAircraft) != 0)
    {
        // An aircraft turning: its velocity turned by its yaw and pitch rates.
        const Vector3s& rates = static_cast<const Aircraft&>(target).rates;
        const Vector3s fast{static_cast<int16_t>(shl(int32_t{target.velocity.x}, 3)),
                            static_cast<int16_t>(shl(int32_t{target.velocity.y}, 3)),
                            static_cast<int16_t>(shl(int32_t{target.velocity.z}, 3))};
        const Vector3s turn = cross14(fast, Vector3s{0, rates.y, rates.z});

        relative = {static_cast<int16_t>(relative.x - turn.x), static_cast<int16_t>(relative.y - turn.y),
                    static_cast<int16_t>(relative.z - turn.z)};
    }

    const int16_t opening = static_cast<int16_t>(-static_cast<int16_t>(dot14(relative, direction)));
    int16_t closing = static_cast<int16_t>(muzzleSpeed - opening);

    if (closing <= kSlowestClosing)
    {
        closing = kSlowestClosing;
    }

    const int16_t time = static_cast<int16_t>(divide(shl(distance, 4), closing));

    relative.y = static_cast<int16_t>(relative.y - static_cast<int16_t>(sar(mul(int32_t{time}, kGravity), 19)));

    const int32_t ahead =
        static_cast<int16_t>(kOne14 - static_cast<int16_t>(divide(shl(int32_t{opening}, 14), muzzleSpeed)));

    relative.x = static_cast<int16_t>(divide(shl(int32_t{relative.x}, 14), muzzleSpeed));
    relative.y = static_cast<int16_t>(divide(shl(int32_t{relative.y}, 14), muzzleSpeed));
    relative.z = static_cast<int16_t>(divide(shl(int32_t{relative.z}, 14), muzzleSpeed));
    direction = {static_cast<int16_t>(part14(direction.x, ahead) - relative.x),
                 static_cast<int16_t>(part14(direction.y, ahead) - relative.y),
                 static_cast<int16_t>(part14(direction.z, ahead) - relative.z)};
    normalize(direction);

    return static_cast<int16_t>(time >> 4);
}

} // namespace reborn::sim
