#include "sim/SeekerPick.h"

#include "core/Pose.h"
#include "core/X86.h"
#include "sim/World.h"

namespace reborn::sim
{

using namespace core;
using namespace core::fixed;
using x86::add;
using x86::sub;

namespace
{
constexpr int32_t kDepth = 0x5780;         // how far before and behind the target an object may be
constexpr int32_t kHeatFromBehind = 0xEA6; // the range from behind >> 8
} // namespace

int32_t infraredRange(const SimObject& target, const Vector3s& direction)
{
    const int32_t behind = static_cast<int16_t>(
        x86::sar(dot14(direction, target.pose.axes.axis[0]), 1) + kOne14);
    return x86::shl(int32_t{static_cast<int16_t>(x86::sar(x86::mul(behind, kHeatFromBehind), 14))}, 8);
}

SimObject* seekerPick(const World& world, uint32_t seen, int16_t cone, int32_t distance, const SimObject& seeker,
                      SimObject* current, const Vector3s& direction)
{
    SimObject* best = current;
    int32_t bestDistance = add(distance, kDepth);
    for (SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        if ((object->flags & kObjectMoving) == 0 || (object->flags & seen) == 0 || object == &seeker ||
            (object->flags & kObjectWeapon) != 0)
        {
            continue;
        }
        const Vector3i away = fixed::sub(object->pose.position, seeker.pose.position);
        const int32_t length = approxLength3(away.x, away.y, away.z);
        if (length < sub(distance, kDepth) || length > add(distance, kDepth))
        {
            continue;
        }
        Vector3s towards;
        scaleTo14(away, towards);
        normalize(towards);
        if (dot14(direction, towards) < cone || length > bestDistance)
        {
            continue;
        }
        best = object;
        bestDistance = length;
    }
    return best;
}

} // namespace reborn::sim
