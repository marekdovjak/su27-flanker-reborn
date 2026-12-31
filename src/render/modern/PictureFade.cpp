#include "render/modern/PictureFade.h"

namespace reborn::render::modern
{

namespace
{
// A jump: farther than any aircraft and any turn of the outside view carry the eye (world units; the second one a
// second).
constexpr float kJump = 300.0f * 32.0f;
constexpr float kJumpASecond = 8000.0f * 32.0f;

Vec3 way(const core::fixed::Vector3i& from, const Vec3& fromPart, const core::fixed::Vector3i& to, const Vec3& toPart)
{
    return {static_cast<float>(int64_t{to.x} - from.x) + (toPart.x - fromPart.x),
            static_cast<float>(int64_t{to.y} - from.y) + (toPart.y - fromPart.y),
            static_cast<float>(int64_t{to.z} - from.z) + (toPart.z - fromPart.z)};
}

Vec3 between(const Vec3& a, const Vec3& b, float share)
{
    return {a.x + (b.x - a.x) * share, a.y + (b.y - a.y) * share, a.z + (b.z - a.z) * share};
}
} // namespace

void EyeHistory::clear()
{
    count_ = 0;
    next_ = 0;
}

Fade EyeHistory::take(uint64_t nowUs, const ModernCamera& camera, double steps, uint32_t view)
{
    Moment now;

    now.us = nowUs;
    now.steps = steps;
    now.position = camera.position;
    now.fraction = camera.fraction;
    now.axes = camera.axes;

    if (count_ > 0)
    {
        const Vec3 moved = way(last_.position, last_.fraction, now.position, now.fraction);
        const bool back = nowUs < last_.us || steps < last_.steps;
        const uint64_t passed = back ? 0 : nowUs - last_.us;
        const float most = kJump + kJumpASecond * static_cast<float>(passed) / 1000000.0f;

        if (back || view != view_ || passed > kPauseUs || dot(moved, moved) > most * most)
        {
            clear();
        }
    }

    view_ = view;
    last_ = now;

    Fade fade;

    fade.on = true;
    fade.axes = now.axes;

    if (count_ > 0)
    {
        // The moment kFadeUs ago between the two kept around it; the oldest when all are younger.
        const uint64_t target = nowUs > kFadeUs ? nowUs - kFadeUs : 0;
        size_t older = 0;

        while (older + 1 < count_ && moment(older).us > target)
        {
            ++older;
        }

        const Moment& a = moment(older);
        const Moment& b = older > 0 ? moment(older - 1) : now;
        float share = 0.0f;

        if (a.us < target && b.us > a.us)
        {
            share = static_cast<float>(target - a.us) / static_cast<float>(b.us - a.us);
        }

        const Vec3 fromA = way(a.position, a.fraction, now.position, now.fraction);
        const Vec3 fromB = way(b.position, b.fraction, now.position, now.fraction);

        fade.moved = between(fromA, fromB, share);

        for (size_t i = 0; i < 3; ++i)
        {
            fade.axes[i] = between(a.axes[i], b.axes[i], share);
        }

        fade.steps = static_cast<float>((now.steps - a.steps) - (b.steps - a.steps) * static_cast<double>(share));
    }

    if (count_ == 0 || nowUs - moment(0).us >= kApartUs)
    {
        moments_[next_] = now;
        next_ = (next_ + 1) % kMoments;
        count_ = count_ < kMoments ? count_ + 1 : kMoments;
    }

    return fade;
}

} // namespace reborn::render::modern
