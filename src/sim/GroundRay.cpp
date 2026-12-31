#include "sim/GroundRay.h"

#include "core/X86.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;
using x86::add;
using x86::mul;
using x86::sar;
using x86::shl;

namespace
{
constexpr int32_t kGravity = 0x4E7A;  // the vertical velocity's change a step << 14 (9.81 m/s^2)
constexpr int32_t kGravity4 = 0x139E; // and << 12

int32_t divide(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}
} // namespace

bool rayToGround(Vector3i& point, const Vector3i& from, const Vector3s& direction)
{
    if (int32_t{direction.y} >= kRayLevel)
    {
        return false;
    }

    const int32_t along = x86::neg(divShift14WideShortDivisor(from.y, direction.y).value);

    point = {add(from.x, mulShift14Wide(along, direction.x)), 0, add(from.z, mulShift14Wide(along, direction.z))};

    return true;
}

int16_t shotFallTime(int32_t height, int32_t vy)
{
    const int32_t lead = divide(shl(vy, 14), kGravity);
    const int32_t fall = divide(shl(height, 13), kGravity4);

    return static_cast<int16_t>(
        add(lead, static_cast<int32_t>(squareRoot(static_cast<uint32_t>(add(fall, mul(lead, lead)))))));
}

int32_t shotDrop(int32_t time)
{
    return sar(mul(mul(time, time), kGravity), 15);
}

} // namespace reborn::sim
