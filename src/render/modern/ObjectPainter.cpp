#include "render/modern/ObjectPainter.h"

#include "render/modern/LampGlow.h"
#include "render/modern/PictureFade.h"

#include "scene/ObjectModels.h"

namespace reborn::render::modern
{

using namespace gl;

namespace
{

#define REBORN_FRAGMENT_PRECISION                                                                                      \
    "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"                                                                              \
    "precision highp float;\n"                                                                                         \
    "#else\n"                                                                                                          \
    "precision mediump float;\n"                                                                                       \
    "#endif\n"

// A model: each corner's shade (a frame index, continuous in the smooth look; ModernObjects' entryShade is the same
// arithmetic on the CPU, the tests' reference) from its face's colour entry on the eye's side, lit by its normal (the
// corner's in the smooth look, the face's in the flat one) where the entry says; a patterned face's second colour and
// its pattern's rows; pulled towards the camera by its layer (a decal, a flat kind on the ground, a shadow) as a share
// of its distance, which keeps its place on the target. A shadow is the shadow's colour and pattern, all of it in one
// layer (its faces' decal layers left out: one plane).
constexpr const char* kModelAttributes[] = {"position", "normal", "plane", "colours", "extra"};
constexpr const char* kModelVertex =
    "attribute vec3 position;\n"
    "attribute vec3 normal;\n"
    "attribute vec4 plane;\n"
    "attribute vec4 colours;\n"
    "attribute vec2 extra;\n"
    "uniform mat4 model;\n"
    "uniform mat4 projection;\n"
    "uniform vec3 eye;\n"
    "uniform vec3 sun;\n"
    "uniform vec4 light;\n" // ambient, sun's light, smooth (1) or flat (0), a layer's share of the distance
    "uniform vec4 entries[64];\n"
    "uniform float shares[17];\n" // a pattern's pixels drawn of its 16
    "#ifndef REBORN_SMOOTH_ALONE\n"
    "uniform vec4 patterns[17];\n"
    "varying vec4 rows;\n"
    "#endif\n"
    "uniform float pointSize;\n"
    "uniform float shadowMode;\n"
    "uniform float side;\n" // the side whose faces are drawn (a vertex's extra.y its sides' bits); -1 every face
    "uniform float bias;\n"
    "varying float shade;\n"
    "varying float shade2;\n"
    "varying float share;\n"
    "float shadeOf(vec4 e, vec3 n)\n"
    "{\n"
    "    if (e.x < 1.5)\n"
    "    {\n"
    "        return e.y;\n"
    "    }\n"
    "    float value = e.w;\n"
    "    if (e.x > 2.5)\n"
    "    {\n"
    "        value = (light.x + light.y * max(dot(n, sun), 0.0)) * e.w;\n"
    "    }\n"
    "    value = clamp(value, 0.0, 255.0);\n"
    "    if (light.z > 0.5)\n"
    "    {\n"
    // A ramp's shades: 0..255 by the scale's step, 32 (grey, 1/8) or 16 (1/16), so its top is 256 * scale - 1.
    "        return e.y + clamp(value * e.z - 0.5, 0.0, 256.0 * e.z - 1.0);\n"
    "    }\n"
    "    return e.y + floor(value * e.z);\n"
    "}\n"
    "void main()\n"
    "{\n"
    "    vec4 world = model * vec4(position, 1.0);\n"
    "    world.xyz *= 1.0 - ((shadowMode > 0.5 ? 0.0 : extra.x) + bias) * light.w;\n"
    "    gl_Position = projection * world;\n"
    "    gl_PointSize = pointSize;\n"
    "    if (shadowMode > 0.5)\n"
    "    {\n"
    "        shade = 10.0;\n"
    "        shade2 = -1.0;\n"
    "#ifndef REBORN_SMOOTH_ALONE\n"
    "        rows = patterns[8];\n"
    "#endif\n"
    "        share = shares[8];\n"
    "        return;\n"
    "    }\n"
    "    float facing = dot(eye, plane.xyz) - plane.w;\n"
    "    float index = facing < 0.0 ? colours.y : colours.x;\n"
    "    if (side >= 0.0 && mod(floor((extra.y + 0.5) / exp2(side)), 2.0) < 0.5)\n"
    "    {\n"
    "        index = -1.0;\n"
    "    }\n"
    "    if (index < 0.0)\n"
    "    {\n"
    "        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);\n"
    "        shade = 0.0;\n"
    "        shade2 = -2.0;\n"
    "#ifndef REBORN_SMOOTH_ALONE\n"
    "        rows = vec4(15.0);\n"
    "#endif\n"
    "        share = 1.0;\n"
    "        return;\n"
    "    }\n"
    "    vec3 n = light.z > 0.5 ? normal : plane.xyz;\n"
    "    if (facing < 0.0)\n"
    "    {\n"
    "        n = -n;\n"
    "    }\n"
    "    shade = shadeOf(entries[int(index)], n);\n"
    "    shade2 = colours.z;\n"
    "    if (colours.z >= 0.0)\n"
    "    {\n"
    "        shade2 = shadeOf(entries[int(colours.z)], n);\n"
    "    }\n"
    "    share = colours.w >= 0.0 ? shares[int(max(colours.w, 0.0))] : 1.0;\n"
    "#ifndef REBORN_SMOOTH_ALONE\n"
    "    rows = colours.w >= 0.0 ? patterns[int(max(colours.w, 0.0))] : vec4(15.0);\n"
    "#endif\n"
    "}\n";
constexpr const char* kModelFragment = REBORN_FRAGMENT_PRECISION
    "uniform sampler2D palette;\n"
    "uniform vec4 look;\n" // smooth (1) or flat (0), the target's height
    "uniform vec2 part;\n" // while it fades: the pixels it is drawn in, by their numbers from the first up to the
                           // second
    "varying float shade;\n"
    "varying float shade2;\n"
    "#ifndef REBORN_SMOOTH_ALONE\n"
    "varying vec4 rows;\n"
    "#endif\n"
    "varying float share;\n" REBORN_FADE_NOISE "vec3 paletteAt(float i)\n"
    "{\n"
    "    return texture2D(palette, vec2((i + 0.5) / 256.0, 0.5)).rgb;\n"
    "}\n"
    "vec3 colourOf(float s)\n"
    "{\n"
    "#ifndef REBORN_SMOOTH_ALONE\n"
    "    if (look.x < 0.5)\n"
    "    {\n"
    "        return paletteAt(floor(s + 0.5));\n"
    "    }\n"
    "#endif\n"
    "    float i = floor(s);\n"
    "    return mix(paletteAt(i), paletteAt(i + 1.0), s - i);\n"
    "}\n"
    "void main()\n"
    "{\n"
    "    if (part.y - part.x < 0.999)\n"
    "    {\n"
    "        float number = fadeNoise();\n"
    "        if (number < part.x || number >= part.y)\n"
    "        {\n"
    "            discard;\n"
    "        }\n"
    "    }\n"
    "    vec3 c = colourOf(shade);\n"
    "    float alpha = 1.0;\n"
    "    if (shade2 > -1.5)\n"
    "    {\n"
    "#ifndef REBORN_SMOOTH_ALONE\n"
    "        if (look.x < 0.5)\n"
    "        {\n"
    "            float column = floor(mod(floor(gl_FragCoord.x) + 0.5, 4.0));\n"
    "            float row = floor(mod(look.y - 0.5 - floor(gl_FragCoord.y), 4.0));\n"
    "            float bits = floor(dot(rows, vec4(equal(vec4(row), vec4(0.0, 1.0, 2.0, 3.0)))) + 0.5);\n"
    "            if (mod(floor((bits + 0.5) / exp2(column)), 2.0) < 0.5)\n"
    "            {\n"
    "                if (shade2 < 0.0)\n"
    "                {\n"
    "                    discard;\n"
    "                }\n"
    "                c = colourOf(shade2);\n"
    "            }\n"
    "        }\n"
    "        else\n"
    "#endif\n"
    "        if (shade2 < 0.0)\n"
    "        {\n"
    "            alpha = share;\n"
    "        }\n"
    "        else\n"
    "        {\n"
    "            c = mix(colourOf(shade2), c, share);\n"
    "        }\n"
    "    }\n"
    "    fragmentColour = vec4(c, alpha);\n"
    "}\n";

// A shadow's piece on one face of the ground: cut at the face's edges (planes along the sun through them). In the
// smooth look alone.
constexpr const char* kCutAttributes[] = {"position"};
constexpr const char* kCutVertex = "attribute vec3 position;\n"
                                   "uniform mat4 model;\n"
                                   "uniform mat4 projection;\n"
                                   "uniform vec4 cuts[4];\n"
                                   "uniform float pull;\n"
                                   "varying vec4 inside;\n"
                                   "void main()\n"
                                   "{\n"
                                   "    vec4 world = model * vec4(position, 1.0);\n"
                                   "    inside = vec4(dot(world.xyz, cuts[0].xyz) - cuts[0].w,\n"
                                   "                  dot(world.xyz, cuts[1].xyz) - cuts[1].w,\n"
                                   "                  dot(world.xyz, cuts[2].xyz) - cuts[2].w,\n"
                                   "                  dot(world.xyz, cuts[3].xyz) - cuts[3].w);\n"
                                   "    world.xyz *= pull;\n"
                                   "    gl_Position = projection * world;\n"
                                   "}\n";
constexpr const char* kCutFragment =
    REBORN_FRAGMENT_PRECISION "uniform sampler2D palette;\n"
                              "uniform vec2 part;\n"
                              "uniform float share;\n"
                              "varying vec4 inside;\n" REBORN_FADE_NOISE "void main()\n"
                              "{\n"
                              "    if (any(lessThan(inside, vec4(0.0))))\n"
                              "    {\n"
                              "        discard;\n"
                              "    }\n"
                              "    if (part.y - part.x < 0.999)\n"
                              "    {\n"
                              "        float number = fadeNoise();\n"
                              "        if (number < part.x || number >= part.y)\n"
                              "        {\n"
                              "            discard;\n"
                              "        }\n"
                              "    }\n"
                              "    fragmentColour = vec4(texture2D(palette, vec2(10.5 / 256.0, 0.5)).rgb, share);\n"
                              "}\n";

// The gathered objects' corners (GatheredObjects.h), whose shades are counted already; drawn by the models' fragment
// shader in the smooth look alone.
constexpr const char* kGatheredAttributes[] = {"position", "shades"};
constexpr const char* kGatheredVertex = "attribute vec3 position;\n"
                                        "attribute vec3 shades;\n"
                                        "uniform mat4 projection;\n"
                                        "varying float shade;\n"
                                        "varying float shade2;\n"
                                        "varying float share;\n"
                                        "void main()\n"
                                        "{\n"
                                        "    gl_Position = projection * vec4(position, 1.0);\n"
                                        "    shade = shades.x;\n"
                                        "    shade2 = shades.y;\n"
                                        "    share = shades.z;\n"
                                        "}\n";

// A mark: a square point of its side in the target's pixels, its frame index's colour, its share (1 but in a fade).
constexpr const char* kMarkAttributes[] = {"position", "info"};
constexpr const char* kMarkVertex = "attribute vec3 position;\n"
                                    "attribute vec3 info;\n"
                                    "uniform mat4 projection;\n"
                                    "varying float index;\n"
                                    "varying float share;\n"
                                    "void main()\n"
                                    "{\n"
                                    "    gl_Position = projection * vec4(position, 1.0);\n"
                                    "    gl_PointSize = info.x;\n"
                                    "    index = info.y;\n"
                                    "    share = info.z;\n"
                                    "}\n";
constexpr const char* kMarkFragment = REBORN_FRAGMENT_PRECISION
    "uniform sampler2D palette;\n"
    "varying float index;\n"
    "varying float share;\n"
    "void main()\n"
    "{\n"
    "    fragmentColour = vec4(texture2D(palette, vec2((floor(index + 0.5) + 0.5) / 256.0, 0.5)).rgb, share);\n"
    "}\n";

// A lamp's glow: a round point, its middle bright and a little whiter, soft to its edge; a lamp that is out (a blinking
// one's dark colour) shows nothing.
constexpr const char* kLampAttributes[] = {"position", "info"};
constexpr const char* kLampVertex = "attribute vec3 position;\n"
                                    "attribute vec3 info;\n" // the side in pixels, the light's share, the colour
                                    "uniform mat4 projection;\n"
                                    "varying float share;\n"
                                    "varying float index;\n"
                                    "void main()\n"
                                    "{\n"
                                    "    gl_Position = projection * vec4(position, 1.0);\n"
                                    "    gl_PointSize = info.x;\n"
                                    "    share = info.y;\n"
                                    "    index = info.z;\n"
                                    "}\n";
constexpr const char* kLampFragment =
    REBORN_FRAGMENT_PRECISION "uniform sampler2D palette;\n"
                              "varying float share;\n"
                              "varying float index;\n" REBORN_LAMP_GLOW "void main()\n"
                              "{\n"
                              "    float away = length(gl_PointCoord * 2.0 - 1.0);\n"
                              "    if (away >= 1.0)\n"
                              "    {\n"
                              "        discard;\n"
                              "    }\n"
                              "    vec3 c = texture2D(palette, vec2((floor(index + 0.5) + 0.5) / 256.0, 0.5)).rgb;\n"
                              "    fragmentColour = lampGlow(c, away, share);\n"
                              "}\n";

// A trail's ribbon: its colour a frame index; the smooth look translucent by the pattern's share (continuous along
// the trail), the flat look the piece's pattern by the target's pixels (4 x 4, clear bits transparent).
constexpr const char* kTrailAttributes[] = {"position", "info", "across"};
constexpr const char* kTrailVertex = "attribute vec3 position;\n"
                                     "attribute vec3 info;\n"   // the colour, the share, the pattern
                                     "attribute vec2 across;\n" // a soft puff's corner from its middle
                                     "uniform mat4 projection;\n"
                                     "#ifndef REBORN_SMOOTH_ALONE\n"
                                     "uniform vec4 patterns[17];\n"
                                     "varying vec4 rows;\n"
                                     "#endif\n"
                                     "varying vec2 middle;\n"
                                     "varying float colour;\n"
                                     "varying float share;\n"
                                     "void main()\n"
                                     "{\n"
                                     "    gl_Position = projection * vec4(position, 1.0);\n"
                                     "    colour = info.x;\n"
                                     "    middle = across;\n"
                                     "    share = info.y;\n"
                                     "#ifndef REBORN_SMOOTH_ALONE\n"
                                     "    rows = patterns[int(info.z + 0.5)];\n"
                                     "#endif\n"
                                     "}\n";
constexpr const char* kTrailFragment =
    REBORN_FRAGMENT_PRECISION "uniform sampler2D palette;\n"
                              "uniform vec4 look;\n" // smooth (1) or flat (0), the target's height
                              "varying vec2 middle;\n"
                              "varying float colour;\n"
                              "varying float share;\n"
                              "#ifndef REBORN_SMOOTH_ALONE\n"
                              "varying vec4 rows;\n"
                              "#endif\n"
                              "void main()\n"
                              "{\n"
                              "    vec3 c = texture2D(palette, vec2((floor(colour + 0.5) + 0.5) / 256.0, 0.5)).rgb;\n"
                              "    float alpha = share * (1.0 - smoothstep(0.45, 1.0, length(middle)));\n"
                              "#ifndef REBORN_SMOOTH_ALONE\n"
                              "    if (look.x < 0.5)\n"
                              "    {\n"
                              "        float column = floor(mod(floor(gl_FragCoord.x) + 0.5, 4.0));\n"
                              "        float row = floor(mod(look.y - 0.5 - floor(gl_FragCoord.y), 4.0));\n"
                              "        vec4 at = vec4(equal(vec4(row), vec4(0.0, 1.0, 2.0, 3.0)));\n"
                              "        float bits = floor(dot(rows, at) + 0.5);\n"
                              "        if (mod(floor((bits + 0.5) / exp2(column)), 2.0) < 0.5)\n"
                              "        {\n"
                              "            discard;\n"
                              "        }\n"
                              "        alpha = 1.0;\n"
                              "    }\n"
                              "#endif\n"
                              "    fragmentColour = vec4(c, alpha);\n"
                              "}\n";

#undef REBORN_FRAGMENT_PRECISION

// Desktop GL's switch for gl_PointSize (OpenGL ES always has it).
constexpr GLenum kProgramPointSize = 0x8642;
constexpr size_t kMarkFloats = 6;
constexpr size_t kLampFloats = 6;
constexpr size_t kTrailFloats = 8;

const void* offsetPointer(size_t bytes)
{
    return reinterpret_cast<const void*>(static_cast<uintptr_t>(bytes));
}
} // namespace

bool ObjectPainter::create(const Functions& functions, char* log, size_t logSize, const char* defines)
{
    destroy();
    gl_ = &functions;

    const Functions& f = functions;

    program_ = makeProgram(f, kModelVertex, kModelFragment, kModelAttributes, 5, log, logSize, defines);
    markProgram_ =
        program_ == 0 ? 0 : makeProgram(f, kMarkVertex, kMarkFragment, kMarkAttributes, 2, log, logSize, defines);
    trailProgram_ = markProgram_ == 0
                        ? 0
                        : makeProgram(f, kTrailVertex, kTrailFragment, kTrailAttributes, 3, log, logSize, defines);
    lampProgram_ =
        trailProgram_ == 0 ? 0 : makeProgram(f, kLampVertex, kLampFragment, kLampAttributes, 2, log, logSize, defines);

    if (program_ == 0 || markProgram_ == 0 || trailProgram_ == 0 || lampProgram_ == 0)
    {
        destroy();
        return false;
    }

    model_ = f.getUniformLocation(program_, "model");
    projection_ = f.getUniformLocation(program_, "projection");
    eye_ = f.getUniformLocation(program_, "eye");
    sun_ = f.getUniformLocation(program_, "sun");
    light_ = f.getUniformLocation(program_, "light");
    entries_ = f.getUniformLocation(program_, "entries");
    patterns_ = f.getUniformLocation(program_, "patterns");
    shares_ = f.getUniformLocation(program_, "shares");
    pointSize_ = f.getUniformLocation(program_, "pointSize");
    shadowMode_ = f.getUniformLocation(program_, "shadowMode");
    side_ = f.getUniformLocation(program_, "side");
    bias_ = f.getUniformLocation(program_, "bias");
    part_ = f.getUniformLocation(program_, "part");
    lookUniform_ = f.getUniformLocation(program_, "look");
    f.useProgram(program_);
    f.uniform1i(f.getUniformLocation(program_, "palette"), 1);
    markProjection_ = f.getUniformLocation(markProgram_, "projection");
    f.useProgram(markProgram_);
    f.uniform1i(f.getUniformLocation(markProgram_, "palette"), 1);
    trailProjection_ = f.getUniformLocation(trailProgram_, "projection");
    trailPatterns_ = f.getUniformLocation(trailProgram_, "patterns");
    trailLook_ = f.getUniformLocation(trailProgram_, "look");
    f.useProgram(trailProgram_);
    f.uniform1i(f.getUniformLocation(trailProgram_, "palette"), 1);
    lampProjection_ = f.getUniformLocation(lampProgram_, "projection");
    f.useProgram(lampProgram_);
    f.uniform1i(f.getUniformLocation(lampProgram_, "palette"), 1);

    if (!smoke_.create(f, smokeLook_, log, logSize))
    {
        smokeLook_ = Smoke::Off;
    }

    if (groundShadows_ != GroundShadows::Off && !makeCutProgram(log, logSize))
    {
        groundShadows_ = GroundShadows::Off;
    }

    return true;
}

bool ObjectPainter::makeCutProgram(char* log, size_t logSize)
{
    const Functions& f = *gl_;

    cutProgram_ = makeProgram(f, kCutVertex, kCutFragment, kCutAttributes, 1, log, logSize);

    if (cutProgram_ == 0)
    {
        return false;
    }

    cutModel_ = f.getUniformLocation(cutProgram_, "model");
    cutProjection_ = f.getUniformLocation(cutProgram_, "projection");
    cutCuts_ = f.getUniformLocation(cutProgram_, "cuts");
    cutPull_ = f.getUniformLocation(cutProgram_, "pull");
    cutPart_ = f.getUniformLocation(cutProgram_, "part");
    cutShare_ = f.getUniformLocation(cutProgram_, "share");
    f.useProgram(cutProgram_);
    f.uniform1i(f.getUniformLocation(cutProgram_, "palette"), 1);

    return true;
}

bool ObjectPainter::setGroundShadows(GroundShadows shadows, char* log, size_t logSize)
{
    groundShadows_ = shadows;

    if (gl_ == nullptr)
    {
        return true;
    }

    if (shadows == GroundShadows::Off)
    {
        if (cutProgram_ != 0)
        {
            gl_->deleteProgram(cutProgram_);
            cutProgram_ = 0;
        }

        return true;
    }

    if (cutProgram_ == 0 && !makeCutProgram(log, logSize))
    {
        groundShadows_ = GroundShadows::Off;
        return false;
    }

    return true;
}

float ObjectPainter::shadowShare() const
{
    return groundShadows_ == GroundShadows::Strong ? kStrongShadowShare
                                                   : patternShares_[static_cast<size_t>(kShadowPattern)];
}

bool ObjectPainter::setSmoke(Smoke look, char* log, size_t logSize)
{
    if (look == smokeLook_)
    {
        return true;
    }

    smokeLook_ = look;

    if (gl_ != nullptr && !smoke_.create(*gl_, look, log, logSize))
    {
        smokeLook_ = Smoke::Off;
        return false;
    }

    return true;
}

void ObjectPainter::destroy()
{
    if (gl_ == nullptr)
    {
        return;
    }

    const Functions& f = *gl_;

    freeBuffers();
    smoke_.destroy();

    if (cutProgram_ != 0)
    {
        f.deleteProgram(cutProgram_);
        cutProgram_ = 0;
    }

    if (program_ != 0)
    {
        f.deleteProgram(program_);
    }

    if (markProgram_ != 0)
    {
        f.deleteProgram(markProgram_);
    }

    if (trailProgram_ != 0)
    {
        f.deleteProgram(trailProgram_);
    }

    if (lampProgram_ != 0)
    {
        f.deleteProgram(lampProgram_);
    }

    markStream_.destroy(f);
    setGathering(false);
    program_ = markProgram_ = trailProgram_ = lampProgram_ = 0;
    meshes_.clear();
    gl_ = nullptr;
}

void ObjectPainter::freeBuffers()
{
    const Functions& f = *gl_;

    for (size_t i = 0; i < bufferCount_; ++i)
    {
        f.deleteBuffers(1, &buffers_[i].vertices);
        f.deleteBuffers(1, &buffers_[i].indices);
    }

    bufferCount_ = 0;
    gathered_.forget();
}

bool ObjectPainter::setGathering(bool on, uint32_t moving)
{
    gathered_.setMoving(moving);

    if (gl_ == nullptr)
    {
        return false;
    }

    const Functions& f = *gl_;

    if (on && gatheredProgram_ == 0 && gathered_.open())
    {
        gatheredProgram_ = makeProgram(f, kGatheredVertex, kModelFragment, kGatheredAttributes, 2, nullptr, 0,
                                       "#define REBORN_SMOOTH_ALONE\n");

        if (gatheredProgram_ != 0)
        {
            gatheredProjection_ = f.getUniformLocation(gatheredProgram_, "projection");
            f.useProgram(gatheredProgram_);
            f.uniform1i(f.getUniformLocation(gatheredProgram_, "palette"), 1);
            f.uniform2f(f.getUniformLocation(gatheredProgram_, "part"), 0.0f, 1.0f);
        }
    }

    if (!on || gatheredProgram_ == 0)
    {
        if (gatheredProgram_ != 0)
        {
            f.deleteProgram(gatheredProgram_);
            gatheredVertices_.destroy(f);
            gatheredIndices_.destroy(f);
        }

        gatheredProgram_ = 0;
        gathered_.close();
    }

    return gatheredProgram_ != 0;
}

void ObjectPainter::gather(const ModernObjects& objects, const Light& light, Look look)
{
    gathering_ = gatheredProgram_ != 0 && look == Look::Smooth;

    if (!gathering_ ||
        !gathered_.gather(objects, meshes_, {light.ambient, light.sunLight}, patternShares_, shadowShare()))
    {
        return;
    }

    const Functions& f = *gl_;

    gatheredVertices_.write(f, kArrayBuffer, static_cast<GLsizeiptr>(gathered_.vertices().size_bytes()),
                            gathered_.vertices().data(), StreamBuffer::Data::Passes);
    gatheredIndices_.write(f, kElementArrayBuffer, static_cast<GLsizeiptr>(gathered_.indices().size_bytes()),
                           gathered_.indices().data(), StreamBuffer::Data::Passes);
    f.bindBuffer(kArrayBuffer, 0);
    f.bindBuffer(kElementArrayBuffer, 0);
}

// Between the models drawn one by one, whose program and five arrays are set again after it.
void ObjectPainter::drawGathered(GatheredObjects::Part part, const std::array<float, 16>& projection)
{
    const GatheredObjects::Range range = gathered_.range(part);

    if (range.count == 0)
    {
        return;
    }

    const Functions& f = *gl_;

    for (size_t i = 2; i < 5; ++i)
    {
        f.disableVertexAttribArray(static_cast<GLuint>(i));
    }

    f.useProgram(gatheredProgram_);
    f.uniformMatrix4fv(gatheredProjection_, 1, kFalse, projection.data());
    gatheredVertices_.bind(f, kArrayBuffer);
    gatheredIndices_.bind(f, kElementArrayBuffer);

    constexpr GLsizei kStride = static_cast<GLsizei>(sizeof(GatheredVertex));

    f.vertexAttribPointer(0, 3, kFloat, kFalse, kStride, nullptr);
    f.vertexAttribPointer(1, 3, kFloat, kFalse, kStride, offsetPointer(offsetof(GatheredVertex, shade)));
    f.drawElements(part == GatheredObjects::kLines ? kLines : kTriangles, static_cast<GLsizei>(range.count),
                   kUnsignedShort, offsetPointer(size_t{range.first} * sizeof(uint16_t)));
    ++drawn_;
    f.useProgram(program_);

    for (size_t i = 2; i < 5; ++i)
    {
        f.enableVertexAttribArray(static_cast<GLuint>(i));
    }

    boundBuffers_ = 0xFFFFFFFFu;
}

void ObjectPainter::setTables(const data::PictureTables& tables)
{
    for (size_t p = 0; p < data::kFillPatterns; ++p)
    {
        int drawn = 0;

        for (size_t r = 0; r < 4; ++r)
        {
            const uint8_t bits = tables.fillPatterns[p][r] & 0xF;

            patternValues_[4 * p + r] = static_cast<float>(bits);

            for (int b = 0; b < 4; ++b)
            {
                drawn += (bits >> b) & 1;
            }
        }

        patternShares_[p] = static_cast<float>(drawn) / 16.0f;
    }
}

uint32_t ObjectPainter::upload(void* context, const ModelMesh& mesh, std::span<const MeshVertex> vertices,
                               const std::array<std::span<const uint16_t>, kMeshLists>& indices)
{
    (void)mesh;

    ObjectPainter& self = *static_cast<ObjectPainter*>(context);

    if (self.bufferCount_ >= self.buffers_.size())
    {
        return 0xFFFFFFFFu;
    }

    const Functions& f = *self.gl_;

    self.gathered_.keep(static_cast<uint32_t>(self.bufferCount_), vertices, indices);

    Buffers& b = self.buffers_[self.bufferCount_];

    f.genBuffers(1, &b.vertices);
    f.genBuffers(1, &b.indices);
    f.bindBuffer(kArrayBuffer, b.vertices);
    f.bufferData(kArrayBuffer, static_cast<GLsizeiptr>(vertices.size_bytes()), vertices.data(), kStaticDraw);

    size_t total = 0;

    for (size_t l = 0; l < kMeshLists; ++l)
    {
        b.first[l] = static_cast<uint32_t>(total);
        total += indices[l].size();
    }

    f.bindBuffer(kElementArrayBuffer, b.indices);
    f.bufferData(kElementArrayBuffer, static_cast<GLsizeiptr>(total * sizeof(uint16_t)), nullptr, kStaticDraw);

    for (size_t l = 0; l < kMeshLists; ++l)
    {
        if (!indices[l].empty())
        {
            f.bufferSubData(kElementArrayBuffer, static_cast<GLintptr>(b.first[l] * sizeof(uint16_t)),
                            static_cast<GLsizeiptr>(indices[l].size_bytes()), indices[l].data());
        }
    }

    return static_cast<uint32_t>(self.bufferCount_++);
}

void ObjectPainter::setModels(const scene::ObjectModels* models, bool asNeeded)
{
    if (gl_ == nullptr)
    {
        return;
    }

    freeBuffers();
    meshes_.clear();

    if (models != nullptr && asNeeded)
    {
        meshes_.buildAsNeeded(*models);
    }
    else if (models != nullptr)
    {
        meshes_.build(*models, &ObjectPainter::upload, this);
    }

    gl_->bindBuffer(kArrayBuffer, 0);
    gl_->bindBuffer(kElementArrayBuffer, 0);
}

size_t ObjectPainter::makeWaiting(size_t most)
{
    if (gl_ == nullptr || meshes_.waiting() == 0)
    {
        return 0;
    }

    const size_t made = meshes_.makeWaiting(most, &ObjectPainter::upload, this);

    gl_->bindBuffer(kArrayBuffer, 0);
    gl_->bindBuffer(kElementArrayBuffer, 0);

    return made;
}

// A mark no pixel of the target has yet: the marks of a picture go up from the one its clear left, so that the stencil
// is cleared in the middle of it only when they run out (a small chip that draws in tiles begins them all again then).
void ObjectPainter::nextStencilMark()
{
    gl_->stencilMask(0xFF);

    if (stencilMark_ >= 0xFF)
    {
        gl_->clearStencil(0);
        gl_->clear(kStencilBufferBit);
        stencilMark_ = 0;
    }

    ++stencilMark_;
    marked_ = true;
}

void ObjectPainter::draw(const ModernObjects& objects, const ModernCamera& camera, const DepthPass& pass, Look look,
                         const Light& light, GLuint paletteTexture, bool stencil)
{
    drawn_ = 0;

    if (gl_ == nullptr || objects.empty())
    {
        return;
    }

    const Functions& f = *gl_;
    std::array<float, 16> projection{};

    camera.matrix(pass.nearPlane, pass.farPlane, projection);
    f.activeTexture(kTexture0 + 1);
    f.bindTexture(kTexture2d, paletteTexture);
    f.activeTexture(kTexture0);

    if (!f.es)
    {
        f.enable(kProgramPointSize);
    }

    f.enable(kDepthTest);
    f.depthMask(kTrue);
    f.enable(kBlend);

    if (covering_)
    {
        f.blendFuncSeparate(kSrcAlpha, kOneMinusSrcAlpha, kOne, kOneMinusSrcAlpha);
    }
    else
    {
        f.blendFunc(kSrcAlpha, kOneMinusSrcAlpha);
    }

    f.disable(kCullFace);

    f.useProgram(program_);
    f.uniformMatrix4fv(projection_, 1, kFalse, projection.data());
    f.uniform4f(light_, light.ambient, light.sunLight, look == Look::Smooth ? 1.0f : 0.0f, kLayerShare);

    if (patterns_ >= 0) // the flat look's: EKA2L1 takes no value for a place that is not there
    {
        f.uniform4f(lookUniform_, look == Look::Smooth ? 1.0f : 0.0f, static_cast<float>(camera.height), 0.0f, 0.0f);
        f.uniform4fv(patterns_, static_cast<GLsizei>(data::kFillPatterns), patternValues_.data());
    }

    f.uniform1fv(shares_, static_cast<GLsizei>(data::kFillPatterns), patternShares_.data());

    for (size_t i = 0; i < 5; ++i)
    {
        f.enableVertexAttribArray(static_cast<GLuint>(i));
    }

    boundBuffers_ = 0xFFFFFFFFu;
    shadowValue_ = biasValue_ = pointValue_ = -1.0f;
    sideValue_ = -2.0f;
    partValue_ = 0xFFFFFFFFu;
    entriesFirst_ = 0xFFFFFFFFu;
    entriesCount_ = 0;

    // The models, then the shadows over the ground they lie on, each pixel darkened once: with a stencil, a pixel's
    // first shadow fragment marks it and no other of any shadow passes there (the shadows' triangles overlap where
    // the model's faces do, and in one plane their depths differ by the rounding); without, a strict depth test
    // against the shadow's own depth (overlaps in one plane mostly once).
    for (const bool shadows : {false, true})
    {
        f.depthFunc(shadows && !stencil ? kLess : kLequal);

        const bool darker = shadows && look == Look::Smooth && groundShadows_ == GroundShadows::Strong;

        if (darker)
        {
            setShadowShare(kStrongShadowShare);
        }

        bool marking = false;

        const auto mark = [&]()
        {
            if (shadows && stencil && !marking)
            {
                marking = true;
                nextStencilMark();
                f.enable(kStencilTest);
                f.stencilFunc(kNotequal, stencilMark_, 0xFF);
                f.stencilOp(kKeep, kKeep, kReplace);
                f.depthMask(kFalse);
            }
        };

        if (gathering_ && shadows)
        {
            mark();
            drawGathered(GatheredObjects::kShadows, projection);
        }
        else if (gathering_)
        {
            drawGathered(GatheredObjects::kFaces, projection);
            drawGathered(GatheredObjects::kLines, projection);
        }

        for (size_t i = 0; i < objects.draws().size(); ++i)
        {
            const ModelDraw& d = objects.draws()[i];

            if (d.cutCount > 0 || (d.shadow != ShadowMode::None) != shadows || d.depth + d.radius < pass.nearPlane ||
                d.depth - d.radius > pass.farPlane || (gathering_ && gathered_.holds(i)))
            {
                continue;
            }

            mark();
            drawModel(objects, d, Lists::Whole);

            if (stencil && !shadows && d.coverCount > 0)
            {
                drawOverCovers(objects, d, Lists::Whole);
            }
        }

        if (shadows && cutProgram_ != 0 && !objects.cuts().empty())
        {
            mark();
            drawCutShadows(objects, projection, pass);
        }

        if (marking)
        {
            f.disable(kStencilTest);
            f.depthMask(kTrue);
        }

        if (darker)
        {
            setShadowShare(patternShares_[static_cast<size_t>(kShadowPattern)]);
        }
    }

    // What is seen through (the vapour over a wing, an engine's flame) after all it may stand before: it writes its
    // depth, so a wing drawn after it would be missing there.
    f.depthFunc(kLequal);

    if (gathering_)
    {
        drawGathered(GatheredObjects::kSheer, projection);
    }

    for (size_t i = 0; i < objects.draws().size(); ++i)
    {
        const ModelDraw& d = objects.draws()[i];

        if (d.shadow != ShadowMode::None || d.depth + d.radius < pass.nearPlane || d.depth - d.radius > pass.farPlane ||
            d.puffs || (gathering_ && gathered_.holds(i)) ||
            meshes_.level(meshes_.mesh(d.mesh), d.level).ends[kListSheer] == 0)
        {
            continue;
        }

        drawModel(objects, d, Lists::Sheer);

        if (stencil && d.coverCount > 0)
        {
            drawOverCovers(objects, d, Lists::Sheer);
        }
    }

    for (size_t i = 0; i < 5; ++i)
    {
        f.disableVertexAttribArray(static_cast<GLuint>(i));
    }

    f.bindBuffer(kElementArrayBuffer, 0);

    // The marks.
    f.depthFunc(kLequal);
    f.useProgram(markProgram_);
    f.uniformMatrix4fv(markProjection_, 1, kFalse, projection.data());
    f.enableVertexAttribArray(0);
    f.enableVertexAttribArray(1);

    size_t count = 0;

    const auto flush = [&]()
    {
        if (count == 0)
        {
            return;
        }

        markStream_.write(f, kArrayBuffer, static_cast<GLsizeiptr>(count * kMarkFloats * sizeof(float)),
                          markVertices_.data(), StreamBuffer::Data::Stays);
        f.vertexAttribPointer(0, 3, kFloat, kFalse, kMarkFloats * sizeof(float), markStream_.at(0));
        f.vertexAttribPointer(1, 3, kFloat, kFalse, kMarkFloats * sizeof(float), markStream_.at(3 * sizeof(float)));
        f.drawArrays(kPoints, 0, static_cast<GLsizei>(count));
        count = 0;
    };

    for (const MarkDraw& m : objects.marks())
    {
        const float depth = dot(camera.axes[2], m.at);

        if (depth < pass.nearPlane || depth > pass.farPlane)
        {
            continue;
        }

        float* v = &markVertices_[count * kMarkFloats];

        v[0] = m.at.x;
        v[1] = m.at.y;
        v[2] = m.at.z;
        v[3] = m.size;
        v[4] = static_cast<float>(m.colour);
        v[5] = static_cast<float>(m.share) / 255.0f;

        if (++count * kMarkFloats + kMarkFloats > markVertices_.size())
        {
            flush();
        }
    }

    flush();
    drawLamps(objects, camera, pass, projection);

    // The trails, translucent: tested against the depth, not written.
    if (!objects.trailVertices().empty())
    {
        f.useProgram(trailProgram_);
        f.uniformMatrix4fv(trailProjection_, 1, kFalse, projection.data());

        if (trailPatterns_ >= 0)
        {
            f.uniform4f(trailLook_, look == Look::Smooth ? 1.0f : 0.0f, static_cast<float>(camera.height), 0.0f, 0.0f);
            f.uniform4fv(trailPatterns_, static_cast<GLsizei>(data::kFillPatterns), patternValues_.data());
        }

        f.depthMask(kFalse);

        size_t vertices = 0;

        const auto flushTrails = [&]()
        {
            if (vertices == 0)
            {
                return;
            }

            constexpr GLsizei kStride = static_cast<GLsizei>(kTrailFloats * sizeof(float));

            markStream_.write(f, kArrayBuffer, static_cast<GLsizeiptr>(vertices * kTrailFloats * sizeof(float)),
                              markVertices_.data(), StreamBuffer::Data::Stays);
            f.vertexAttribPointer(0, 3, kFloat, kFalse, kStride, markStream_.at(0));
            f.vertexAttribPointer(1, 3, kFloat, kFalse, kStride, markStream_.at(3 * sizeof(float)));
            f.vertexAttribPointer(2, 2, kFloat, kFalse, kStride, markStream_.at(6 * sizeof(float)));
            f.drawArrays(kTriangles, 0, static_cast<GLsizei>(vertices));
            vertices = 0;
        };

        f.enableVertexAttribArray(2);

        for (const TrailVertex& t : objects.trailVertices())
        {
            float* v = &markVertices_[vertices * kTrailFloats];

            v[0] = t.at.x;
            v[1] = t.at.y;
            v[2] = t.at.z;
            v[3] = t.colour;
            v[4] = t.share;
            v[5] = t.pattern;
            v[6] = t.acrossX;
            v[7] = t.acrossY;

            // Whole triangles in a batch.
            if (++vertices % 3 == 0 && (vertices + 3) * kTrailFloats > markVertices_.size())
            {
                flushTrails();
            }
        }

        flushTrails();
        f.disableVertexAttribArray(2);
        f.depthMask(kTrue);
    }

    f.disableVertexAttribArray(0);
    f.disableVertexAttribArray(1);
    f.bindBuffer(kArrayBuffer, 0);

    if (const SoftSmoke* smoke = objects.smoke())
    {
        smoke_.draw(*smoke, objects.smokeLightOf(camera), projection);
    }

    f.disable(kBlend);
}

void ObjectPainter::drawLamps(const ModernObjects& objects, const ModernCamera& camera, const DepthPass& pass,
                              const std::array<float, 16>& projection)
{
    // Tested against the depth, not written: glows over one another blend and never pass the lamps' own colour.
    if (objects.lamps().empty())
    {
        return;
    }

    const Functions& f = *gl_;

    f.useProgram(lampProgram_);
    f.uniformMatrix4fv(lampProjection_, 1, kFalse, projection.data());
    f.depthMask(kFalse);

    size_t count = 0;

    const auto flush = [&]()
    {
        if (count == 0)
        {
            return;
        }

        constexpr GLsizei kStride = static_cast<GLsizei>(kLampFloats * sizeof(float));

        markStream_.write(f, kArrayBuffer, static_cast<GLsizeiptr>(count * kLampFloats * sizeof(float)),
                          markVertices_.data(), StreamBuffer::Data::Stays);
        f.vertexAttribPointer(0, 3, kFloat, kFalse, kStride, markStream_.at(0));
        f.vertexAttribPointer(1, 3, kFloat, kFalse, kStride, markStream_.at(3 * sizeof(float)));
        f.drawArrays(kPoints, 0, static_cast<GLsizei>(count));
        count = 0;
    };

    for (const LampDraw& lamp : objects.lamps())
    {
        const float depth = dot(camera.axes[2], lamp.at);

        if (depth < pass.nearPlane || depth > pass.farPlane)
        {
            continue;
        }

        float* v = &markVertices_[count * kLampFloats];

        v[0] = lamp.at.x;
        v[1] = lamp.at.y;
        v[2] = lamp.at.z;
        v[3] = lamp.size;
        v[4] = lamp.share;
        v[5] = static_cast<float>(lamp.colour);

        if ((++count + 1) * kLampFloats > markVertices_.size())
        {
            flush();
        }
    }

    flush();
    f.depthMask(kTrue);
}

void ObjectPainter::drawModel(const ModernObjects& objects, const ModelDraw& d, Lists lists)
{
    if (meshes_.mesh(d.mesh).gpu < bufferCount_)
    {
        useModel(objects, d);
        drawLists(d, lists);
        ++drawn_;
    }
}

void ObjectPainter::drawOverCovers(const ModernObjects& objects, const ModelDraw& d, Lists lists)
{
    // The original draws a flat part after the faces it lies on, whatever stands above it by a little; here the depth
    // has hidden it there. Those faces again where they are what is seen (their own depth is the target's), marked in
    // the stencil, then the part over the marked pixels alone. Its depth is not written: the faces' stays.
    const ModelDraw& under = objects.draws()[d.under];

    if (meshes_.mesh(under.mesh).gpu >= bufferCount_ || meshes_.mesh(d.mesh).gpu >= bufferCount_)
    {
        return;
    }

    const Functions& f = *gl_;

    nextStencilMark();
    f.enable(kStencilTest);
    f.stencilFunc(kAlways, stencilMark_, 0xFF);
    f.stencilOp(kKeep, kKeep, kReplace);
    f.colorMask(kFalse, kFalse, kFalse, kFalse);
    f.depthMask(kFalse);
    useModel(objects, under);

    const Buffers& b = buffers_[meshes_.mesh(under.mesh).gpu];

    for (const MeshFace& face : objects.covers().subspan(d.firstCover, d.coverCount))
    {
        f.drawElements(kTriangles, face.indexCount, kUnsignedShort,
                       offsetPointer((size_t{b.first[face.list]} + face.firstIndex) * sizeof(uint16_t)));
    }

    f.colorMask(kTrue, kTrue, kTrue, kTrue);
    f.stencilFunc(kEqual, stencilMark_, 0xFF);
    f.stencilOp(kKeep, kKeep, kKeep);
    f.depthFunc(kAlways);
    useModel(objects, d);
    drawLists(d, lists);
    f.depthFunc(kLequal);
    f.depthMask(kTrue);
    f.disable(kStencilTest);
}

// The models' program's share of the shadows' pattern.
void ObjectPainter::setShadowShare(float share)
{
    std::array<float, data::kFillPatterns> shares = patternShares_;

    shares[static_cast<size_t>(kShadowPattern)] = share;
    gl_->uniform1fv(shares_, static_cast<GLsizei>(shares.size()), shares.data());
}

void ObjectPainter::drawCutShadows(const ModernObjects& objects, const std::array<float, 16>& projection,
                                   const DepthPass& pass)
{
    const Functions& f = *gl_;

    f.useProgram(cutProgram_);
    f.uniformMatrix4fv(cutProjection_, 1, kFalse, projection.data());
    f.uniform1f(cutPull_, 1.0f - kShadowLayers * kLayerShare);
    f.uniform1f(cutShare_, shadowShare());

    for (const ModelDraw& d : objects.draws())
    {
        if (d.cutCount == 0 || d.depth + d.radius < pass.nearPlane || d.depth - d.radius > pass.farPlane)
        {
            continue;
        }

        std::array<ShadowCut, ShadowPiece::kMaxCuts> cuts{};

        for (size_t i = 0; i < cuts.size(); ++i)
        {
            // One it has not: everything is inside.
            cuts[i] = i < d.cutCount ? objects.cuts()[d.firstCut + i] : ShadowCut{Vec3{}, -1.0f};
        }

        f.uniform4fv(cutCuts_, static_cast<GLsizei>(cuts.size()), &cuts[0].inward.x);
        f.uniform2f(cutPart_, static_cast<float>(d.from) / 255.0f, static_cast<float>(d.to) / 255.0f);

        const std::array<float, 16> model = {
            d.axes[0].x, d.axes[0].y, d.axes[0].z, 0.0f, d.axes[1].x, d.axes[1].y, d.axes[1].z, 0.0f,
            d.axes[2].x, d.axes[2].y, d.axes[2].z, 0.0f, d.origin.x,  d.origin.y,  d.origin.z,  1.0f};

        f.uniformMatrix4fv(cutModel_, 1, kFalse, model.data());
        bindModel(meshes_.mesh(d.mesh));
        drawLists(d, Lists::Whole);
    }

    f.useProgram(program_);
}

void ObjectPainter::bindModel(const ModelMesh& mesh)
{
    if (mesh.gpu == boundBuffers_)
    {
        return;
    }

    // The same model drawn again (a row of the cells' buildings, a model's parts) keeps its buffers.
    const Functions& f = *gl_;
    const Buffers& b = buffers_[mesh.gpu];

    boundBuffers_ = mesh.gpu;
    f.bindBuffer(kArrayBuffer, b.vertices);
    f.bindBuffer(kElementArrayBuffer, b.indices);

    const GLsizei stride = static_cast<GLsizei>(sizeof(MeshVertex));

    f.vertexAttribPointer(0, 3, kFloat, kFalse, stride, offsetPointer(offsetof(MeshVertex, x)));
    f.vertexAttribPointer(1, 3, kFloat, kFalse, stride, offsetPointer(offsetof(MeshVertex, nx)));
    f.vertexAttribPointer(2, 4, kFloat, kFalse, stride, offsetPointer(offsetof(MeshVertex, px)));
    f.vertexAttribPointer(3, 4, kFloat, kFalse, stride, offsetPointer(offsetof(MeshVertex, front)));
    f.vertexAttribPointer(4, 2, kFloat, kFalse, stride, offsetPointer(offsetof(MeshVertex, layer)));
}

void ObjectPainter::useModel(const ModernObjects& objects, const ModelDraw& d)
{
    const ModelMesh& mesh = meshes_.mesh(d.mesh);
    const Functions& f = *gl_;
    const std::array<float, 16> model = {d.axes[0].x, d.axes[0].y, d.axes[0].z, 0.0f,        d.axes[1].x, d.axes[1].y,
                                         d.axes[1].z, 0.0f,        d.axes[2].x, d.axes[2].y, d.axes[2].z, 0.0f,
                                         d.origin.x,  d.origin.y,  d.origin.z,  1.0f};

    f.uniformMatrix4fv(model_, 1, kFalse, model.data());
    f.uniform3f(eye_, d.eye.x, d.eye.y, d.eye.z);
    f.uniform3f(sun_, d.sun.x, d.sun.y, d.sun.z);

    const float shadowValue = d.shadow != ShadowMode::None ? 1.0f : 0.0f;
    const float biasValue = d.shadow != ShadowMode::None ? kShadowLayers : d.layers;

    if (shadowValue != shadowValue_)
    {
        f.uniform1f(shadowMode_, shadowValue);
        shadowValue_ = shadowValue;
    }

    if (biasValue != biasValue_)
    {
        f.uniform1f(bias_, biasValue);
        biasValue_ = biasValue;
    }

    const float sideValue = d.shadow != ShadowMode::None ? -1.0f : static_cast<float>(d.side);

    if (sideValue != sideValue_)
    {
        f.uniform1f(side_, sideValue);
        sideValue_ = sideValue;
    }

    const uint32_t partValue = static_cast<uint32_t>(d.from) << 8 | d.to;

    if (partValue != partValue_)
    {
        f.uniform2f(part_, static_cast<float>(d.from) / 255.0f, static_cast<float>(d.to) / 255.0f);
        partValue_ = partValue;
    }

    if (d.pointSize != pointValue_)
    {
        f.uniform1f(pointSize_, d.pointSize);
        pointValue_ = d.pointSize;
    }

    if (d.entryCount > 0 && (d.firstEntry != entriesFirst_ || d.entryCount > entriesCount_))
    {
        const std::span<const ShadeEntry> entries = objects.entries().subspan(d.firstEntry, d.entryCount);

        f.uniform4fv(entries_, static_cast<GLsizei>(entries.size()), &entries[0].kind);
        entriesFirst_ = d.firstEntry;
        entriesCount_ = d.entryCount;
    }

    bindModel(mesh);
}

void ObjectPainter::drawLists(const ModelDraw& d, Lists lists)
{
    const Functions& f = *gl_;
    const ModelMesh& mesh = meshes_.mesh(d.mesh);
    const Buffers& b = buffers_[mesh.gpu];

    const auto list = [&](GLenum mode, MeshList l, uint32_t count)
    {
        if (count > 0)
        {
            f.drawElements(mode, static_cast<GLsizei>(count), kUnsignedShort,
                           offsetPointer(size_t{b.first[l]} * sizeof(uint16_t)));
        }
    };

    const MeshLevel& level = meshes_.level(mesh, d.level);

    if (d.shadow == ShadowMode::List)
    {
        list(kTriangles, kListShadow, mesh.indexCount[kListShadow]);
        return;
    }

    if (lists == Lists::Sheer || d.shadow != ShadowMode::None)
    {
        list(kTriangles, kListSheer, level.ends[kListSheer]);
    }

    if (lists == Lists::Sheer)
    {
        return;
    }

    list(kTriangles, kListFaces, level.ends[kListFaces]);

    if ((d.levelFlags & data::kModelLevelDetail) != 0)
    {
        list(kTriangles, kListDetail, level.ends[kListDetail]);
    }

    if (d.shadow != ShadowMode::None)
    {
        return;
    }

    if ((d.levelFlags & data::kModelLevelLines) != 0)
    {
        list(kLines, kListLines, level.ends[kListLines]);
    }

    if (d.pointSize > 0.0f)
    {
        list(kPoints, kListLights, level.ends[kListLights]);
    }
}

} // namespace reborn::render::modern
