#include "render/modern/ModernOverlay.h"

#include "data/Picture.h"
#include "scene/CockpitSides.h"
#include "scene/Instruments.h"
#include "scene/OverlayData.h"

namespace reborn::render::modern
{

using namespace gl;

namespace
{

#define REBORN_OVERLAY_PRECISION                                                                                       \
    "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"                                                                              \
    "precision highp float;\n"                                                                                         \
    "#else\n"                                                                                                          \
    "precision mediump float;\n"                                                                                       \
    "#endif\n"

// A position in the target's pixels (from the top left) to clip space.
#define REBORN_OVERLAY_POSITION                                                                                        \
    "    gl_Position = vec4(position.x * 2.0 / size.x - 1.0, 1.0 - position.y * 2.0 / size.y, 0.0, 1.0);\n"

// The vectors: a rectangle around a line (or a polygon's box) with a pixel more on each side; each fragment's place
// along and across it from its middle (the target's pixels) and its half sizes. The coverage of a pixel's box filter
// on each axis, their product.
constexpr const char* kVectorAttributes[] = {"position", "local", "extent", "tint"};
constexpr const char* kVectorVertex = "attribute vec2 position;\n"
                                      "attribute vec2 local;\n"
                                      "attribute vec2 extent;\n"
                                      "attribute vec4 tint;\n"
                                      "uniform vec2 size;\n"
                                      "varying vec2 along;\n"
                                      "varying vec2 halfSize;\n"
                                      "varying vec3 colour;\n"
                                      "void main()\n"
                                      "{\n"
                                      "    colour = tint.rgb;\n"
                                      "    along = local;\n"
                                      "    halfSize = extent;\n" REBORN_OVERLAY_POSITION "}\n";
constexpr const char* kVectorFragment =
    REBORN_OVERLAY_PRECISION "varying vec3 colour;\n"
                             "varying vec2 along;\n"
                             "varying vec2 halfSize;\n"
                             "void main()\n"
                             "{\n"
                             "    vec2 c = clamp(halfSize + 0.5 - abs(along), 0.0, 1.0);\n"
                             "    c = min(c, min(2.0 * halfSize, vec2(1.0)));\n"
                             "    fragmentColour = vec4(colour, c.x * c.y);\n"
                             "}\n";

// A glyph: its quad's texels of the atlas (its outline drawn white on black, sampled through its mipmaps).
constexpr const char* kGlyphAttributes[] = {"position", "texel", "tint"};
constexpr const char* kGlyphVertex = "attribute vec2 position;\n"
                                     "attribute vec2 texel;\n"
                                     "attribute vec4 tint;\n"
                                     "uniform vec2 size;\n"
                                     "varying vec2 place;\n"
                                     "varying vec3 colour;\n"
                                     "void main()\n"
                                     "{\n"
                                     "    colour = tint.rgb;\n"
                                     "    place = texel;\n" REBORN_OVERLAY_POSITION "}\n";
constexpr const char* kGlyphFragment = REBORN_OVERLAY_PRECISION "uniform sampler2D atlas;\n"
                                                                "varying vec3 colour;\n"
                                                                "varying vec2 place;\n"
                                                                "void main()\n"
                                                                "{\n"
                                                                "    float a = texture2D(atlas, place).r;\n"
                                                                "    fragmentColour = vec4(colour, a);\n"
                                                                "}\n";
// The same without mipmaps (OverlaySettings::atlasMipmaps off): the mean of four places, `tint.w` off the pixel's
// middle each way, each the mean of the two by two texels around it: some 4 to 6 texels a pixel in each direction. The
// places come from the corners, not from the pixel's program: a small chip reads a texture ahead only at a varying as
// it is.
constexpr const char* kSpreadGlyphVertex = "attribute vec2 position;\n"
                                           "attribute vec2 texel;\n"
                                           "attribute vec4 tint;\n"
                                           "uniform vec2 size;\n"
                                           "varying vec3 colour;\n"
                                           "varying vec2 place1;\n"
                                           "varying vec2 place2;\n"
                                           "varying vec2 place3;\n"
                                           "varying vec2 place4;\n"
                                           "void main()\n"
                                           "{\n"
                                           "    float spread = tint.w;\n"
                                           "    colour = tint.rgb;\n"
                                           "    place1 = texel + vec2(spread, spread);\n"
                                           "    place2 = texel + vec2(-spread, spread);\n"
                                           "    place3 = texel + vec2(spread, -spread);\n"
                                           "    place4 = texel - vec2(spread, spread);\n" REBORN_OVERLAY_POSITION "}\n";
constexpr const char* kSpreadGlyphFragment =
    REBORN_OVERLAY_PRECISION "uniform sampler2D atlas;\n"
                             "varying vec3 colour;\n"
                             "varying vec2 place1;\n"
                             "varying vec2 place2;\n"
                             "varying vec2 place3;\n"
                             "varying vec2 place4;\n"
                             "void main()\n"
                             "{\n"
                             "    float a = texture2D(atlas, place1).r + texture2D(atlas, place2).r +\n"
                             "              texture2D(atlas, place3).r + texture2D(atlas, place4).r;\n"
                             "    fragmentColour = vec4(colour, a * 0.25);\n"
                             "}\n";

// The atlas' outlines: triangles in the atlas' texels, white.
constexpr const char* kAtlasAttributes[] = {"position"};
constexpr const char* kAtlasVertex = "attribute vec2 position;\n"
                                     "uniform vec2 size;\n"
                                     "void main()\n"
                                     "{\n"
                                     "    gl_Position = vec4(position * 2.0 / size - 1.0, 0.0, 1.0);\n"
                                     "}\n";
constexpr const char* kAtlasFragment = REBORN_OVERLAY_PRECISION "void main()\n"
                                                                "{\n"
                                                                "    fragmentColour = vec4(1.0);\n"
                                                                "}\n";

// A cockpit's picture into its kept picture: each fragment's place in the picture's pixels; its colour through the
// frame's palette (red the index, alpha 0 a gap), premultiplied. The programs: the pixels as they are, small enough for
// every graphics chip; made smaller (OverlaySettings::averageReduced), the mean of the two by two pixels a fragment
// covers at most, by their shares; and enlarged, the edges smoothed ("smooth_pixels", below).
constexpr const char* kPictureAttributes[] = {"position", "spot"};
constexpr const char* kPictureVertex = "attribute vec2 position;\n"
                                       "attribute vec2 spot;\n"
                                       "uniform vec2 size;\n"
                                       "varying vec2 place;\n"
                                       "void main()\n"
                                       "{\n"
                                       "    place = spot;\n" REBORN_OVERLAY_POSITION "}\n";
#define REBORN_OVERLAY_PICTURE_AT                                                                                      \
    "uniform sampler2D picture;\n"                                                                                     \
    "uniform sampler2D palette;\n"                                                                                     \
    "uniform vec2 pictureSize;\n"                                                                                      \
    "varying vec2 place;\n"                                                                                            \
    "vec4 at(vec2 pixel)\n"                                                                                            \
    "{\n"                                                                                                              \
    "    if (pixel.x < 0.0 || pixel.y < 0.0 || pixel.x >= pictureSize.x || pixel.y >= pictureSize.y)\n"                \
    "        return vec4(0.0);\n"                                                                                      \
    "    vec4 t = texture2D(picture, (pixel + 0.5) / pictureSize);\n"                                                  \
    "    if (t.a < 0.5)\n"                                                                                             \
    "        return vec4(0.0);\n"                                                                                      \
    "    return vec4(texture2D(palette, vec2((t.r * 255.0 + 0.5) / 256.0, 0.5)).rgb, 1.0);\n"                          \
    "}\n"
constexpr const char* kPlainFragment = REBORN_OVERLAY_PRECISION REBORN_OVERLAY_PICTURE_AT "void main()\n"
                                                                                          "{\n"
                                                                                          "    fragmentColour = "
                                                                                          "at(floor(place));\n"
                                                                                          "}\n";
constexpr const char* kReducedFragment = REBORN_OVERLAY_PRECISION REBORN_OVERLAY_PICTURE_AT
    "uniform vec2 scale;\n"
    "void main()\n"
    "{\n"
    "    vec2 first = place - 0.5 / scale;\n"
    "    vec2 p = floor(first + 0.001);\n"
    "    vec2 w = clamp((p + 1.0 - first) * scale, 0.0, 1.0);\n"
    "    vec4 above = mix(at(p + vec2(1.0, 0.0)), at(p), w.x);\n"
    "    vec4 below = mix(at(p + 1.0), at(p + vec2(0.0, 1.0)), w.x);\n"
    "    fragmentColour = mix(below, above, w.y);\n"
    "}\n";
// The same mean from the picture in its colours (OverlaySettings::reducedInTwo), a texel of nothing around it, in the
// lower left corner of a texture of `held` texels, its first row the last: by one place between the texels.
constexpr const char* kReducedColoursFragment = REBORN_OVERLAY_PRECISION
    "uniform sampler2D picture;\n"
    "uniform vec2 pictureSize;\n"
    "uniform vec2 scale;\n"
    "uniform vec2 held;\n"
    "varying vec2 place;\n"
    "void main()\n"
    "{\n"
    "    vec2 first = place - 0.5 / scale;\n"
    "    vec2 p = floor(first + 0.001);\n"
    "    vec2 w = clamp((p + 1.0 - first) * scale, 0.0, 1.0);\n"
    "    vec2 between = p + 2.5 - w;\n"
    "    fragmentColour = texture2D(picture, vec2(between.x, pictureSize.y + 2.0 - between.y) / held);\n"
    "}\n";
// The enlarged picture, its edges smoothed: the remastered shim's smooth_pixels shader (MIT, by the same author) in
// GLSL ES 1.00 (loops by constant counts). An edge not quite level or upright is a staircase in the picture: each stair
// is replaced by a slope from the middle of the step at one end to the middle of the step at the other; a corner (a
// step of more than a pixel) stays; neighbours of nearly the same colour blend. In three draws, as a palette that
// changes makes the picture again at every step: first the picture in its colours, a texel of nothing around it, in the
// lower left corner of a texture of `held` texels, its first row the last; then, for each of its pixels and each of its
// four sides, how far the edge there goes both ways and what is at its ends (the same for all the target's pixels in
// it); then the target's pixels, by four pixels of the picture and what the second draw found.
#define REBORN_OVERLAY_COLOURS_AT                                                                                      \
    "#ifdef GL_ES\n"                                                                                                   \
    "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"                                                                              \
    "precision highp sampler2D;\n"                                                                                     \
    "#else\n"                                                                                                          \
    "precision mediump sampler2D;\n"                                                                                   \
    "#endif\n"                                                                                                         \
    "#endif\n"                                                                                                         \
    "uniform sampler2D picture;\n"                                                                                     \
    "uniform vec2 pictureSize;\n"                                                                                      \
    "uniform vec2 held;\n"                                                                                             \
    "varying vec2 place;\n"                                                                                            \
    "vec4 at(vec2 pixel)\n"                                                                                            \
    "{\n"                                                                                                              \
    "    return texture2D(picture, vec2(pixel.x + 1.5, pictureSize.y + 0.5 - pixel.y) / held);\n"                      \
    "}\n"                                                                                                              \
    "float diff(vec4 a, vec4 b) { return dot(abs(a - b), vec4(0.299, 0.587, 0.114, 1.0)); }\n"
// One side of every pixel: `over` to the neighbour there, `along` the edge between the two. The pixels of the edge each
// way (0 to 20) and to where the next stair ends (0: none), as bytes.
constexpr const char* kEdgesFragment = REBORN_OVERLAY_PRECISION REBORN_OVERLAY_COLOURS_AT
    "uniform vec2 along;\n"
    "uniform vec2 over;\n"
    "bool rather(vec4 pixel, vec4 a, vec4 b) { return diff(pixel, a) < diff(pixel, b); }\n"
    "vec2 follow(vec4 e, vec4 n, vec2 p, vec2 along)\n"
    "{\n"
    "    for (int k = 1; k <= 20; ++k)\n"
    "    {\n"
    "        vec2 q = p + float(k) * along;\n"
    "        vec4 here = at(q);\n"
    "        vec4 beyond = at(q + over);\n"
    "        bool sameSide = rather(here, e, n);\n"
    "        if (sameSide && rather(beyond, n, e))\n"
    "            continue;\n"
    "        bool stair = !sameSide && 2.0 * diff(here, at(q - over)) > diff(e, n);\n"
    "        if (stair && rather(beyond, e, n))\n"
    "        {\n"
    "            float more = 0.0;\n"
    "            for (int i = -2; i <= 1; ++i)\n"
    "                for (int j = -1; j <= 2; ++j)\n"
    "                {\n"
    "                    vec4 c = at(q + float(i) * along + float(j) * over);\n"
    "                    more += sign(diff(c, n) - diff(c, e));\n"
    "                }\n"
    "            stair = more > 0.5;\n"
    "        }\n"
    "        float next = 0.0;\n"
    "        if (stair)\n"
    "        {\n"
    "            next = 10.0;\n"
    "            for (int m = 1; m < 10; ++m)\n"
    "            {\n"
    "                vec2 r = q + float(m) * along;\n"
    "                if (rather(at(r), e, n) || rather(at(r - over), n, e))\n"
    "                {\n"
    "                    next = float(m);\n"
    "                    break;\n"
    "                }\n"
    "            }\n"
    "        }\n"
    "        return vec2(float(k - 1), next);\n"
    "    }\n"
    "    return vec2(20.0, 0.0);\n"
    "}\n"
    "void main()\n"
    "{\n"
    "    vec2 p = floor(place);\n"
    "    vec4 e = at(p);\n"
    "    vec4 n = at(p + over);\n"
    "    if (diff(e, n) < 0.06)\n"
    "    {\n"
    "        fragmentColour = vec4(0.0);\n"
    "        return;\n"
    "    }\n"
    "    fragmentColour = vec4(follow(e, n, p, -along), follow(e, n, p, along)) / 255.0;\n"
    "}\n";
constexpr const char* kSmoothFragment = REBORN_OVERLAY_PRECISION REBORN_OVERLAY_COLOURS_AT
    "uniform sampler2D edges;\n"
    "uniform vec2 edgesHeld;\n"
    "uniform vec2 scale;\n"
    // The four pixels round the fragment and the shares it has of them.
    "vec4 c00;\n"
    "vec4 c01;\n"
    "vec4 c10;\n"
    "vec4 c11;\n"
    "vec4 shares;\n"
    "vec4 blended(vec4 pixel)\n"
    "{\n"
    "    vec4 weights = shares * (1.0 - smoothstep(0.06, 0.16, vec4(diff(c00, pixel), diff(c01, pixel),\n"
    "                                                               diff(c10, pixel), diff(c11, pixel))));\n"
    "    vec4 sum = weights.x * c00 + weights.y * c01 + weights.z * c10 + weights.w * c11;\n"
    "    float all = weights.x + weights.y + weights.z + weights.w;\n"
    "    return all > 0.001 ? sum / all : pixel;\n"
    "}\n"
    "vec4 smoothed(vec4 colour, vec4 e, vec4 n, vec2 p, vec2 quarter, float x, float y)\n"
    "{\n"
    "    if (diff(e, n) < 0.06)\n"
    "        return colour;\n"
    "    vec2 texel = vec2(p.x + 1.5, pictureSize.y + 0.5 - p.y) + quarter * (pictureSize + 2.0);\n"
    "    vec4 ends = floor(texture2D(edges, texel / edgesHeld) * 255.0 + 0.5);\n"
    "    vec2 a = vec2(ends.x + x, ends.y);\n"
    "    vec2 b = vec2(ends.z + (1.0 - x), ends.w);\n"
    "    vec2 end = a.x < b.x ? a : b;\n"
    "    float halfway = min(0.5 * (a.x + b.x), end.y);\n"
    "    if (end.x >= halfway)\n"
    "        return colour;\n"
    "    float pixels = (0.5 - 0.5 * end.x / halfway - y) * min(scale.x, scale.y) /\n"
    "                   sqrt(1.0 + 0.25 / (halfway * halfway));\n"
    "    return mix(colour, blended(n), clamp(pixels + 0.5, 0.0, 1.0));\n"
    "}\n"
    "void main()\n"
    "{\n"
    "    vec2 p = floor(place);\n"
    "    vec2 inside = place - p;\n"
    "    vec2 side = vec2(inside.x < 0.5 ? -1.0 : 1.0, inside.y < 0.5 ? -1.0 : 1.0);\n"
    "    vec4 e = at(p);\n"
    "    vec4 besideX = at(p + vec2(side.x, 0.0));\n"
    "    vec4 besideY = at(p + vec2(0.0, side.y));\n"
    "    if (e.a + besideX.a + besideY.a == 0.0)\n"
    "    {\n"
    "        fragmentColour = vec4(0.0);\n"
    "        return;\n"
    "    }\n"
    "    vec4 corner = at(p + side);\n"
    "    if (e == besideX && e == besideY && e == corner)\n"
    "    {\n"
    "        fragmentColour = e;\n"
    "        return;\n"
    "    }\n"
    "    vec4 left0 = side.x < 0.0 ? besideX : e;\n"
    "    vec4 left1 = side.x < 0.0 ? corner : besideY;\n"
    "    vec4 right0 = side.x < 0.0 ? e : besideX;\n"
    "    vec4 right1 = side.x < 0.0 ? besideY : corner;\n"
    "    c00 = side.y < 0.0 ? left1 : left0;\n"
    "    c01 = side.y < 0.0 ? left0 : left1;\n"
    "    c10 = side.y < 0.0 ? right1 : right0;\n"
    "    c11 = side.y < 0.0 ? right0 : right1;\n"
    "    vec2 part = place - 0.5 - (p + min(side, 0.0));\n"
    "    shares = vec4((1.0 - part.x) * (1.0 - part.y), (1.0 - part.x) * part.y, part.x * (1.0 - part.y),\n"
    "                  part.x * part.y);\n"
    "    vec4 colour = blended(e);\n"
    "    vec2 far = 0.5 - abs(inside - 0.5);\n"
    "    colour = smoothed(colour, e, besideY, p, vec2(side.y < 0.0 ? 0.0 : 1.0, 0.0), inside.x, far.y);\n"
    "    colour = smoothed(colour, e, besideX, p, vec2(side.x < 0.0 ? 0.0 : 1.0, 1.0), inside.y, far.x);\n"
    "    fragmentColour = colour;\n"
    "}\n";

// A kept picture onto the target: premultiplied.
constexpr const char* kKeptAttributes[] = {"position", "texel"};
constexpr const char* kKeptVertex = "attribute vec2 position;\n"
                                    "attribute vec2 texel;\n"
                                    "uniform vec2 size;\n"
                                    "varying vec2 place;\n"
                                    "void main()\n"
                                    "{\n"
                                    "    place = texel;\n" REBORN_OVERLAY_POSITION "}\n";
constexpr const char* kKeptFragment = REBORN_OVERLAY_PRECISION "uniform sampler2D picture;\n"
                                                               "varying vec2 place;\n"
                                                               "void main()\n"
                                                               "{\n"
                                                               "    fragmentColour = texture2D(picture, place);\n"
                                                               "}\n";

#undef REBORN_OVERLAY_COLOURS_AT
#undef REBORN_OVERLAY_PICTURE_AT
#undef REBORN_OVERLAY_POSITION
#undef REBORN_OVERLAY_PRECISION

const void* offsetPointer(size_t bytes)
{
    return reinterpret_cast<const void*>(static_cast<uintptr_t>(bytes));
}

float magnitude(float v)
{
    return v < 0.0f ? -v : v;
}

int32_t roundedOf(float v)
{
    if (!(v > -1.0e9f))
    {
        return -1000000000;
    }

    if (!(v < 1.0e9f))
    {
        return 1000000000;
    }

    return static_cast<int32_t>(v < 0.0f ? v - 0.5f : v + 0.5f);
}

int32_t floorOf(float v)
{
    const int32_t i = roundedOf(v);

    return static_cast<float>(i) > v ? i - 1 : i;
}

int32_t ceilingOf(float v)
{
    const int32_t i = roundedOf(v);

    return static_cast<float>(i) < v ? i + 1 : i;
}

float squareRootOf(float v)
{
    return squareRoot(v);
}

// The font's glyphs' width and height (its converted head), 0 without one.
void fontSize(std::span<const uint8_t> font, int32_t& width, int32_t& height)
{
    width = font.size() >= 6 ? (font[2] | (font[3] << 8)) : 0;
    height = font.size() >= 6 ? (font[4] | (font[5] << 8)) : 0;
}

// The characters a text item draws: its count, or with none up to its first 0.
size_t textCount(const scene::OverlayItem& item)
{
    if (item.count > 0)
    {
        return static_cast<size_t>(item.count) < item.text.size() ? static_cast<size_t>(item.count) : item.text.size();
    }

    size_t n = 0;

    while (n < item.text.size() && item.text[n] != 0)
    {
        ++n;
    }

    return n;
}

constexpr uint32_t kSymbolCode = 0x100;
constexpr uint32_t kLampCode = 0x80000000u;
} // namespace

ModernOverlay::~ModernOverlay()
{
    delete[] pictureBytes_;
    delete[] pictureIndices_;
    delete[] pictureDrawn_;
    delete[] pictureRgba_;
    delete[] canvasIndices_;
    delete[] canvasDrawn_;
    delete tracer_;
    delete glyph_;
    delete world_;
    delete side_;
}

bool ModernOverlay::makePictureProgram(PictureProgram& made, const char* fragment, char* log, size_t logSize)
{
    const Functions& f = *gl_;

    made.program = makeProgram(f, kPictureVertex, fragment, kPictureAttributes, 2, log, logSize);

    if (made.program == 0)
    {
        return false;
    }

    made.pictureSize = f.getUniformLocation(made.program, "pictureSize");
    made.targetSize = f.getUniformLocation(made.program, "size");
    made.scale = f.getUniformLocation(made.program, "scale");
    made.held = f.getUniformLocation(made.program, "held");
    made.along = f.getUniformLocation(made.program, "along");
    made.over = f.getUniformLocation(made.program, "over");
    made.edgesHeld = f.getUniformLocation(made.program, "edgesHeld");
    f.useProgram(made.program);
    f.uniform1i(f.getUniformLocation(made.program, "picture"), 0);

    // The palette, or the edges where the picture is in its colours; EKA2L1 takes a uniform that is not there for an
    // error.
    for (const char* const second : {"palette", "edges"})
    {
        if (const GLint at = f.getUniformLocation(made.program, second); at >= 0)
        {
            f.uniform1i(at, 1);
        }
    }

    return true;
}

bool ModernOverlay::create(const Functions& functions, char* log, size_t logSize, const OverlaySettings& settings)
{
    destroy();
    gl_ = &functions;
    settings_ = settings;

    const Functions& f = functions;

    vectorProgram_ = makeProgram(f, kVectorVertex, kVectorFragment, kVectorAttributes, 4, log, logSize);
    glyphProgram_ = vectorProgram_ == 0 ? 0
                    : settings_.atlasMipmaps
                        ? makeProgram(f, kGlyphVertex, kGlyphFragment, kGlyphAttributes, 3, log, logSize)
                        : makeProgram(f, kSpreadGlyphVertex, kSpreadGlyphFragment, kGlyphAttributes, 3, log, logSize);
    atlasProgram_ =
        glyphProgram_ == 0 ? 0 : makeProgram(f, kAtlasVertex, kAtlasFragment, kAtlasAttributes, 1, log, logSize);

    const bool pictures = atlasProgram_ != 0 && makePictureProgram(plain_, kPlainFragment, log, logSize) &&
                          (!settings_.smoothEnlarged || (makePictureProgram(edges_, kEdgesFragment, log, logSize) &&
                                                         makePictureProgram(smooth_, kSmoothFragment, log, logSize)));

    keptProgram_ = !pictures ? 0 : makeProgram(f, kKeptVertex, kKeptFragment, kKeptAttributes, 2, log, logSize);

    if (keptProgram_ == 0)
    {
        destroy();
        return false;
    }

    vectorSize_ = f.getUniformLocation(vectorProgram_, "size");
    glyphSize_ = f.getUniformLocation(glyphProgram_, "size");
    atlasSize_ = f.getUniformLocation(atlasProgram_, "size");
    keptSize_ = f.getUniformLocation(keptProgram_, "size");
    f.useProgram(glyphProgram_);
    f.uniform1i(f.getUniformLocation(glyphProgram_, "atlas"), 0);
    f.useProgram(keptProgram_);
    f.uniform1i(f.getUniformLocation(keptProgram_, "picture"), 0);
    f.genBuffers(1, &buffer_);
    f.genTextures(1, &paletteTexture_);
    f.activeTexture(kTexture0 + 1);
    f.bindTexture(kTexture2d, paletteTexture_);
    setSampling(f, Filter::Nearest, Wrap::ClampToEdge);
    f.activeTexture(kTexture0);

    // The atlas, cleared, its mipmaps (if any) made.
    GLint largest = 0;

    f.getIntegerv(kMaxTextureSize, &largest);
    atlasSide_ = largest > 0 && largest < settings_.atlasSide ? largest : settings_.atlasSide;
    f.genTextures(1, &atlas_);
    f.bindTexture(kTexture2d, atlas_);
    setSampling(f, settings_.atlasMipmaps ? Filter::Mipmaps : Filter::Linear, Wrap::ClampToEdge);
    f.genFramebuffers(1, &atlasFramebuffer_);

    GLint was = 0;

    f.getIntegerv(kFramebufferBinding, &was);
    f.bindFramebuffer(kFramebuffer, atlasFramebuffer_);

    const auto drawnInto = [&](GLenum type)
    {
        f.texImage2D(kTexture2d, 0, static_cast<GLint>(kRgba), atlasSide_, atlasSide_, 0, kRgba, type, nullptr);
        f.framebufferTexture2D(kFramebuffer, kColorAttachment0, kTexture2d, atlas_, 0);

        return f.checkFramebufferStatus(kFramebuffer) == kFramebufferComplete;
    };

    // A texel is covered or not: four bits hold it as well as eight, but not the shares between of the mipmaps. A
    // driver may refuse to draw into four bits: a Nokia 808's does, and by that it is told from the E7's and the X7's.
    // Its chip stands still for good over a picture made smaller in two draws.
    bool complete = !settings_.atlasMipmaps && drawnInto(kUnsignedShort4444);

    settings_.reducedInTwo = settings_.reducedInTwo && complete;
    complete = complete || drawnInto(kUnsignedByte);

    if (complete)
    {
        f.disable(kScissorTest);
        f.clearColor(0.0f, 0.0f, 0.0f, 0.0f);
        f.clear(kColorBufferBit);
    }

    f.bindFramebuffer(kFramebuffer, static_cast<GLuint>(was));

    if (settings_.atlasMipmaps)
    {
        f.generateMipmap(kTexture2d);
    }

    const char* const reduced = settings_.reducedInTwo ? kReducedColoursFragment : kReducedFragment;

    if (!complete || (settings_.averageReduced && !makePictureProgram(reduced_, reduced, log, logSize)))
    {
        destroy();
        return false;
    }

    if (tracer_ == nullptr)
    {
        tracer_ = new scene::GlyphTracer();
        glyph_ = new scene::GlyphBitmap();
        world_ = new scene::OverlayList();
        side_ = new scene::OverlayList();
        pictureBytes_ = new uint8_t[kMaxPictureBytes];
        pictureIndices_ = new uint8_t[kMaxPicturePixels];
        pictureDrawn_ = new uint8_t[kMaxPicturePixels];
        pictureRgba_ = new uint8_t[kMaxPicturePixels * 4];
        canvasIndices_ = new uint8_t[kMaxPicturePixels];
        canvasDrawn_ = new uint8_t[kMaxPicturePixels];
    }

    cellCount_ = 0;
    strokeCount_ = 0;
    frame_ = 0; // the palette's texture is filled at the first list
    filled_.fill(0);

    return true;
}

void ModernOverlay::destroy()
{
    if (gl_ == nullptr)
    {
        return;
    }

    const Functions& f = *gl_;

    for (GLuint* program : {&vectorProgram_, &glyphProgram_, &atlasProgram_, &plain_.program, &reduced_.program,
                            &edges_.program, &smooth_.program, &keptProgram_})
    {
        if (*program != 0)
        {
            f.deleteProgram(*program);
            *program = 0;
        }
    }

    if (buffer_ != 0)
    {
        f.deleteBuffers(1, &buffer_);
        stream_.destroy(f);
        buffer_ = 0;
    }

    for (GLuint* texture : {&paletteTexture_, &atlas_})
    {
        if (*texture != 0)
        {
            f.deleteTextures(1, texture);
            *texture = 0;
        }
    }

    if (atlasFramebuffer_ != 0)
    {
        f.deleteFramebuffers(1, &atlasFramebuffer_);
        atlasFramebuffer_ = 0;
    }

    const auto give = [&](Kept& kept)
    {
        deleteTarget(f, kept.target);

        if (kept.indices != 0)
        {
            f.deleteTextures(1, &kept.indices);
        }

        kept.tiles.destroy(f);
        kept = Kept{};
    };

    for (Kept& kept : kept_)
    {
        give(kept);
    }

    give(backdrop_);
    give(sides_);
    deleteTarget(f, coloured_);
    deleteTarget(f, edgesHeld_);
    coverCount_ = 0;
    sideBytes_ = {};
    sideCanvas_ = false;
    cellCount_ = 0;
    strokeCount_ = 0;
    gl_ = nullptr;
}

void ModernOverlay::restoreTarget()
{
    const Functions& f = *gl_;

    f.bindFramebuffer(kFramebuffer, static_cast<GLuint>(framebuffer_));
    f.viewport(0, 0, mapping_.width, mapping_.height);
}

// ---- the atlas ----

void ModernOverlay::clearAtlas()
{
    const Functions& f = *gl_;

    ++atlasStarts_;
    cellCount_ = 0;
    strokeCount_ = 0;
    atlasTexels_ = 0;
    filled_.fill(0);
    f.bindFramebuffer(kFramebuffer, atlasFramebuffer_);
    f.disable(kScissorTest);
    f.clearColor(0.0f, 0.0f, 0.0f, 0.0f);
    f.clear(kColorBufferBit);
    atlasChanged_ = true;
}

void ModernOverlay::updateMipmaps()
{
    if (!atlasChanged_ || !settings_.atlasMipmaps)
    {
        return;
    }

    const Functions& f = *gl_;

    f.activeTexture(kTexture0);
    f.bindTexture(kTexture2d, atlas_);
    f.generateMipmap(kTexture2d);
    atlasChanged_ = false;
}

bool ModernOverlay::place(Cell& c)
{
    // Whole blocks of the oversampling's size, so a glyph's pixels are whole texels of the mipmap that has one a pixel.
    const int32_t block = settings_.atlasOversample;
    const int32_t w = ((c.width + 2) * c.oversample + block - 1) / block * block;
    const int32_t h = ((c.height + 2) * c.oversample + block - 1) / block * block;

    // Where it ends lowest over what is there: a tall narrow glyph leaves its neighbours their room.
    const int32_t blocks = atlasSide_ / block < kMaxColumns ? atlasSide_ / block : kMaxColumns;
    const int32_t across = w / block;
    int32_t best = -1;
    int32_t lowest = atlasSide_ - h + 1;

    for (int32_t first = 0; first + across <= blocks; ++first)
    {
        int32_t y = 0;

        for (int32_t i = first; i < first + across; ++i)
        {
            y = filled_[static_cast<size_t>(i)] > y ? filled_[static_cast<size_t>(i)] : y;
        }

        if (y < lowest)
        {
            lowest = y;
            best = first;
        }
    }

    if (best < 0)
    {
        return false;
    }

    c.x = best * block;
    c.y = lowest;

    for (int32_t i = best; i < best + across; ++i)
    {
        filled_[static_cast<size_t>(i)] = lowest + h;
    }

    atlasTexels_ += static_cast<size_t>(w) * static_cast<size_t>(h);

    return true;
}

const ModernOverlay::Cell* ModernOverlay::cell(const uint8_t* source, uint32_t code, std::span<const uint8_t> bytes,
                                               const scene::OverlayItem* lamp)
{
    for (size_t i = 0; i < cellCount_; ++i)
    {
        if (cells_[i].source == source && cells_[i].code == code)
        {
            return &cells_[i];
        }
    }

    send(); // the outline's triangles take the vertices' place

    if (cellCount_ == kMaxCells || strokeCount_ + scene::GlyphTracer::kMaxStrokes > strokes_.size())
    {
        // Full: the atlas begun again (the glyphs still wanted come back as they are drawn).
        clearAtlas();
        restoreTarget();
    }

    Cell* c = &cells_[cellCount_++];

    *c = Cell{};
    c->source = source;
    c->code = code;

    bool read = false;

    if (lamp != nullptr)
    {
        read = lampGlyph(*lamp);
    }
    else if (code == kSymbolCode)
    {
        read = scene::symbolGlyph(bytes, *glyph_, c->hotX, c->hotY);

        if (read && settings_.strokesAsLines)
        {
            tracer_->takeStrokes(*glyph_);
            c->firstStroke = strokeCount_;
            c->strokeCount = tracer_->strokes().size();

            for (const scene::GlyphTracer::Edge& stroke : tracer_->strokes())
            {
                strokes_[strokeCount_++] = stroke;
            }
        }
    }
    else
    {
        read = scene::fontGlyph(bytes, static_cast<uint8_t>(code), *glyph_);
    }

    const bool traced = read && tracer_->trace(*glyph_);

    if (!traced || tracer_->triangleCount() == 0)
    {
        // Not read or not traced: missing; no outline (a space): nothing to draw.
        report_.glyphsMissing += traced ? 0 : 1;
        c->width = read ? glyph_->width : 0;
        c->height = read ? glyph_->height : 0;

        return c;
    }

    c->width = glyph_->width;
    c->height = glyph_->height;

    const int32_t across = (atlasSide_ - 1) / (c->width + 2);
    const int32_t down = (atlasSide_ - 1) / (c->height + 2);

    c->oversample = settings_.atlasOversample;
    c->oversample = across < c->oversample ? across : c->oversample;
    c->oversample = down < c->oversample ? down : c->oversample;

    while (c->oversample > 1 &&
           (c->width + 2) * (c->height + 2) * c->oversample * c->oversample > settings_.largestCell)
    {
        c->oversample /= 2;
    }

    if (c->oversample < 1)
    {
        ++report_.glyphsMissing;
        return c;
    }

    if (!place(*c))
    {
        // No room: the atlas begun again with this glyph first.
        Cell made = *c;

        clearAtlas();

        for (size_t i = 0; i < made.strokeCount; ++i)
        {
            strokes_[i] = strokes_[made.firstStroke + i];
        }

        made.firstStroke = 0;
        strokeCount_ = made.strokeCount;
        cells_[0] = made;
        cellCount_ = 1;
        c = &cells_[0];

        if (!place(*c))
        {
            ++report_.glyphsMissing;
            restoreTarget();

            return c;
        }
    }

    // The outline into its cell: a glyph's pixel x spans the texels from (x + 1) * k on (a pixel's padding round it).
    const Functions& f = *gl_;

    f.bindFramebuffer(kFramebuffer, atlasFramebuffer_);
    f.viewport(0, 0, atlasSide_, atlasSide_);
    f.disable(kScissorTest);
    f.disable(kBlend);
    f.disable(kDepthTest);
    f.disable(kCullFace);
    f.useProgram(atlasProgram_);
    f.uniform2f(atlasSize_, static_cast<GLfloat>(atlasSide_), static_cast<GLfloat>(atlasSide_));
    f.bindBuffer(kArrayBuffer, buffer_);

    const std::span<const float> triangles = tracer_->triangles();
    const float k = static_cast<float>(c->oversample);
    const float ox = static_cast<float>(c->x) + 1.5f * k;
    const float oy = static_cast<float>(c->y) + 1.5f * k;
    size_t at = 0;

    while (at < triangles.size())
    {
        size_t n = 0;

        for (; at < triangles.size() && n < vertices_.size() / 6 * 6; at += 2, n += 2)
        {
            vertices_[n] = ox + triangles[at] * k;
            vertices_[n + 1] = oy + triangles[at + 1] * k;
        }

        streamData(f, kArrayBuffer, static_cast<GLsizeiptr>(n * sizeof(float)), vertices_.data());
        f.enableVertexAttribArray(0);
        f.vertexAttribPointer(0, 2, kFloat, kFalse, 2 * sizeof(float), nullptr);
        f.drawArrays(kTriangles, 0, static_cast<GLsizei>(n / 2));
        f.disableVertexAttribArray(0);
    }

    restoreTarget();
    c->traced = true;
    atlasChanged_ = true;
    ++report_.glyphsTraced;

    return c;
}

// ---- the items ----

// Whether anything of the item is within its clip, whose box on the target box_ then is.
bool ModernOverlay::clipped(const scene::OverlayItem& item)
{
    const scene::OverlayClip& clip = item.state.clip;
    const scene::OverlayPart part = item.state.part;
    int32_t left = roundedOf(mapping_.partX(part, static_cast<float>(clip.x1)));
    int32_t right = roundedOf(mapping_.partX(part, static_cast<float>(clip.x2) + 1.0f));
    int32_t top = roundedOf(mapping_.y(static_cast<float>(clip.y1)));
    int32_t bottom = roundedOf(mapping_.y(static_cast<float>(clip.y2) + 1.0f));

    left = left < 0 ? 0 : left;
    top = top < 0 ? 0 : top;
    right = right > mapping_.width ? mapping_.width : right;
    bottom = bottom > mapping_.height ? mapping_.height : bottom;

    if (right <= left || bottom <= top)
    {
        return false;
    }

    box_ = {left, mapping_.height - bottom, right - left, bottom - top};

    return true;
}

// Room for `count` more corners of that kind within the box, of the palette's colour; their first number. They join an
// earlier draw when all that was gathered since is of the same colour: one colour over itself is the same in any order.
float* ModernOverlay::gather(BatchKind kind, const std::array<int32_t, 4>& box, GLuint texture, size_t count,
                             int32_t colour)
{
    const size_t numbers = count * kNumbers[static_cast<size_t>(kind)];

    if (numberCount_ + numbers > vertices_.size() || batchCount_ == batches_.size() || runCount_ == runs_.size())
    {
        send();
    }

    size_t at = batchCount_; // the draw they join, among batches_

    for (size_t i = batchCount_; i > 0 && kind != BatchKind::Picture; --i)
    {
        const Batch& batch = batches_[i - 1];

        if (batch.kind == kind && batch.box == box && batch.texture == texture)
        {
            at = i - 1;
            break;
        }

        if (batch.colour != colour || colour == kSeveralColours)
        {
            break;
        }
    }

    if (at == batchCount_)
    {
        batches_[batchCount_++] = {kind, box, texture, static_cast<uint32_t>(numberCount_), 0, colour, nullptr};
    }

    Batch& batch = batches_[at];

    batch.count += static_cast<uint32_t>(count);
    batch.colour = batch.colour == colour ? colour : kSeveralColours;

    if (runCount_ == 0 || runs_[runCount_ - 1].batch != at)
    {
        runs_[runCount_++] = {static_cast<uint32_t>(at), static_cast<uint32_t>(numberCount_), 0};
    }

    runs_[runCount_ - 1].numbers += static_cast<uint32_t>(numbers);

    float* const out = vertices_.data() + numberCount_;

    numberCount_ += numbers;

    return out;
}

// The numbers gathered, each draw's together: as they are, or put in order when some joined an earlier draw.
const float* ModernOverlay::inOrder()
{
    if (runCount_ == batchCount_)
    {
        return vertices_.data();
    }

    uint32_t to = 0;

    for (size_t i = 0; i < batchCount_; ++i)
    {
        const uint32_t first = to;

        for (size_t k = i; k < runCount_; ++k)
        {
            for (uint32_t n = 0; runs_[k].batch == i && n < runs_[k].numbers; ++n)
            {
                ordered_[to++] = vertices_[runs_[k].first + n];
            }
        }

        batches_[i].first = batches_[i].tiled != nullptr ? 0 : first;
    }

    return ordered_.data();
}

// The item's colour at a corner, and what the glyphs' program reads besides (kSpreadGlyphVertex).
float* ModernOverlay::tint(float* out, const scene::OverlayItem& item, float spread) const
{
    const data::Rgb c = palette_[item.state.colour];

    *out++ = static_cast<float>(c.r) / 255.0f;
    *out++ = static_cast<float>(c.g) / 255.0f;
    *out++ = static_cast<float>(c.b) / 255.0f;
    *out++ = spread;

    return out;
}

// All that was gathered drawn, in the items' order: the corners sent at once, neighbours alike in one draw. A small
// graphics chip's driver takes as long for each sending and each draw as for hundreds of their corners.
void ModernOverlay::send()
{
    const size_t count = batchCount_;
    const size_t numbers = numberCount_;
    const float* const corners = inOrder();

    batchCount_ = numberCount_ = runCount_ = 0;

    if (count == 0)
    {
        return;
    }

    const Functions& f = *gl_;
    bool glyphs = false;

    for (size_t i = 0; i < count; ++i)
    {
        glyphs = glyphs || batches_[i].kind == BatchKind::Glyphs;
    }

    if (glyphs)
    {
        updateMipmaps();
    }

    f.enable(kBlend);
    f.activeTexture(kTexture0);

    if (numbers != 0)
    {
        stream_.write(f, kArrayBuffer, static_cast<GLsizeiptr>(numbers * sizeof(float)), corners,
                      StreamBuffer::Data::Passes);
    }

    const StreamBuffer* bound = &stream_;
    const std::array<GLuint, 3> programs{vectorProgram_, glyphProgram_, keptProgram_};
    const std::array<GLint, 3> sizes{vectorSize_, glyphSize_, keptSize_};
    std::array<bool, 3> sized{};
    GLuint arrays = 0; // on

    for (size_t i = 0; i < count; ++i)
    {
        const Batch& batch = batches_[i];
        const size_t kind = static_cast<size_t>(batch.kind);
        const bool picture = batch.kind == BatchKind::Picture;

        if (picture)
        {
            f.disable(kScissorTest);
            f.blendFunc(kOne, kOneMinusSrcAlpha);
        }
        else
        {
            f.enable(kScissorTest);
            f.scissor(batch.box[0], batch.box[1], batch.box[2], batch.box[3]);
            f.blendFunc(kSrcAlpha, kOneMinusSrcAlpha);
        }

        f.useProgram(programs[kind]);

        if (!sized[kind])
        {
            sized[kind] = true;
            f.uniform2f(sizes[kind], static_cast<GLfloat>(mapping_.width), static_cast<GLfloat>(mapping_.height));
        }

        if (batch.kind != BatchKind::Vectors)
        {
            f.bindTexture(kTexture2d, batch.texture);
        }

        // A corner's vectors: pairs, and but for the pictures the colour's four.
        const GLsizei stride = static_cast<GLsizei>(kNumbers[kind] * sizeof(float));
        const GLuint pairs = static_cast<GLuint>(picture ? kNumbers[kind] : kNumbers[kind] - 4) / 2;
        const GLuint vectors = picture ? pairs : pairs + 1;
        const StreamBuffer* const from = batch.tiled != nullptr ? &batch.tiled->tiles : &stream_;

        if (from != bound)
        {
            bound = from;
            bound->bind(f, kArrayBuffer);
        }

        for (GLuint k = 0; k < vectors; ++k)
        {
            if (k >= arrays)
            {
                f.enableVertexAttribArray(k);
            }

            f.vertexAttribPointer(k, k < pairs ? 2 : 4, kFloat, kFalse, stride,
                                  from->at((batch.first + k * 2) * sizeof(float)));
        }

        for (GLuint k = vectors; k < arrays; ++k)
        {
            f.disableVertexAttribArray(k);
        }

        arrays = vectors;
        f.drawArrays(picture && batch.tiled == nullptr ? kTriangleStrip : kTriangles, 0,
                     static_cast<GLsizei>(batch.count));
        report_.draws += picture ? 0 : 1;
    }

    for (GLuint k = 0; k < arrays; ++k)
    {
        f.disableVertexAttribArray(k);
    }
}

void ModernOverlay::drawItem(const scene::OverlayItem& item, float shiftX, float shiftY)
{
    ++report_.items;

    switch (item.kind)
    {
    case scene::OverlayKind::Line:
        drawLine(item, shiftX, shiftY);
        break;

    case scene::OverlayKind::Polygon:
        if (item.state.part == scene::OverlayPart::Lamp)
        {
            drawLamp(item);
        }
        else
        {
            drawPolygon(item);
        }

        break;

    case scene::OverlayKind::Symbol:
        drawSymbol(item, shiftX, shiftY);
        break;

    case scene::OverlayKind::Text:
        drawText(item, shiftX, shiftY);
        break;

    case scene::OverlayKind::Picture:
        drawPicture(item);
        break;

    case scene::OverlayKind::Scene:
        // The radar screen's camera picture, over the items drawn so far and under those that follow.
        if (scene_ != nullptr)
        {
            scene_->drawScene(item, *screenCamera_);
        }

        break;

    case scene::OverlayKind::Mirror:
        // A mirror's picture, over the items drawn so far and under those that follow.
        send();

        if (scene_ != nullptr)
        {
            scene_->drawMirror(item);
        }

        break;
    }
}

void ModernOverlay::drawLine(const scene::OverlayItem& item, float shiftX, float shiftY)
{
    // A thick line's other lines are in its first.
    if (item.thick == 0 || !clipped(item))
    {
        return;
    }

    const float cx = static_cast<float>(item.state.centreX) + 0.5f + shiftX;
    const float cy = static_cast<float>(item.state.centreY) + 0.5f + shiftY;

    line(item, cx + item.fx1, cy + item.fy1, cx + item.fx2, cy + item.fy2, item.width * static_cast<float>(item.thick));
}

// A line between its ends' pixels' centres on the overlay: its width across its run, half a pixel past its ends.
void ModernOverlay::line(const scene::OverlayItem& item, float fromX, float fromY, float toX, float toY, float width)
{
    const scene::OverlayPart part = item.state.part;
    const float x1 = mapping_.partX(part, fromX);
    const float y1 = mapping_.y(fromY);
    const float x2 = mapping_.partX(part, toX);
    const float y2 = mapping_.y(toY);
    float dx = x2 - x1;
    float dy = y2 - y1;
    const float length = squareRootOf(dx * dx + dy * dy);

    if (length > 0.0001f)
    {
        dx /= length;
        dy /= length;
    }
    else
    {
        dx = 1.0f;
        dy = 0.0f;
    }

    const float s = mapping_.scale;
    const float run = magnitude(dx) > magnitude(dy) ? magnitude(dx) : magnitude(dy);
    const float along = length * 0.5f + 0.5f * s;
    const float across = 0.5f * width * run * s;
    const float mx = (x1 + x2) * 0.5f;
    const float my = (y1 + y2) * 0.5f;
    const float ea = along + 1.0f;
    const float ec = across + 1.0f;
    const std::array<std::array<float, 2>, 6> corners = {
        {{-ea, -ec}, {ea, -ec}, {ea, ec}, {-ea, -ec}, {ea, ec}, {-ea, ec}}};
    float* out = gather(BatchKind::Vectors, box_, 0, corners.size(), item.state.colour);

    for (const std::array<float, 2>& c : corners)
    {
        *out++ = mx + c[0] * dx - c[1] * dy;
        *out++ = my + c[0] * dy + c[1] * dx;
        *out++ = c[0];
        *out++ = c[1];
        *out++ = along;
        *out++ = across;
        out = tint(out, item, 0.0f);
    }
}

void ModernOverlay::drawPolygon(const scene::OverlayItem& item)
{
    // A box (a rectangle, the frame's black): the box of the corners' columns (both included) and rows (the last
    // not), in the colour (a pattern's fill drawn solid). Any other polygon as the original fills it.
    if (item.cornerCount < 3 || !clipped(item))
    {
        return;
    }

    const std::span<const scene::OverlayCorner> corners(item.corners.data(), item.cornerCount);

    if (!overlayBox(corners))
    {
        drawTrapezoids(item);
        return;
    }

    float x1 = item.corners[0].x;
    float x2 = x1;
    float y1 = item.corners[0].y;
    float y2 = y1;

    for (size_t i = 1; i < item.cornerCount; ++i)
    {
        const float x = item.corners[i].x;
        const float y = item.corners[i].y;

        x1 = x < x1 ? x : x1;
        x2 = x > x2 ? x : x2;
        y1 = y < y1 ? y : y1;
        y2 = y > y2 ? y : y2;
    }

    const scene::OverlayPart part = item.state.part;
    const float cx = static_cast<float>(item.state.centreX);
    const float cy = static_cast<float>(item.state.centreY);
    const float left = mapping_.partX(part, cx + x1);
    const float right = mapping_.partX(part, cx + x2 + 1.0f);
    const float top = mapping_.y(cy + y1);
    const float bottom = mapping_.y(cy + y2);

    if (!(right > left) || !(bottom > top))
    {
        return;
    }

    const float hx = (right - left) * 0.5f;
    const float hy = (bottom - top) * 0.5f;
    const float mx = (left + right) * 0.5f;
    const float my = (top + bottom) * 0.5f;
    const std::array<std::array<float, 2>, 6> corners6 = {
        {{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}}};
    float* out = gather(BatchKind::Vectors, box_, 0, corners6.size(), item.state.colour);

    for (const std::array<float, 2>& c : corners6)
    {
        const float ax = c[0] * (hx + 1.0f);
        const float ay = c[1] * (hy + 1.0f);

        *out++ = mx + ax;
        *out++ = my + ay;
        *out++ = ax;
        *out++ = ay;
        *out++ = hx;
        *out++ = hy;
        out = tint(out, item, 0.0f);
    }
}

void ModernOverlay::drawTrapezoids(const scene::OverlayItem& item)
{
    // The original's spans as trapezoids (OverlayLayout.h): each smoothed across its left and right sides by the
    // vectors' coverage (a fragment's distances to the two sides, the box filter's across them), with a pixel more
    // beyond each side; its top and bottom between the rows are hard, so the trapezoids of one polygon join without
    // a seam.
    std::array<OverlayTrapezoid, kMaxOverlayTrapezoids> trapezoids{};
    const size_t count =
        overlayTrapezoids(std::span<const scene::OverlayCorner>(item.corners.data(), item.cornerCount), trapezoids);
    const scene::OverlayPart part = item.state.part;
    const float cx = static_cast<float>(item.state.centreX);
    const float cy = static_cast<float>(item.state.centreY);

    // Along the rows the coverage is whole: a half size no fragment reaches.
    constexpr float kWhole = 1000.0f;
    constexpr float kMostBeyond = 64.0f;

    for (size_t i = 0; i < count; ++i)
    {
        const OverlayTrapezoid& t = trapezoids[i];
        const float top = mapping_.y(cy + t.top);
        const float bottom = mapping_.y(cy + t.bottom);
        const float lt = mapping_.partX(part, cx + t.leftTop);
        const float lb = mapping_.partX(part, cx + t.leftBottom);
        const float rt = mapping_.partX(part, cx + t.rightTop);
        const float rb = mapping_.partX(part, cx + t.rightBottom);
        const float height = bottom - top;

        if (!(height > 0.0f))
        {
            continue;
        }

        // The sides' normals into the trapezoid (unit), and how far across a pixel beyond each side lies.
        const float leftLength = squareRootOf(height * height + (lb - lt) * (lb - lt));
        const float rightLength = squareRootOf(height * height + (rb - rt) * (rb - rt));
        const float lnx = height / leftLength;
        const float lny = -(lb - lt) / leftLength;
        const float rnx = -height / rightLength;
        const float rny = (rb - rt) / rightLength;
        const float leftBeyond = 1.0f / lnx < kMostBeyond ? 1.0f / lnx : kMostBeyond;
        const float rightBeyond = -1.0f / rnx < kMostBeyond ? -1.0f / rnx : kMostBeyond;
        const std::array<std::array<float, 2>, 6> places = {{{lt - leftBeyond, top},
                                                             {rt + rightBeyond, top},
                                                             {rb + rightBeyond, bottom},
                                                             {lt - leftBeyond, top},
                                                             {rb + rightBeyond, bottom},
                                                             {lb - leftBeyond, bottom}}};
        float* out = gather(BatchKind::Vectors, box_, 0, places.size(), item.state.colour);

        for (const std::array<float, 2>& p : places)
        {
            const float toLeft = lnx * (p[0] - lt) + lny * (p[1] - top);
            const float toRight = rnx * (p[0] - rt) + rny * (p[1] - top);

            *out++ = p[0];
            *out++ = p[1];
            *out++ = (toLeft - toRight) * 0.5f;
            *out++ = 0.0f;
            *out++ = (toLeft + toRight) * 0.5f;
            *out++ = kWhole;
            out = tint(out, item, 0.0f);
        }
    }
}

void ModernOverlay::quad(const scene::OverlayItem& item, float left, float top, float right, float bottom,
                         const Cell& c)
{
    const float side = static_cast<float>(atlasSide_);
    const float u1 = static_cast<float>(c.x) / side;
    const float v1 = static_cast<float>(c.y) / side;
    const float u2 = static_cast<float>(c.x + (c.width + 2) * c.oversample) / side;
    const float v2 = static_cast<float>(c.y + (c.height + 2) * c.oversample) / side;
    const std::array<std::array<float, 4>, 6> corners = {{{left, top, u1, v1},
                                                          {right, top, u2, v1},
                                                          {right, bottom, u2, v2},
                                                          {left, top, u1, v1},
                                                          {right, bottom, u2, v2},
                                                          {left, bottom, u1, v2}}};

    // A quarter of a pixel of the target in the atlas' texels, by the cell's own.
    const float spread =
        settings_.atlasMipmaps ? 0.0f : 0.25f * static_cast<float>(c.oversample) / (mapping_.scale * side);
    float* out = gather(BatchKind::Glyphs, box_, atlas_, corners.size(), item.state.colour);

    for (const std::array<float, 4>& corner : corners)
    {
        for (const float v : corner)
        {
            *out++ = v;
        }

        out = tint(out, item, spread);
    }
}

void ModernOverlay::drawText(const scene::OverlayItem& item, float shiftX, float shiftY)
{
    const std::span<const uint8_t> font = item.state.fontBytes;
    int32_t width = 0;
    int32_t height = 0;

    fontSize(font, width, height);

    if (width <= 0 || height <= 0 || !clipped(item))
    {
        return;
    }

    const scene::OverlayPart part = item.state.part;
    const float x = static_cast<float>(item.state.centreX) + item.fx1 + shiftX;
    const float y = static_cast<float>(item.state.centreY) + item.fy1 + shiftY;
    const size_t count = textCount(item);

    for (size_t i = 0; i < count; ++i)
    {
        const Cell* c = cell(font.data(), static_cast<uint8_t>(item.text[i]), font);

        if (c == nullptr || !c->traced)
        {
            continue;
        }

        const float gx = x + static_cast<float>(i) * static_cast<float>(width);

        quad(item, mapping_.partX(part, gx - 1.0f), mapping_.y(y - 1.0f),
             mapping_.partX(part, gx + static_cast<float>(c->width) + 1.0f),
             mapping_.y(y + static_cast<float>(c->height) + 1.0f), *c);
    }
}

void ModernOverlay::drawSymbol(const scene::OverlayItem& item, float shiftX, float shiftY)
{
    if (item.symbol.empty() || !clipped(item))
    {
        return;
    }

    const Cell* c = cell(item.symbol.data(), kSymbolCode, item.symbol);

    if (c == nullptr || (!c->traced && c->strokeCount == 0))
    {
        return;
    }

    const scene::OverlayPart part = item.state.part;
    const float gx = static_cast<float>(item.state.centreX) + item.fx1 + shiftX - static_cast<float>(c->hotX);
    const float gy = static_cast<float>(item.state.centreY) + item.fy1 + shiftY - static_cast<float>(c->hotY);

    for (size_t i = 0; i < c->strokeCount; ++i)
    {
        const scene::GlyphTracer::Edge& stroke = strokes_[c->firstStroke + i];

        line(item, gx + 0.5f + stroke.a.x, gy + 0.5f + stroke.a.y, gx + 0.5f + stroke.b.x, gy + 0.5f + stroke.b.y,
             1.0f);
    }

    report_.strokes += c->strokeCount;

    if (!c->traced)
    {
        return;
    }

    quad(item, mapping_.partX(part, gx - 1.0f), mapping_.y(gy - 1.0f),
         mapping_.partX(part, gx + static_cast<float>(c->width) + 1.0f),
         mapping_.y(gy + static_cast<float>(c->height) + 1.0f), *c);
}

// ---- the lamps ----

// The lamp's cell: the source is the front picture's bytes, the code its box's corner (from the cockpit's offset).
const ModernOverlay::Cell* ModernOverlay::lampCell(const scene::OverlayItem& item)
{
    if (front_.empty() || item.cornerCount != 4)
    {
        return nullptr;
    }

    const uint32_t left = static_cast<uint16_t>(item.corners[0].x) & 0x7FFFu;
    const uint32_t top = static_cast<uint16_t>(item.corners[0].y);

    return cell(front_.data(), kLampCode | left << 16 | top, front_, &item);
}

// A lamp's shape: its box's pixels (the columns both included, the last row not, as a rectangle is filled) of its
// unlit colour in the front picture. The unlit colours stay in every light, so a shape traced once stays.
bool ModernOverlay::lampGlyph(const scene::OverlayItem& item)
{
    if (!frontExpanded_)
    {
        const size_t size = front_.size() < kMaxPictureBytes ? front_.size() : kMaxPictureBytes;

        for (size_t i = 0; i < size; ++i)
        {
            pictureBytes_[i] = front_[i];
        }

        data::Picture picture;

        if (picture.open(std::span<uint8_t>(pictureBytes_, size)) != data::PictureError::None)
        {
            return false;
        }

        const size_t pixels = static_cast<size_t>(picture.width()) * picture.height();

        if (pixels == 0 || pixels > kMaxPicturePixels ||
            !picture.expand(std::span<uint8_t>(pictureIndices_, pixels), std::span<uint8_t>(pictureDrawn_, pixels)))
        {
            return false;
        }

        const bool hot = picture.form() != data::PictureForm::Plain;

        frontWidth_ = picture.width();
        frontHeight_ = picture.height();
        frontHotX_ = hot ? picture.hotX() : 0;
        frontHotY_ = hot ? picture.hotY() : 0;
        frontExpanded_ = true;
    }

    const std::span<const uint8_t> indices(pictureIndices_, kMaxPicturePixels);
    const std::span<const uint8_t> drawn(pictureDrawn_, kMaxPicturePixels);

    return scene::colourGlyph(indices, drawn, frontWidth_, frontHeight_, item.corners[0].x + frontHotX_,
                              item.corners[0].y + frontHotY_, item.corners[2].x + 1 + frontHotX_,
                              item.corners[2].y + frontHotY_, item.state.colour2, *glyph_);
}

void ModernOverlay::drawLamp(const scene::OverlayItem& item)
{
    const Cell* c = lampCell(item);

    if (c == nullptr || !c->traced || !clipped(item))
    {
        return;
    }

    const float gx = static_cast<float>(item.state.centreX + item.corners[0].x);
    const float gy = static_cast<float>(item.state.centreY + item.corners[0].y);

    quad(item, mapping_.x(gx - 1.0f), mapping_.y(gy - 1.0f), mapping_.x(gx + static_cast<float>(c->width) + 1.0f),
         mapping_.y(gy + static_cast<float>(c->height) + 1.0f), *c);
}

// The instruments for a window that shows the cockpit's sides: chosen by the widened clip and drawn again from what the
// list's read and kept, the slip balls where the pictures so far left them.
void ModernOverlay::makeSideInstruments(const scene::CockpitRecord& record, const scene::OverlayData& data)
{
    side_->begin(record.instrumentsState);

    // The list's begin puts the centre at the corner: the pan's again.
    side_->setCentre(record.instrumentsState.centreX, record.instrumentsState.centreY);

    if (!record.trig)
    {
        return;
    }

    const int32_t extra = ceilingOf(mapping_.left / mapping_.scale);

    side_->setClip(scene::widenedClip(record.instrumentsState.clip, extra));

    scene::InstrumentState kept = record.instruments;

    scene::chooseInstruments(side_->state(), record.padlock, kept);

    // The mirrors too in the widened clip (the list's own instruments are not drawn with the sides): those in the
    // cockpit's sides shown as well.
    scene::showMirrorsIn(side_->state(), kept);
    scene::drawInstruments(*side_, data, record.attitudeTape, record.inputs, record.lookAway, *record.trig,
                           scene::SlipBalls::Stay, kept);
    sideScreen_ = kept.screen.camera;
}

// ---- the pictures ----

bool ModernOverlay::makeKept(Kept& kept, const scene::OverlayItem& item)
{
    kept.width = kept.height = 0;

    if (kept.indices == 0 || kept.indexBytes != item.picture.data() || kept.indexSize != item.picture.size() ||
        kept.indexLight != lightNow_)
    {
        // Its indices from its bytes (a copy: the picture's opening wants them writable).
        kept.indexBytes = nullptr;
        frontExpanded_ = false;

        const size_t size = item.picture.size() < kMaxPictureBytes ? item.picture.size() : kMaxPictureBytes;

        for (size_t i = 0; i < size; ++i)
        {
            pictureBytes_[i] = item.picture[i];
        }

        data::Picture picture;

        if (picture.open(std::span<uint8_t>(pictureBytes_, size)) != data::PictureError::None)
        {
            return false;
        }

        const int32_t pw = picture.width();
        const int32_t ph = picture.height();
        const size_t pixels = static_cast<size_t>(pw) * static_cast<size_t>(ph);

        if (pixels == 0 || pixels > kMaxPicturePixels ||
            !picture.expand(std::span<uint8_t>(pictureIndices_, pixels), std::span<uint8_t>(pictureDrawn_, pixels)))
        {
            return false;
        }

        upload(kept, pictureIndices_, pictureDrawn_, pw, ph);

        const bool hot = picture.form() != data::PictureForm::Plain;

        kept.pictureWidth = pw;
        kept.pictureHeight = ph;
        kept.hotX = hot ? picture.hotX() : 0;
        kept.hotY = hot ? picture.hotY() : 0;
        kept.indexBytes = item.picture.data();
        kept.indexSize = item.picture.size();
        kept.indexLight = lightNow_;
    }

    const float px = static_cast<float>(item.state.centreX) + item.fx1 - static_cast<float>(kept.hotX);
    const float py = static_cast<float>(item.state.centreY) + item.fy1 - static_cast<float>(kept.hotY);

    return render(kept, px, py, item.state.clip);
}

bool ModernOverlay::sameColours(const Kept& kept) const
{
    bool same = true;

    for (size_t i = 0; same && i < palette_.size(); ++i)
    {
        same = !kept.has[i] || (kept.palette[i].r == palette_[i].r && kept.palette[i].g == palette_[i].g &&
                                kept.palette[i].b == palette_[i].b);
    }

    return same;
}

void ModernOverlay::upload(Kept& kept, const uint8_t* indices, const uint8_t* drawn, int32_t pw, int32_t ph)
{
    const Functions& f = *gl_;
    const size_t pixels = static_cast<size_t>(pw) * static_cast<size_t>(ph);

    kept.has.fill(false);

    for (size_t i = 0; i < pixels; ++i)
    {
        kept.has[indices[i]] = true;
        pictureRgba_[i * 4] = indices[i];
        pictureRgba_[i * 4 + 1] = 0;
        pictureRgba_[i * 4 + 2] = 0;
        pictureRgba_[i * 4 + 3] = drawn[i] != 0 ? 255 : 0;
    }

    uploaded_ = drawn;

    if (kept.indices == 0)
    {
        f.genTextures(1, &kept.indices);
    }

    f.activeTexture(kTexture0);
    f.bindTexture(kTexture2d, kept.indices);
    f.pixelStorei(kUnpackAlignment, 4);
    f.texImage2D(kTexture2d, 0, static_cast<GLint>(kRgba), pw, ph, 0, kRgba, kUnsignedByte, pictureRgba_);
    setSampling(f, Filter::Nearest, Wrap::ClampToEdge);
}

// The picture by one of its programs into the target bound: `corners` (the target's pixel and the picture's, from the
// top left) from `texture`, with `second` (the palette, or the picture's edges).
void ModernOverlay::drawInto(const PictureProgram& program, const Kept& kept, GLuint texture, GLuint second,
                             float targetWidth, float targetHeight, const std::array<float, 16>& corners)
{
    const Functions& f = *gl_;

    f.useProgram(program.program);
    f.uniform2f(program.targetSize, targetWidth, targetHeight);
    f.uniform2f(program.pictureSize, static_cast<GLfloat>(kept.pictureWidth), static_cast<GLfloat>(kept.pictureHeight));

    if (program.scale >= 0)
    {
        f.uniform2f(program.scale, mapping_.scale, mapping_.scale);
    }

    if (program.held >= 0)
    {
        f.uniform2f(program.held, static_cast<GLfloat>(coloured_.width), static_cast<GLfloat>(coloured_.height));
    }

    if (program.edgesHeld >= 0)
    {
        f.uniform2f(program.edgesHeld, static_cast<GLfloat>(edgesHeld_.width), static_cast<GLfloat>(edgesHeld_.height));
    }

    f.activeTexture(kTexture0 + 1);
    f.bindTexture(kTexture2d, second);
    f.activeTexture(kTexture0);
    f.bindTexture(kTexture2d, texture);
    f.bindBuffer(kArrayBuffer, buffer_);
    streamData(f, kArrayBuffer, static_cast<GLsizeiptr>(sizeof corners), corners.data());
    f.enableVertexAttribArray(0);
    f.enableVertexAttribArray(1);
    f.vertexAttribPointer(0, 2, kFloat, kFalse, 4 * sizeof(float), nullptr);
    f.vertexAttribPointer(1, 2, kFloat, kFalse, 4 * sizeof(float), offsetPointer(2 * sizeof(float)));
    f.drawArrays(kTriangleStrip, 0, 4);
    f.disableVertexAttribArray(0);
    f.disableVertexAttribArray(1);
}

// The picture's pixels and a texel around them, for a draw at the picture's own size.
std::array<float, 16> ModernOverlay::wholePicture(const Kept& kept)
{
    const float w = static_cast<float>(kept.pictureWidth);
    const float h = static_cast<float>(kept.pictureHeight);

    return {0.0f, 0.0f,     -1.0f, -1.0f,    w + 2.0f, 0.0f,     w + 1.0f, -1.0f,
            0.0f, h + 2.0f, -1.0f, h + 1.0f, w + 2.0f, h + 2.0f, w + 1.0f, h + 1.0f};
}

// Room for so many texels in one target kept for all the pictures: grown when one has no room.
bool ModernOverlay::makeRoom(Target& target, int32_t width, int32_t height)
{
    if (target.width >= width && target.height >= height)
    {
        return true;
    }

    return makeTarget(*gl_, target, target.width < width ? width : target.width,
                      target.height < height ? height : target.height, 0, false, false);
}

// The picture in its colours into coloured_, a texel of nothing around it.
bool ModernOverlay::colourPicture(const Kept& kept, Filter filter)
{
    const Functions& f = *gl_;
    const int32_t w = kept.pictureWidth + 2;
    const int32_t h = kept.pictureHeight + 2;

    if (!makeRoom(coloured_, w, h))
    {
        return false;
    }

    f.bindTexture(kTexture2d, coloured_.texture);
    setSampling(f, filter, Wrap::ClampToEdge);
    f.bindFramebuffer(kFramebuffer, coloured_.framebuffer);
    f.viewport(0, 0, w, h);
    f.clear(kColorBufferBit);
    drawInto(plain_, kept, kept.indices, paletteTexture_, static_cast<float>(w), static_cast<float>(h),
             wholePicture(kept));

    return true;
}

// The edges at each pixel's four sides (kEdgesFragment) from coloured_ into edgesHeld_, a quarter a side: above, below,
// and over them the left and the right one.
bool ModernOverlay::findEdges(const Kept& kept)
{
    const Functions& f = *gl_;
    const int32_t w = kept.pictureWidth + 2;
    const int32_t h = kept.pictureHeight + 2;

    if (!makeRoom(edgesHeld_, 2 * w, 2 * h))
    {
        return false;
    }

    f.bindTexture(kTexture2d, edgesHeld_.texture);
    setSampling(f, Filter::Nearest, Wrap::ClampToEdge);
    f.bindFramebuffer(kFramebuffer, edgesHeld_.framebuffer);
    f.clear(kColorBufferBit);

    const std::array<float, 16> corners = wholePicture(kept);

    f.useProgram(edges_.program);

    for (int32_t side = 0; side < 4; ++side)
    {
        const float over = side % 2 == 0 ? -1.0f : 1.0f;
        const bool across = side >= 2; // the left or the right neighbour, the edge upright

        f.uniform2f(edges_.along, across ? 0.0f : 1.0f, across ? 1.0f : 0.0f);
        f.uniform2f(edges_.over, across ? over : 0.0f, across ? 0.0f : over);
        f.viewport(side % 2 * w, side / 2 * h, w, h);
        drawInto(edges_, kept, coloured_.texture, paletteTexture_, static_cast<float>(w), static_cast<float>(h),
                 corners);
    }

    return true;
}

bool ModernOverlay::render(Kept& kept, float px, float py, const scene::OverlayClip& clip)
{
    const Functions& f = *gl_;

    send(); // one gathered may show what its target held
    kept.width = kept.height = 0;

    const int32_t w = kept.pictureWidth;
    const int32_t h = kept.pictureHeight;

    // Its region of the target: the picture's pixels within the clip.
    int32_t left = floorOf(mapping_.x(px));
    int32_t right = ceilingOf(mapping_.x(px + static_cast<float>(w)));
    int32_t top = floorOf(mapping_.y(py));
    int32_t bottom = ceilingOf(mapping_.y(py + static_cast<float>(h)));
    const int32_t clipLeft = roundedOf(mapping_.x(static_cast<float>(clip.x1)));
    const int32_t clipRight = roundedOf(mapping_.x(static_cast<float>(clip.x2) + 1.0f));
    const int32_t clipTop = roundedOf(mapping_.y(static_cast<float>(clip.y1)));
    const int32_t clipBottom = roundedOf(mapping_.y(static_cast<float>(clip.y2) + 1.0f));

    left = left < clipLeft ? clipLeft : left;
    right = right > clipRight ? clipRight : right;
    top = top < clipTop ? clipTop : top;
    bottom = bottom > clipBottom ? clipBottom : bottom;
    left = left < 0 ? 0 : left;
    top = top < 0 ? 0 : top;
    right = right > mapping_.width ? mapping_.width : right;
    bottom = bottom > mapping_.height ? mapping_.height : bottom;

    if (right <= left || bottom <= top)
    {
        uploaded_ = nullptr;
        kept.tileCorners = kept.coverCorners = 0;

        return true; // nothing of it shows
    }

    const bool moved =
        kept.left != left || kept.top != top || kept.target.width != right - left || kept.target.height != bottom - top;
    const int32_t rw = right - left;
    const int32_t rh = bottom - top;

    if (kept.target.texture == 0 || kept.target.width != rw || kept.target.height != rh)
    {
        if (!makeTarget(f, kept.target, rw, rh, 0, false, false))
        {
            restoreTarget();
            return false;
        }
    }

    kept.left = left;
    kept.top = top;
    kept.width = rw;
    kept.height = rh;

    // Drawn into it: each target pixel's place in the picture's pixels.
    f.bindFramebuffer(kFramebuffer, kept.target.framebuffer);
    f.viewport(0, 0, rw, rh);
    f.disable(kScissorTest);
    f.disable(kBlend);
    f.clearColor(0.0f, 0.0f, 0.0f, 0.0f);
    f.clear(kColorBufferBit);

    const float s = mapping_.scale;
    const float originX = mapping_.x(px);
    const float originY = mapping_.y(py);
    const float placeLeft = (static_cast<float>(left) - originX) / s;
    const float placeTop = (static_cast<float>(top) - originY) / s;
    const float placeRight = (static_cast<float>(right) - originX) / s;
    const float placeBottom = (static_cast<float>(bottom) - originY) / s;
    const float fw = static_cast<float>(rw);
    const float fh = static_cast<float>(rh);
    const std::array<float, 16> quadVertices = {0.0f, 0.0f, placeLeft, placeTop,    fw, 0.0f, placeRight, placeTop,
                                                0.0f, fh,   placeLeft, placeBottom, fw, fh,   placeRight, placeBottom};

    // (Two by two pixels hold what a fragment covers down to half of the size; smaller, the nearest again.)
    const bool smooth = kept.scaling == PictureScaling::Smooth;
    const PictureProgram& program = smooth && s > 1.001f && smooth_.program != 0                 ? smooth_
                                    : smooth && s < 0.999f && s >= 0.5f && reduced_.program != 0 ? reduced_
                                                                                                 : plain_;
    const bool enlarged = &program == &smooth_;
    const bool inColours = enlarged || (&program == &reduced_ && settings_.reducedInTwo);

    if (inColours) // first in its colours at its own size
    {
        if (!colourPicture(kept, enlarged ? Filter::Nearest : Filter::Linear) || (enlarged && !findEdges(kept)))
        {
            restoreTarget();
            return false;
        }

        f.bindFramebuffer(kFramebuffer, kept.target.framebuffer);
        f.viewport(0, 0, rw, rh);
    }

    drawInto(program, kept, inColours ? coloured_.texture : kept.indices,
             enlarged ? edgesHeld_.texture : paletteTexture_, fw, fh, quadVertices);
    resolveTarget(f, kept.target);
    restoreTarget();
    makeTiles(kept, {placeLeft, placeTop, 1.0f / s}, moved);
    ++report_.picturesMade;

    return true;
}

// The tiles of a large picture: they stay while it is made again in other colours at the same place.
void ModernOverlay::makeTiles(Kept& kept, const PicturePlace& place, bool moved)
{
    const uint8_t* const drawn = uploaded_;

    uploaded_ = nullptr;
    moved = moved || kept.tilePlace.left != place.left || kept.tilePlace.top != place.top ||
            kept.tilePlace.step != place.step;

    if (drawn == nullptr && !moved)
    {
        return;
    }

    kept.tilePlace = place;
    kept.tileCorners = kept.coverCorners = 0;

    if (drawn == nullptr || 4 * int64_t{kept.width} * kept.height < int64_t{mapping_.width} * mapping_.height)
    {
        return;
    }

    const size_t pixels = static_cast<size_t>(kept.pictureWidth) * static_cast<size_t>(kept.pictureHeight);
    const size_t count = pictureTiles(std::span<const uint8_t>(drawn, pixels), kept.pictureWidth, kept.pictureHeight,
                                      place, kept.width, kept.height, tiles_);

    if (count == 0)
    {
        return;
    }

    float* out = vertices_.data();

    // Two triangles a tile: its corners by the sides they lie on.
    constexpr std::array<std::array<bool, 2>, 6> kSides{
        {{false, false}, {true, false}, {true, true}, {false, false}, {true, true}, {false, true}}};
    const float width = static_cast<float>(kept.width);
    const float height = static_cast<float>(kept.height);

    for (size_t i = 0; i < count; ++i)
    {
        for (const std::array<bool, 2>& at : kSides)
        {
            const float x = static_cast<float>(at[0] ? tiles_[i].right : tiles_[i].left);
            const float y = static_cast<float>(at[1] ? tiles_[i].bottom : tiles_[i].top);

            *out++ = static_cast<float>(kept.left) + x;
            *out++ = static_cast<float>(kept.top) + y;
            *out++ = x / width;
            *out++ = 1.0f - y / height;
        }

        kept.tileCorners += 6;
    }

    for (size_t i = 0; i < count; ++i)
    {
        for (const std::array<bool, 2>& at : kSides)
        {
            if (tiles_[i].opaque)
            {
                *out++ = static_cast<float>(kept.left + (at[0] ? tiles_[i].right : tiles_[i].left));
                *out++ = static_cast<float>(mapping_.height - kept.top - (at[1] ? tiles_[i].bottom : tiles_[i].top));
                ++kept.coverCorners;
            }
        }
    }

    kept.tiles.write(*gl_, kArrayBuffer, static_cast<GLsizeiptr>((out - vertices_.data()) * sizeof(float)),
                     vertices_.data(), StreamBuffer::Data::Passes);
}

void ModernOverlay::covering(const Kept& kept)
{
    if (kept.coverCorners != 0 && coverCount_ < covers_.size())
    {
        covers_[coverCount_++] = &kept;
        ++report_.covering;
    }
}

void ModernOverlay::cover()
{
    const Functions& f = *gl_;

    f.colorMask(kFalse, kFalse, kFalse, kFalse);
    f.disable(kBlend);
    f.enable(kDepthTest);
    f.depthFunc(kAlways);
    f.depthMask(kTrue);
    depthRange(f, 0.0f, 0.0f);
    f.useProgram(atlasProgram_);
    f.uniform2f(atlasSize_, static_cast<GLfloat>(mapping_.width), static_cast<GLfloat>(mapping_.height));
    f.enableVertexAttribArray(0);

    for (size_t i = 0; i < coverCount_; ++i)
    {
        const Kept& kept = *covers_[i];

        kept.tiles.bind(f, kArrayBuffer);
        f.vertexAttribPointer(0, 2, kFloat, kFalse, 2 * sizeof(float),
                              kept.tiles.at(size_t{kept.tileCorners} * 4 * sizeof(float)));
        f.drawArrays(kTriangles, 0, static_cast<GLsizei>(kept.coverCorners));
    }

    f.disableVertexAttribArray(0);
    depthRange(f, 0.0f, 1.0f);
    f.colorMask(kTrue, kTrue, kTrue, kTrue);
}

// The item's picture at the target's scale, made now unless it is kept; null when it cannot be.
ModernOverlay::Kept* ModernOverlay::keptOf(const scene::OverlayItem& item)
{
    if (item.picture.empty())
    {
        return nullptr;
    }

    // A kept picture of the same inputs, else the oldest made again.
    Kept* found = nullptr;

    for (Kept& kept : kept_)
    {
        if (kept.used && kept.bytes == item.picture.data() && kept.size == item.picture.size() &&
            kept.light == lightNow_ && kept.x == static_cast<float>(item.state.centreX) + item.fx1 &&
            kept.y == static_cast<float>(item.state.centreY) + item.fy1 && kept.clip.x1 == item.state.clip.x1 &&
            kept.clip.y1 == item.state.clip.y1 && kept.clip.x2 == item.state.clip.x2 &&
            kept.clip.y2 == item.state.clip.y2 && kept.targetWidth == mapping_.width &&
            kept.targetHeight == mapping_.height && kept.scaling == scaling_ && sameColours(kept))
        {
            found = &kept;
            break;
        }
    }

    if (found == nullptr)
    {
        // The same picture moved (the attitude ball's tape) takes its own place again, its indices kept; else a free
        // one, else the oldest.
        for (Kept& kept : kept_)
        {
            if (kept.used && kept.lastFrame != frame_ && kept.bytes == item.picture.data() &&
                kept.size == item.picture.size())
            {
                found = &kept;
                break;
            }

            if (found == nullptr || (found->used && (!kept.used || kept.lastFrame < found->lastFrame)))
            {
                found = &kept;
            }
        }

        if (found->targetWidth != mapping_.width || found->targetHeight != mapping_.height)
        {
            found->indexBytes = nullptr; // its tiles are found from its pixels
        }

        found->used = true;
        found->bytes = item.picture.data();
        found->size = item.picture.size();
        found->light = lightNow_;
        found->x = static_cast<float>(item.state.centreX) + item.fx1;
        found->y = static_cast<float>(item.state.centreY) + item.fy1;
        found->clip = item.state.clip;
        found->targetWidth = mapping_.width;
        found->targetHeight = mapping_.height;
        found->scaling = scaling_;
        found->palette = palette_;

        if (!makeKept(*found, item))
        {
            found->used = false;
            return nullptr;
        }
    }

    found->lastFrame = frame_;

    return found;
}

void ModernOverlay::drawPicture(const scene::OverlayItem& item)
{
    if (const Kept* const kept = keptOf(item); kept != nullptr)
    {
        drawKept(*kept);
    }
}

void ModernOverlay::drawBackground()
{
    constexpr int32_t kWidth = static_cast<int32_t>(kOverlayWidth);
    constexpr int32_t kHeight = static_cast<int32_t>(kOverlayHeight);
    constexpr size_t kPixels = static_cast<size_t>(kWidth) * kHeight;

    if (background_.size() < kPixels)
    {
        return;
    }

    Kept& kept = backdrop_;

    if (!kept.used || backdropVersion_ != backgroundVersion_ || kept.targetWidth != mapping_.width ||
        kept.targetHeight != mapping_.height || kept.scaling != scaling_ || !sameColours(kept))
    {
        // Its indices from the picture, every pixel drawn (pictureIndices_ no longer the front picture's).
        frontExpanded_ = false;

        for (size_t i = 0; i < kPixels; ++i)
        {
            pictureIndices_[i] = background_[i];
            pictureDrawn_[i] = 1;
        }

        upload(kept, pictureIndices_, pictureDrawn_, kWidth, kHeight);
        kept.used = true;
        kept.pictureWidth = kWidth;
        kept.pictureHeight = kHeight;
        kept.hotX = 0;
        kept.hotY = 0;
        kept.targetWidth = mapping_.width;
        kept.targetHeight = mapping_.height;
        kept.scaling = scaling_;
        kept.palette = palette_;
        backdropVersion_ = backgroundVersion_;

        const scene::OverlayClip whole{0, 0, static_cast<int16_t>(kWidth - 1), static_cast<int16_t>(kHeight - 1)};

        if (!render(kept, 0.0f, 0.0f, whole))
        {
            kept.used = false;
            return;
        }
    }

    drawKept(kept);
}

void ModernOverlay::drawKept(const Kept& kept)
{
    if (kept.width == 0)
    {
        return;
    }

    ++report_.pictures;

    if (kept.tileCorners == 0)
    {
        const TargetBox box{kept.left, kept.top, kept.width, kept.height};

        show(kept.target.texture, box, box);

        return;
    }

    gather(BatchKind::Picture, {}, kept.target.texture, 0, kSeveralColours);

    Batch& batch = batches_[batchCount_ - 1];

    batch.tiled = &kept;
    batch.first = 0;
    batch.count = kept.tileCorners;
}

void ModernOverlay::show(GLuint texture, const TargetBox& box, const TargetBox& seen)
{
    if (box.empty() || seen.empty())
    {
        return;
    }

    const float left = static_cast<float>(seen.left);
    const float top = static_cast<float>(seen.top);
    const float right = left + static_cast<float>(seen.width);
    const float bottom = top + static_cast<float>(seen.height);

    // Its texture's rows from the bottom: the region's top is its last row.
    const float width = static_cast<float>(box.width);
    const float height = static_cast<float>(box.height);
    const float s1 = static_cast<float>(seen.left - box.left) / width;
    const float s2 = static_cast<float>(seen.left + seen.width - box.left) / width;
    const float t1 = static_cast<float>(box.top + box.height - seen.top) / height;
    const float t2 = static_cast<float>(box.top + box.height - seen.top - seen.height) / height;
    const std::array<float, 16> corners = {left, top,    s1, t1, right, top,    s2, t1,
                                           left, bottom, s1, t2, right, bottom, s2, t2};
    float* out = gather(BatchKind::Picture, {}, texture, 4, kSeveralColours);

    for (const float number : corners)
    {
        *out++ = number;
    }
}

// The cockpit with its sides in a window wider than the frame (render-modern.md "The cockpit's sides"): the clip
// widened by the columns beside the frame, the five pictures that meet it composed into one picture (scene's
// CockpitSides) and that drawn as a cockpit's picture is; kept while its inputs stay. False at 4:3 (or narrower),
// without a cockpit, or when the composition fails: then the list's own pictures are drawn.
bool ModernOverlay::prepareSides(const scene::CockpitRecord& record)
{
    if (!record.drawn || mapping_.left < 1.0f)
    {
        return false;
    }

    const int32_t extra = ceilingOf(mapping_.left / mapping_.scale);
    const scene::OverlayClip clip = scene::widenedClip(record.state.clip, extra);
    std::array<const uint8_t*, scene::kCockpitPictureCount> bytes{};

    for (size_t i = 0; i < bytes.size(); ++i)
    {
        bytes[i] = record.pictures[i].data();
    }

    Kept& kept = sides_;
    const float x = static_cast<float>(record.state.centreX);
    const float y = static_cast<float>(record.state.centreY);

    // The composed picture stays while its pictures, their light, the pan, the clip and the target do; its drawing
    // while the scaling and the palette do too.
    const bool sameCanvas = sideCanvas_ && sideBytes_ == bytes && kept.light == lightNow_ && kept.x == x &&
                            kept.y == y && kept.clip.x1 == clip.x1 && kept.clip.y1 == clip.y1 &&
                            kept.clip.x2 == clip.x2 && kept.clip.y2 == clip.y2 && kept.targetWidth == mapping_.width &&
                            kept.targetHeight == mapping_.height;

    if (sameCanvas && kept.used && kept.scaling == scaling_ && sameColours(kept))
    {
        report_.sidePictures = sidePictures_;
        return true;
    }

    kept.used = false;

    if (!sameCanvas)
    {
        sideCanvas_ = false;
        frontExpanded_ = false;

        scene::CockpitScratch scratch;

        scratch.bytes = std::span<uint8_t>(pictureBytes_, kMaxPictureBytes);
        scratch.pixels = std::span<uint8_t>(pictureIndices_, kMaxPicturePixels);
        scratch.mask = std::span<uint8_t>(pictureDrawn_, kMaxPicturePixels);
        scratch.indices = std::span<uint8_t>(canvasIndices_, kMaxPicturePixels);
        scratch.drawn = std::span<uint8_t>(canvasDrawn_, kMaxPicturePixels);

        scene::CockpitCanvas canvas;

        if (!scene::composeCockpit(record, clip, scratch, canvas))
        {
            return false;
        }

        upload(kept, canvasIndices_, canvasDrawn_, canvas.width, canvas.height);
        kept.pictureWidth = canvas.width;
        kept.pictureHeight = canvas.height;
        kept.hotX = canvas.left; // the composed picture's top left in the frame
        kept.hotY = canvas.top;
        sideBytes_ = bytes;
        kept.light = lightNow_;
        kept.x = x;
        kept.y = y;
        kept.clip = clip;
        sidePictures_ = canvas.pictures;
        sideCanvas_ = true;
    }

    kept.scaling = scaling_;

    if (!render(kept, static_cast<float>(kept.hotX), static_cast<float>(kept.hotY), clip))
    {
        return false;
    }

    kept.used = true;
    kept.targetWidth = mapping_.width;
    kept.targetHeight = mapping_.height;
    kept.palette = palette_;
    report_.sidePictures = sidePictures_;

    return true;
}

// ---- the list ----

bool ModernOverlay::begin(const scene::OverlayList& list, const scene::OverlayData& data,
                          const data::FramePalette& palette, int32_t width, int32_t height)
{
    report_ = OverlayReport{};

    if (gl_ == nullptr || width <= 0 || height <= 0 || list.count() == 0)
    {
        return false;
    }

    const Functions& f = *gl_;

    ++frame_;
    mapping_ = overlayMapping(width, height);
    lightNow_ = list.cockpitLight;
    f.getIntegerv(kFramebufferBinding, &framebuffer_);

    if (!(palette == palette_) || frame_ == 1)
    {
        palette_ = palette;

        std::array<uint8_t, 256 * 4> rgba{};

        for (size_t i = 0; i < palette.size(); ++i)
        {
            rgba[i * 4] = palette[i].r;
            rgba[i * 4 + 1] = palette[i].g;
            rgba[i * 4 + 2] = palette[i].b;
            rgba[i * 4 + 3] = 255;
        }

        f.activeTexture(kTexture0 + 1);
        f.bindTexture(kTexture2d, paletteTexture_);
        f.pixelStorei(kUnpackAlignment, 4);
        f.texImage2D(kTexture2d, 0, static_cast<GLint>(kRgba), 256, 1, 0, kRgba, kUnsignedByte, rgba.data());
        f.activeTexture(kTexture0);
    }

    // The instruments for a window wider than 4:3; the lamps' picture (the bytes stay where they are from picture to
    // picture, but may be another light's: expanded again when a new lamp is wanted).
    const scene::CockpitRecord& cockpit = list.cockpit();

    front_ = cockpit.drawn ? cockpit.pictures[0] : std::span<const uint8_t>();
    frontExpanded_ = false;
    side_->begin(scene::OverlayState{});

    const bool wide = cockpit.drawn && mapping_.left >= 1.0f;

    if (wide)
    {
        makeSideInstruments(cockpit, data);
    }

    return true;
}

void ModernOverlay::prepareGlyphs(const scene::OverlayItem& item)
{
    if (item.kind == scene::OverlayKind::Text)
    {
        const size_t count = textCount(item);

        for (size_t i = 0; i < count; ++i)
        {
            cell(item.state.fontBytes.data(), static_cast<uint8_t>(item.text[i]), item.state.fontBytes);
        }
    }
    else if (item.kind == scene::OverlayKind::Symbol && !item.symbol.empty())
    {
        cell(item.symbol.data(), kSymbolCode, item.symbol);
    }
    else if (item.kind == scene::OverlayKind::Polygon && item.state.part == scene::OverlayPart::Lamp)
    {
        lampCell(item);
    }
}

void ModernOverlay::prepareItem(const scene::OverlayItem& item)
{
    if (item.kind == scene::OverlayKind::Picture)
    {
        if (const Kept* const kept = keptOf(item); kept != nullptr)
        {
            covering(*kept);
        }
    }
    else if (item.kind == scene::OverlayKind::Mirror && scene_ != nullptr)
    {
        scene_->prepareMirror(item);
    }
    else if (item.kind == scene::OverlayKind::Scene && scene_ != nullptr)
    {
        scene_->prepareScene(item, *screenCamera_);
    }
}

void ModernOverlay::prepare(const scene::OverlayList& list, const scene::OverlayData& data,
                            const data::FramePalette& palette, int32_t width, int32_t height, SceneDraw* scene)
{
    coverCount_ = 0;
    begun_ = begin(list, data, palette, width, height);

    if (!begun_)
    {
        return;
    }

    scene_ = scene;

    const Functions& f = *gl_;

    f.disable(kDepthTest);
    f.disable(kStencilTest);
    f.disable(kCullFace);
    f.depthMask(kFalse);

    for (size_t i = 0; i < list.count(); ++i)
    {
        prepareGlyphs(list.item(i));
    }

    for (size_t i = 0; i < side_->count(); ++i)
    {
        prepareGlyphs(side_->item(i));
    }

    const scene::CockpitRecord& cockpit = list.cockpit();
    const bool sides = prepareSides(cockpit);

    screenCamera_ = sides ? &sideScreen_ : &cockpit.instruments.screen.camera;

    if (sides)
    {
        covering(sides_);
    }

    for (size_t i = 0; i < list.count(); ++i)
    {
        if (!sides || !besides(cockpit, list.item(i), i))
        {
            prepareItem(list.item(i));
        }
    }

    for (size_t i = 0; sides && i < side_->count(); ++i)
    {
        prepareItem(side_->item(i));
    }

    restoreTarget();
    f.depthMask(kTrue);
}

void ModernOverlay::draw(const scene::OverlayList& list, const scene::OverlayData& data,
                         const data::FramePalette& palette, const scene::ViewRect& view,
                         const scene::HudAttitude& attitude, const HudShift& shift, bool anchored, int32_t width,
                         int32_t height, SceneDraw* scene)
{
    if (!begun_ && !begin(list, data, palette, width, height))
    {
        return;
    }

    begun_ = false;
    scene_ = scene;

    const Functions& f = *gl_;

    // The HUD's world-bound parts at this attitude.
    const scene::HudRecord& hud = list.hud();

    world_->begin(scene::OverlayState{});

    if (hud.drawn)
    {
        scene::drawHudWorld(*world_, data, hud, attitude);
    }

    report_.hudAnchored = anchored && hud.drawn;
    report_.shift = report_.hudAnchored ? shift : HudShift{};

    const float sx = report_.shift.x;
    const float sy = report_.shift.y;

    const scene::CockpitRecord& cockpit = list.cockpit();
    const bool wide = cockpit.drawn && mapping_.left >= 1.0f;

    // Every glyph the items draw in the atlas first, its mipmaps made once.
    const auto prepareAll = [&]
    {
        for (size_t i = 0; i < list.count(); ++i)
        {
            prepareGlyphs(list.item(i));
        }

        for (size_t i = 0; i < world_->count(); ++i)
        {
            prepareGlyphs(world_->item(i));
        }

        for (size_t i = 0; i < side_->count(); ++i)
        {
            prepareGlyphs(side_->item(i));
        }
    };

    const uint32_t startsBefore = atlasStarts_;

    prepareAll();

    if (atlasStarts_ != startsBefore)
    {
        // The atlas started again on the way and lost this picture's first glyphs: this picture's alone, from an empty
        // one (traced while drawing they would have no mipmaps yet).
        clearAtlas();
        prepareAll();
    }

    updateMipmaps();
    restoreTarget();
    f.disable(kDepthTest);
    f.disable(kCullFace);
    f.depthMask(kFalse);

    // The frame's part outside the view (the original's world is drawn only in it): black, under the overlay.
    {
        scene::OverlayItem black;

        black.kind = scene::OverlayKind::Polygon;
        black.state.colour = 0;
        black.cornerCount = 4;

        const auto box = [&](int32_t x1, int32_t y1, int32_t x2, int32_t y2)
        {
            if (x1 > x2 || y1 >= y2)
            {
                return;
            }

            const int16_t l = static_cast<int16_t>(x1);
            const int16_t t = static_cast<int16_t>(y1);
            const int16_t r = static_cast<int16_t>(x2);
            const int16_t b = static_cast<int16_t>(y2);

            black.corners = {scene::OverlayCorner{l, t}, scene::OverlayCorner{r, t}, scene::OverlayCorner{r, b},
                             scene::OverlayCorner{l, b}};
            drawPolygon(black);
        };

        const int32_t last = static_cast<int32_t>(kOverlayWidth) - 1;
        const int32_t rows = static_cast<int32_t>(kOverlayHeight);
        const int32_t top = view.top < 0 ? 0 : view.top;
        const int32_t bottom = view.bottom + 1 > rows ? rows : view.bottom + 1;

        box(0, 0, last, top);
        box(0, bottom, last, rows);
        box(0, top, view.left - 1, bottom);
        box(view.right + 1, top, last, bottom);
    }

    // The map's or the clock's kept picture under the list.
    drawBackground();
    restoreTarget();

    // The cockpit with its sides (a window wider than 4:3), drawn where the list's cockpit begins in place of the
    // list's own cockpit pictures; its instruments in place of the list's.
    const bool sides = wide && prepareSides(cockpit);

    report_.sides = sides;
    screenCamera_ = sides ? &sideScreen_ : &cockpit.instruments.screen.camera;
    restoreTarget();

    const auto drawSides = [&](size_t at)
    {
        if (sides && cockpit.start == at)
        {
            drawKept(sides_);
        }

        if (sides && cockpit.instrumentsStart == at)
        {
            for (size_t i = 0; i < side_->count(); ++i)
            {
                drawItem(side_->item(i), 0.0f, 0.0f);
            }
        }
    };

    // The world-bound parts that begin at an item, drawn before it.
    const auto worldParts = [&](size_t at, bool last)
    {
        if (!hud.drawn)
        {
            return;
        }

        for (size_t p = 0; p < scene::kOverlayParts; ++p)
        {
            const scene::OverlayPart part = static_cast<scene::OverlayPart>(p);

            if (!scene::worldBound(part) || !hud.parts[p] || (last ? hud.start[p] < at : hud.start[p] != at))
            {
                continue;
            }

            for (size_t i = 0; i < world_->count(); ++i)
            {
                if (world_->item(i).state.part == part)
                {
                    drawItem(world_->item(i), sx, sy);
                }
            }
        }
    };

    for (size_t i = 0; i < list.count(); ++i)
    {
        drawSides(i);
        worldParts(i, false);

        const scene::OverlayItem& item = list.item(i);

        if (hud.drawn && scene::worldBound(item.state.part))
        {
            continue;
        }

        if (sides && besides(cockpit, item, i))
        {
            continue;
        }

        // A picture the list gives twice (the original draws a chosen one as it is chosen and again) once.
        if (item.kind == scene::OverlayKind::Picture)
        {
            bool before = false;

            for (size_t k = 0; k < i && !before; ++k)
            {
                const scene::OverlayItem& other = list.item(k);

                before = other.kind == scene::OverlayKind::Picture && other.picture.data() == item.picture.data() &&
                         other.x1 == item.x1 && other.y1 == item.y1 && other.state.centreX == item.state.centreX &&
                         other.state.centreY == item.state.centreY && other.state.clip.x1 == item.state.clip.x1 &&
                         other.state.clip.y1 == item.state.clip.y1 && other.state.clip.x2 == item.state.clip.x2 &&
                         other.state.clip.y2 == item.state.clip.y2;
            }

            if (before)
            {
                continue;
            }
        }

        const bool moved = hudPart(item.state.part);

        drawItem(item, moved ? sx : 0.0f, moved ? sy : 0.0f);
    }

    drawSides(list.count());
    worldParts(list.count(), true);
    send();
    report_.atlasTexels = atlasTexels_;
    f.disable(kScissorTest);
    f.disable(kBlend);
    f.depthMask(kTrue);
}

} // namespace reborn::render::modern
