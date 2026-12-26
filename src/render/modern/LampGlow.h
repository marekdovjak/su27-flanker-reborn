// A lamp at night as a glowing point (.claude/docs/render-modern.md "The night's lights"), the same for the objects'
// light points and the ground's: how large its glow is and how much of its light arrives from a distance, and the
// shaders' part that colours it. Portable, no GL.
#pragma once

namespace reborn::render::modern
{

// A glow: a bright middle, 0.3 of its radius, and a soft light around it.
inline constexpr float kLampGlow = 140.0f;         // a glow's radius beside its lamp (world units)
inline constexpr float kLampLeast = 3.4f;          // the least and the most radius, in the original's pixels: the far
inline constexpr float kLampMost = 8.0f;           // lamps keep the first
inline constexpr float kLampLeastPixels = 4.0f;    // and in the target's
inline constexpr float kLampRaised = 0.15f;        // an object's lamp raised by so much of its radius (half the middle)
inline constexpr float kLampHalfLight = 512000.0f; // the distance half its light arrives from (world units, 16 km)
inline constexpr float kLampFades = 0.2f;          // the last part of its reach, over which it goes out

struct LampRadii
{
    float least = 0.0f; // the target's pixels
    float most = 0.0f;
};

// The least and the most radius of a glow on a target of `scale` pixels per the original's.
inline LampRadii lampRadii(float scale)
{
    LampRadii r;
    r.least = kLampLeast * scale < kLampLeastPixels ? kLampLeastPixels : kLampLeast * scale;
    r.most = kLampMost * scale < r.least ? r.least : kLampMost * scale;
    return r;
}

// The share of a lamp's light from a distance (world units): a far town is a haze of faint points, not a line.
inline float lampShare(float distance)
{
    const float away = distance / kLampHalfLight;
    return 1.0f / (1.0f + away * away);
}

} // namespace reborn::render::modern

// The fragments' part: a lamp's colour `away` from its middle (0) to its edge (1); the middle bright and a little
// whiter, the light around it soft to the edge. A lamp that is out (a blinking one's dark colour) shows nothing.
#define REBORN_LAMP_GLOW                                                                                               \
    "vec4 lampGlow(vec3 c, float away, float share)\n"                                                                 \
    "{\n"                                                                                                              \
    "    float most = max(c.r, max(c.g, c.b));\n"                                                                      \
    "    float middle = 1.0 - smoothstep(0.14, 0.34, away);\n"                                                         \
    "    float glow = 0.5 * (1.0 - away) * (1.0 - away);\n"                                                            \
    "    float light = share * max(middle, glow) * smoothstep(0.1, 0.25, most);\n"                                     \
    "    return vec4(mix(c, vec3(most), 0.4 * middle), light);\n"                                                      \
    "}\n"
