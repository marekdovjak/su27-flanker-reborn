// The change of detail made soft (.claude/docs/render-modern.md "The fade"): what comes into its reach, goes out of it
// or changes its level of detail does so over a quarter of a second. Nothing is kept of the things themselves: how much
// of a thing is shown follows from its distance now and its distance at the fade's beginning, so all that is
// remembered is where the eye was a moment ago. Portable, no GL.
#pragma once

#include "core/Pose.h"
#include "core/Types.h"
#include "render/modern/ModernCamera.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace reborn::render::modern
{

inline constexpr uint32_t kFadeUs = 250000; // how long a fade takes

// The share of the fade's time a thing was within its reach: `within` whether it is now; `now` and `then` how far
// within it is now and was at the fade's beginning (below 0: beyond), the way between them even. 1 when it is within
// and was, 0 when neither.
inline float fadeShare(bool within, float now, float then)
{
    if (within == (then >= 0.0f))
    {
        return within ? 1.0f : 0.0f;
    }

    const float inside = within ? now : then;
    const float outside = within ? then : now;
    const float way = inside - outside;

    if (!(way > 0.0f))
    {
        return within ? 1.0f : 0.0f;
    }

    const float share = inside / way;

    return share < 0.0f ? 0.0f : (share > 1.0f ? 1.0f : share);
}

// The eye's way since the fade's beginning, as a picture is drawn with it.
struct Fade
{
    bool on = false;            // false: everything as its distance now says
    Vec3 moved{};               // the eye's place now less its place then (world units)
    std::array<Vec3, 3> axes{}; // the camera's axes then (the cells' distances are measured along them)
    float steps = 0.0f;         // the simulation's steps between them (the objects' own way)
};

// Where the eye was in the last moments.
class EyeHistory
{
public:
    void clear();

    // The eye of a picture at the window's time, which never goes back; `steps` the simulation's moment. The way since
    // kFadeUs ago, or since the oldest moment known: nothing fades in a view's first picture. Another view (`view`), a
    // jump of the eye and a pause between two pictures begin anew.
    Fade take(uint64_t nowUs, const ModernCamera& camera, double steps, uint32_t view);

private:
    struct Moment
    {
        uint64_t us = 0;
        double steps = 0.0;
        core::fixed::Vector3i position{};
        Vec3 fraction{};
        std::array<Vec3, 3> axes{};
    };

    // The moments kept, no closer than kApartUs: enough for the fade's length at any refresh rate.
    static constexpr uint32_t kApartUs = 8000;
    static constexpr size_t kMoments = kFadeUs / kApartUs + 3;
    static constexpr uint32_t kPauseUs = 500000;

    const Moment& moment(size_t back) const // 0: the latest kept
    {
        return moments_[(next_ + kMoments - 1 - back) % kMoments];
    }

    std::array<Moment, kMoments> moments_{};
    size_t count_ = 0;
    size_t next_ = 0;
    Moment last_{}; // the last picture's
    uint32_t view_ = 0;
};

} // namespace reborn::render::modern

// The fragments' part: a pixel's own number, 0 up to 1, spread evenly over any few pixels (interleaved gradient noise).
// A thing drawn in the pixels whose number is under its share and another in the rest cover the target together.
#define REBORN_FADE_NOISE                                                                                              \
    "float fadeNoise()\n"                                                                                              \
    "{\n"                                                                                                              \
    "    return fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));\n"                      \
    "}\n"
