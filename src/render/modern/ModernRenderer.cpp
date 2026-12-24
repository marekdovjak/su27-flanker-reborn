#include "render/modern/ModernRenderer.h"

#include "scene/FrameSnapshot.h"
#include "scene/OverlayData.h"
#include "scene/PictureLooks.h"

namespace reborn::render::modern
{

using namespace gl;

namespace
{

// The fragment shaders' precision: high where the driver has it in fragments (the target's pixel coordinates and
// the colours exact on large targets), else medium (OpenGL ES 2.0's least).
#define REBORN_FRAGMENT_PRECISION                                                                                      \
    "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"                                                                              \
    "precision highp float;\n"                                                                                         \
    "#else\n"                                                                                                          \
    "precision mediump float;\n"                                                                                       \
    "#endif\n"

// The backdrop: triangles in the target's pixels (from the top left), each corner's two colours and the pattern's
// four rows. A pixel takes the colour where its bit (column & 3 of row & 3, the rows from the target's top) is set,
// the second colour where it is clear; the smooth look's rows are all set.
constexpr const char* kBackdropAttributes[] = {"position", "colour", "colour2", "rows"};
constexpr const char* kBackdropVertex = "attribute vec2 position;\n"
                                        "attribute vec3 colour;\n"
                                        "attribute vec3 colour2;\n"
                                        "attribute vec4 rows;\n"
                                        "uniform vec2 size;\n"
                                        "varying vec3 shade;\n"
                                        "varying vec3 shade2;\n"
                                        "varying vec4 pattern;\n"
                                        "void main()\n"
                                        "{\n"
                                        "    shade = colour;\n"
                                        "    shade2 = colour2;\n"
                                        "    pattern = rows;\n"
                                        "    gl_Position = vec4(position.x * 2.0 / size.x - 1.0, 1.0 - position.y * "
                                        "2.0 / size.y, 0.0, 1.0);\n"
                                        "}\n";
constexpr const char* kBackdropFragment = REBORN_FRAGMENT_PRECISION
    "uniform vec2 size;\n"
    "varying vec3 shade;\n"
    "varying vec3 shade2;\n"
    "varying vec4 pattern;\n"
    "void main()\n"
    "{\n"
    "    float column = mod(floor(gl_FragCoord.x), 4.0);\n"
    "    float row = mod(size.y - 1.0 - floor(gl_FragCoord.y), 4.0);\n"
    "    float bits = floor(dot(pattern, vec4(equal(vec4(row), vec4(0.0, 1.0, 2.0, 3.0)))) + 0.5);\n"
    "    float bit = mod(floor(bits / exp2(column)), 2.0);\n"
    "    fragmentColour = vec4(mix(shade2, shade, bit), 1.0);\n"
    "}\n";

// The sun: a quad in the target's pixels; its texture's red the frame index (index / 255), alpha 0 in a gap; the
// colour from the frame's palette (256 x 1), as the frame presenter reads it.
constexpr const char* kSunAttributes[] = {"position", "texel"};
constexpr const char* kSunVertex = "attribute vec2 position;\n"
                                   "attribute vec2 texel;\n"
                                   "uniform vec2 size;\n"
                                   "varying vec2 place;\n"
                                   "void main()\n"
                                   "{\n"
                                   "    place = texel;\n"
                                   "    gl_Position = vec4(position.x * 2.0 / size.x - 1.0, 1.0 - position.y * 2.0 / "
                                   "size.y, 0.0, 1.0);\n"
                                   "}\n";
constexpr const char* kSunFragment =
    REBORN_FRAGMENT_PRECISION "uniform sampler2D picture;\n"
                              "uniform sampler2D palette;\n"
                              "varying vec2 place;\n"
                              "void main()\n"
                              "{\n"
                              "    vec4 texel = texture2D(picture, place);\n"
                              "    if (texel.a < 0.5)\n"
                              "    {\n"
                              "        discard;\n"
                              "    }\n"
                              "    fragmentColour = texture2D(palette, vec2((texel.r * 255.0 + 0.5) / 256.0, 0.5));\n"
                              "}\n";

#undef REBORN_FRAGMENT_PRECISION

// The most sides of the sun's picture kept.
constexpr int32_t kMaxSunSide = 256;

const void* offsetPointer(size_t bytes)
{
    return reinterpret_cast<const void*>(static_cast<uintptr_t>(bytes));
}

} // namespace

bool ModernRenderer::create(const Functions& functions, char* log, size_t logSize)
{
    destroy();
    gl_ = &functions;
    const Functions& f = functions;
    char ownLog[512] = {};
    if (log == nullptr || logSize == 0)
    {
        log = ownLog;
        logSize = sizeof ownLog;
    }
    backdropProgram_ = makeProgram(f, kBackdropVertex, kBackdropFragment, kBackdropAttributes, 4, log, logSize);
    sunProgram_ = backdropProgram_ == 0 ? 0 : makeProgram(f, kSunVertex, kSunFragment, kSunAttributes, 2, log, logSize);
    if (backdropProgram_ == 0 || sunProgram_ == 0 || !overlay_.create(f, log, logSize))
    {
        destroy();
        return false;
    }
    if (!ground_.create(f, log, logSize) || !painter_.create(f, log, logSize))
    {
        destroy();
        return false;
    }
    backdropSize_ = f.getUniformLocation(backdropProgram_, "size");
    sunSize_ = f.getUniformLocation(sunProgram_, "size");
    f.useProgram(sunProgram_);
    f.uniform1i(f.getUniformLocation(sunProgram_, "picture"), 0);
    f.uniform1i(f.getUniformLocation(sunProgram_, "palette"), 1);
    f.genBuffers(1, &backdropBuffer_);
    f.genBuffers(1, &sunBuffer_);
    f.genTextures(1, &sunTexture_);
    f.genTextures(1, &paletteTexture_);
    f.activeTexture(kTexture0 + 1);
    f.bindTexture(kTexture2d, paletteTexture_);
    setSampling(f, Filter::Nearest, Wrap::ClampToEdge);
    f.activeTexture(kTexture0);
    f.bindTexture(kTexture2d, sunTexture_);
    setSampling(f, Filter::Nearest, Wrap::ClampToEdge);
    paletteSet_ = false;
    return true;
}

void ModernRenderer::destroy()
{
    if (gl_ == nullptr)
    {
        return;
    }
    const Functions& f = *gl_;
    painter_.destroy();
    objects_.setModels(nullptr, nullptr, nullptr);
    ground_.destroy();
    overlay_.destroy();
    if (backdropProgram_ != 0)
    {
        f.deleteProgram(backdropProgram_);
    }
    if (sunProgram_ != 0)
    {
        f.deleteProgram(sunProgram_);
    }
    for (GLuint* buffer : {&backdropBuffer_, &sunBuffer_})
    {
        if (*buffer != 0)
        {
            f.deleteBuffers(1, buffer);
        }
    }
    for (GLuint* texture : {&sunTexture_, &paletteTexture_})
    {
        if (*texture != 0)
        {
            f.deleteTextures(1, texture);
        }
    }
    backdropProgram_ = sunProgram_ = backdropBuffer_ = sunBuffer_ = sunTexture_ = paletteTexture_ = 0;
    sunWidth_ = sunHeight_ = 0;
    gl_ = nullptr;
}

void ModernRenderer::setTables(const data::PictureTables& tables)
{
    tables_ = tables;
    haveTables_ = scene::horizonSkyBand(tables_) != nullptr;
    painter_.setTables(tables_);
    ground_.setTables(tables_);
}

void ModernRenderer::setObjectModels(const scene::ObjectModels* models, sim::MapFiles* map)
{
    painter_.setModels(models);
    objects_.setModels(models, models != nullptr ? &painter_.meshes() : nullptr, &tables_);
    objects_.setMap(map);
}

void ModernRenderer::setSunPicture(const SunPicture& picture)
{
    sunWidth_ = sunHeight_ = 0;
    const size_t pixels = static_cast<size_t>(picture.width) * static_cast<size_t>(picture.height);
    if (gl_ == nullptr || picture.width <= 0 || picture.height <= 0 || picture.width > kMaxSunSide ||
        picture.height > kMaxSunSide || picture.indices.size() < pixels || picture.drawn.size() < pixels)
    {
        return;
    }
    std::array<uint8_t, static_cast<size_t>(kMaxSunSide) * kMaxSunSide * 4> rgba{};
    for (size_t i = 0; i < pixels; ++i)
    {
        rgba[i * 4] = picture.indices[i];
        rgba[i * 4 + 3] = picture.drawn[i] != 0 ? 255 : 0;
    }
    const Functions& f = *gl_;
    f.activeTexture(kTexture0);
    f.bindTexture(kTexture2d, sunTexture_);
    f.pixelStorei(kUnpackAlignment, 4);
    f.texImage2D(kTexture2d, 0, static_cast<GLint>(kRgba), picture.width, picture.height, 0, kRgba, kUnsignedByte,
                 rgba.data());
    sunWidth_ = picture.width;
    sunHeight_ = picture.height;
    sunHotX_ = picture.hotX;
    sunHotY_ = picture.hotY;
}

data::Rgb ModernRenderer::skyColour(const scene::FrameSnapshot& snapshot) const
{
    if (!haveTables_ || !snapshot.viewDrawn)
    {
        return {};
    }
    return scene::bandColour(tables_, *scene::horizonSkyBand(tables_), snapshot.palette);
}

void ModernRenderer::setPalette(const data::FramePalette& palette)
{
    if (paletteSet_ && palette == palette_)
    {
        return;
    }
    std::array<uint8_t, 256 * 4> rgba{};
    for (size_t i = 0; i < palette.size(); ++i)
    {
        rgba[i * 4] = palette[i].r;
        rgba[i * 4 + 1] = palette[i].g;
        rgba[i * 4 + 2] = palette[i].b;
        rgba[i * 4 + 3] = 255;
    }
    const Functions& f = *gl_;
    f.activeTexture(kTexture0 + 1);
    f.bindTexture(kTexture2d, paletteTexture_);
    f.pixelStorei(kUnpackAlignment, 4);
    f.texImage2D(kTexture2d, 0, static_cast<GLint>(kRgba), 256, 1, 0, kRgba, kUnsignedByte, rgba.data());
    f.activeTexture(kTexture0);
    palette_ = palette;
    paletteSet_ = true;
}

void ModernRenderer::draw(const scene::FrameSnapshot& snapshot, int64_t sinceStepUs, int32_t width, int32_t height)
{
    report_ = DrawReport{};
    // The objects' poses and the camera for the picture's moment (the snapshot's own with the smooth motion off).
    motion_.refresh(snapshot, sinceStepUs);
    if (gl_ == nullptr || width <= 0 || height <= 0)
    {
        return;
    }
    const Functions& f = *gl_;
    f.viewport(0, 0, width, height);
    f.disable(kScissorTest);
    f.disable(kDepthTest);
    f.disable(kCullFace);
    f.disable(kBlend);
    f.colorMask(kTrue, kTrue, kTrue, kTrue);
    f.depthMask(kTrue);
    // The map and the clock: no world of their own here; their kept pictures (classic flat's) under the overlay.
    const bool flatView = snapshot.view == scene::ViewKind::Map || snapshot.view == scene::ViewKind::Clock;
    const data::Rgb sky = flatView ? data::Rgb{} : skyColour(snapshot);
    overlay_.setBackground(flatView ? background_ : std::span<const uint8_t>(), backgroundVersion_);
    f.clearColor(static_cast<GLfloat>(sky.r) / 255.0f, static_cast<GLfloat>(sky.g) / 255.0f,
                 static_cast<GLfloat>(sky.b) / 255.0f, 1.0f);
    clearDepth(f, 1.0f);
    f.clear(kColorBufferBit | kDepthBufferBit);

    ModernCamera camera;
    if (flatView)
    {
        drawOverlay(nullptr, snapshot, width, height);
        return;
    }
    if (!haveTables_ || !snapshot.viewDrawn ||
        !camera.place(motion_.camera(), CameraTarget{width, height, fieldOfView_}))
    {
        drawOverlay(nullptr, snapshot, width, height); // the overlay without a world (its HUD where the list has it)
        return;
    }
    if (motion_.cameraMade())
    {
        camera.refine(motion_.cameraPose());
    }
    report_.placed = true;

    // The backdrop and the sun, behind everything: no depth.
    drawBackdrop(camera, snapshot);
    drawSun(camera, snapshot);

    // The parts' CPU times (the report's) by the clock given.
    uint64_t mark = clock_ != nullptr ? clock_() : 0;
    const auto lap = [&](int64_t& out)
    {
        if (clock_ != nullptr)
        {
            const uint64_t now = clock_();
            out = static_cast<int64_t>(now - mark);
            mark = now;
        }
    };

    // The objects of the picture, and the palette they are shaded through.
    objects_.setLook(look_);
    objects_.build(snapshot, camera, &motion_);
    lap(report_.objectsUs);
    report_.objects = objects_.report();
    const bool objects = !objects_.draws().empty() || !objects_.marks().empty() || !objects_.trailVertices().empty();
    if (objects)
    {
        setPalette(snapshot.palette);
    }
    const sim::TimeOfDayState& day = motion_.report().smoothed ? motion_.timeOfDay() : snapshot.timeOfDay;
    const ObjectPainter::Light light{static_cast<float>(day.ambient), static_cast<float>(day.sunLight)};

    // The 3D world's depth passes, the farthest first, each with its own cleared depth: the ground, then the
    // objects.
    ground_.prepare(camera, motion_.camera(), snapshot, completeGround_);
    lap(report_.groundUs);
    report_.depthPasses = depthPasses(kNear, kFar, depthBits_, report_.passes);
    for (size_t i = 0; i < report_.depthPasses; ++i)
    {
        f.clear(kDepthBufferBit);
        ground_.draw(camera, snapshot, report_.passes[i]);
        if (objects)
        {
            painter_.draw(objects_, camera, report_.passes[i], look_, light, paletteTexture_, stencilBits_ > 0);
        }
    }
    f.disable(kDepthTest);
    f.disable(kBlend);
    report_.ground = ground_.report();
    lap(report_.passesUs);

    // The 2D overlay over the world.
    drawOverlay(&camera, snapshot, width, height);
    lap(report_.overlayUs);
}

void ModernRenderer::drawOverlay(const ModernCamera* camera, const scene::FrameSnapshot& snapshot, int32_t width,
                                 int32_t height)
{
    if (overlayList_ == nullptr || overlayData_ == nullptr || !overlayData_->loaded)
    {
        return;
    }
    // The HUD anchored where its aircraft's nose is projected, its attitude the step's moved by the aircraft's turn
    // to the picture's moment (none with the smooth motion off).
    const scene::HudRecord& hud = overlayList_->hud();
    HudShift shift{};
    bool anchored = false;
    scene::HudAttitude attitude = scene::hudAttitude(hud.inputs);
    for (size_t i = 0; camera != nullptr && hud.drawn && i < snapshot.objectCount; ++i)
    {
        if (snapshot.objects[i].id != hud.subjectId)
        {
            continue;
        }
        const bool smoothed = motion_.report().smoothed && i < motion_.objectCount();
        Vec3 nose{static_cast<float>(snapshot.objects[i].drawn.axes.axis[0].x),
                  static_cast<float>(snapshot.objects[i].drawn.axes.axis[0].y),
                  static_cast<float>(snapshot.objects[i].drawn.axes.axis[0].z)};
        if (smoothed)
        {
            const scene::smooth::Axes3d& moment = motion_.object(i).axes;
            nose =
                Vec3{static_cast<float>(moment[0].x), static_cast<float>(moment[0].y), static_cast<float>(moment[0].z)};
            const scene::smooth::StepPose step = scene::smooth::stepPose(snapshot.objects[i].pose, {});
            attitude = attitudeAt(attitude, step.axes, moment);
        }
        float x = 0.0f;
        float y = 0.0f;
        anchored = noseOnOverlay(*camera, overlayMapping(width, height), nose, x, y);
        shift = anchored ? hudShift(hud, x, y) : HudShift{};
        break;
    }
    ScreenScene screen(*this, snapshot, width, height);
    overlay_.draw(*overlayList_, *overlayData_, snapshot.palette, snapshot.camera.rect, attitude, shift, anchored,
                  width, height, snapshot.screenDrawn ? &screen : nullptr);
}

// The radar screen's camera picture: the ground through the screen's own camera into its box on the target, at this
// renderer's own detail (render-modern.md "The radar screen"). The depth is cleared for it and the viewport, the depth
// test and the scissor are put back, so the overlay goes on where it left off.
void ModernRenderer::ScreenScene::drawScene()
{
    ModernRenderer& r = owner_;
    if (r.gl_ == nullptr)
    {
        return;
    }
    const gl::Functions& f = *r.gl_;
    // The screen's box on the target (the overlay's own mapping), as whole pixels.
    const OverlayMapping mapping = overlayMapping(width_, height_);
    const int32_t left = static_cast<int32_t>(mapping.x(static_cast<float>(scene::kRadarScreenX - scene::kRadarScreenHalfX)) + 0.5f);
    const int32_t right = static_cast<int32_t>(mapping.x(static_cast<float>(scene::kRadarScreenX + scene::kRadarScreenHalfX + 1)) + 0.5f);
    const int32_t top = static_cast<int32_t>(mapping.y(static_cast<float>(scene::kRadarScreenY - scene::kRadarScreenHalfY)) + 0.5f);
    const int32_t bottom = static_cast<int32_t>(mapping.y(static_cast<float>(scene::kRadarScreenY + scene::kRadarScreenHalfY + 1)) + 0.5f);
    const int32_t boxWidth = right - left;
    const int32_t boxHeight = bottom - top;
    if (boxWidth <= 0 || boxHeight <= 0)
    {
        return;
    }
    ModernCamera camera;
    if (!camera.place(snapshot_.screenCamera, CameraTarget{boxWidth, boxHeight, kFieldOfViewOriginal}))
    {
        return;
    }
    // Its own viewport and scissor over the box, its own depth.
    f.viewport(left, height_ - bottom, boxWidth, boxHeight);
    f.enable(kScissorTest);
    f.scissor(left, height_ - bottom, boxWidth, boxHeight);
    f.enable(kDepthTest);
    f.depthFunc(kLequal);
    f.clear(kDepthBufferBit);
    r.ground_.setStyleColours(snapshot_.screenScope ? &r.tables_.scopeGroundStyles : &r.tables_.tvGroundStyles);
    r.ground_.prepare(camera, snapshot_.screenCamera, snapshot_, true);
    DepthPass pass{};
    pass.nearPlane = kNear;
    pass.farPlane = kFar;
    r.ground_.draw(camera, snapshot_, pass);
    r.ground_.setStyleColours(nullptr);
    // Back to the overlay's own state.
    f.disable(kDepthTest);
    f.disable(kScissorTest);
    f.viewport(0, 0, width_, height_);
}

void ModernRenderer::drawBackdrop(const ModernCamera& camera, const scene::FrameSnapshot& snapshot)
{
    const size_t count = skyBackdrop(camera, motion_.camera(), tables_, snapshot.palette, look_, backdrop_);
    report_.backdropVertices = count;
    if (count == 0)
    {
        return;
    }
    const Functions& f = *gl_;
    f.useProgram(backdropProgram_);
    f.uniform2f(backdropSize_, static_cast<GLfloat>(camera.width), static_cast<GLfloat>(camera.height));
    f.bindBuffer(kArrayBuffer, backdropBuffer_);
    streamData(f, kArrayBuffer, static_cast<GLsizeiptr>(count * sizeof(BackdropVertex)), backdrop_.data());
    const GLsizei stride = static_cast<GLsizei>(sizeof(BackdropVertex));
    const auto attribute = [&](GLuint index, GLint size, size_t offset)
    {
        f.enableVertexAttribArray(index);
        f.vertexAttribPointer(index, size, kFloat, kFalse, stride, offsetPointer(offset));
    };
    attribute(0, 2, offsetof(BackdropVertex, x));
    attribute(1, 3, offsetof(BackdropVertex, colour));
    attribute(2, 3, offsetof(BackdropVertex, colour2));
    attribute(3, 4, offsetof(BackdropVertex, rows));
    f.drawArrays(kTriangles, 0, static_cast<GLsizei>(count));
    for (GLuint i = 0; i < 4; ++i)
    {
        f.disableVertexAttribArray(i);
    }
}

void ModernRenderer::drawSun(const ModernCamera& camera, const scene::FrameSnapshot& snapshot)
{
    if (sunWidth_ == 0)
    {
        return;
    }
    const SunPlace place = sunPlace(camera, snapshot);
    if (!place.shown)
    {
        return;
    }
    // The hot spot at the sun's place (the original's pixel of the place is the hot spot's), scaled by the target's
    // pixels per the original's, its corner on the target's pixels.
    const float s = camera.scale;
    const auto snap = [](float v) { return static_cast<float>(static_cast<int32_t>(v < 0.0f ? v - 0.5f : v + 0.5f)); };
    const float left = snap(place.x - (static_cast<float>(sunHotX_) + 0.5f) * s);
    const float top = snap(place.y - (static_cast<float>(sunHotY_) + 0.5f) * s);
    const float right = left + static_cast<float>(sunWidth_) * s;
    const float bottom = top + static_cast<float>(sunHeight_) * s;
    if (right <= 0.0f || bottom <= 0.0f || left >= static_cast<float>(camera.width) ||
        top >= static_cast<float>(camera.height))
    {
        return;
    }
    report_.sunDrawn = true;
    setPalette(snapshot.palette);
    const std::array<GLfloat, 16> quad = {left, bottom, 0.0f, 1.0f, right, bottom, 1.0f, 1.0f,
                                          left, top,    0.0f, 0.0f, right, top,    1.0f, 0.0f};
    const Functions& f = *gl_;
    f.useProgram(sunProgram_);
    f.uniform2f(sunSize_, static_cast<GLfloat>(camera.width), static_cast<GLfloat>(camera.height));
    f.activeTexture(kTexture0 + 1);
    f.bindTexture(kTexture2d, paletteTexture_);
    f.activeTexture(kTexture0);
    f.bindTexture(kTexture2d, sunTexture_);
    f.bindBuffer(kArrayBuffer, sunBuffer_);
    streamData(f, kArrayBuffer, static_cast<GLsizeiptr>(sizeof quad), quad.data());
    f.enableVertexAttribArray(0);
    f.enableVertexAttribArray(1);
    f.vertexAttribPointer(0, 2, kFloat, kFalse, 4 * sizeof(GLfloat), nullptr);
    f.vertexAttribPointer(1, 2, kFloat, kFalse, 4 * sizeof(GLfloat), offsetPointer(2 * sizeof(GLfloat)));
    f.drawArrays(kTriangleStrip, 0, 4);
    f.disableVertexAttribArray(0);
    f.disableVertexAttribArray(1);
}

bool ModernRenderer::capture(const scene::FrameSnapshot& snapshot, int64_t sinceStepUs, int32_t width, int32_t height,
                             std::span<uint8_t> rgba)
{
    if (gl_ == nullptr || width <= 0 || height <= 0 ||
        rgba.size() < static_cast<size_t>(width) * static_cast<size_t>(height) * 4)
    {
        return false;
    }
    const Functions& f = *gl_;
    Target target;
    if (!makeTarget(f, target, width, height, 0, true))
    {
        return false;
    }
    f.bindFramebuffer(kFramebuffer, target.framebuffer);
    const int32_t windowBits = depthBits_;
    const int32_t windowStencil = stencilBits_;
    depthBits_ = 16; // the passes of the target's least depth (packed with the stencil it has 24 bits)
    stencilBits_ = target.stencilBits;
    completeGround_ = true;
    draw(snapshot, sinceStepUs, width, height);
    completeGround_ = false;
    depthBits_ = windowBits;
    stencilBits_ = windowStencil;
    resolveTarget(f, target);
    f.pixelStorei(kPackAlignment, 4); // rows of R, G, B, A are whole words
    f.readPixels(0, 0, width, height, kRgba, kUnsignedByte, rgba.data());
    f.bindFramebuffer(kFramebuffer, 0);
    deleteTarget(f, target);
    return f.getError() == kNoError;
}

} // namespace reborn::render::modern
