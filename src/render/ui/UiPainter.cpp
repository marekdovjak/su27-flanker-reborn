#include "render/ui/UiPainter.h"

namespace reborn::render::ui
{

using namespace gl;
using reborn::ui::Box;
using reborn::ui::GlyphAtlas;
using reborn::ui::Shape;

namespace
{
constexpr const char* kVertexShader = "attribute vec2 position;\n"
                                      "attribute vec4 place;\n"
                                      "attribute vec2 edge;\n"
                                      "attribute vec4 fill;\n"
                                      "attribute vec4 line;\n"
                                      "attribute vec2 letter;\n"
                                      "varying vec4 vPlace;\n"
                                      "varying vec2 vEdge;\n"
                                      "varying vec4 vFill;\n"
                                      "varying vec4 vLine;\n"
                                      "varying vec2 vLetter;\n"
                                      "void main()\n"
                                      "{\n"
                                      "    vPlace = place;\n"
                                      "    vEdge = edge;\n"
                                      "    vFill = fill;\n"
                                      "    vLine = line;\n"
                                      "    vLetter = letter;\n"
                                      "    gl_Position = vec4(position, 0.0, 1.0);\n"
                                      "}\n";

// A box by the distance to its edge as the touch controls' (touch.md "The picture"); a radius of -1 is a letter (its
// share of the pixel in the texture), -2 a slope (place.y the distance below its line),
// -3 a slow change of colour: a step of the target's 8 bits is wide there and seen as a stripe, so each pixel is moved
// by up to half a step, by its place alone (a still picture stays still).
constexpr const char* kFragmentShader =
    "#ifdef GL_ES\n"
    "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
    "precision highp float;\n"
    "#else\n"
    "precision mediump float;\n"
    "#endif\n"
    "#endif\n"
    "uniform sampler2D letters;\n"
    "varying vec4 vPlace;\n"
    "varying vec2 vEdge;\n"
    "varying vec4 vFill;\n"
    "varying vec4 vLine;\n"
    "varying vec2 vLetter;\n"
    "void main()\n"
    "{\n"
    "    vec4 inside = vec4(vFill.rgb * vFill.a, vFill.a);\n"
    "    float drawn = texture2D(letters, vLetter).r;\n"
    "    if (vEdge.x < -2.5)\n"
    "    {\n"
    "        float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));\n"
    "        float other = fract(52.9829189 * fract(dot(gl_FragCoord.yx + 17.0, vec2(0.06711056, 0.00583715))));\n"
    "        float through = clamp(16.0 * vFill.a * (1.0 - vFill.a), 0.0, 1.0);\n"
    // Some GPUs round what is under it, times what the alpha leaves of it, before they add: the alpha's own noise.
    "        fragmentColour = inside + vec4(vec3(noise - 0.5), 3.0 * (other - 0.5) * through) / 255.0;\n"
    "    }\n"
    "    else if (vEdge.x < -1.5)\n"
    "    {\n"
    "        fragmentColour = inside * clamp(vPlace.y + 0.5, 0.0, 1.0);\n"
    "    }\n"
    "    else if (vEdge.x < -0.5)\n"
    "    {\n"
    "        fragmentColour = inside * drawn;\n"
    "    }\n"
    "    else\n"
    "    {\n"
    "        vec2 beyond = abs(vPlace.xy) - vPlace.zw + vEdge.x;\n"
    "        float outside = length(max(beyond, 0.0)) + min(max(beyond.x, beyond.y), 0.0) - vEdge.x;\n"
    "        float whole = clamp(0.5 - outside, 0.0, 1.0);\n"
    "        float inner = clamp(0.5 - outside - vEdge.y, 0.0, 1.0);\n"
    "        vec4 border = vec4(vLine.rgb * vLine.a, vLine.a);\n"
    // The border lies over the fill, so that a faint one is seen on a faint panel.
    "        float edge = whole - inner;\n"
    "        fragmentColour = inside * whole * (1.0 - border.a * edge) + border * edge;\n"
    "    }\n"
    "}\n";

constexpr const char* kAttributes[] = {"position", "place", "edge", "fill", "line", "letter"};
constexpr GLint kSizes[] = {2, 4, 2, 4, 4, 2};
constexpr GLuint kAttributeCount = 6;

int32_t wholeOf(float v)
{
    const int32_t whole = static_cast<int32_t>(v);

    return static_cast<float>(whole) > v ? whole - 1 : whole;
}

// Of 0 or more, by Newton's steps (no <cmath> in the portable code): near enough for a line's length in pixels.
float squareRoot(float value)
{
    if (!(value > 0.0f))
    {
        return 0.0f;
    }

    float root = value > 1.0f ? value : 1.0f;

    for (int i = 0; i < 40; ++i)
    {
        const float next = (root + value / root) / 2.0f;

        if (!(next < root))
        {
            break;
        }

        root = next;
    }

    return root;
}
} // namespace

bool UiPainter::create(const Functions& functions, char* log, size_t logSize)
{
    program_ = makeProgram(functions, kVertexShader, kFragmentShader, kAttributes, kAttributeCount, log, logSize);

    if (program_ == 0)
    {
        return false;
    }

    gl_ = &functions;

    const Functions& f = *gl_;

    f.useProgram(program_);
    f.uniform1i(f.getUniformLocation(program_, "letters"), 0);
    f.genBuffers(1, &vertices_);
    f.genBuffers(1, &indices_);

    static_assert(kBatch * 4 <= 0x10000);
    std::array<uint16_t, kBatch * 6> indices{};

    for (size_t i = 0; i < kBatch; ++i)
    {
        constexpr std::array<uint16_t, 6> kQuad{0, 1, 2, 2, 1, 3};

        for (size_t k = 0; k < kQuad.size(); ++k)
        {
            indices[i * 6 + k] = static_cast<uint16_t>(i * 4 + kQuad[k]);
        }
    }

    f.bindBuffer(kElementArrayBuffer, indices_);
    f.bufferData(kElementArrayBuffer, sizeof indices, indices.data(), kStaticDraw);
    f.bindBuffer(kElementArrayBuffer, 0);

    f.genTextures(1, &texture_);
    f.activeTexture(kTexture0);
    f.bindTexture(kTexture2d, texture_);
    setSampling(f, Filter::Nearest, Wrap::ClampToEdge); // each letter is drawn at its own size, pixel on pixel
    f.pixelStorei(kUnpackAlignment, 1);
    atlas_.clear();
    f.texImage2D(kTexture2d, 0, static_cast<GLint>(f.singleChannelFormat), kAtlasSide, kAtlasSide, 0,
                 f.singleChannelFormat, kUnsignedByte, pixels_.data());
    f.bindTexture(kTexture2d, 0);

    int32_t first = 0;
    int32_t last = 0;

    atlas_.takeChanged(first, last);

    return true;
}

void UiPainter::destroy()
{
    if (gl_ == nullptr)
    {
        return;
    }

    gl_->deleteBuffers(1, &vertices_);
    gl_->deleteBuffers(1, &indices_);
    gl_->deleteTextures(1, &texture_);
    gl_->deleteProgram(program_);
    vertices_ = 0;
    indices_ = 0;
    texture_ = 0;
    program_ = 0;
    gl_ = nullptr;
}

// A line is a box with round ends, turned: the shader is given each corner's place along and across it. What is outside
// the clip is not cut: the canvas leaves out only lines wholly outside it.
void UiPainter::putLine(const Shape& shape, float* out) const
{
    const float dx = shape.x1 - shape.box.x;
    const float dy = shape.y1 - shape.box.y;
    const float length = squareRoot(dx * dx + dy * dy);
    const float alongX = length > 0.0f ? dx / length : 1.0f;
    const float alongY = length > 0.0f ? dy / length : 0.0f;

    // A thinner line than a pixel is a pixel wide, and fainter.
    const float wide = shape.size < 1.0f ? 1.0f : shape.size;
    const float alpha = shape.top.a * (shape.size < 1.0f ? shape.size : 1.0f);
    const float halfAlong = length / 2.0f + wide / 2.0f;
    const float halfAcross = wide / 2.0f;

    for (int corner = 0; corner < 4; ++corner)
    {
        const float along = ((corner & 1) != 0 ? 1.0f : -1.0f) * (halfAlong + 1.0f);
        const float across = ((corner & 2) != 0 ? 1.0f : -1.0f) * (halfAcross + 1.0f);
        const float x = shape.box.x + dx / 2.0f + alongX * along - alongY * across;
        const float y = shape.box.y + dy / 2.0f + alongY * along + alongX * across;
        const float corners[kFloats] = {x * perX_ - 1.0f, 1.0f - y * perY_, along,       across,
                                        halfAlong,        halfAcross,       halfAcross,  0.0f,
                                        shape.top.r,      shape.top.g,      shape.top.b, alpha};

        for (const float value : corners)
        {
            *out++ = value;
        }
    }
}

void UiPainter::putTriangle(const Shape& shape, float* out) const
{
    const float places[4][2] = {
        {shape.box.x, shape.box.y}, {shape.x1, shape.y1}, {shape.x2, shape.y2}, {shape.x2, shape.y2}};

    for (const auto& place : places)
    {
        // As a slope whose line is far above.
        const float corners[kFloats] = {place[0] * perX_ - 1.0f,
                                        1.0f - place[1] * perY_,
                                        0.0f,
                                        16.0f,
                                        0.0f,
                                        0.0f,
                                        -2.0f,
                                        0.0f,
                                        shape.top.r,
                                        shape.top.g,
                                        shape.top.b,
                                        shape.top.a};

        for (const float value : corners)
        {
            *out++ = value;
        }
    }
}

bool UiPainter::put(const Shape& shape, float* out)
{
    if (shape.kind == Shape::Kind::Line)
    {
        putLine(shape, out);
        return true;
    }

    if (shape.kind == Shape::Kind::Triangle)
    {
        putTriangle(shape, out);
        return true;
    }

    // The corners' places before the clip, and what goes from corner to corner.
    Box box = shape.box;
    float radius = shape.radius;
    GlyphAtlas::Glyph glyph;

    if (shape.kind == Shape::Kind::Letter)
    {
        const float quarters = shape.box.x * static_cast<float>(GlyphAtlas::kPhases);
        const int32_t pen = wholeOf(quarters + 0.5f);
        const int32_t whole = wholeOf(static_cast<float>(pen) / static_cast<float>(GlyphAtlas::kPhases));
        const uint32_t phase = static_cast<uint32_t>(pen - whole * static_cast<int32_t>(GlyphAtlas::kPhases));

        if (!atlas_.find(shape.letter, shape.size, shape.weight, phase, glyph))
        {
            full_ = true;
            return false;
        }

        box = {static_cast<float>(whole + glyph.left), static_cast<float>(wholeOf(shape.box.y + 0.5f) + glyph.top),
               static_cast<float>(glyph.width), static_cast<float>(glyph.height)};
        radius = -1.0f;
    }
    else if (shape.kind == Shape::Kind::Slope)
    {
        const float high = shape.box.y < shape.rightY ? shape.box.y : shape.rightY;

        box = {shape.box.x, high - 1.0f, shape.box.w, shape.box.bottom() - high + 1.0f};
        radius = -2.0f;
    }
    else if (shape.slow)
    {
        radius = -3.0f;
    }
    else
    {
        const float half = (box.w < box.h ? box.w : box.h) / 2.0f;

        radius = radius < half ? radius : half;

        // A box whose edges lie on whole pixels stays sharp; a rounded one takes a pixel more for the edge's share.
        box = {box.x - 1.0f, box.y - 1.0f, box.w + 2.0f, box.h + 2.0f};
    }

    const Box seen = reborn::ui::intersection(box, shape.clip);

    if (seen.w <= 0.0f || seen.h <= 0.0f)
    {
        return false;
    }

    const float middleX = shape.box.x + shape.box.w / 2.0f;
    const float middleY = shape.box.y + shape.box.h / 2.0f;

    for (int corner = 0; corner < 4; ++corner)
    {
        const float x = (corner & 1) != 0 ? seen.right() : seen.x;
        const float y = (corner & 2) != 0 ? seen.bottom() : seen.y;

        *out++ = x * perX_ - 1.0f;
        *out++ = 1.0f - y * perY_;

        const float across = shape.box.w > 0.0f ? (x - shape.box.x) / shape.box.w : 0.0f;

        if (shape.kind == Shape::Kind::Slope)
        {
            *out++ = 0.0f;
            *out++ = y - (shape.box.y + (shape.rightY - shape.box.y) * across);
        }
        else
        {
            *out++ = x - middleX;
            *out++ = y - middleY;
        }

        *out++ = shape.box.w / 2.0f;
        *out++ = shape.box.h / 2.0f;
        *out++ = radius;
        *out++ = shape.border;

        float down = shape.across ? across : shape.box.h > 0.0f ? (y - shape.box.y) / shape.box.h : 0.0f;

        down = down < 0.0f ? 0.0f : down > 1.0f ? 1.0f : down;

        const auto between = [down](float a, float b) { return a + (b - a) * down; };
        const bool letter = shape.kind == Shape::Kind::Letter;

        *out++ = letter ? shape.top.r : between(shape.top.r, shape.bottom.r);
        *out++ = letter ? shape.top.g : between(shape.top.g, shape.bottom.g);
        *out++ = letter ? shape.top.b : between(shape.top.b, shape.bottom.b);
        *out++ = letter ? shape.top.a : between(shape.top.a, shape.bottom.a);
        *out++ = shape.line.r;
        *out++ = shape.line.g;
        *out++ = shape.line.b;
        *out++ = shape.line.a;

        constexpr float kTexel = 1.0f / static_cast<float>(kAtlasSide);

        *out++ = (static_cast<float>(glyph.x) + x - box.x) * kTexel;
        *out++ = (static_cast<float>(glyph.y) + y - box.y) * kTexel;
    }

    return true;
}

void UiPainter::upload()
{
    int32_t first = 0;
    int32_t last = 0;

    atlas_.takeChanged(first, last);

    if (first != last)
    {
        gl_->pixelStorei(kUnpackAlignment, 1);
        gl_->texSubImage2D(kTexture2d, 0, 0, first, kAtlasSide, last - first, gl_->singleChannelFormat, kUnsignedByte,
                           pixels_.data() + static_cast<size_t>(first) * static_cast<size_t>(kAtlasSide));
    }
}

void UiPainter::flush(size_t count)
{
    if (count == 0)
    {
        return;
    }

    const Functions& f = *gl_;

    upload();
    streamData(f, kArrayBuffer, static_cast<GLsizeiptr>(count * 4 * kFloats * sizeof(float)), batch_.data());

    size_t offset = 0;

    for (GLuint i = 0; i < kAttributeCount; ++i)
    {
        f.vertexAttribPointer(i, kSizes[i], kFloat, kFalse, kFloats * sizeof(float),
                              reinterpret_cast<const void*>(offset * sizeof(float)));
        f.enableVertexAttribArray(i);
        offset += static_cast<size_t>(kSizes[i]);
    }

    f.drawElements(kTriangles, static_cast<GLsizei>(count * 6), kUnsignedShort, nullptr);
}

void UiPainter::draw(std::span<const Shape> shapes, int32_t width, int32_t height)
{
    if (gl_ == nullptr || shapes.empty() || width <= 0 || height <= 0)
    {
        return;
    }

    const Functions& f = *gl_;

    f.viewport(0, 0, width, height);
    f.disable(kDepthTest);
    f.disable(kStencilTest);
    f.disable(kScissorTest);
    f.disable(kCullFace);
    f.colorMask(kTrue, kTrue, kTrue, kTrue);
    f.enable(kBlend);
    f.blendEquation(kFuncAdd);
    f.blendFunc(kOne, kOneMinusSrcAlpha); // the shader's colours are multiplied by their alpha
    f.useProgram(program_);
    f.activeTexture(kTexture0);
    f.bindTexture(kTexture2d, texture_);
    f.bindBuffer(kArrayBuffer, vertices_);
    f.bindBuffer(kElementArrayBuffer, indices_);
    perX_ = 2.0f / static_cast<float>(width);
    perY_ = 2.0f / static_cast<float>(height);

    size_t count = 0;

    for (const Shape& shape : shapes)
    {
        full_ = false;

        float* const out = batch_.data() + count * 4 * kFloats;
        bool seen = put(shape, out);

        if (full_)
        {
            // What is in the batch is drawn with the letters as they are; then they begin anew.
            flush(count);
            count = 0;
            atlas_.clear();
            seen = put(shape, batch_.data());
        }

        count += seen ? 1 : 0;

        if (count == kBatch)
        {
            flush(count);
            count = 0;
        }
    }

    flush(count);

    for (GLuint i = 0; i < kAttributeCount; ++i)
    {
        f.disableVertexAttribArray(i);
    }

    f.disable(kBlend);
    f.bindTexture(kTexture2d, 0);
    f.bindBuffer(kElementArrayBuffer, 0);
    f.bindBuffer(kArrayBuffer, 0);
}

} // namespace reborn::render::ui
