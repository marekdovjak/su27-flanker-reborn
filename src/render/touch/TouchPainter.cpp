#include "render/touch/TouchPainter.h"

namespace reborn::render::touch
{

using namespace gl;

namespace
{
constexpr const char* kVertexShader = "attribute vec2 position;\n"
                                      "attribute vec4 place;\n"
                                      "attribute vec2 edge;\n"
                                      "attribute vec4 fill;\n"
                                      "attribute vec4 line;\n"
                                      "varying vec4 vPlace;\n"
                                      "varying vec2 vEdge;\n"
                                      "varying vec4 vFill;\n"
                                      "varying vec4 vLine;\n"
                                      "void main()\n"
                                      "{\n"
                                      "    vPlace = place;\n"
                                      "    vEdge = edge;\n"
                                      "    vFill = fill;\n"
                                      "    vLine = line;\n"
                                      "    gl_Position = vec4(position, 0.0, 1.0);\n"
                                      "}\n";

// The distance to the box's edge in pixels gives the share of the pixel inside it, and inside its border's inner edge.
constexpr const char* kFragmentShader =
    "#ifdef GL_ES\n"
    "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
    "precision highp float;\n"
    "#else\n"
    "precision mediump float;\n"
    "#endif\n"
    "#endif\n"
    "varying vec4 vPlace;\n" // the place in the box, the box's half sizes
    "varying vec2 vEdge;\n"  // the corner's radius, the border's width
    "varying vec4 vFill;\n"
    "varying vec4 vLine;\n"
    "void main()\n"
    "{\n"
    "    vec2 beyond = abs(vPlace.xy) - vPlace.zw + vEdge.x;\n"
    "    float outside = length(max(beyond, 0.0)) + min(max(beyond.x, beyond.y), 0.0)"
    " - vEdge.x;\n"
    "    float whole = clamp(0.5 - outside, 0.0, 1.0);\n"
    "    float inner = clamp(0.5 - outside - vEdge.y, 0.0, 1.0);\n"
    "    vec4 inside = vec4(vFill.rgb * vFill.a, vFill.a);\n"
    "    vec4 border = vec4(vLine.rgb * vLine.a, vLine.a);\n"
    "    fragmentColour = inside * inner + border * (whole - inner);\n"
    "}\n";

constexpr const char* kAttributes[] = {"position", "place", "edge", "fill", "line"};
constexpr GLint kSizes[] = {2, 4, 2, 4, 4};
constexpr GLuint kAttributeCount = 5;
} // namespace

bool TouchPainter::create(const Functions& functions, char* log, size_t logSize)
{
    program_ = makeProgram(functions, kVertexShader, kFragmentShader, kAttributes, kAttributeCount, log, logSize);

    if (program_ == 0)
    {
        return false;
    }

    gl_ = &functions;
    gl_->genBuffers(1, &indices_);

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

    gl_->bindBuffer(kElementArrayBuffer, indices_);
    gl_->bufferData(kElementArrayBuffer, sizeof indices, indices.data(), kStaticDraw);
    gl_->bindBuffer(kElementArrayBuffer, 0);

    return true;
}

void TouchPainter::destroy()
{
    if (gl_ == nullptr)
    {
        return;
    }

    more_.destroy(*gl_);

    for (Kept& kept : kept_)
    {
        kept.stream.destroy(*gl_);
        kept.count = 0;
    }

    gl_->deleteBuffers(1, &indices_);
    gl_->deleteProgram(program_);
    indices_ = 0;
    program_ = 0;
    gl_ = nullptr;
}

// The shapes' corners into the buffer.
void TouchPainter::put(StreamBuffer& stream, std::span<const scene::TouchShape> shapes, int32_t width, int32_t height)
{
    const float perX = 2.0f / static_cast<float>(width);
    const float perY = 2.0f / static_cast<float>(height);
    float* out = batch_.data();

    for (const scene::TouchShape& s : shapes)
    {
        for (int32_t corner = 0; corner < 4; ++corner)
        {
            // A pixel more all round for the edge's share.
            const float along = (s.halfLong + 1.0f) * ((corner & 1) != 0 ? 1.0f : -1.0f);
            const float aside = (s.halfThick + 1.0f) * ((corner & 2) != 0 ? 1.0f : -1.0f);
            const float x = s.x + along * s.alongX - aside * s.alongY;
            const float y = s.y + along * s.alongY + aside * s.alongX;

            *out++ = x * perX - 1.0f;
            *out++ = 1.0f - y * perY;
            *out++ = along;
            *out++ = aside;
            *out++ = s.halfLong;
            *out++ = s.halfThick;
            *out++ = s.corner;
            *out++ = s.border;

            for (const float v : s.fill)
            {
                *out++ = v;
            }

            for (const float v : s.line)
            {
                *out++ = v;
            }
        }
    }

    stream.write(*gl_, kArrayBuffer, static_cast<GLsizeiptr>(shapes.size() * 4 * kFloats * sizeof(float)),
                 batch_.data(), StreamBuffer::Data::Passes);
}

void TouchPainter::draw(std::span<const scene::TouchShape> shapes, int32_t width, int32_t height)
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
    f.bindBuffer(kElementArrayBuffer, indices_);

    for (size_t first = 0; first < shapes.size(); first += kBatch)
    {
        const size_t count = shapes.size() - first < kBatch ? shapes.size() - first : kBatch;
        const std::span<const scene::TouchShape> now = shapes.subspan(first, count);
        Kept* const kept = first / kBatch < kKept ? &kept_[first / kBatch] : nullptr;
        StreamBuffer& stream = kept != nullptr ? kept->stream : more_;
        bool same = kept != nullptr && kept->count == count && kept->width == width && kept->height == height;

        for (size_t i = 0; same && i < count; ++i)
        {
            same = kept->shapes[i] == now[i];
        }

        if (!same)
        {
            put(stream, now, width, height);
        }

        stream.bind(f, kArrayBuffer);

        if (kept != nullptr && !same)
        {
            kept->width = width;
            kept->height = height;
            kept->count = count;

            for (size_t i = 0; i < count; ++i)
            {
                kept->shapes[i] = now[i];
            }
        }

        size_t offset = 0;

        for (GLuint i = 0; i < kAttributeCount; ++i)
        {
            f.vertexAttribPointer(i, kSizes[i], kFloat, kFalse, kFloats * sizeof(float),
                                  stream.at(offset * sizeof(float)));
            f.enableVertexAttribArray(i);
            offset += static_cast<size_t>(kSizes[i]);
        }

        f.drawElements(kTriangles, static_cast<GLsizei>(count * 6), kUnsignedShort, nullptr);
    }

    for (GLuint i = 0; i < kAttributeCount; ++i)
    {
        f.disableVertexAttribArray(i);
    }

    f.disable(kBlend);
    f.bindBuffer(kElementArrayBuffer, 0);
    f.bindBuffer(kArrayBuffer, 0);
}

} // namespace reborn::render::touch
