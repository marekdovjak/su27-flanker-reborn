#include "render/modern/ModernGround.h"

#include "core/X86.h"
#include "data/Symbol.h"
#include "render/gl/MeshParts.h"
#include "render/modern/LampGlow.h"
#include "scene/FrameSnapshot.h"
#include "scene/PictureLooks.h"
#include "scene/PoseSmoothing.h"

#include <new>

namespace reborn::render::modern
{

using namespace gl;

namespace
{

// The fragment shader's precision: high where the driver has it in fragments.
#define REBORN_FRAGMENT_PRECISION                                                                                      \
    "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"                                                                              \
    "precision highp float;\n"                                                                                         \
    "#else\n"                                                                                                          \
    "precision mediump float;\n"                                                                                       \
    "#endif\n"

// The ground's vertex (scene's GroundVertex) as five vectors.
constexpr const char* kAttributes[] = {"place", "normalStyle", "colours", "centre", "corner"};

// The programs, each with what its part of the ground needs and no more: a small graphics chip pays for all that a
// program holds at every corner and every pixel, and for a `discard` anywhere in it by looking at the depth late
// (render-modern.md "The ground's programs"). A vertex left out (past the reach, or by the camera's flags) goes beyond
// the far plane with its triangle. Their vectors and numbers:
//   place        metres from the chunk's centre (x, y up, z), or as `tiled` says; the kind
//   normalStyle  the normal; w, a polygon's style, is not read here: with it read too the graphics chip of a Nokia 808
//                stops for good at the first draw (player.md "The live background"). What a style means for the drawing
//                is in the kind.
//   colours      the shade, the colour, the second colour (frame indices), the pattern
//   centre       the tile's centre and level, or the mesh's centre and radius (metres)
//   corner       a dot's corner and side (the original's pixels); a contested face's corner: how far under (x)
//   tiled        1: the places from `centre` in its level's steps (PackedCorners.h)
//   offset       the chunk's centre from the camera (world units)
//   reach        the tiles' reach at levels 0, 2 and 4, the meshes' (metres)
//   meshes       flat: near within the radius plus x and at most y; the far styles' step; 1: the far set. Smooth: the
//                far styles' colours begin at x, one more by each z
//   flags        the points, the style 1 dots, the polygons filled
//   farStyles    flat: the two colours and the pattern; smooth: the colour seen (RGB)
//   light        the ambient, the sun's light, the light of the ground at sea level
//   under        how far under its rivals a contested face is drawn: a share of the distance (the depth of a point so
//                much farther, its place on the target kept)
//   pixel        clip units per pixel across and up, the target's pixels per the original's
//   lamps        the points' glow: its radius' pixels times the distance, least, most; km^-2
//   before       the eye's way since the fade's beginning (world units); 1: a fade, 0: none
//   reachBefore  the reach then
//   made         how much of the region shows
//   horizon      the elevation at the target's pixel (from its top left), the horizon's level
//   target       its height, the haze's start and end (km)
// The sea's look (REBORN_SEA; SeaLook.h's SeaNumbers):
//   waterColours the colours of the styles that are water (frame indices)
//   skyLow, skyHigh, seaHaze, glint, waveEye, windEye   its numbers of the picture
//   waves, mask  its textures: the waves' tile, the map's sea
//   maskEye      the eye's place in the mask, the mask's share a km, the eye's height (km)

// The flat look, all of it: the two colours chosen per pixel by the 4 x 4 pattern in the target's pixels.
constexpr const char* kFlatVertex =
    "attribute vec4 place;\n"
    "attribute vec4 colours;\n"
    "attribute vec4 centre;\n"
    "attribute vec4 corner;\n"
    "uniform mat4 matrix;\n"
    "uniform float tiled;\n"
    "uniform vec3 offset;\n"
    "uniform vec4 reach;\n"
    "uniform vec4 meshes;\n"
    "uniform vec3 flags;\n"
    "uniform vec3 farStyles[9];\n"
    "uniform vec4 patternRows[18];\n"
    "uniform float under;\n"
    "uniform vec3 pixel;\n"
    "varying vec3 indices;\n" // the colour, the second, 1: cut at the horizon
    "varying vec4 rows;\n"
    "void main()\n"
    "{\n"
    "    float kind = place.w;\n"
    "    vec3 spot = place.xyz;\n"
    "    if (tiled > 0.5)\n"
    "    {\n"
    "        float metres = kind > 2.5 ? 1.0 : (centre.w < 1.0 ? 4.0 : (centre.w < 3.0 ? 1.0 : 0.25));\n"
    "        spot = centre.xyz + spot * metres;\n"
    "    }\n"
    "    vec3 rel = offset + spot * 32.0;\n"
    "    bool keep = true;\n"
    "    vec3 look = colours.yzw;\n"
    "    if (kind < 2.5)\n"
    "    {\n"
    "        float d = length(offset + vec3(centre.x, 0.0, centre.z) * 32.0) / 32.0;\n"
    "        keep = d <= (centre.w < 1.0 ? reach.x : (centre.w < 3.0 ? reach.y : reach.z));\n"
    "        if (kind < 0.5)\n"
    "        {\n"
    "            keep = keep && (flags.z > 0.5 || kind < -0.5);\n"
    "        }\n"
    "        else\n"
    "        {\n"
    "            keep = keep && (kind < 1.5 ? flags.y : flags.x) > 0.5;\n"
    "        }\n"
    "    }\n"
    "    else if (kind < 5.5 || kind > 6.5)\n"
    "    {\n"
    "        float d = length(offset + centre.xyz * 32.0) / 32.0;\n"
    "        float beyond = d - centre.w - meshes.x;\n"
    "        keep = d <= reach.w && kind < 6.5;\n"
    "        if (beyond < 0.0 && d <= meshes.y)\n"
    "        {\n"
    "            keep = keep && kind < 3.5;\n"
    "        }\n"
    "        else if (meshes.w > 0.5)\n"
    "        {\n"
    "            float steps = beyond >= 8.0 * meshes.z ? 7.0 : (beyond < 0.0 ? -floor(-beyond / meshes.z) : "
    "floor(beyond / meshes.z));\n"
    "            keep = keep && kind > 3.5;\n"
    "            look = farStyles[int(clamp(steps + 1.0, 0.0, 8.0) + 0.5)];\n"
    "        }\n"
    "        else\n"
    "        {\n"
    "            keep = keep && kind > 4.5;\n"
    "            look = farStyles[0];\n"
    "        }\n"
    "    }\n"
    "    rows = patternRows[int(look.z + 0.5)];\n"
    "    indices = vec3(look.xy, kind < 0.5 ? 1.0 : 0.0);\n"
    "    gl_Position = matrix * vec4(rel, 1.0);\n"
    "    float below = kind > 2.5 && corner.z <= 0.0 ? corner.x : 0.0;\n"
    "    gl_Position.z -= matrix[3].z * (under + below);\n"
    "    if (corner.z > 0.0)\n"
    "    {\n"
    "        keep = keep && gl_Position.w > 0.0;\n"
    "        gl_Position.xy += corner.xy * (corner.z * pixel.z * 0.5) * pixel.xy * gl_Position.w;\n"
    "    }\n"
    "    if (!keep)\n"
    "    {\n"
    "        gl_Position = vec4(0.0, 0.0, 2.0, 1.0);\n"
    "    }\n"
    "}\n";

// The ground at sea level not above the horizon: the original's sky is drawn over it there.
constexpr const char* kFlatFragment = REBORN_FRAGMENT_PRECISION
    "uniform sampler2D palette;\n"
    "uniform vec4 horizon;\n"
    "uniform vec3 target;\n"
    "varying vec3 indices;\n"
    "varying vec4 rows;\n"
    "void main()\n"
    "{\n"
    "    if (indices.z > 0.5 && horizon.x + horizon.y * gl_FragCoord.x + horizon.z * (target.x - gl_FragCoord.y) > "
    "horizon.w)\n"
    "    {\n"
    "        discard;\n"
    "    }\n"
    "    vec3 a = texture2D(palette, vec2((floor(indices.x + 0.5) + 0.5) / 256.0, 0.5)).rgb;\n"
    "    vec3 b = texture2D(palette, vec2((floor(indices.y + 0.5) + 0.5) / 256.0, 0.5)).rgb;\n"
    "    float column = floor(mod(floor(gl_FragCoord.x) + 0.5, 4.0));\n"
    "    float row = floor(mod(target.x - 0.5 - floor(gl_FragCoord.y), 4.0));\n"
    "    float bits = floor(dot(rows, vec4(equal(vec4(row), vec4(0.0, 1.0, 2.0, 3.0)))) + 0.5);\n"
    "    fragmentColour = vec4(mix(b, a, mod(floor((bits + 0.5) / exp2(column)), 2.0)), 1.0);\n"
    "}\n";

// The smooth look: what comes or goes (PictureFade.h's fadeShare), `part` of it seen.
#define REBORN_GROUND_COMES                                                                                            \
    "uniform vec4 before;\n"                                                                                           \
    "uniform vec4 reachBefore;\n"                                                                                      \
    "uniform float made;\n"                                                                                            \
    "varying float part;\n"                                                                                            \
    "float shown(float reachNow, float reachThen, vec3 place)\n"                                                       \
    "{\n"                                                                                                              \
    "    float now = reachNow - length(place) / 32.0;\n"                                                               \
    "    float then = reachThen - length(place + before.xyz) / 32.0;\n"                                                \
    "    if ((now >= 0.0) == (then >= 0.0))\n"                                                                         \
    "    {\n"                                                                                                          \
    "        return now >= 0.0 ? 1.0 : 0.0;\n"                                                                         \
    "    }\n"                                                                                                          \
    "    return clamp(max(now, then) / abs(now - then), 0.0, 1.0);\n"                                                  \
    "}\n"
// Its ground at sea level, by day with its points (REBORN_POINTS), by night with them glowing (REBORN_LAMPS). The two
// colours' places in the palette are the same at all of a face's corners; `share` of the pixels has the first.
constexpr const char* kLevelVertex =
    "attribute vec4 place;\n"
    "attribute vec4 colours;\n"
    "attribute vec4 centre;\n"
    "uniform mat4 matrix;\n"
    "uniform float tiled;\n"
    "uniform vec3 offset;\n"
    "uniform vec4 reach;\n"
    "uniform vec3 flags;\n"
    "uniform float patternShare[18];\n"
    "varying vec3 relative;\n"
    "varying vec2 first;\n"
    "varying vec2 second;\n"
    "varying float share;\n"
    "#ifdef REBORN_SEA\n"
    "uniform vec4 waterColours;\n"
    "varying float water;\n"
    "#endif\n"
    "#ifdef REBORN_POINTS\n"
    "attribute vec4 corner;\n"
    "uniform vec3 pixel;\n"
    "varying float point;\n"
    "#endif\n"
    "#ifdef REBORN_LAMPS\n"
    "attribute vec4 corner;\n"
    "uniform vec3 pixel;\n"
    "uniform vec4 lamps;\n"
    "varying vec3 lamp;\n"
    "#endif\n" REBORN_GROUND_COMES "void main()\n"
    "{\n"
    "    vec3 spot = place.xyz;\n"
    "    if (tiled > 0.5)\n"
    "    {\n"
    "        spot = centre.xyz + spot * (centre.w < 1.0 ? 4.0 : (centre.w < 3.0 ? 1.0 : 0.25));\n"
    "    }\n"
    "    vec3 rel = offset + spot * 32.0;\n"
    "    relative = rel / 32000.0;\n"
    "    float d = length(offset + vec3(centre.x, 0.0, centre.z) * 32.0) / 32.0;\n"
    "    float most = centre.w < 1.0 ? reach.x : (centre.w < 3.0 ? reach.y : reach.z);\n"
    "    bool keep = d <= most;\n"
    "    part = made;\n"
    "    if (before.w > 0.5)\n"
    "    {\n"
    "        float mostThen = centre.w < 1.0 ? reachBefore.x : (centre.w < 3.0 ? reachBefore.y : reachBefore.z);\n"
    "        part = min(part, shown(most, mostThen, offset + vec3(centre.x, 0.0, centre.z) * 32.0));\n"
    "        keep = part > 0.0;\n"
    "    }\n"
    "    first = vec2((floor(colours.y + 0.5) + 0.5) / 256.0, 0.5);\n"
    "    second = vec2((floor(colours.z + 0.5) + 0.5) / 256.0, 0.5);\n"
    "    share = patternShare[int(colours.w + 0.5)];\n"
    "#ifdef REBORN_SEA\n"
    "    vec4 apart = abs(waterColours - colours.y);\n"
    "    water = place.w < 0.5 && min(min(apart.x, apart.y), min(apart.z, apart.w)) < 0.5 ? 1.0 : 0.0;\n"
    "#endif\n"
    "    gl_Position = matrix * vec4(rel, 1.0);\n"
    "#ifdef REBORN_LAMPS\n"
    "    lamp = vec3(0.0);\n"
    "    if (place.w > 0.5)\n"
    "    {\n"
    "        keep = keep && (place.w < 1.5 ? flags.y : flags.x) > 0.5 && gl_Position.w > 0.0;\n"
    "        float away = dot(relative, relative) * lamps.w;\n"
    "        lamp = vec3(corner.xy, part * clamp((1.0 - d / most) * 5.0, 0.0, 1.0) / (1.0 + away));\n"
    // (A lamp without a glow is none to the fragment shader: past the reach, where the fade still keeps its piece,
    // its square would be drawn as ground in the lamp's full colour.)
    "        keep = keep && lamp.z > 0.0;\n"
    "        float side = clamp(lamps.x / gl_Position.w, lamps.y, lamps.z);\n"
    "        gl_Position.xy += corner.xy * side * pixel.xy * gl_Position.w;\n"
    "    }\n"
    "    else\n"
    "    {\n"
    "        keep = keep && (flags.z > 0.5 || place.w < -0.5);\n"
    "    }\n"
    "#elif defined(REBORN_POINTS)\n"
    "    point = place.w > 0.5 ? 1.0 : 0.0;\n"
    "    if (place.w > 0.5)\n"
    "    {\n"
    "        keep = keep && (place.w < 1.5 ? flags.y : flags.x) > 0.5 && gl_Position.w > 0.0;\n"
    "        gl_Position.xy += corner.xy * (corner.z * pixel.z * 0.5) * pixel.xy * gl_Position.w;\n"
    "    }\n"
    "    else\n"
    "    {\n"
    "        keep = keep && (flags.z > 0.5 || place.w < -0.5);\n"
    "    }\n"
    "#else\n"
    "    keep = keep && place.w < 0.5 && (flags.z > 0.5 || place.w < -0.5);\n"
    "#endif\n"
    "    if (!keep)\n"
    "    {\n"
    "        gl_Position = vec4(0.0, 0.0, 2.0, 1.0);\n"
    "    }\n"
    "}\n";
#define REBORN_GROUND_HAZE(beyond)                                                                                     \
    "    float t = clamp((length(relative) - target.y) / (target.z - target.y), 0.0, 1.0);\n"                          \
    "    fragmentColour = vec4(mix(c, " beyond ", t * t * (3.0 - 2.0 * t)), 1.0);\n"
// The sea's look (render-modern.md "The sea"): the water's own colour and the sky in it, how much of each by the angle
// it is looked at from and by how rough it is; the sun's glint, the share of the small faces of the water that turn it
// to the eye. REBORN_SEA 1: rough everywhere alike; 2: waves of two sizes, whose slopes too small to show make it
// rougher; 3: patches of wind, and foam where the waves are steepest.
#define REBORN_SEA_LOOK                                                                                                \
    "#ifdef REBORN_SEA\n"                                                                                              \
    "varying float water;\n"                                                                                           \
    "uniform vec3 sun;\n"                                                                                              \
    "uniform vec3 skyLow;\n"                                                                                           \
    "uniform vec3 skyHigh;\n"                                                                                          \
    "uniform vec3 seaHaze;\n"                                                                                          \
    "uniform vec4 glint;\n"                                                                                            \
    "#if REBORN_SEA > 1\n"                                                                                             \
    "uniform sampler2D waves;\n"                                                                                       \
    "uniform vec4 waveEye;\n"                                                                                          \
    "uniform vec4 windEye;\n"                                                                                          \
    "#endif\n"                                                                                                         \
    "vec3 seaSeen(vec3 own)\n"                                                                                         \
    "{\n"                                                                                                              \
    "    vec3 v = relative / -length(relative);\n"                                                                     \
    "    vec2 slope = vec2(0.0);\n"                                                                                    \
    "#if REBORN_SEA == 1\n"                                                                                            \
    "    float rough = 0.036;\n"                                                                                       \
    "#else\n"                                                                                                          \
    "    vec2 p = relative.xz;\n"                                                                                      \
    "    vec4 a = texture2D(waves, vec2(dot(p, vec2(4.55, 2.65)), dot(p, vec2(-2.65, 4.55))) + waveEye.xy);\n"         \
    "    vec4 b = texture2D(waves, vec2(dot(p, vec2(1.13, -0.37)), dot(p, vec2(0.37, 1.13))) + waveEye.zw);\n"         \
    "    vec2 ga = a.xy * 2.0 - 1.0;\n"                                                                                \
    "    vec2 gb = b.xy * 2.0 - 1.0;\n"                                                                                \
    "    vec2 lost = vec2(max(a.z * 0.5 - dot(ga, ga), 0.0), max(b.z * 0.5 - dot(gb, gb), 0.0));\n"                    \
    "    vec2 much = vec2(0.38, 0.33);\n"                                                                              \
    "    float rough = 0.012;\n"                                                                                       \
    "#if REBORN_SEA > 2\n"                                                                                             \
    "    float gusts = 0.55 * texture2D(waves, vec2(dot(p, vec2(0.071, 0.043)), dot(p, vec2(-0.043, 0.071)))\n"        \
    "        + windEye.xy).a + 0.45 * texture2D(waves, vec2(dot(p, vec2(0.019, -0.031)), dot(p, vec2(0.031, "          \
    "0.019)))\n"                                                                                                       \
    "        + windEye.zw).a;\n"                                                                                       \
    "    float wind = mix(0.55 + smoothstep(0.3, 0.75, gusts), 1.0, smoothstep(12.0, 55.0, length(p)) * 0.8);\n"       \
    "    much *= wind;\n"                                                                                              \
    "    rough *= 0.4 + 0.6 * wind;\n"                                                                                 \
    "#endif\n"                                                                                                         \
    "    slope = vec2(dot(ga, vec2(4.55, -2.65)), dot(ga, vec2(2.65, 4.55))) * (much.x / 5.265)\n"                     \
    "        + vec2(dot(gb, vec2(1.13, 0.37)), dot(gb, vec2(-0.37, 1.13))) * (much.y / 1.189);\n"                      \
    "    rough += dot(lost, much * much);\n"                                                                           \
    "#endif\n"                                                                                                         \
    "    vec3 n = normalize(vec3(-slope.x, 1.0, -slope.y));\n"                                                         \
    "    float facing = max(dot(n, v), 0.0);\n"                                                                        \
    "    float sigma = sqrt(rough);\n"                                                                                 \
    "    float mirror = 0.02 + 0.98 * pow(1.0 - facing, 5.0 * exp(-2.69 * sigma))\n"                                   \
    "        / (1.0 + 22.7 * sigma * sqrt(sigma));\n"                                                                  \
    "    float up = clamp(2.0 * facing * n.y - v.y, 0.0, 1.0);\n"                                                      \
    "    vec3 c = mix(own, mix(skyLow, skyHigh, clamp((up + sigma) * 1.6 - 0.1, 0.0, 1.0)), mirror);\n"                \
    "#if REBORN_SEA > 2\n"                                                                                             \
    "    float foam = smoothstep(0.34, 0.56, ga.x + 0.5 * gb.x + 0.30 * (wind - 1.25)) * smoothstep(0.42, 0.62, "      \
    "b.w);\n"                                                                                                          \
    "    c = mix(c, own * 0.2 + skyLow * 0.82, foam * 0.8);\n"                                                         \
    "#endif\n"                                                                                                         \
    "    vec3 h = normalize(v + sun);\n"                                                                               \
    "    vec2 off = -h.xz / h.y - slope;\n"                                                                            \
    "    float turned = 0.02 + 0.98 * pow(1.0 - max(dot(h, v), 0.0), 5.0);\n"                                          \
    "    float shine = turned * exp(-dot(off, off) / rough)\n"                                                         \
    "        / (12.57 * rough * max(v.y, 0.08) * h.y * h.y * h.y * h.y);\n"                                            \
    "    return mix(c, glint.rgb, glint.w * (1.0 - exp(-shine * glint.w)));\n"                                         \
    "}\n"                                                                                                              \
    "#endif\n"
// Its haze: the water goes to a colour of its own.
#define REBORN_LEVEL_HAZE                                                                                              \
    "#ifdef REBORN_SEA\n"                                                                                              \
    "    vec3 beyond = hazeColour;\n"                                                                                  \
    "    if (water > 0.5)\n"                                                                                           \
    "    {\n"                                                                                                          \
    "        beyond = seaHaze;\n"                                                                                      \
    "        c = seaSeen(c);\n"                                                                                        \
    "    }\n" REBORN_GROUND_HAZE("beyond") "#else\n" REBORN_GROUND_HAZE("hazeColour") "#endif\n"
constexpr const char* kLevelFragment = REBORN_FRAGMENT_PRECISION
    "uniform sampler2D palette;\n"
    "uniform vec4 horizon;\n"
    "uniform vec3 target;\n"
    "uniform vec3 hazeColour;\n"
    "varying vec3 relative;\n"
    "varying vec2 first;\n"
    "varying vec2 second;\n"
    "varying float share;\n"
    "varying float part;\n"
    "#ifdef REBORN_LAMPS\n"
    "varying vec3 lamp;\n" REBORN_LAMP_GLOW "#endif\n"
    "#ifdef REBORN_POINTS\n"
    "varying float point;\n"
    "#else\n"
    "const float point = 0.0;\n"
    "#endif\n" REBORN_SEA_LOOK "void main()\n"
    "{\n"
    "    vec3 c = texture2D(palette, first).rgb;\n"
    "#ifdef REBORN_LAMPS\n"
    "    if (lamp.z > 0.0)\n"
    "    {\n"
    "        float away = length(lamp.xy);\n"
    "        if (away >= 1.0)\n"
    "        {\n"
    "            discard;\n"
    "        }\n"
    "        fragmentColour = lampGlow(c, away, lamp.z);\n"
    "        return;\n"
    "    }\n"
    "#endif\n"
    "    if (point < 0.5 && horizon.x + horizon.y * gl_FragCoord.x + horizon.z * (target.x - gl_FragCoord.y) > "
    "horizon.w)\n"
    "    {\n"
    "        discard;\n"
    "    }\n"
    "    c = mix(texture2D(palette, second).rgb, c, share);\n" REBORN_LEVEL_HAZE
    "    fragmentColour.a = part < 0.996 ? part : 1.0;\n"
    "}\n";
// The meshes over it, near and far alike, the contested faces with them.
// With REBORN_RELIEF (render-modern.md "The hills' relief") the light is taken at each pixel, from 2 on with the slopes
// and shades of the relief's tile, laid from above twice, its sides 2.6 km and 620 m (whole times in a region, so it
// goes on over a region's border); less of it the steeper the slope, down which it is drawn out.
#define REBORN_HILL_LIGHT                                                                                              \
    "#ifdef REBORN_RELIEF\n"                                                                                           \
    "varying vec3 slope;\n"                                                                                            \
    "varying vec3 spotAt;\n"                                                                                           \
    "uniform vec3 sun;\n"                                                                                              \
    "uniform vec3 light;\n"                                                                                            \
    "#if REBORN_RELIEF > 1\n"                                                                                          \
    "uniform sampler2D tile;\n"                                                                                        \
    "uniform float strength;\n"                                                                                        \
    "#endif\n"                                                                                                         \
    "vec3 seenAs(vec3 own)\n"                                                                                          \
    "{\n"                                                                                                              \
    "    vec3 n = normalize(slope);\n"                                                                                 \
    "    float sky = 1.0;\n"                                                                                           \
    "#if REBORN_RELIEF > 1\n"                                                                                          \
    "    vec2 at = spotAt.xz / 65536.0;\n"                                                                             \
    "    vec4 a = texture2D(tile, vec2(dot(at, vec2(23.0, 11.0)), dot(at, vec2(-11.0, 23.0))));\n"                     \
    "    vec4 b = texture2D(tile, vec2(dot(at, vec2(97.0, -41.0)), dot(at, vec2(41.0, 97.0))));\n"                     \
    "    vec2 ga = a.xy * 2.0 - 1.0;\n"                                                                                \
    "    vec2 gb = b.xy * 2.0 - 1.0;\n"                                                                                \
    "    ga = vec2(dot(ga, vec2(23.0, -11.0)), dot(ga, vec2(11.0, 23.0))) / 25.5;\n"                                   \
    "    gb = vec2(dot(gb, vec2(97.0, 41.0)), dot(gb, vec2(-41.0, 97.0))) / 105.3;\n"                                  \
    "    float much = strength * smoothstep(0.0, 120.0, spotAt.y) * (0.35 + 0.65 * smoothstep(0.02, 0.2, 1.0 - "       \
    "n.y))\n"                                                                                                          \
    "        * smoothstep(0.3, 0.75, n.y);\n"                                                                          \
    "    n = normalize(n - vec3(ga.x + 0.6 * gb.x, 0.0, ga.y + 0.6 * gb.y) * (0.85 * much));\n"                        \
    "    own *= 1.0 + much * (0.5 * (a.z - 0.5) + 0.35 * (b.z - 0.5));\n"                                              \
    "    sky += 0.22 * dot(n.xz, normalize(sun.xz + vec2(0.0001))) + 0.22 * length(n.xz);\n"                           \
    "#endif\n"                                                                                                         \
    "    float e = (light.x * sky + light.y * max(dot(n, sun), 0.0)) / max(light.z, 0.001);\n"                         \
    "#if REBORN_RELIEF > 1\n"                                                                                          \
    "    e = 1.0 + (e - 1.0) / (1.0 + max(e - 1.0, 0.0) * 0.4);\n"                                                     \
    "#endif\n"                                                                                                         \
    "    return own * clamp(e, 0.5, 1.5);\n"                                                                           \
    "}\n"                                                                                                              \
    "#else\n"                                                                                                          \
    "vec3 seenAs(vec3 own)\n"                                                                                          \
    "{\n"                                                                                                              \
    "    return own;\n"                                                                                                \
    "}\n"                                                                                                              \
    "#endif\n"

constexpr const char* kMeshVertex =
    "attribute vec4 place;\n"
    "attribute vec4 normalStyle;\n"
    "attribute vec4 colours;\n"
    "attribute vec4 centre;\n"
    "attribute vec4 corner;\n"
    "uniform mat4 matrix;\n"
    "uniform float tiled;\n"
    "uniform vec3 offset;\n"
    "uniform vec4 reach;\n"
    "uniform vec4 meshes;\n"
    "uniform vec3 farStyles[9];\n"
    "uniform vec3 shades[32];\n"
    "uniform float shadeBase;\n"
    "uniform float under;\n"
    "varying vec3 relative;\n"
    "varying vec3 shaded;\n"
    "#ifdef REBORN_RELIEF\n"
    "varying vec3 slope;\n"
    "varying vec3 spotAt;\n"
    "#else\n"
    "uniform vec3 sun;\n"
    "uniform vec3 light;\n"
    "#endif\n" REBORN_GROUND_COMES "void main()\n"
    "{\n"
    "    vec3 spot = place.xyz;\n"
    "    if (tiled > 0.5)\n"
    "    {\n"
    "        spot = centre.xyz + spot;\n"
    "    }\n"
    "    vec3 rel = offset + spot * 32.0;\n"
    "    relative = rel / 32000.0;\n"
    "#ifdef REBORN_RELIEF\n" // a shade between two after the pieces' borders are joined; the light at the pixel
    "    float factor = 1.0;\n"
    "    float at = clamp(colours.x - shadeBase, 0.0, 31.0);\n"
    "    vec3 own = mix(shades[int(at)], shades[int(min(at + 1.0, 31.0))], fract(at));\n"
    "    slope = normalStyle.xyz;\n"
    "    spotAt = spot;\n"
    "#else\n"
    "    float lit = light.x + light.y * max(dot(normalStyle.xyz, sun), 0.0);\n"
    "    float factor = clamp(lit / max(light.z, 0.001), 0.5, 1.5);\n"
    "    vec3 own = shades[int(clamp(colours.x - shadeBase, 0.0, 31.0) + 0.5)];\n"
    "#endif\n"
    "    float steps = clamp((length(rel) / 32.0 - meshes.x) / meshes.z, 0.0, 8.0);\n"
    "    own = mix(steps < 1.0 ? own : farStyles[int(steps)], farStyles[int(min(steps + 1.0, 8.0))], fract(steps));\n"
    "    shaded = own * factor;\n"
    "    gl_Position = matrix * vec4(rel, 1.0);\n"
    "    gl_Position.z -= matrix[3].z * (under + corner.x);\n"
    "    float d = length(offset + centre.xyz * 32.0) / 32.0;\n"
    "    bool keep = d <= reach.w;\n"
    "    part = made;\n"
    "    if (before.w > 0.5)\n"
    "    {\n"
    "        part = min(part, shown(reach.w, reachBefore.w, offset + centre.xyz * 32.0));\n"
    "        keep = part > 0.0;\n"
    "    }\n"
    "    if (!keep || (place.w > 3.5 && place.w < 6.5))\n"
    "    {\n"
    "        gl_Position = vec4(0.0, 0.0, 2.0, 1.0);\n"
    "    }\n"
    "}\n";
constexpr const char* kMeshFragment =
    REBORN_FRAGMENT_PRECISION "uniform vec3 target;\n"
                              "uniform vec3 hazeColour;\n"
                              "varying vec3 relative;\n"
                              "varying vec3 shaded;\n" REBORN_HILL_LIGHT "void main()\n"
                              "{\n"
                              "    vec3 c = seenAs(shaded);\n" REBORN_GROUND_HAZE("hazeColour") "}\n";
// Those that come or go: each in its share of the pixels.
constexpr const char* kMeshComesFragment =
    REBORN_FRAGMENT_PRECISION "uniform vec3 target;\n"
                              "uniform vec3 hazeColour;\n"
                              "varying vec3 relative;\n"
                              "varying vec3 shaded;\n"
                              "varying float part;\n" REBORN_HILL_LIGHT REBORN_FADE_NOISE "void main()\n"
                              "{\n"
                              "    if (part < 0.996 && fadeNoise() >= part)\n"
                              "    {\n"
                              "        discard;\n"
                              "    }\n"
                              "    vec3 c = seenAs(shaded);\n" REBORN_GROUND_HAZE("hazeColour") "}\n";

// The dots near the camera (kind 6): a square of so many of the original's pixels.
constexpr const char* kDotVertex = "attribute vec4 place;\n"
                                   "attribute vec4 colours;\n"
                                   "attribute vec4 corner;\n"
                                   "uniform mat4 matrix;\n"
                                   "uniform vec3 offset;\n"
                                   "uniform vec3 pixel;\n"
                                   "varying vec3 relative;\n"
                                   "varying vec2 first;\n"
                                   "void main()\n"
                                   "{\n"
                                   "    vec3 rel = offset + place.xyz * 32.0;\n"
                                   "    relative = rel / 32000.0;\n"
                                   "    first = vec2((floor(colours.y + 0.5) + 0.5) / 256.0, 0.5);\n"
                                   "    gl_Position = matrix * vec4(rel, 1.0);\n"
                                   "    float side = corner.z * pixel.z * 0.5;\n"
                                   "    gl_Position.xy += corner.xy * side * pixel.xy * gl_Position.w;\n"
                                   "    if (gl_Position.w <= 0.0)\n"
                                   "    {\n"
                                   "        gl_Position = vec4(0.0, 0.0, 2.0, 1.0);\n"
                                   "    }\n"
                                   "}\n";
constexpr const char* kDotFragment =
    REBORN_FRAGMENT_PRECISION "uniform sampler2D palette;\n"
                              "uniform vec3 target;\n"
                              "uniform vec3 hazeColour;\n"
                              "varying vec3 relative;\n"
                              "varying vec2 first;\n"
                              "void main()\n"
                              "{\n"
                              "    vec3 c = texture2D(palette, first).rgb;\n" REBORN_GROUND_HAZE("hazeColour") "}\n";

// The sea from the ground's reach to the horizon, in the haze's colour: a wall round the eye (`place`: the way to it,
// 0 at its foot and 1 at its top), each pixel's place on the sea found by its line from the eye, on it the map's mask.
constexpr const char* kFarSeaVertex = "attribute vec4 place;\n"
                                      "uniform mat4 matrix;\n"
                                      "uniform vec3 offset;\n" // its distance, its foot and its top
                                      "varying vec3 relative;\n"
                                      "void main()\n"
                                      "{\n"
                                      "    vec3 rel = vec3(place.x * offset.x, mix(offset.y, offset.z, place.z),\n"
                                      "        place.y * offset.x);\n"
                                      "    relative = rel / 32000.0;\n"
                                      "    gl_Position = matrix * vec4(rel, 1.0);\n"
                                      "}\n";
constexpr const char* kFarSeaFragment = REBORN_FRAGMENT_PRECISION
    "uniform sampler2D mask;\n"
    "uniform vec4 maskEye;\n"
    "uniform vec4 horizon;\n"
    "uniform vec3 target;\n"
    "uniform vec3 seaHaze;\n"
    "uniform float made;\n"
    "varying vec3 relative;\n"
    "void main()\n"
    "{\n"
    "    vec2 spot = relative.xz * min(maskEye.w / max(-relative.y, 0.001), 1500.0 / length(relative.xz));\n"
    "    float sea = texture2D(mask, maskEye.xy + spot * maskEye.z).r;\n"
    "    if (horizon.x + horizon.y * gl_FragCoord.x + horizon.z * (target.x - gl_FragCoord.y) > horizon.w)\n"
    "    {\n"
    "        discard;\n"
    "    }\n"
    "    fragmentColour = vec4(seaHaze, made * sea * smoothstep(0.9 * target.z, target.z, length(spot)));\n"
    "}\n";

#undef REBORN_SEA_LOOK
#undef REBORN_LEVEL_HAZE
#undef REBORN_HILL_LIGHT
#undef REBORN_GROUND_HAZE
#undef REBORN_FRAGMENT_PRECISION

// The camera's flags the ground reads (the time of day's windows, models.md).
constexpr uint16_t kFlagUnfilled = 0x4;
constexpr uint16_t kFlagPoints = 0x8;
constexpr uint16_t kFlagStyleOneDots = 0x10;
constexpr uint16_t kFlagDots = 0x200;
constexpr uint16_t kFlagMeshes = 0x1000;
constexpr uint16_t kFlagMeshesFar = 0x2000;

constexpr float kDotKind = 6.0f;           // the dots near the camera (made each picture)
constexpr int32_t kRegionUnits = 0x200000; // a region's side in world units
constexpr float kHalfDiagonal = 46341.0f;  // a region's half diagonal (metres)
constexpr float kRegionMetres = 65536.0f;
// The farthest ground (metres): short of the depth's passes' far end (400 km) and of the rings kept.
constexpr float kMostReach = 380000.0f;
constexpr size_t kChunkVertices = scene::GroundChunkBuilder::kChunkVertices;
constexpr size_t kChunkIndices = scene::GroundChunkBuilder::kChunkIndices;
constexpr uint16_t kStyleSolid = 17;
constexpr size_t kFewFaces = 300; // a sub-block's: their rivals found in a step that is not heavy
// A layer of the contested faces: so much of the distance under the one over it. About a 16-bit depth buffer's step at
// a pass's far end (the passes' far over near, 36, over 65,536), many of a 24-bit one's; the layers are drawn from the
// topmost, so even two of one depth leave the upper one.
constexpr float kLayerShare = 1.0f / 2048.0f;
// With the hills' relief: the sub-blocks around a region, looked at before its own, and how many of its triangles are
// joined with what is near them in a step.
constexpr int32_t kBeside = 20;
constexpr size_t kJoinedAtOnce = 3 * 2048;
constexpr size_t kFewJoined = 3 * 512; // a step that is not heavy
// The original's metres of a mesh's far styles: near within its radius plus the first and at most the second, then a
// style farther by each step (`meshFarStyle`). The flat look's times the ground's distance; the smooth look's not, from
// the second on, by each vertex's own distance.
constexpr float kMeshNear = 4000.0f;
constexpr float kMeshNearMost = 5000.0f;
constexpr float kMeshFarStep = 1750.0f;
constexpr size_t kMeshFarStyles = 9; // the low faces' and the far ones'
// The far sea's wall: how far (within the farthest pass's depths), of how many sides; how many pictures it comes in.
constexpr float kSeaWall = 200000.0f * 32.0f;
constexpr size_t kSeaWallSides = 24;
constexpr float kSeaComes = 1.0f / 64.0f;
constexpr uint8_t kDotsLight = 7; // the dots' colours: light grey over two of the day's colours, else black
constexpr uint8_t kDotsDark = 0;

const void* offsetPointer(size_t bytes)
{
    return reinterpret_cast<const void*>(static_cast<uintptr_t>(bytes));
}

float floatOf(int64_t value)
{
    return static_cast<float>(value);
}

int32_t floorDiv(int64_t value, int64_t by)
{
    const int64_t q = value / by;

    return static_cast<int32_t>(q * by > value ? q - 1 : q);
}

// Whether a polygon item holds a point (its tile's units), its edges by the even-odd rule.
bool holds(const data::TerrainPolygon& polygon, float z, float x)
{
    const int32_t count = polygon.head().count;
    bool inside = false;

    for (int32_t i = 0, j = count - 1; i < count; j = i++)
    {
        const data::MapPointRecord a = polygon.point(i);
        const data::MapPointRecord b = polygon.point(j);

        if ((a.z > z) != (b.z > z))
        {
            const float at = static_cast<float>(a.x) + (z - static_cast<float>(a.z)) * static_cast<float>(b.x - a.x) /
                                                           static_cast<float>(b.z - a.z);

            if (x < at)
            {
                inside = !inside;
            }
        }
    }

    return inside;
}

} // namespace

struct ModernGround::Scratch
{
    scene::GroundChunkBuilder builder;
    std::array<scene::GroundVertex, kChunkVertices> vertices;
    std::array<uint32_t, kChunkIndices> indices{};
    std::array<uint32_t, kChunkIndices> sorted{};
    std::array<uint32_t, kChunkVertices> vertexMap{};
    std::array<uint32_t, kMaxPartVertices> partVertices{};
    std::array<uint16_t, kChunkIndices> partIndices{};
    std::array<scene::GroundVertex, kMaxPartVertices> partData;
    std::array<int32_t, scene::GroundChunkBuilder::kMaxContested> keys{};
    std::array<uint8_t, scene::GroundChunkBuilder::kMaxContested> layers{};
};

// What the hills' relief needs besides, only while it is on.
struct ModernGround::Hills
{
    HillSeams seams;
    std::array<uint32_t, kChunkVertices> placeOf{};
    size_t joined = 0; // of the building chunk's mesh indices
};

// What the sea's look needs besides, only while it is on.
struct ModernGround::Water
{
    GLuint waves = 0; // the tile, with waves
    GLuint map = 0;   // the mask, once every region was looked at
    GLuint wall = 0;
    SeaMask mask;
    data::MapRegion region;
    int32_t next = 0;   // the mask's region looked at next
    float share = 0.0f; // of the far sea, that comes in

    // The dots left out: of the tiles near the eye, which lie on water.
    struct Tile
    {
        bool known = false;
        bool filled = false; // the polygons were
        int32_t z = 0;
        int32_t x = 0;
        uint32_t onWater = 0; // a bit for each dot
    };

    std::array<Tile, 64> tiles{};

    // The map's again.
    void forget()
    {
        mask.clear();
        next = 0;
        share = 0.0f;
        tiles.fill(Tile{});
    }
};

ModernGround::Contested::~Contested()
{
    delete[] faces;
    delete[] rivals;
    delete[] layers;
    delete[] source;
}

ModernGround::~ModernGround()
{
    delete scratch_;
    delete hills_;
}

void ModernGround::Program::findUniforms(const Functions& f)
{
    const auto at = [&](const char* name) { return f.getUniformLocation(id, name); };

    u.matrix = at("matrix");
    u.offset = at("offset");
    u.reach = at("reach");
    u.meshes = at("meshes");
    u.flags = at("flags");
    u.farStyles = at("farStyles");
    u.patternRows = at("patternRows");
    u.patternShare = at("patternShare");
    u.shades = at("shades");
    u.shadeBase = at("shadeBase");
    u.sun = at("sun");
    u.light = at("light");
    u.lamps = at("lamps");
    u.before = at("before");
    u.reachBefore = at("reachBefore");
    u.made = at("made");
    u.pixel = at("pixel");
    u.under = at("under");
    u.tiled = at("tiled");
    u.horizon = at("horizon");
    u.target = at("target");
    u.hazeColour = at("hazeColour");
    u.palette = at("palette");
    u.tile = at("tile");
    u.strength = at("strength");
    u.waterColours = at("waterColours");
    u.skyLow = at("skyLow");
    u.skyHigh = at("skyHigh");
    u.seaHaze = at("seaHaze");
    u.glint = at("glint");
    u.waves = at("waves");
    u.waveEye = at("waveEye");
    u.windEye = at("windEye");
    u.mask = at("mask");
    u.maskEye = at("maskEye");
}

bool ModernGround::create(const Functions& functions, char* log, size_t logSize, bool smoothAlone)
{
    destroy();
    gl_ = &functions;

    const Functions& f = functions;

    struct Text
    {
        const char* vertex;
        const char* fragment;
        const char* defines;
        uint8_t reads; // the vectors it reads, a bit for each
    };

    const std::array<Text, kPlainPrograms> texts{{{kFlatVertex, kFlatFragment, "", 0x1D},
                                                  {kLevelVertex, kLevelFragment, "", 0x0D},
                                                  {kLevelVertex, kLevelFragment, "#define REBORN_POINTS\n", 0x1D},
                                                  {kLevelVertex, kLevelFragment, "#define REBORN_LAMPS\n", 0x1D},
                                                  {kMeshVertex, kMeshFragment, "", 0x1F},
                                                  {kMeshVertex, kMeshComesFragment, "", 0x1F},
                                                  {kDotVertex, kDotFragment, "", 0x15}}};

    for (size_t i = 0; i < texts.size(); ++i)
    {
        if (smoothAlone && i == static_cast<size_t>(ProgramKind::Flat))
        {
            continue;
        }

        Program& program = programs_[i];

        program.id = makeProgram(f, texts[i].vertex, texts[i].fragment, kAttributes, 5, log, logSize, texts[i].defines);

        if (program.id == 0)
        {
            destroy();
            return false;
        }

        program.findUniforms(f);
        program.reads = texts[i].reads;
    }

    if (scratch_ == nullptr)
    {
        scratch_ = new (std::nothrow) Scratch;
    }

    if (scratch_ == nullptr)
    {
        destroy();
        return false;
    }

    if (haveTables_)
    {
        scratch_->builder.setTables(tables_);
    }

    f.activeTexture(kTexture0);

    for (PaletteTexture& own : palettes_)
    {
        own = PaletteTexture{};
        f.genTextures(1, &own.texture);
        f.bindTexture(kTexture2d, own.texture);
        setSampling(f, Filter::Nearest, Wrap::ClampToEdge);
    }

    // The dots' and the sea's quads: two triangles each. Their corners may be in the program's memory; then so are
    // these: a driver that keeps them (a Nokia E7's) waits at the draw for all the chip was given, to read back which
    // corners it wants.
    for (size_t i = 0; i < kMaxDots; ++i)
    {
        const uint16_t v = static_cast<uint16_t>(4 * i);
        const std::array<uint16_t, 6> q{v, static_cast<uint16_t>(v + 1), static_cast<uint16_t>(v + 2),
                                        v, static_cast<uint16_t>(v + 2), static_cast<uint16_t>(v + 3)};

        for (size_t k = 0; k < 6; ++k)
        {
            quads_[6 * i + k] = q[k];
        }
    }

    if (!f.features.programArrays)
    {
        f.genBuffers(1, &quadIndices_);
        f.bindBuffer(kElementArrayBuffer, quadIndices_);
        f.bufferData(kElementArrayBuffer, static_cast<GLsizeiptr>(sizeof quads_), quads_.data(), kStaticDraw);
    }

    if (relief_ != Relief::Off && !makeHills(log, logSize))
    {
        relief_ = Relief::Off;
    }

    if (seaLook_ != Sea::Off && !makeSea(log, logSize))
    {
        seaLook_ = Sea::Off;
    }

    return true;
}

bool ModernGround::setRelief(Relief relief, char* log, size_t logSize)
{
    const bool plain = relief_ == Relief::Off;
    const bool tiled = relief_ > Relief::Smooth;

    relief_ = relief;

    if (plain != (relief == Relief::Off)) // the pieces' borders joined or not
    {
        building_ = nullptr;

        for (Chunk& chunk : chunks_)
        {
            chunk.again = chunk.built && chunk.present;
        }
    }

    if (gl_ == nullptr || (plain == (relief == Relief::Off) && tiled == (relief > Relief::Smooth)))
    {
        return true; // made with the rest, or the same programs
    }

    freeHills(relief == Relief::Off);

    if (relief != Relief::Off && !makeHills(log, logSize))
    {
        setRelief(Relief::Off);
        return false;
    }

    return true;
}

bool ModernGround::makeHills(char* log, size_t logSize)
{
    const Functions& f = *gl_;
    const bool tiled = relief_ > Relief::Smooth;
    const char* const defines = tiled ? "#define REBORN_RELIEF 2\n" : "#define REBORN_RELIEF 1\n";

    for (const ProgramKind kind : {ProgramKind::Hills, ProgramKind::HillsCome})
    {
        Program& program = programs_[static_cast<size_t>(kind)];

        program.id = makeProgram(f, kMeshVertex, kind == ProgramKind::Hills ? kMeshFragment : kMeshComesFragment,
                                 kAttributes, 5, log, logSize, defines);

        if (program.id == 0)
        {
            freeHills();
            return false;
        }

        program.findUniforms(f);
        program.reads = 0x1F;
    }

    if (hills_ == nullptr)
    {
        hills_ = new (std::nothrow) Hills;
    }

    if (hills_ == nullptr)
    {
        freeHills();
        return false;
    }

    if (tiled)
    {
        constexpr size_t kPixels = kReliefTile * kReliefTile;
        uint8_t* const rgba = new (std::nothrow) uint8_t[4 * kPixels];
        float* const work = new (std::nothrow) float[2 * kPixels];
        const bool made = rgba != nullptr && work != nullptr;

        if (made)
        {
            makeReliefTile({rgba, 4 * kPixels}, {work, 2 * kPixels});
            f.genTextures(1, &reliefTile_);
            f.activeTexture(kTexture0 + 1);
            f.bindTexture(kTexture2d, reliefTile_);
            setSampling(f, Filter::Mipmaps, Wrap::Repeat, 8.0f);
            f.pixelStorei(kUnpackAlignment, 4);
            f.texImage2D(kTexture2d, 0, static_cast<GLint>(kRgba), static_cast<GLsizei>(kReliefTile),
                         static_cast<GLsizei>(kReliefTile), 0, kRgba, kUnsignedByte, rgba);
            f.generateMipmap(kTexture2d);
            f.activeTexture(kTexture0);
        }

        delete[] rgba;
        delete[] work;

        if (!made)
        {
            freeHills();
            return false;
        }
    }

    return true;
}

// The programs and the tile; with `all` what the chunks are built with too (a chunk half made may need it still).
void ModernGround::freeHills(bool all)
{
    for (const ProgramKind kind : {ProgramKind::Hills, ProgramKind::HillsCome})
    {
        Program& program = programs_[static_cast<size_t>(kind)];

        if (program.id != 0)
        {
            gl_->deleteProgram(program.id);
        }

        program = Program{};
    }

    if (reliefTile_ != 0)
    {
        gl_->deleteTextures(1, &reliefTile_);
        reliefTile_ = 0;
    }

    if (all)
    {
        delete hills_;
        hills_ = nullptr;
    }
}

bool ModernGround::setSea(Sea sea, char* log, size_t logSize)
{
    if (sea == seaLook_)
    {
        return true;
    }

    seaLook_ = sea;

    if (gl_ == nullptr)
    {
        return true; // made with the rest
    }

    freeSea(sea == Sea::Off);

    if (sea != Sea::Off && !makeSea(log, logSize))
    {
        seaLook_ = Sea::Off;
        return false;
    }

    return true;
}

bool ModernGround::makeSea(char* log, size_t logSize)
{
    const Functions& f = *gl_;
#define REBORN_SEA_PROGRAMS(look)                                                                                      \
    {"#define REBORN_SEA " look "\n", "#define REBORN_SEA " look "\n#define REBORN_POINTS\n",                          \
     "#define REBORN_SEA " look "\n#define REBORN_LAMPS\n"}
    constexpr const char* kDefines[3][3] = {REBORN_SEA_PROGRAMS("1"), REBORN_SEA_PROGRAMS("2"),
                                            REBORN_SEA_PROGRAMS("3")};
#undef REBORN_SEA_PROGRAMS
    const auto& defines = kDefines[static_cast<size_t>(seaLook_) - 1];
    const std::array<const char*, 4> own{defines[0], defines[1], defines[2], ""};

    for (size_t i = 0; i < own.size(); ++i)
    {
        const bool far = i == 3;
        Program& program = programs_[static_cast<size_t>(ProgramKind::Sea) + i];

        program.id = makeProgram(f, far ? kFarSeaVertex : kLevelVertex, far ? kFarSeaFragment : kLevelFragment,
                                 kAttributes, 5, log, logSize, own[i]);

        if (program.id == 0)
        {
            freeSea();
            return false;
        }

        program.findUniforms(f);
        program.reads = far ? 0x01 : (i == 0 ? 0x0D : 0x1D);
    }

    if (water_ == nullptr)
    {
        water_ = new (std::nothrow) Water;

        if (water_ == nullptr)
        {
            freeSea();
            return false;
        }

        water_->forget();

        std::array<std::array<GLfloat, 4>, 4 * kSeaWallSides> corners{};

        for (size_t i = 0; i < corners.size(); ++i)
        {
            const size_t k = i & 3;
            const double turn = static_cast<double>(i / 4 + (k == 1 || k == 2 ? 1 : 0)) / kSeaWallSides;
            double sine = 0.0;
            double cosine = 0.0;

            scene::smooth::sineCosine(6.283185307179586 * turn, sine, cosine);
            corners[i] = {static_cast<GLfloat>(sine), static_cast<GLfloat>(cosine), k > 1 ? 1.0f : 0.0f, 0.0f};
        }

        f.genBuffers(1, &water_->wall);
        f.bindBuffer(kArrayBuffer, water_->wall);
        f.bufferData(kArrayBuffer, static_cast<GLsizeiptr>(sizeof corners), corners.data(), kStaticDraw);
    }

    if (seaLook_ == Sea::Soft)
    {
        return true;
    }

    constexpr size_t kPixels = kWavesTile * kWavesTile;
    uint8_t* const rgba = new (std::nothrow) uint8_t[4 * kPixels];
    float* const work = new (std::nothrow) float[2 * kPixels];
    const bool made = rgba != nullptr && work != nullptr;

    if (made)
    {
        makeWavesTile({rgba, 4 * kPixels}, {work, 2 * kPixels});
        f.genTextures(1, &water_->waves);
        f.activeTexture(kTexture0 + 1);
        f.bindTexture(kTexture2d, water_->waves);
        setSampling(f, Filter::Mipmaps, Wrap::Repeat, 4.0f);
        f.pixelStorei(kUnpackAlignment, 4);
        f.texImage2D(kTexture2d, 0, static_cast<GLint>(kRgba), static_cast<GLsizei>(kWavesTile),
                     static_cast<GLsizei>(kWavesTile), 0, kRgba, kUnsignedByte, rgba);
        f.generateMipmap(kTexture2d);
        f.activeTexture(kTexture0);
    }

    delete[] rgba;
    delete[] work;

    if (!made)
    {
        freeSea();
    }

    return made;
}

// The programs and the waves; with `all` what is known of the map's water too.
void ModernGround::freeSea(bool all)
{
    for (const ProgramKind kind :
         {ProgramKind::Sea, ProgramKind::SeaPoints, ProgramKind::SeaLamps, ProgramKind::FarSea})
    {
        Program& program = programs_[static_cast<size_t>(kind)];

        if (program.id != 0)
        {
            gl_->deleteProgram(program.id);
        }

        program = Program{};
    }

    if (water_ == nullptr)
    {
        return;
    }

    if (water_->waves != 0)
    {
        gl_->deleteTextures(1, &water_->waves);
        water_->waves = 0;
    }

    if (all)
    {
        if (water_->map != 0)
        {
            gl_->deleteTextures(1, &water_->map);
        }

        gl_->deleteBuffers(1, &water_->wall);
        delete water_;
        water_ = nullptr;
    }
}

// Where the whole map has sea: a region read at each picture (all with `complete`), then the mask to the chip.
void ModernGround::lookForSea(bool complete)
{
    constexpr int32_t kAll = SeaMask::kRegions * SeaMask::kRegions;
    Water& water = *water_;
    bool read = false;

    while (water.next < kAll && (complete || !read))
    {
        const int32_t z = water.next / SeaMask::kRegions;
        const int32_t x = water.next % SeaMask::kRegions;

        ++water.next;

        const auto block = [](int32_t i) { return static_cast<uint16_t>(16 * (i - SeaMask::kRegions / 2)); };
        const data::MapFileName name = data::mapFileName(block(z), block(x), data::MapLevel::Region);
        const std::span<const uint8_t> bytes = files_->mapFile(name.view());

        read = !bytes.empty();

        if (read && water.region.open(bytes) == data::MapError::None)
        {
            water.mask.set(z, x, water.region.tile());
        }

        if (water.next == kAll)
        {
            const Functions& f = *gl_;

            if (water.map == 0)
            {
                f.genTextures(1, &water.map);
            }

            f.activeTexture(kTexture0 + 1);
            f.bindTexture(kTexture2d, water.map);
            setSampling(f, Filter::Mipmaps, Wrap::ClampToEdge);
            f.pixelStorei(kUnpackAlignment, 4);

            constexpr GLsizei kSide = static_cast<GLsizei>(SeaMask::kSide);

            f.texImage2D(kTexture2d, 0, static_cast<GLint>(f.singleChannelFormat), kSide, kSide, 0,
                         f.singleChannelFormat, kUnsignedByte, water.mask.pixels().data());
            f.generateMipmap(kTexture2d);
            f.activeTexture(kTexture0);
        }
    }

    if (water.next == kAll)
    {
        water.share = complete || water.share + kSeaComes >= 1.0f ? 1.0f : water.share + kSeaComes;
    }
}

void ModernGround::destroy()
{
    if (gl_ != nullptr)
    {
        for (Chunk& chunk : chunks_)
        {
            freeChunk(chunk);
        }

        freeHills();
        freeSea();

        const Functions& f = *gl_;

        for (const Program& program : programs_)
        {
            if (program.id != 0)
            {
                f.deleteProgram(program.id);
            }
        }

        for (StreamBuffer* stream : {&dotStream_, &seaStream_, &listStream_, &ownListStream_})
        {
            stream->destroy(*gl_);
        }

        if (quadIndices_ != 0)
        {
            f.deleteBuffers(1, &quadIndices_);
        }

        for (const PaletteTexture& own : palettes_)
        {
            if (own.texture != 0)
            {
                f.deleteTextures(1, &own.texture);
            }
        }
    }

    programs_ = {};
    quadIndices_ = 0;
    palettes_ = {};
    delete[] list_;
    list_ = nullptr;
    seaVertices_ = 0;
    building_ = nullptr;
    gl_ = nullptr;
}

void ModernGround::setTables(const data::PictureTables& tables)
{
    tables_ = tables;
    layers_ = scene::groundLayers(tables_);
    haveTables_ = true;

    if (scratch_ != nullptr)
    {
        scratch_->builder.setTables(tables_);
    }

    for (Chunk& chunk : chunks_)
    {
        freeChunk(chunk);
    }
}

void ModernGround::setMapFiles(sim::MapFiles* files)
{
    for (Chunk& chunk : chunks_)
    {
        freeChunk(chunk);
    }

    files_ = files;
    blocks_.reset();

    if (files_ != nullptr)
    {
        blocks_.emplace(*files_);
    }

    if (water_ != nullptr)
    {
        water_->forget();
    }
}

void ModernGround::setDistance(uint32_t multiplier)
{
    multiplier_ = multiplier < 1 ? 1 : (multiplier > 64 ? 64 : multiplier);
}

void ModernGround::setLook(Look look)
{
    if (inCells_ && look != look_) // the cells' contested faces lie as the look they were made in has them
    {
        for (Chunk& chunk : chunks_)
        {
            freeChunk(chunk);
        }
    }

    look_ = look;
}

void ModernGround::freeChunk(Chunk& chunk)
{
    freeParts(chunk);

    if (building_ == &chunk)
    {
        building_ = nullptr;
    }

    chunk = Chunk{};
}

void ModernGround::freeParts(Chunk& chunk)
{
    if (gl_ != nullptr)
    {
        for (size_t i = 0; i < chunk.partCount; ++i)
        {
            gl_->deleteBuffers(1, &chunk.parts[i].vertices);

            if (chunk.parts[i].indices != 0)
            {
                gl_->deleteBuffers(1, &chunk.parts[i].indices);
            }
        }

        if (chunk.contested != nullptr)
        {
            gl_->deleteBuffers(1, &chunk.contested->vertices);
            gl_->deleteBuffers(1, &chunk.contested->indices);
        }
    }

    delete chunk.contested;

    for (size_t i = 0; i < chunk.partCount; ++i)
    {
        delete chunk.parts[i].cells;
    }

    chunk.parts = {};
    chunk.partCount = 0;
    chunk.contested = nullptr;
}

ModernGround::Chunk* ModernGround::find(uint16_t z, uint16_t x)
{
    for (Chunk& chunk : chunks_)
    {
        if (chunk.used && chunk.z == z && chunk.x == x)
        {
            return &chunk;
        }
    }

    return nullptr;
}

ModernGround::Chunk* ModernGround::take(uint16_t z, uint16_t x)
{
    Chunk* slot = nullptr;

    for (Chunk& chunk : chunks_)
    {
        if (!chunk.used)
        {
            slot = &chunk;
            break;
        }

        if (chunk.lastUse != clock_ && (slot == nullptr || chunk.lastUse < slot->lastUse))
        {
            slot = &chunk;
        }
    }

    if (slot == nullptr)
    {
        return nullptr;
    }

    freeChunk(*slot);
    slot->used = true;
    slot->z = z;
    slot->x = x;

    return slot;
}

core::fixed::Vector3i ModernGround::chunkCentre(const Chunk& chunk) const
{
    return {data::mapBlockCentre(chunk.x, data::MapLevel::Region), 0,
            data::mapBlockCentre(chunk.z, data::MapLevel::Region)};
}

int32_t ModernGround::buildStep()
{
    if (building_ == nullptr)
    {
        // The nearest chunk wanted and not made; with all of them made, the nearest to be made anew.
        for (Chunk& chunk : chunks_)
        {
            if (chunk.used && chunk.wanted && (!chunk.built || chunk.again) &&
                (building_ == nullptr ||
                 (chunk.built == building_->built ? chunk.distance < building_->distance : !chunk.built)))
            {
                building_ = &chunk;
            }
        }

        if (building_ == nullptr)
        {
            return 0;
        }

        buildStep_ = hills_ != nullptr ? -kBeside : 0;

        if (hills_ != nullptr)
        {
            hills_->seams.begin();
            hills_->joined = 0;
        }
        else
        {
            scratch_->builder.begin(building_->z, building_->x, scratch_->vertices, scratch_->indices);
        }
    }

    Chunk& chunk = *building_;
    scene::GroundChunkBuilder& builder = scratch_->builder;
    int32_t work = 1;

    if (buildStep_ < 0)
    {
        work = lookBeside(chunk) ? 2 : 1;

        if (++buildStep_ == 0)
        {
            builder.begin(chunk.z, chunk.x, scratch_->vertices, scratch_->indices);
        }

        return work;
    }

    if (builder.facesWaiting() > 0)
    {
        // The rivals of the sub-block just added, between its step and the next.
        work = builder.facesWaiting() > kFewFaces ? 2 : 1;
        builder.findRivals();

        return work;
    }

    if (buildStep_ == 0)
    {
        if (const data::MapRegion* region = blocks_->region(chunk.z, chunk.x))
        {
            chunk.present = true;
            builder.addRegion(*region);
            work = 2;
        }
    }
    else if (buildStep_ <= 16)
    {
        const int32_t s = buildStep_ - 1;
        const uint16_t z = static_cast<uint16_t>(chunk.z + 4 * (s & 3));
        const uint16_t x = static_cast<uint16_t>(chunk.x + 4 * (s >> 2));

        if (const data::MapSubBlock* sub = blocks_->subBlock(z, x))
        {
            chunk.present = true;
            builder.addSubBlock(z, x, *sub);
            work = 2;
        }
    }
    else if (buildStep_ == 17)
    {
        builder.finish(scratch_->sorted); // the layers sorted: a step of its own
        work = chunk.present ? 2 : 1;
    }
    else if (const size_t joined = hills_ != nullptr ? joinHills() : 0; joined != 0)
    {
        return joined > kFewJoined ? 2 : 1; // the same step again
    }
    else
    {
        upload(chunk);
        building_ = nullptr;
        work = chunk.present ? 2 : 1;
    }

    ++buildStep_;

    return work;
}

// The hills' relief: one of the sub-blocks around the chunk (by buildStep_), its meshes' near faces kept for the
// chunk's own; true when it was read for it (a heavy step).
bool ModernGround::lookBeside(const Chunk& chunk)
{
    // Around the chunk's own 4 x 4: six along two of its sides, the corners among them, four along the other two.
    const int32_t n = buildStep_ + kBeside;
    const int32_t z = n < 12 ? n % 6 - 1 : (n < 16 ? -1 : 4);
    const int32_t x = n < 12 ? (n < 6 ? -1 : 4) : n % 4;
    const uint16_t blockZ = static_cast<uint16_t>(chunk.z + 4 * z);
    const uint16_t blockX = static_cast<uint16_t>(chunk.x + 4 * x);
    const bool read = !blocks_->holdsSubBlock(blockZ, blockX);
    const data::MapSubBlock* const sub = blocks_->subBlock(blockZ, blockX);

    if (sub == nullptr)
    {
        return false;
    }

    scene::GroundChunkBuilder& builder = scratch_->builder;

    builder.begin(chunk.z, chunk.x, scratch_->vertices, scratch_->indices);
    builder.addNeighbour(blockZ, blockX, *sub);
    builder.finish(scratch_->sorted);
    hills_->seams.addNeighbours({scratch_->vertices.data(), builder.vertexCount()},
                                {scratch_->indices.data(), builder.meshIndexCount()});

    return read;
}

// The built chunk's near faces drawn together over their meshes' borders, a part of them: how many of its mesh
// indices; 0 when all are done.
size_t ModernGround::joinHills()
{
    const scene::GroundChunkBuilder& builder = scratch_->builder;
    const std::span<scene::GroundVertex> corners(scratch_->vertices.data(), builder.vertexCount());
    const std::span<const uint32_t> indices(scratch_->indices.data() + builder.flatIndexCount(),
                                            builder.meshIndexCount());

    if (hills_->joined >= indices.size())
    {
        return 0;
    }

    if (hills_->joined == 0)
    {
        hills_->seams.findPlaces(corners, hills_->placeOf);
    }

    const size_t left = indices.size() - hills_->joined;
    const size_t count = left < kJoinedAtOnce ? left : kJoinedAtOnce;

    hills_->seams.gather(corners, indices.subspan(hills_->joined, count));
    hills_->joined += count;

    if (hills_->joined == indices.size())
    {
        hills_->seams.apply(corners, hills_->placeOf);
    }

    return count;
}

void ModernGround::upload(Chunk& chunk)
{
    const Functions& f = *gl_;
    scene::GroundChunkBuilder& builder = scratch_->builder;

    freeParts(chunk);
    chunk.madeUs = chunk.again ? chunk.madeUs : madeUs_; // in place of the one of before: it does not come in again
    chunk.built = true;
    chunk.again = false;
    chunk.highest = builder.highest();
    ++chunksMade_;

    const scene::GroundCounts& counts = builder.counts();

    made_.polygons += counts.polygons;
    made_.polygonsLeftOut += counts.polygonsLeftOut;
    made_.polygonsForced += counts.polygonsForced;
    made_.points += counts.points;
    made_.styleOneDots += counts.styleOneDots;
    made_.meshes += counts.meshes;
    made_.meshFaces += counts.meshFaces;
    made_.meshFacesTurning += counts.meshFacesTurning;
    made_.meshFacesForced += counts.meshFacesForced;
    made_.subBlocks += counts.subBlocks;
    made_.cells += counts.cells;
    made_.full = made_.full || counts.full;

    if (!chunk.present || builder.indexCount() == 0)
    {
        return;
    }

    // The sea level's triangles and the meshes' apart, each in parts of at most 65,536 vertices (16-bit indices).
    const size_t vertexCount = builder.vertexCount();

    for (size_t i = 0; i < vertexCount; ++i)
    {
        scratch_->vertexMap[i] = kNoPartVertex;
    }

    std::span<const uint32_t> all(scratch_->indices.data(), builder.indexCount());

    if (inCells_ && look_ == Look::Smooth && builder.contestedIndexCount() > 0)
    {
        layerContested();
    }
    else if (builder.contestedIndexCount() > 0 &&
             uploadContested(chunk, all.last(builder.contestedIndexCount()), vertexCount))
    {
        all = all.first(all.size() - builder.contestedIndexCount());
    }

    for (int range = 0; range < 2; ++range)
    {
        const std::span<const uint32_t> indices =
            range == 0 ? all.first(builder.flatIndexCount()) : all.subspan(builder.flatIndexCount());
        size_t first = 0;

        while (first * 3 < indices.size() && chunk.partCount < kMaxParts)
        {
            const MeshPart part =
                nextMeshPart(indices, first, std::span<uint32_t>(scratch_->vertexMap.data(), vertexCount),
                             scratch_->partVertices, scratch_->partIndices);

            if (part.triangleCount == 0)
            {
                break;
            }

            for (size_t i = 0; i < part.vertexCount; ++i)
            {
                scratch_->partData[i] = scratch_->vertices[scratch_->partVertices[i]];
            }

            Part& made = chunk.parts[chunk.partCount++];

            made.mesh = range == 1;
            made.count = static_cast<int32_t>(3 * part.triangleCount);
            made.cells = cellsOf({scratch_->partData.data(), part.vertexCount},
                                 {scratch_->partIndices.data(), 3 * part.triangleCount}, made.mesh);
            f.genBuffers(1, &made.vertices);
            f.bindBuffer(kArrayBuffer, made.vertices);
            made.layout = store({scratch_->partData.data(), part.vertexCount});

            if (made.cells != nullptr)
            {
                first += part.triangleCount;
                continue;
            }

            f.genBuffers(1, &made.indices);
            f.bindBuffer(kElementArrayBuffer, made.indices);
            f.bufferData(kElementArrayBuffer, static_cast<GLsizeiptr>(3 * part.triangleCount * sizeof(uint16_t)),
                         scratch_->partIndices.data(), kStaticDraw);
            first += part.triangleCount;
        }
    }
}

// A part's triangles in cells; null when they are off or there is no memory (the part is then drawn whole).
GroundCells* ModernGround::cellsOf(std::span<const scene::GroundVertex> vertices, std::span<const uint16_t> indices,
                                   bool meshes)
{
    if (!inCells_)
    {
        return nullptr;
    }

    if (list_ == nullptr)
    {
        list_ = new (std::nothrow) uint16_t[kListIndices];
    }

    if (list_ == nullptr || indices.size() > kListIndices)
    {
        return nullptr;
    }

    GroundCells* cells = new (std::nothrow) GroundCells;

    if (cells != nullptr && !cells->make(vertices, indices, meshes))
    {
        delete cells;
        cells = nullptr;
    }

    return cells;
}

// The ground in cells: the chunk's contested faces drawn with its others, each corner with its face's layer (the smooth
// look's are the same from everywhere), the topmost layer's first.
void ModernGround::layerContested()
{
    const scene::GroundChunkBuilder& builder = scratch_->builder;
    const std::span<const scene::ContestedFace> faces = builder.contested();
    const std::span<uint32_t> indices(scratch_->indices.data() + builder.indexCount() - builder.contestedIndexCount(),
                                      builder.contestedIndexCount());
    const uint32_t used = scene::contestedLayers(faces, builder.rivals(), nullptr, scratch_->keys, scratch_->layers);
    size_t written = 0;

    for (size_t layer = 0; layer < used; ++layer)
    {
        for (size_t i = 0; i < faces.size(); ++i)
        {
            for (size_t k = 0; scratch_->layers[i] == layer && k < faces[i].indexCount; ++k)
            {
                const uint32_t corner = indices[faces[i].firstIndex + k];

                scratch_->vertices[corner].cornerX =
                    static_cast<float>(layer < kMaxLayers ? layer : kMaxLayers - 1) * kLayerShare;
                scratch_->sorted[written++] = corner;
            }
        }
    }

    for (size_t i = 0; i < written; ++i)
    {
        indices[i] = scratch_->sorted[i];
    }
}

bool ModernGround::uploadContested(Chunk& chunk, std::span<const uint32_t> indices, size_t vertexCount)
{
    const Functions& f = *gl_;
    const scene::GroundChunkBuilder& builder = scratch_->builder;
    const MeshPart part = nextMeshPart(indices, 0, std::span<uint32_t>(scratch_->vertexMap.data(), vertexCount),
                                       scratch_->partVertices, scratch_->partIndices);

    if (3 * part.triangleCount != indices.size())
    {
        return false;
    }

    Contested* made = new (std::nothrow) Contested;

    if (made == nullptr)
    {
        return false;
    }

    made->faceCount = builder.contested().size();
    made->rivalCount = builder.rivals().size();
    made->indexCount = indices.size();
    made->faces = new (std::nothrow) scene::ContestedFace[made->faceCount];
    made->rivals = new (std::nothrow) scene::FaceRivals[made->rivalCount];
    made->layers = new (std::nothrow) uint8_t[made->faceCount];
    made->source = new (std::nothrow) uint16_t[made->indexCount];

    if (made->faces == nullptr || made->rivals == nullptr || made->layers == nullptr || made->source == nullptr)
    {
        delete made;
        return false;
    }

    for (size_t i = 0; i < made->faceCount; ++i)
    {
        made->faces[i] = builder.contested()[i];
    }

    for (size_t i = 0; i < made->rivalCount; ++i)
    {
        made->rivals[i] = builder.rivals()[i];
    }

    for (size_t i = 0; i < made->indexCount; ++i)
    {
        made->source[i] = scratch_->partIndices[i];
    }

    for (size_t i = 0; i < part.vertexCount; ++i)
    {
        const scene::GroundVertex& v = scratch_->vertices[scratch_->partVertices[i]];

        scratch_->partData[i] = v;

        const Vec3 at{v.x, v.y, v.z};
        const auto lower = [](float a, float b) { return a < b ? a : b; };

        made->low = i == 0 ? at : Vec3{lower(made->low.x, v.x), lower(made->low.y, v.y), lower(made->low.z, v.z)};
        made->high =
            i == 0 ? at : Vec3{-lower(-made->high.x, -v.x), -lower(-made->high.y, -v.y), -lower(-made->high.z, -v.z)};
    }

    f.genBuffers(1, &made->vertices);
    f.genBuffers(1, &made->indices);
    f.bindBuffer(kArrayBuffer, made->vertices);
    made->layout = store({scratch_->partData.data(), part.vertexCount});
    chunk.contested = made;

    return true;
}

void ModernGround::orderContested(const Chunk& chunk, const core::fixed::Vector3i& eye)
{
    // The layers of the chunk's contested faces: flat, the original's order seen from the eye; smooth, the
    // simulation's, the same from everywhere (a face's light would jump as the eye moves).
    Contested& c = *chunk.contested;
    const bool smooth = look_ == Look::Smooth;

    if (smooth && c.fixed)
    {
        return;
    }

    c.fixed = smooth;

    const std::span<const scene::ContestedFace> faces(c.faces, c.faceCount);
    const std::span<const scene::FaceRivals> rivals(c.rivals, c.rivalCount);
    const core::fixed::Vector3i centre = chunkCentre(chunk);
    const scene::GroundEye from{static_cast<int32_t>((int64_t{eye.x} - centre.x) >> 5), eye.y >> 5,
                                static_cast<int32_t>((int64_t{eye.z} - centre.z) >> 5)};
    const uint32_t used =
        scene::contestedLayers(faces, rivals, smooth ? nullptr : &from, scratch_->keys, scratch_->layers);
    bool same = c.layerCount > 0;

    for (size_t i = 0; i < c.faceCount; ++i)
    {
        same = same && c.layers[i] == scratch_->layers[i];
        c.layers[i] = scratch_->layers[i];
    }

    if (same)
    {
        return;
    }

    ++report_.contestedOrdered;
    c.layerCount = used < kMaxLayers ? used : kMaxLayers;

    size_t written = 0;

    for (size_t layer = 0; layer < c.layerCount; ++layer)
    {
        for (size_t i = 0; i < c.faceCount; ++i)
        {
            const size_t own = c.layers[i] < kMaxLayers ? c.layers[i] : kMaxLayers - 1;

            if (own != layer)
            {
                continue;
            }

            for (size_t k = 0; k < c.faces[i].indexCount; ++k)
            {
                scratch_->partIndices[written++] = c.source[c.faces[i].firstIndex + k];
            }
        }

        c.ends[layer] = static_cast<int32_t>(written);
    }

    gl_->bindBuffer(kElementArrayBuffer, c.indices);
    streamData(*gl_, kElementArrayBuffer, static_cast<GLsizeiptr>(written * sizeof(uint16_t)),
               scratch_->partIndices.data());
}

void ModernGround::takeHorizon(const ModernCamera& camera, const scene::ViewCamera& view,
                               const scene::FrameSnapshot& snapshot)
{
    // Every part of the picture from one view's camera: the backdrop's horizon is the one the ground is cut at and
    // hazes to (with the smooth motion the view's camera at the picture's moment, not the snapshot's).
    report_.horizon = skyElevation(camera, view, look_ == Look::Flat);
    report_.viewAltitude = view.pose.position.y;
    haze_ = groundHorizonColour(view, tables_, snapshot.palette);
}

void ModernGround::prepare(const ModernCamera& camera, const scene::ViewCamera& view,
                           const scene::FrameSnapshot& snapshot, bool complete)
{
    const uint32_t made = report_.chunksMade;

    report_ = GroundReport{};
    report_.chunksMade = made;
    drawnCount_ = 0;
    dotVertices_ = 0;
    seaSent_ = dotsSent_ = farSeaPassed_ = false;
    shownAny_ = {};

    if (gl_ == nullptr || !haveTables_)
    {
        return;
    }

    takeHorizon(camera, view, snapshot);

    if (!blocks_ || scratch_ == nullptr)
    {
        return;
    }

    ++clock_;

    const core::fixed::Vector3i& eye = camera.position;

    reach_ = scene::groundReach(eye.y);

    const float m = static_cast<float>(multiplier_);

    meshReach_ = m * reach_.metres[2];
    meshReach_ = meshReach_ < kMostReach ? meshReach_ : kMostReach;
    report_.reach = meshReach_;

    const bool smooth = look_ == Look::Smooth;
    int32_t rings = smooth ? static_cast<int32_t>((meshReach_ + kHalfDiagonal) / kRegionMetres) + 1
                           : reach_.rings * static_cast<int32_t>(multiplier_);

    rings = rings > kMaxRings ? kMaxRings : rings;

    for (Chunk& chunk : chunks_)
    {
        chunk.wanted = false;
    }

    squares_ = scene::groundSquares(eye, rings);
    squareChunks_.fill(nullptr);

    for (int32_t i = -rings; i <= rings; ++i)
    {
        for (int32_t k = -rings; k <= rings; ++k)
        {
            const uint16_t z = squares_.regionZ(i);
            const uint16_t x = squares_.regionX(k);

            // The square's nearest point to the eye (metres, across the ground).
            const float distance = squares_.nearestMetres(i, k);

            if (smooth && distance > meshReach_)
            {
                continue;
            }

            Chunk* chunk = find(z, x);

            if (chunk == nullptr && (chunk = take(z, x)) == nullptr)
            {
                continue;
            }

            chunk->wanted = true;
            chunk->lastUse = clock_;
            ++report_.chunksWanted;
            squareChunks_[squares_.index(i, k)] = chunk;
            chunk->distance = distance;
        }
    }

    // A little of the building at each picture (one step, or as many as setBuildBudget says, that read a block or
    // upload a chunk, and with a clock no more steps begun past its budget); all of it before a complete one.
    madeUs_ = fades() && !complete ? fadeNowUs_ : 0;

    uint32_t heavy = 0;
    const uint64_t buildStart = timer_ != nullptr ? timer_() : 0;

    for (uint32_t steps = 0; complete || steps < 256; ++steps)
    {
        const int32_t work = buildStep();

        if (work == 0)
        {
            break;
        }

        ++report_.stepsBuilt;
        heavy += work == 2 ? 1 : 0;

        if (!complete && (heavy >= heavySteps_ || (timer_ != nullptr && timer_() - buildStart >= buildBudgetUs_)))
        {
            break;
        }
    }

    report_.buildUs = timer_ != nullptr ? static_cast<int64_t>(timer_() - buildStart) : -1;
    report_.chunksMade = chunksMade_;
    report_.counts = made_;

    for (Chunk& chunk : chunks_)
    {
        if (!chunk.used)
        {
            continue;
        }

        ++report_.chunksKept;

        if (chunk.wanted && (!chunk.built || chunk.again))
        {
            ++report_.chunksPending;
        }

        if (chunk.wanted && chunk.built && chunk.present && (chunk.partCount > 0 || chunk.contested != nullptr) &&
            drawnCount_ < drawn_.size())
        {
            drawn_[drawnCount_++] = &chunk;
        }
    }

    makeDots(camera, snapshot);
    report_.dots = static_cast<uint32_t>(dotVertices_ / 4);

    // The smooth look: the sea past the map's last regions, where a square's region is known to be absent.
    seaVertices_ = 0;

    if (smooth)
    {
        std::array<scene::RegionState, scene::GroundSquares::kMaxSquares> states{};

        for (size_t i = 0; i < squares_.count(); ++i)
        {
            const Chunk* chunk = squareChunks_[i];

            states[i] = chunk == nullptr || !chunk->built
                            ? scene::RegionState::Unknown
                            : (chunk->present ? scene::RegionState::Present : scene::RegionState::Absent);
        }

        seaVertices_ = scene::seaBeyondMap(squares_, meshReach_, states, tables_, sea_);
        seaEye_ = eye;
    }

    report_.seaSquares = static_cast<uint32_t>(seaVertices_ / 4);

    if (smooth && water_ != nullptr && styleColours_ == nullptr)
    {
        lookForSea(complete);
    }
}

bool ModernGround::visible(const ModernCamera& camera, const Chunk& chunk, const DepthPass& pass) const
{
    core::fixed::Vector3i centre = chunkCentre(chunk);

    centre.y = static_cast<int32_t>(chunk.highest * 16.0f);

    const Vec3 c = camera.toCamera(camera.relative(centre));
    const float r = (kHalfDiagonal + chunk.highest * 0.5f) * 32.0f;

    if (c.z + r < pass.nearPlane || c.z - r > pass.farPlane)
    {
        return false;
    }

    const auto outside = [&](float tangent, float across, float sign)
    {
        // The side plane across = tangent * z; outside when the centre lies beyond it by more than the radius.
        const float d = sign * (across - tangent * c.z) / squareRoot(1.0f + tangent * tangent);

        return d > r;
    };

    return !(outside(camera.tangentX(static_cast<float>(camera.width)), c.x, 1.0f) ||
             outside(camera.tangentX(0.0f), c.x, -1.0f) ||
             outside(camera.tangentY(static_cast<float>(camera.height)), c.y, 1.0f) ||
             outside(camera.tangentY(0.0f), c.y, -1.0f));
}

int32_t ModernGround::topmostStyle(uint16_t flags, int32_t z, int32_t x)
{
    const uint16_t blockZ = data::mapBlockOf(z);
    const uint16_t blockX = data::mapBlockOf(x);
    int32_t bestRank = -1;
    int32_t best = -1;

    const auto look = [&](const data::TerrainTile& tile, uint16_t bz, uint16_t bx, data::MapLevel level, float unit)
    {
        const float pz = floatOf(int64_t{z} - data::mapBlockCentre(bz, level)) / unit;
        const float px = floatOf(int64_t{x} - data::mapBlockCentre(bx, level)) / unit;
        data::TerrainItemCursor cursor = tile.items();
        data::TerrainItem item;

        while (cursor.next(item))
        {
            if (item.classId != data::MapClass::Polygon)
            {
                continue;
            }

            const data::TerrainPolygon polygon = item.polygon();
            const int16_t style = polygon.head().style;

            if (scene::groundStyle(tables_, style) == nullptr || style == scene::kStyleNeverDrawn ||
                polygon.head().detailSize < 2 || ((flags & kFlagUnfilled) != 0 && style != scene::kStyleAlwaysFilled) ||
                layers_.rank[static_cast<size_t>(style)] <= bestRank || !holds(polygon, pz, px))
            {
                continue;
            }

            bestRank = layers_.rank[static_cast<size_t>(style)];
            best = style;
        }
    };

    if (const data::MapRegion* region = blocks_->region(blockZ, blockX))
    {
        look(region->tile(), blockZ, blockX, data::MapLevel::Region, 128.0f);
    }

    if (const data::MapSubBlock* sub = blocks_->subBlock(blockZ, blockX))
    {
        look(sub->tile(), blockZ, blockX, data::MapLevel::SubBlock, 32.0f);
        look(sub->cell(static_cast<size_t>(((blockX & 3) << 2) | (blockZ & 3))).tile, blockZ, blockX,
             data::MapLevel::Cell, 8.0f);
    }

    return best;
}

uint8_t ModernGround::underFirstDot(const ModernCamera& camera, const scene::FrameSnapshot& snapshot, int32_t z,
                                    int32_t x)
{
    // The frame index the original's picture has under the first dot when the dots are drawn: the topmost polygon
    // there (the tiles at sea level; the meshes are drawn after the dots), else the ground's band at its elevation.
    const data::GroundStyleRecord* const best = scene::groundStyle(tables_, topmostStyle(cameraFlags(snapshot), z, x));
    float px = 0.0f;
    float py = 0.0f;
    const Vec3 c = camera.toCamera(camera.relative({x, 0, z}));

    camera.project(c, px, py);

    const int32_t column = static_cast<int32_t>(px / camera.scale) & 3;
    const int32_t row = static_cast<int32_t>(py / camera.scale) & 3;

    const auto chosen = [&](uint8_t colour, uint8_t colour2, size_t pattern)
    {
        const uint8_t bits = pattern < tables_.fillPatterns.size() ? tables_.fillPatterns[pattern][row] : 0xFF;

        return static_cast<uint8_t>((((bits >> column) & 1) != 0 ? colour : colour2) + data::kGameColourBase);
    };

    if (best != nullptr)
    {
        return best->fillMode == 0 ? static_cast<uint8_t>(best->colour + data::kGameColourBase)
                                   : static_cast<uint8_t>(chosen(best->colour, best->colour2, best->pattern));
    }

    const SkyElevation& elevation = report_.horizon;
    scene::SkyBands bands(tables_);

    bands.setGroundLevels(report_.viewAltitude);

    const float e = elevation(px, py);

    for (int32_t b = 0; bands.band(b) != nullptr; ++b)
    {
        if (static_cast<float>(bands.band(b)->level) <= e)
        {
            return chosen(bands.band(b)->colour, bands.band(b)->colour2, bands.band(b)->pattern);
        }
    }

    return 0;
}

uint16_t ModernGround::cameraFlags(const scene::FrameSnapshot& snapshot) const
{
    const uint16_t view = snapshot.timeOfDay.cameraFlags;

    if (styleColours_ == nullptr)
    {
        return view;
    }

    return static_cast<uint16_t>(scene::kScreenCameraFlags | (view & (kFlagMeshes | kFlagMeshesFar)));
}

// The dots of a tile of level 6 that lie on water, a bit for each: looked for once while the tile is near.
uint32_t ModernGround::dotsOnWater(uint16_t flags, int32_t tileZ, int32_t tileX)
{
    Water::Tile& tile = water_->tiles[static_cast<size_t>((tileZ & 7) * 8 + (tileX & 7))];
    const bool filled = (flags & kFlagUnfilled) == 0;

    if (!tile.known || tile.filled != filled || tile.z != tileZ || tile.x != tileX)
    {
        tile = {true, filled, tileZ, tileX, 0};

        for (size_t p = 0; p < data::kGroundDotPoints; ++p)
        {
            const int64_t z = (int64_t{tileZ} << 15) + (1 << 14) + 2 * int64_t{tables_.groundDotPoints[p][0]};
            const int64_t x = (int64_t{tileX} << 15) + (1 << 14) + 2 * int64_t{tables_.groundDotPoints[p][1]};
            const bool on = isWaterStyle(topmostStyle(flags, static_cast<int32_t>(z), static_cast<int32_t>(x)));

            tile.onWater |= on ? 1u << p : 0u;
        }
    }

    return tile.onWater;
}

void ModernGround::makeDots(const ModernCamera& camera, const scene::FrameSnapshot& snapshot)
{
    // The original's dots (render-classic.md "The tiles' items"): on the tiles of level 6 (1 km) near the camera
    // that the tree reaches unprojected (every tile around them no farther ahead than 1.25 of its sphere), each 24
    // points of FSIM.LBB's table (8 when the tile's centre is beyond 0x3E), a dot whose size grows as it nears.
    if ((cameraFlags(snapshot) & kFlagDots) == 0)
    {
        return;
    }

    const core::fixed::Vector3i& eye = camera.position;
    const Vec3& ahead = camera.axes[2];
    const int64_t tileUnits = int64_t{1} << 15;
    const int32_t tz = floorDiv(eye.z, tileUnits);
    const int32_t tx = floorDiv(eye.x, tileUnits);
    const bool waves = water_ != nullptr && seaLook_ > Sea::Soft && look_ == Look::Smooth && styleColours_ == nullptr;

    for (int32_t i = -3; i <= 3; ++i)
    {
        for (int32_t k = -3; k <= 3; ++k)
        {
            const int64_t cz = (int64_t{tz + i} << 15) + (tileUnits >> 1);
            const int64_t cx = (int64_t{tx + k} << 15) + (tileUnits >> 1);
            bool reached = true;
            float distance6 = 0.0f;

            for (int32_t level = 0; level <= 6 && reached; ++level)
            {
                const int64_t side = int64_t{kRegionUnits} >> level;
                const int64_t lz = floorDiv(cz, side) * side + side / 2;
                const int64_t lx = floorDiv(cx, side) * side + side / 2;
                const Vec3 rel{floatOf(lx - eye.x), floatOf(-int64_t{eye.y}), floatOf(lz - eye.z)};
                const float depth = dot(rel, ahead) / 256.0f; // the original's units of a tile's centre (8 m)
                const float radius = static_cast<float>(tables_.tileRadii[static_cast<size_t>(level)]);
                const float distance = squareRoot(dot(rel, rel)) / 32.0f;

                reached = depth + radius > 0.0f && depth <= 1.25f * radius + 1.0f &&
                          distance <= reach_.metres[static_cast<size_t>(level)];
                distance6 = distance;
            }

            const uint16_t blockZ = data::mapBlockOf(static_cast<int32_t>(cz));
            const uint16_t blockX = data::mapBlockOf(static_cast<int32_t>(cx));

            if (!reached || blocks_->subBlock(blockZ, blockX) == nullptr)
            {
                continue;
            }

            const size_t count = distance6 / 8.0f > 62.0f ? 8 : data::kGroundDotPoints;

            // The sea's waves stand for the dots there.
            const uint32_t left = waves ? dotsOnWater(cameraFlags(snapshot), tz + i, tx + k) : 0;
            size_t first = dotVertices_;

            for (size_t p = 0; p < count && dotVertices_ + 4 <= dots_.size(); ++p)
            {
                const int64_t z = cz + 2 * int64_t{tables_.groundDotPoints[p][0]};
                const int64_t x = cx + 2 * int64_t{tables_.groundDotPoints[p][1]};
                const Vec3 rel{floatOf(x - eye.x), floatOf(-int64_t{eye.y}), floatOf(z - eye.z)};
                const Vec3 c = camera.toCamera(rel);
                float px = 0.0f;
                float py = 0.0f;

                if (((left >> p) & 1) != 0 || !camera.project(c, px, py) || px < 0.0f || py < 0.0f ||
                    px >= static_cast<float>(camera.width) || py >= static_cast<float>(camera.height))
                {
                    continue;
                }

                if (first == dotVertices_)
                {
                    const uint8_t under =
                        underFirstDot(camera, snapshot, static_cast<int32_t>(z), static_cast<int32_t>(x));

                    dotColour_ = (under == 0xDC || under == 0xE2) ? kDotsLight : kDotsDark;
                }

                const int32_t index = 6 - static_cast<int32_t>(squareRoot(dot(rel, rel)) / 4096.0f);
                const float size =
                    index < 1
                        ? 1.0f
                        : static_cast<float>(tables_.dotSymbols[static_cast<size_t>(index & 7)].symbol().head().width);
                constexpr std::array<std::array<float, 2>, 4> corners{
                    {{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}}};

                for (const auto& corner : corners)
                {
                    scene::GroundVertex& v = dots_[dotVertices_++];

                    v = scene::GroundVertex{};
                    v.x = rel.x / 32.0f;
                    v.y = rel.y / 32.0f;
                    v.z = rel.z / 32.0f;
                    v.kind = kDotKind;
                    v.shade = v.colour = v.colour2 = static_cast<float>(dotColour_ + data::kGameColourBase);
                    v.pattern = kStyleSolid;
                    v.cornerX = corner[0];
                    v.cornerY = corner[1];
                    v.size = size;
                }
            }
        }
    }
}

PackedLayout ModernGround::store(std::span<scene::GroundVertex> corners)
{
    const PackedLayout layout = packs_ ? packedCorners(corners) : plainCorners();
    const size_t bytes = packs_ ? packCorners(corners, layout) : corners.size_bytes();

    gl_->bufferData(kArrayBuffer, static_cast<GLsizeiptr>(bytes), corners.data(), kStaticDraw);

    return layout;
}

void ModernGround::attributes(GLuint buffer, const PackedLayout& layout)
{
    gl_->bindBuffer(kArrayBuffer, buffer);
    attributes(layout, nullptr);
}

// Of the buffer bound, or the stream's.
void ModernGround::attributes(const PackedLayout& layout, const StreamBuffer* stream)
{
    using Type = PackedVector::Type;
    const Functions& f = *gl_;

    if (used_->u.tiled >= 0)
    {
        f.uniform1f(used_->u.tiled, layout.tiled ? 1.0f : 0.0f);
    }

    for (GLuint i = 0; i < layout.vectors.size(); ++i)
    {
        if ((used_->reads & (1u << i)) == 0)
        {
            continue;
        }

        const PackedVector& vector = layout.vectors[i];
        const GLenum type = vector.type == Type::Byte           ? kByte
                            : vector.type == Type::UnsignedByte ? kUnsignedByte
                            : vector.type == Type::Float        ? kFloat
                                                                : kShort;

        f.vertexAttribPointer(i, vector.count, type, vector.type == Type::Share ? kTrue : kFalse, layout.stride,
                              stream != nullptr ? stream->at(vector.offset) : offsetPointer(vector.offset));
    }
}

bool ModernGround::glowing(const scene::FrameSnapshot& snapshot) const
{
    return lampsOn_ && look_ == Look::Smooth && (cameraFlags(snapshot) & (kFlagPoints | kFlagStyleOneDots)) != 0;
}

void ModernGround::use(ProgramKind kind, const ModernCamera& camera, const scene::FrameSnapshot& snapshot,
                       const DepthPass& pass)
{
    const Functions& f = *gl_;
    Program& program = programs_[static_cast<size_t>(kind)];

    used_ = &program;
    f.useProgram(program.id);

    // Its vectors' arrays and no other: a driver reads each that is on.
    for (GLuint i = 0; i < 5; ++i)
    {
        const uint8_t bit = static_cast<uint8_t>(1u << i);

        if (((arrays_ ^ program.reads) & bit) != 0)
        {
            if ((program.reads & bit) != 0)
            {
                f.enableVertexAttribArray(i);
            }
            else
            {
                f.disableVertexAttribArray(i);
            }
        }
    }

    arrays_ = program.reads;

    std::array<float, 16> matrix{};

    camera.matrix(pass.nearPlane, pass.farPlane, matrix);
    f.uniformMatrix4fv(program.u.matrix, 1, kFalse, matrix.data());

    if (program.u.tile >= 0) // in every pass: what is drawn between them may take the unit
    {
        f.activeTexture(kTexture0 + 1);
        f.bindTexture(kTexture2d, reliefTile_);
        f.activeTexture(kTexture0);
    }

    if (program.u.waves >= 0 || program.u.mask >= 0)
    {
        f.activeTexture(kTexture0 + 1);
        f.bindTexture(kTexture2d, program.u.waves >= 0 ? water_->waves : water_->map);
        f.activeTexture(kTexture0);
    }

    if (program.setFor == clock_)
    {
        return; // the rest is the same in every pass of a prepared picture
    }

    program.setFor = clock_;
    setUniforms(program.u, camera, snapshot);
}

// A program's numbers for a prepared picture; those it does not have left out (EKA2L1 takes no value for them).
void ModernGround::setUniforms(const Uniforms& u, const ModernCamera& camera, const scene::FrameSnapshot& snapshot)
{
    const Functions& f = *gl_;

    const auto send1 = [&](GLint place, float x)
    {
        if (place >= 0)
        {
            f.uniform1f(place, x);
        }
    };

    const auto send3 = [&](GLint place, float x, float y, float z)
    {
        if (place >= 0)
        {
            f.uniform3f(place, x, y, z);
        }
    };

    const auto send4 = [&](GLint place, float x, float y, float z, float w)
    {
        if (place >= 0)
        {
            f.uniform4f(place, x, y, z, w);
        }
    };

    const float m = static_cast<float>(multiplier_);
    const bool smooth = look_ == Look::Smooth;
    const uint16_t flags = cameraFlags(snapshot);

    const auto capped = [&](size_t level)
    {
        const float r = m * reach_.metres[level];

        return r < kMostReach ? r : kMostReach;
    };

    send4(u.reach, capped(0), capped(2), capped(4), meshReach_);

    const float farSet = (flags & kFlagMeshesFar) != 0 ? 1.0f : 0.0f;

    send4(u.meshes, smooth ? kMeshNearMost : m * kMeshNear, m * kMeshNearMost, smooth ? kMeshFarStep : m * kMeshFarStep,
          farSet);
    send3(u.flags, (flags & kFlagPoints) != 0 ? 1.0f : 0.0f, (flags & kFlagStyleOneDots) != 0 ? 1.0f : 0.0f,
          (flags & kFlagUnfilled) != 0 ? 0.0f : 1.0f);

    std::array<float, 4 * 18> rows{};
    std::array<float, 18> share{};

    for (size_t p = 0; p < 18; ++p)
    {
        int32_t set = 0;

        for (size_t r = 0; r < 4; ++r)
        {
            const uint8_t bits =
                p < data::kFillPatterns ? static_cast<uint8_t>(tables_.fillPatterns[p][r] & 0x0F) : uint8_t{0x0F};

            rows[4 * p + r] = static_cast<float>(bits);

            for (int b = 0; b < 4; ++b)
            {
                set += (bits >> b) & 1;
            }
        }

        share[p] = static_cast<float>(set) / 16.0f;
    }

    if (u.patternRows >= 0) // the flat look's
    {
        f.uniform4fv(u.patternRows, 18, rows.data());
    }

    if (u.patternShare >= 0)
    {
        f.uniform1fv(u.patternShare, 18, share.data());
    }

    // The meshes' far styles: their colours and pattern, or (smooth) the colour these are seen as, not much lighter
    // than the ground at the horizon.
    std::array<float, 3 * kMeshFarStyles> far{};

    for (size_t s = 0; s < kMeshFarStyles; ++s)
    {
        const data::MeshStyleRecord& style = tables_.meshStyles[s];
        const int32_t a = (style.colour + data::kGameColourBase) & 0xFF;
        const int32_t b = (style.colour2 + data::kGameColourBase) & 0xFF;
        const size_t pattern = style.pattern >= 0 && static_cast<size_t>(style.pattern) < data::kFillPatterns
                                   ? static_cast<size_t>(style.pattern)
                                   : size_t{kStyleSolid};

        if (smooth)
        {
            const data::Rgb& set = snapshot.palette[static_cast<size_t>(a)];
            const data::Rgb& clear = snapshot.palette[static_cast<size_t>(b)];
            const auto seen = [&](uint8_t x, uint8_t y) { return (y + (x - y) * share[pattern]) / 255.0f; };
            const std::array<float, 3> held =
                farHillColour({seen(set.r, clear.r), seen(set.g, clear.g), seen(set.b, clear.b)}, haze_);

            far[3 * s] = held[0];
            far[3 * s + 1] = held[1];
            far[3 * s + 2] = held[2];

            continue;
        }

        far[3 * s] = static_cast<float>(a);
        far[3 * s + 1] = static_cast<float>(b);
        far[3 * s + 2] = static_cast<float>(pattern);
    }

    if (u.farStyles >= 0)
    {
        f.uniform3fv(u.farStyles, static_cast<GLsizei>(kMeshFarStyles), far.data());
    }

    // The meshes' shades: the palette from the lowest of the near styles' colours.
    int32_t base = 255;

    for (size_t s = 9; s < data::kMeshStyles; ++s)
    {
        const int32_t c = (tables_.meshStyles[s].colour + data::kGameColourBase) & 0xFF;

        base = c < base ? c : base;
    }

    std::array<float, 3 * 32> shades{};

    for (size_t i = 0; i < 32; ++i)
    {
        const data::Rgb& rgb = snapshot.palette[static_cast<size_t>((base + static_cast<int32_t>(i)) & 0xFF)];

        shades[3 * i] = rgb.r / 255.0f;
        shades[3 * i + 1] = rgb.g / 255.0f;
        shades[3 * i + 2] = rgb.b / 255.0f;
    }

    if (u.shades >= 0)
    {
        f.uniform3fv(u.shades, 32, shades.data());
    }

    send1(u.shadeBase, static_cast<float>(base));

    const core::fixed::Vector3s& s = snapshot.timeOfDay.sunDirection;
    Vec3 sun{s.x / 16384.0f, s.y / 16384.0f, s.z / 16384.0f};
    const float length = squareRoot(dot(sun, sun));

    if (length > 0.0f)
    {
        sun = Vec3{sun.x / length, sun.y / length, sun.z / length};
    }

    send3(u.sun, sun.x, sun.y, sun.z);

    const float ambient = snapshot.timeOfDay.ambient / 16384.0f;
    const float light = snapshot.timeOfDay.sunLight / 16384.0f;

    send3(u.light, ambient, light, ambient + light * (sun.y > 0.0f ? sun.y : 0.0f));
    send3(u.pixel, 2.0f / static_cast<float>(camera.width), 2.0f / static_cast<float>(camera.height), camera.scale);

    const SkyElevation& elevation = report_.horizon;

    send4(u.horizon, elevation.at, elevation.perX, elevation.perY,
          elevation.ok ? static_cast<float>(horizonLevel(tables_)) : 1.0e9f);

    const float hazeEnd = meshReach_ / 1000.0f;

    send3(u.target, static_cast<float>(camera.height), 0.15f * hazeEnd, hazeEnd);
    send3(u.hazeColour, haze_.r / 255.0f, haze_.g / 255.0f, haze_.b / 255.0f);

    const LampRadii radii = lampRadii(camera.scale);
    const float halfKm = kLampHalfLight / 32000.0f;

    send4(u.lamps, glowing(snapshot) ? kLampGlow * camera.pixelsY : 0.0f, radii.least, radii.most,
          1.0f / (halfKm * halfKm));

    const bool fading = fades();
    const Vec3 way = fading ? fade_.moved : Vec3{};

    send4(u.before, way.x, way.y, way.z, fading ? 1.0f : 0.0f);

    if (fading)
    {
        // The levels' reaches go with the eye's height.
        const scene::GroundReach then = scene::groundReach(camera.position.y - static_cast<int32_t>(fade_.moved.y));

        const auto cappedThen = [&](size_t level)
        {
            const float r = m * then.metres[level];

            return r < kMostReach ? r : kMostReach;
        };

        send4(u.reachBefore, cappedThen(0), cappedThen(2), cappedThen(4), cappedThen(2));
    }

    send1(u.made, 1.0f);

    if (u.palette >= 0)
    {
        f.uniform1i(u.palette, 0);
    }

    if (u.tile >= 0)
    {
        f.uniform1i(u.tile, 1);
    }

    if (u.seaHaze >= 0)
    {
        const SeaNumbers sea = seaNumbers(seaLook_, camera.position, moment_, snapshot, tables_);
        const std::array<uint8_t, 4> water = waterColours(tables_);

        send4(u.waterColours, water[0], water[1], water[2], water[3]);
        send3(u.skyLow, sea.skyLow[0], sea.skyLow[1], sea.skyLow[2]);
        send3(u.skyHigh, sea.skyHigh[0], sea.skyHigh[1], sea.skyHigh[2]);
        send3(u.seaHaze, sea.haze[0], sea.haze[1], sea.haze[2]);
        send4(u.glint, sea.glint[0], sea.glint[1], sea.glint[2], sea.glint[3]);
        send4(u.waveEye, sea.waves[0], sea.waves[1], sea.waves[2], sea.waves[3]);
        send4(u.windEye, sea.wind[0], sea.wind[1], sea.wind[2], sea.wind[3]);

        constexpr float kSide = static_cast<float>(SeaMask::kRegions);

        send4(u.maskEye, 0.5f + floatOf(camera.position.x) / kRegionUnits / kSide,
              0.5f + floatOf(camera.position.z) / kRegionUnits / kSide, 32000.0f / kRegionUnits / kSide,
              floatOf(camera.position.y) / 32000.0f);

        for (const GLint texture : {u.waves, u.mask})
        {
            if (texture >= 0)
            {
                f.uniform1i(texture, 1);
            }
        }
    }

    send1(u.strength, relief_ == Relief::Strong ? 1.0f : 0.5f);
    send1(u.under, 0.0f);
}

// What a pass of this picture may show of a chunk: the numbers setUniforms gives the shader, for the cells.
GroundView ModernGround::viewOf(const ModernCamera& camera, const scene::FrameSnapshot& snapshot, const DepthPass& pass,
                                const Chunk& chunk) const
{
    // A dot is drawn around its place: a lamp's glow, a square of a few of the original's pixels.
    const float glow = glowing(snapshot) ? lampRadii(camera.scale).most : 0.0f;
    const float square = 4.0f * camera.scale;
    GroundView view =
        groundView(camera, pass, camera.relative(chunkCentre(chunk)), 2.0f + (glow > square ? glow : square));
    const float m = static_cast<float>(multiplier_);

    // While it fades, what the eye saw where it was comes along: the farther of the two reaches.
    const float moved = fades() ? squareRoot(dot(fade_.moved, fade_.moved)) / 32.0f : 0.0f;
    const scene::GroundReach then =
        fades() ? scene::groundReach(camera.position.y - static_cast<int32_t>(fade_.moved.y)) : reach_;

    const auto farther = [&](float now, float before)
    {
        const float a = now < kMostReach ? now : kMostReach;
        const float b = (before < kMostReach ? before : kMostReach) + moved;

        return (a > b ? a : b) + 1.0f; // a metre, for what the floats lose
    };

    for (size_t level = 0; level < view.reach.size(); ++level)
    {
        view.reach[level] = farther(m * reach_.metres[2 * level], m * then.metres[2 * level]);
    }

    view.meshReach = farther(meshReach_, m * then.metres[2]);

    const uint16_t flags = cameraFlags(snapshot);

    view.dots = (flags & kFlagStyleOneDots) != 0;
    view.points = (flags & kFlagPoints) != 0;
    view.farSets = look_ != Look::Smooth;

    // A mesh within both reaches by more than the eye moved shows all of itself.
    if (shareOf(chunk) >= 1.0f)
    {
        const float before = m * then.metres[2] < kMostReach ? m * then.metres[2] : kMostReach;

        view.meshWhole = (meshReach_ < before ? meshReach_ : before) - moved - 2.0f;
    }

    return view;
}

float ModernGround::shareOf(const Chunk& chunk) const
{
    if (!fades() || chunk.madeUs == 0 || fadeNowUs_ < chunk.madeUs)
    {
        return 1.0f;
    }

    const uint64_t age = fadeNowUs_ - chunk.madeUs;

    return age >= kFadeUs ? 1.0f : static_cast<float>(age) / static_cast<float>(kFadeUs);
}

void ModernGround::drawQuads(size_t count) const
{
    gl_->bindBuffer(kElementArrayBuffer, quadIndices_);
    gl_->drawElements(kTriangles, static_cast<GLsizei>(count * 6), kUnsignedShort,
                      quadIndices_ != 0 ? nullptr : quads_.data());
}

// The sea from the ground's reach to the horizon: in the farthest pass, before all else.
void ModernGround::drawFarSea(const ModernCamera& camera, const scene::FrameSnapshot& snapshot, const DepthPass& pass,
                              bool covered)
{
    if (!(water_->share > 0.0f) || camera.position.y <= 0)
    {
        return;
    }

    const Functions& f = *gl_;

    use(ProgramKind::FarSea, camera, snapshot, pass);

    // Its foot where the sea begins to show, its top a little over the eye's level: the horizon's cut ends it.
    const float foot = -floatOf(camera.position.y) * kSeaWall / (0.9f * meshReach_ * 32.0f);

    f.uniform3f(used_->u.offset, kSeaWall, foot, 0.002f * kSeaWall);
    f.uniform1f(used_->u.made, water_->share);
    f.bindBuffer(kArrayBuffer, water_->wall);
    f.vertexAttribPointer(0, 4, kFloat, kFalse, 0, nullptr);
    covered ? f.enable(kDepthTest) : f.disable(kDepthTest);
    f.depthFunc(kLequal);
    f.depthMask(kFalse);
    f.enable(kBlend);
    f.blendFunc(kSrcAlpha, kOneMinusSrcAlpha);
    drawQuads(kSeaWallSides);
    f.disable(kBlend);
    report_.farSea = true;
}

void ModernGround::draw(const ModernCamera& camera, const scene::FrameSnapshot& snapshot, const DepthPass& pass,
                        bool covered)
{
    if (gl_ == nullptr || (drawnCount_ == 0 && dotVertices_ == 0 && seaVertices_ == 0))
    {
        return;
    }

    const Functions& f = *gl_;
    PaletteTexture& own = palettes_[styleColours_ != nullptr ? 1 : 0];

    if (!own.set || !(own.palette == snapshot.palette) || styleColours_ != own.styles)
    {
        std::array<uint8_t, 256 * 4> rgba{};

        for (size_t i = 0; i < snapshot.palette.size(); ++i)
        {
            rgba[i * 4] = snapshot.palette[i].r;
            rgba[i * 4 + 1] = snapshot.palette[i].g;
            rgba[i * 4 + 2] = snapshot.palette[i].b;
            rgba[i * 4 + 3] = 255;
        }

        // A look's styles: where a chunk holds the view's style colour, the look's colour is shown instead.
        if (styleColours_ != nullptr)
        {
            for (size_t style = 0; style < data::kGroundStyles; ++style)
            {
                const size_t from = (tables_.groundStyles[style].colour + data::kGameColourBase) & 0xFF;
                const size_t to = ((*styleColours_)[style].colour + data::kGameColourBase) & 0xFF;

                if (from < snapshot.palette.size() && to < snapshot.palette.size())
                {
                    rgba[from * 4] = snapshot.palette[to].r;
                    rgba[from * 4 + 1] = snapshot.palette[to].g;
                    rgba[from * 4 + 2] = snapshot.palette[to].b;
                }
            }
        }

        own.styles = styleColours_;
        f.activeTexture(kTexture0);
        f.bindTexture(kTexture2d, own.texture);
        f.pixelStorei(kUnpackAlignment, 4);
        f.texImage2D(kTexture2d, 0, static_cast<GLint>(kRgba), 256, 1, 0, kRgba, kUnsignedByte, rgba.data());
        own.palette = snapshot.palette;
        own.set = true;
    }

    f.activeTexture(kTexture0);
    f.bindTexture(kTexture2d, own.texture);

    // The programs of this picture.
    const bool smooth = look_ == Look::Smooth;
    const bool points = (cameraFlags(snapshot) & (kFlagPoints | kFlagStyleOneDots)) != 0;
    const bool sea = smooth && water_ != nullptr && styleColours_ == nullptr; // the radar's screen without
    const ProgramKind level = !smooth             ? ProgramKind::Flat
                              : !points           ? (sea ? ProgramKind::Sea : ProgramKind::Level)
                              : glowing(snapshot) ? (sea ? ProgramKind::SeaLamps : ProgramKind::LevelLamps)
                                                  : (sea ? ProgramKind::SeaPoints : ProgramKind::LevelPoints);
    const bool relieved = smooth && hills_ != nullptr && styleColours_ == nullptr; // the radar's screen without
    const ProgramKind meshes = relieved ? ProgramKind::Hills : smooth ? ProgramKind::Meshes : ProgramKind::Flat;

    if (sea && !farSeaPassed_)
    {
        farSeaPassed_ = true;
        drawFarSea(camera, snapshot, pass, covered);
    }

    use(level, camera, snapshot, pass);

    std::array<bool, (2 * kMaxRings + 1) * (2 * kMaxRings + 1)> shown{};

    for (size_t i = 0; i < drawnCount_; ++i)
    {
        shown[i] = visible(camera, *drawn_[i], pass);
    }

    const auto place = [&](const Chunk& chunk)
    {
        const Vec3 offset = camera.relative(chunkCentre(chunk));

        f.uniform3f(used_->u.offset, offset.x, offset.y, offset.z);

        if (fades() && used_->u.made >= 0)
        {
            f.uniform1f(used_->u.made, shareOf(chunk));
        }
    };

    // The parts in cells: what the view may show of them goes into the list, the sea level's and the meshes' at once.
    const bool meshesDrawn = (cameraFlags(snapshot) & kFlagMeshes) != 0;
    size_t chosen = 0;
    size_t sent = 0; // of the chosen, drawn
    size_t listed = 0;
    bool ownLists = false; // written over the list

    std::array<bool, (2 * kMaxRings + 1) * (2 * kMaxRings + 1)> contestedShown = shown;

    const auto send = [&](StreamBuffer& stream, size_t indices, StreamBuffer::Data what)
    { stream.write(f, kElementArrayBuffer, static_cast<GLsizeiptr>(indices * sizeof(uint16_t)), list_, what); };

    if (inCells_)
    {
        for (size_t i = 0; i < drawnCount_; ++i)
        {
            const Chunk& chunk = *drawn_[i];

            if (!shown[i])
            {
                continue;
            }

            const GroundView view = viewOf(camera, snapshot, pass, chunk);

            contestedShown[i] = chunk.contested != nullptr && view.box(chunk.contested->low, chunk.contested->high);

            for (size_t p = 0; p < chunk.partCount; ++p)
            {
                const Part& part = chunk.parts[p];

                if (part.cells == nullptr || (part.mesh && !meshesDrawn) || chosen == chosen_.size() ||
                    listed + part.cells->indexCount() > kListIndices)
                {
                    ownLists = ownLists || part.cells != nullptr;
                    continue; // one the list has no room for: by itself, when it is drawn
                }

                const std::span<uint16_t> room{list_ + listed, kListIndices - listed};
                size_t whole = 0;
                const size_t count =
                    part.mesh ? part.cells->chooseMeshes(view, room, whole) : part.cells->choose(view, room);

                chosen_[chosen++] = {&chunk, &part, listed, count, fades() ? whole : count};
                listed += count;
            }
        }

        if (listed != 0)
        {
            send(listStream_, listed, ownLists ? StreamBuffer::Data::Passes : StreamBuffer::Data::Stays);
        }
    }

    enum class Which : uint8_t
    {
        Level,
        Meshes,    // neither coming nor going
        MeshesCome // or not known to be so
    };

    const auto drawParts = [&](Which which)
    {
        sent = 0;

        for (size_t i = 0; i < drawnCount_; ++i)
        {
            if (!shown[i])
            {
                continue;
            }

            const Chunk& chunk = *drawn_[i];
            bool placed = false;

            for (size_t p = 0; p < chunk.partCount; ++p)
            {
                const Part& part = chunk.parts[p];
                size_t first = 0;
                size_t count = static_cast<size_t>(part.count);
                const bool listedPart = sent < chosen && chosen_[sent].part == &part;
                size_t whole = fades() ? 0 : count;

                if (listedPart)
                {
                    first = chosen_[sent].first;
                    count = chosen_[sent].count;
                    whole = chosen_[sent++].whole;
                }

                if (which == Which::Meshes)
                {
                    count = whole;
                }
                else if (which == Which::MeshesCome)
                {
                    first += whole;
                    count -= whole;
                }

                if (part.mesh != (which != Which::Level) || count == 0)
                {
                    continue;
                }

                if (!placed)
                {
                    placed = true;
                    place(chunk);
                }

                attributes(part.vertices, part.layout);

                const StreamBuffer* stream = nullptr;

                if (part.cells == nullptr)
                {
                    f.bindBuffer(kElementArrayBuffer, part.indices);
                }
                else if (listedPart)
                {
                    stream = &listStream_;
                    stream->bind(f, kElementArrayBuffer);
                }
                else // the list, sent already, had no room for it: a list of its own
                {
                    count = part.cells->choose(viewOf(camera, snapshot, pass, chunk), {list_, kListIndices});
                    stream = &ownListStream_;
                    send(ownListStream_, count, StreamBuffer::Data::Passes);
                }

                const size_t from = first * sizeof(uint16_t);

                f.drawElements(kTriangles, static_cast<GLsizei>(count), kUnsignedShort,
                               stream != nullptr ? stream->at(from) : offsetPointer(from));
            }
        }
    };

    // The ground at sea level in its layers' order, without depth: nothing lies below it, so it hides nothing. First
    // the sea past the map's last regions (only where no region is), as a region's tile's polygons.
    covered ? f.enable(kDepthTest) : f.disable(kDepthTest);
    f.depthFunc(kLequal);
    f.depthMask(kFalse);

    if (seaVertices_ > 0)
    {
        const Vec3 offset = camera.relative({seaEye_.x, 0, seaEye_.z});

        f.uniform3f(used_->u.offset, offset.x, offset.y, offset.z);

        if (!seaSent_)
        {
            seaSent_ = true;
            seaStream_.write(f, kArrayBuffer, static_cast<GLsizeiptr>(seaVertices_ * sizeof(scene::GroundVertex)),
                             sea_.data(), StreamBuffer::Data::Stays);
        }

        seaStream_.bind(f, kArrayBuffer);
        attributes(plainCorners(), &seaStream_);
        drawQuads(seaVertices_ / 4);
    }

    // The glowing lamps, the topmost of their region's layers, blend with what they lie on (the rest is opaque).
    const bool blends = glowing(snapshot) || fades();

    if (blends)
    {
        f.enable(kBlend);
        f.blendFunc(kSrcAlpha, kOneMinusSrcAlpha);
    }

    drawParts(Which::Level);

    if (blends)
    {
        f.disable(kBlend);
    }

    if (fades())
    {
        f.uniform1f(used_->u.made, 1.0f); // the next pass' sea and the dots
    }

    for (size_t i = 0; i < drawnCount_; ++i)
    {
        if (shown[i] && !shownAny_[i])
        {
            shownAny_[i] = true;
            ++report_.chunksDrawn;
        }
    }

    if (dotVertices_ > 0)
    {
        if (smooth)
        {
            use(ProgramKind::Dots, camera, snapshot, pass);
        }

        f.uniform3f(used_->u.offset, 0.0f, 0.0f, 0.0f);

        if (!dotsSent_)
        {
            dotsSent_ = true;
            dotStream_.write(f, kArrayBuffer, static_cast<GLsizeiptr>(dotVertices_ * sizeof(scene::GroundVertex)),
                             dots_.data(), StreamBuffer::Data::Stays);
        }

        dotStream_.bind(f, kArrayBuffer);
        attributes(plainCorners(), &dotStream_);
        drawQuads(dotVertices_ / 4);
    }

    // The meshes over it, with depth.
    if (meshesDrawn)
    {
        f.enable(kDepthTest);
        f.depthFunc(kLess);
        f.depthMask(kTrue);

        if (used_ != &programs_[static_cast<size_t>(meshes)])
        {
            use(meshes, camera, snapshot, pass);
        }

        drawParts(Which::Meshes);

        if (fades())
        {
            use(relieved ? ProgramKind::HillsCome : ProgramKind::MeshesCome, camera, snapshot, pass);
            drawParts(Which::MeshesCome);
        }

        // The faces that lie in almost one plane with others, the topmost first, each layer under the one before.
        for (size_t i = 0; i < drawnCount_; ++i)
        {
            Contested* contested = contestedShown[i] ? drawn_[i]->contested : nullptr;

            if (contested == nullptr)
            {
                continue;
            }

            if (contested->orderedAt != clock_)
            {
                contested->orderedAt = clock_;
                orderContested(*drawn_[i], camera.position);
            }

            place(*drawn_[i]);
            attributes(contested->vertices, contested->layout);
            f.bindBuffer(kElementArrayBuffer, contested->indices);

            int32_t first = 0;

            for (size_t layer = 0; layer < contested->layerCount; ++layer)
            {
                f.uniform1f(used_->u.under, static_cast<float>(layer) * kLayerShare);
                f.drawElements(kTriangles, contested->ends[layer] - first, kUnsignedShort,
                               offsetPointer(static_cast<size_t>(first) * sizeof(uint16_t)));
                first = contested->ends[layer];
            }
        }

        f.uniform1f(used_->u.under, 0.0f);
    }

    for (GLuint i = 0; i < 5; ++i)
    {
        if ((arrays_ & (1u << i)) != 0)
        {
            f.disableVertexAttribArray(i);
        }
    }

    arrays_ = 0;
    f.disable(kDepthTest);
    f.depthMask(kTrue);
}

} // namespace reborn::render::modern
