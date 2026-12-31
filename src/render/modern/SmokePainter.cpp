#include "render/modern/SmokePainter.h"

#include <new>

namespace reborn::render::modern
{

using namespace gl;

namespace
{
constexpr const char* kAttributes[] = {"position", "body", "info", "colour"};
constexpr const char* kVertex = "attribute vec3 position;\n"
                                "attribute vec4 body;\n" // the place in the round body, the place in the tile
                                "attribute vec2 info;\n" // the opacity, how high over the ground
                                "attribute vec4 colour;\n"
                                "uniform mat4 projection;\n"
                                "varying vec4 at;\n"
                                "varying vec2 dense;\n"
                                "varying vec4 tint;\n"
                                "void main()\n"
                                "{\n"
                                "    gl_Position = projection * vec4(position, 1.0);\n"
                                "    at = body;\n"
                                "    dense = info;\n"
                                "    tint = colour;\n"
                                "}\n";
// REBORN_SMOKE 1: soft; 2: strong (deeper billows, a second, finer layer of them).
constexpr const char* kFragment =
    "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
    "precision highp float;\n"
    "#else\n"
    "precision mediump float;\n"
    "#endif\n"
    "uniform sampler2D billows;\n"
    "uniform vec3 sun;\n"   // its direction in the view: right, down, towards the eye
    "uniform vec4 light;\n" // the side away from it, what the lit side has more, the least light
    "varying vec4 at;\n"
    "varying vec2 dense;\n"
    "varying vec4 tint;\n"
    "void main()\n"
    "{\n"
    "    vec4 n = texture2D(billows, at.zw);\n"
    "#if REBORN_SMOKE > 1\n"
    "    vec4 finer = texture2D(billows, at.zw * 2.7 + vec2(0.37, 0.11));\n"
    "    n = mix(n, finer, 0.3);\n"
    "    const float rough = 0.95;\n"
    "    const float deep = 1.5;\n"
    "    const float rim = 0.42;\n"
    "#else\n"
    "    const float rough = 0.75;\n"
    "    const float deep = 0.9;\n"
    "    const float rim = 0.6;\n"
    "#endif\n"
    "    float inside = 1.0 - dot(at.xy, at.xy);\n" // 1 in the middle, 0 at the rim
    "    if (dense.y < -250.0)\n" // a cloud's piece: its shade in its colour, its creases a little darker
    "    {\n"
    "        float strong = step(dense.y, -350.0);\n"
    "        float over = clamp(dense.y + mix(300.0, 400.0, strong), 0.0, 1.0);\n"
    "        float cloud = inside - (1.0 - n.a) * mix(0.55, 0.9, strong) * (1.0 - 0.45 * max(inside, 0.0));\n"
    "        float cover = dense.x * smoothstep(0.0, mix(0.8, 0.6, strong), cloud) * over;\n"
    "        fragmentColour = vec4(tint.rgb * (mix(0.95, 0.8, strong) + mix(0.09, 0.32, strong) * n.a) * cover, "
    "cover);\n"
    "        return;\n"
    "    }\n"
    "    if (dense.y < -150.0)\n" // a flame's piece: it flickers a little, covers less than it adds
    "    {\n"
    "        float hot = max(inside, 0.0);\n"
    "        float thick = dense.x * hot * hot * (0.75 + 0.45 * n.a);\n"
    "        fragmentColour = vec4(tint.rgb * thick, 0.8 * thick);\n"
    "        return;\n"
    "    }\n"
    "    if (dense.y < -50.0)\n" // (kMarkedBelow) the light in the air around a fire: added alone
    "    {\n"
    "        float near = max(inside, 0.0);\n"
    "        fragmentColour = vec4(tint.rgb * dense.x * near * near, 0.0);\n"
    "        return;\n"
    "    }\n"
    "    float body = inside - (1.0 - n.a) * rough * (1.0 - 0.45 * max(inside, 0.0));\n"
    "    float alpha = dense.x * smoothstep(0.0, rim, body) * clamp(dense.y, 0.0, 1.0);\n"
    "    if (alpha < 0.004)\n"
    "    {\n"
    "        discard;\n"
    "    }\n"
    // Thin smoke has no surface to light: its billows only thin it.
    "    vec2 slope = (n.rg * 2.0 - 1.0) * deep * smoothstep(0.15, 0.85, dense.x);\n"
    "    vec3 facing = vec3(at.xy + slope, 0.3 + sqrt(max(inside, 0.0)));\n"
    "    float towards = 0.5 + 0.5 * dot(normalize(facing), sun);\n"
    "    vec3 smoke = (tint.rgb * (1.0 - light.z) + light.z) * (light.x + light.y * towards * (0.55 + 0.45 * n.a));\n"
    // The fire: hot where it is thick, red and darker at its rim.
    "    float heat = clamp(0.7 * inside + 0.9 * (n.a - 0.5), 0.0, 1.0);\n"
    "    vec3 fire = mix(tint.rgb * vec3(0.75, 0.24, 0.08), tint.rgb * vec3(1.0, 0.82, 0.5), smoothstep(0.05, 0.6, "
    "heat));\n"
    "    fire += vec3(0.1, 0.22, 0.2) * smoothstep(0.6, 1.0, heat);\n"
    "    vec3 c = mix(smoke, fire, tint.a);\n"
    // The colour times the opacity; what glows covers less of what is behind it than it adds.
    "    fragmentColour = vec4(c * alpha, alpha * (1.0 - 0.25 * tint.a));\n"
    "}\n";
} // namespace

bool SmokePainter::create(const Functions& functions, Smoke look, char* log, size_t logSize)
{
    destroy();

    if (look == Smoke::Off)
    {
        return true;
    }

    gl_ = &functions;

    const Functions& f = functions;
    constexpr size_t kPixels = kBillowsTile * kBillowsTile;
    uint8_t* const rgba = new (std::nothrow) uint8_t[4 * kPixels];
    float* const work = new (std::nothrow) float[kPixels];

    program_ = rgba == nullptr || work == nullptr
                   ? 0
                   : makeProgram(f, kVertex, kFragment, kAttributes, 4, log, logSize,
                                 look == Smoke::Strong ? "#define REBORN_SMOKE 2\n" : "#define REBORN_SMOKE 1\n");

    if (program_ != 0)
    {
        projection_ = f.getUniformLocation(program_, "projection");
        sun_ = f.getUniformLocation(program_, "sun");
        light_ = f.getUniformLocation(program_, "light");
        f.useProgram(program_);
        f.uniform1i(f.getUniformLocation(program_, "billows"), 0);
        makeBillowsTile({rgba, 4 * kPixels}, {work, kPixels});
        f.genTextures(1, &tile_);
        f.activeTexture(kTexture0);
        f.bindTexture(kTexture2d, tile_);
        setSampling(f, Filter::Mipmaps, Wrap::Repeat);
        f.pixelStorei(kUnpackAlignment, 4);
        f.texImage2D(kTexture2d, 0, static_cast<GLint>(kRgba), static_cast<GLsizei>(kBillowsTile),
                     static_cast<GLsizei>(kBillowsTile), 0, kRgba, kUnsignedByte, rgba);
        f.generateMipmap(kTexture2d);

        std::array<uint16_t, 6 * kBatch> corners{};

        for (size_t i = 0; i < kBatch; ++i)
        {
            constexpr std::array<uint16_t, 6> kTwo{0, 1, 2, 0, 2, 3};

            for (size_t k = 0; k < kTwo.size(); ++k)
            {
                corners[6 * i + k] = static_cast<uint16_t>(4 * i + kTwo[k]);
            }
        }

        f.genBuffers(1, &indices_);
        f.bindBuffer(kElementArrayBuffer, indices_);
        f.bufferData(kElementArrayBuffer, static_cast<GLsizeiptr>(sizeof corners), corners.data(), kStaticDraw);
        f.bindBuffer(kElementArrayBuffer, 0);
    }

    delete[] rgba;
    delete[] work;

    if (program_ == 0)
    {
        destroy();
        return false;
    }

    return true;
}

void SmokePainter::destroy()
{
    if (gl_ == nullptr)
    {
        return;
    }

    const Functions& f = *gl_;

    if (program_ != 0)
    {
        f.deleteProgram(program_);
    }

    if (tile_ != 0)
    {
        f.deleteTextures(1, &tile_);
    }

    if (indices_ != 0)
    {
        f.deleteBuffers(1, &indices_);
    }

    stream_.destroy(f);
    program_ = tile_ = indices_ = 0;
    gl_ = nullptr;
}

void SmokePainter::draw(const SoftSmoke& smoke, const SmokeLight& light, const std::array<float, 16>& projection)
{
    if (program_ == 0 || smoke.count() == 0)
    {
        return;
    }

    const Functions& f = *gl_;

    f.useProgram(program_);
    f.uniformMatrix4fv(projection_, 1, kFalse, projection.data());
    f.uniform3f(sun_, light.sun.x, light.sun.y, light.sun.z);
    f.uniform4f(light_, light.dark, light.lit, light.least, 0.0f);
    f.activeTexture(kTexture0);
    f.bindTexture(kTexture2d, tile_);
    f.blendFunc(kOne, kOneMinusSrcAlpha); // the colours come times their opacity
    f.depthMask(kFalse);
    f.bindBuffer(kElementArrayBuffer, indices_);

    for (GLuint i = 0; i < 4; ++i)
    {
        f.enableVertexAttribArray(i);
    }

    constexpr GLsizei kStride = static_cast<GLsizei>(sizeof(SmokeVertex));

    for (size_t done = 0; done < smoke.count();)
    {
        const size_t left = smoke.count() - done;
        const size_t many = left < kBatch ? left : kBatch;

        for (size_t i = 0; i < many; ++i)
        {
            const std::span<const SmokeVertex, 4> corners = smoke.piece(done + i);

            for (size_t k = 0; k < corners.size(); ++k)
            {
                batch_[4 * i + k] = corners[k];
            }
        }

        stream_.write(f, kArrayBuffer, static_cast<GLsizeiptr>(4 * many * sizeof(SmokeVertex)), batch_.data(),
                      StreamBuffer::Data::Stays);
        f.vertexAttribPointer(0, 3, kFloat, kFalse, kStride, stream_.at(0));
        f.vertexAttribPointer(1, 4, kFloat, kFalse, kStride, stream_.at(3 * sizeof(float)));
        f.vertexAttribPointer(2, 2, kFloat, kFalse, kStride, stream_.at(7 * sizeof(float)));
        f.vertexAttribPointer(3, 4, kUnsignedByte, kTrue, kStride, stream_.at(9 * sizeof(float)));
        f.drawElements(kTriangles, static_cast<GLsizei>(6 * many), kUnsignedShort, nullptr);
        done += many;
    }

    for (GLuint i = 0; i < 4; ++i)
    {
        f.disableVertexAttribArray(i);
    }

    f.bindBuffer(kElementArrayBuffer, 0);
    f.bindBuffer(kArrayBuffer, 0);
    f.depthMask(kTrue);
}

} // namespace reborn::render::modern
