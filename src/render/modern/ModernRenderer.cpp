#include "render/modern/ModernRenderer.h"

#include "scene/FrameSnapshot.h"
#include "scene/OverlayData.h"
#include "scene/PictureLooks.h"
#include "scene/RadarScreen.h"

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
    // From the pixels' middles: the graphics chips of Nokia's phones have 4 for the remainder of a multiple of 4.
    "    float column = floor(mod(floor(gl_FragCoord.x) + 0.5, 4.0));\n"
    "    float row = floor(mod(size.y - 0.5 - floor(gl_FragCoord.y), 4.0));\n"
    "    float bits = floor(dot(pattern, vec4(equal(vec4(row), vec4(0.0, 1.0, 2.0, 3.0)))) + 0.5);\n"
    "    float bit = mod(floor((bits + 0.5) / exp2(column)), 2.0);\n"
    "    fragmentColour = vec4(mix(shade2, shade, bit), 1.0);\n"
    "}\n";

// The smooth look's: a corner's colour alone (every bit of its rows is set). The pattern above is a third of a
// picture's time on a small graphics chip, for nothing here.
constexpr const char* kSmoothBackdropAttributes[] = {"position", "colour"};
constexpr const char* kSmoothBackdropVertex =
    "attribute vec2 position;\n"
    "attribute vec3 colour;\n"
    "uniform vec2 size;\n"
    "varying vec3 shade;\n"
    "void main()\n"
    "{\n"
    "    shade = colour;\n"
    "    gl_Position = vec4(position.x * 2.0 / size.x - 1.0, 1.0 - position.y "
    "* 2.0 / size.y, 0.0, 1.0);\n"
    "}\n";
constexpr const char* kSmoothBackdropFragment = REBORN_FRAGMENT_PRECISION "varying vec3 shade;\n"
                                                                          "void main()\n"
                                                                          "{\n"
                                                                          "    fragmentColour = vec4(shade, 1.0);\n"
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

// The smooth look's sun: the same quad, its colours made already (times their alpha).
constexpr const char* kMixedSunFragment = REBORN_FRAGMENT_PRECISION "uniform sampler2D picture;\n"
                                                                    "varying vec2 place;\n"
                                                                    "void main()\n"
                                                                    "{\n"
                                                                    "    fragmentColour = texture2D(picture, place);\n"
                                                                    "}\n";

// The stars: round points without a place, only a direction (behind everything: no depth), larger and stronger the
// brighter, weaker towards the horizon through more air.
constexpr const char* kStarAttributes[] = {"direction", "kind"};
constexpr const char* kStarVertex =
    "attribute vec3 direction;\n"
    "attribute vec2 kind;\n" // its brightness, its warmth
    "uniform mat4 projection;\n"
    "uniform vec4 look;\n" // the stars' strength, the target's pixels per the original's
    "varying vec4 colour;\n"
    "void main()\n"
    "{\n"
    "    vec4 at = projection * vec4(direction * 1000.0, 1.0);\n"
    "    gl_Position = vec4(at.xy, 0.0, at.w);\n"
    "    gl_PointSize = max(3.0, look.y * (1.9 + 1.5 * kind.x));\n"
    "    vec3 tint = vec3(1.0) - max(kind.y, 0.0) * vec3(0.0, 0.12, 0.35) + min(kind.y, 0.0) * vec3(0.3, 0.12, 0.0);\n"
    "    colour = vec4(tint, look.x * (0.3 + 0.7 * kind.x) * smoothstep(0.0, 0.2, direction.y));\n"
    "}\n";
constexpr const char* kStarFragment =
    REBORN_FRAGMENT_PRECISION "varying vec4 colour;\n"
                              "void main()\n"
                              "{\n"
                              "    float light = 1.0 - smoothstep(0.1, 1.0, length(gl_PointCoord * 2.0 - 1.0));\n"
                              "    fragmentColour = vec4(colour.rgb, colour.a * light);\n"
                              "}\n";

// A mirror's picture shown: rectangles in the target's pixels, each with its place in the mirror's picture.
constexpr const char* kMirrorAttributes[] = {"position", "texel"};
constexpr const char* kMirrorFragment = REBORN_FRAGMENT_PRECISION "uniform sampler2D picture;\n"
                                                                  "varying vec2 place;\n"
                                                                  "void main()\n"
                                                                  "{\n"
                                                                  "    fragmentColour = vec4(texture2D(picture, "
                                                                  "place).rgb, 1.0);\n"
                                                                  "}\n";

#undef REBORN_FRAGMENT_PRECISION

// Desktop GL's switch for gl_PointSize (OpenGL ES always has it).
constexpr GLenum kProgramPointSize = 0x8642;

// The objects' shaders without what only the flat look needs.
constexpr const char* kSmoothAlone = "#define REBORN_SMOOTH_ALONE\n";

const void* offsetPointer(size_t bytes)
{
    return reinterpret_cast<const void*>(static_cast<uintptr_t>(bytes));
}

} // namespace

bool ModernRenderer::create(const Functions& functions, char* log, size_t logSize, Parts parts)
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
    smoothBackdropProgram_ = backdropProgram_ == 0 ? 0
                                                   : makeProgram(f, kSmoothBackdropVertex, kSmoothBackdropFragment,
                                                                 kSmoothBackdropAttributes, 2, log, logSize);
    sunProgram_ =
        smoothBackdropProgram_ == 0 ? 0 : makeProgram(f, kSunVertex, kSunFragment, kSunAttributes, 2, log, logSize);
    mixedSunProgram_ =
        sunProgram_ == 0 ? 0 : makeProgram(f, kSunVertex, kMixedSunFragment, kSunAttributes, 2, log, logSize);
    mirrorProgram_ =
        mixedSunProgram_ == 0 ? 0 : makeProgram(f, kSunVertex, kMirrorFragment, kMirrorAttributes, 2, log, logSize);
    starProgram_ =
        mirrorProgram_ == 0 ? 0 : makeProgram(f, kStarVertex, kStarFragment, kStarAttributes, 2, log, logSize);

    if (sunProgram_ == 0 || mixedSunProgram_ == 0 || mirrorProgram_ == 0 || starProgram_ == 0 ||
        (parts != Parts::SmoothWorld && !overlay_.create(f, log, logSize, overlaySettings_)))
    {
        destroy();
        return false;
    }

    const bool smoothAlone = parts != Parts::All;

    if (!ground_.create(f, log, logSize, smoothAlone) ||
        !painter_.create(f, log, logSize, smoothAlone ? kSmoothAlone : ""))
    {
        destroy();
        return false;
    }

    objects_.setSmoke(painter_.smoke());
    objects_.setGroundShadows(painter_.groundShadows() != GroundShadows::Off);
    backdropSize_ = f.getUniformLocation(backdropProgram_, "size");
    smoothBackdropSize_ = f.getUniformLocation(smoothBackdropProgram_, "size");

    // Four corners of (0, 0) to (1, 1), each its place and a colour (none is written).
    constexpr std::array<GLfloat, 20> kWhole{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                             0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f};

    f.genBuffers(1, &wholeBuffer_);
    f.bindBuffer(kArrayBuffer, wholeBuffer_);
    f.bufferData(kArrayBuffer, sizeof kWhole, kWhole.data(), kStaticDraw);
    sunSize_ = f.getUniformLocation(sunProgram_, "size");
    f.useProgram(sunProgram_);
    f.uniform1i(f.getUniformLocation(sunProgram_, "picture"), 0);
    f.uniform1i(f.getUniformLocation(sunProgram_, "palette"), 1);
    mixedSunSize_ = f.getUniformLocation(mixedSunProgram_, "size");
    f.useProgram(mixedSunProgram_);
    f.uniform1i(f.getUniformLocation(mixedSunProgram_, "picture"), 0);
    mirrorSize_ = f.getUniformLocation(mirrorProgram_, "size");
    f.useProgram(mirrorProgram_);
    f.uniform1i(f.getUniformLocation(mirrorProgram_, "picture"), 0);
    starProjection_ = f.getUniformLocation(starProgram_, "projection");
    starLook_ = f.getUniformLocation(starProgram_, "look");

    {
        std::array<Star, kStars> stars;

        makeStars(stars);
        f.genBuffers(1, &starBuffer_);
        f.bindBuffer(kArrayBuffer, starBuffer_);
        f.bufferData(kArrayBuffer, static_cast<GLsizeiptr>(sizeof stars), stars.data(), kStaticDraw);
        f.bindBuffer(kArrayBuffer, 0);
    }

    f.genTextures(1, &sunTexture_);
    f.genTextures(1, &mixedSunTexture_);
    f.genTextures(1, &paletteTexture_);
    f.activeTexture(kTexture0 + 1);
    f.bindTexture(kTexture2d, paletteTexture_);
    setSampling(f, Filter::Nearest, Wrap::ClampToEdge);
    f.activeTexture(kTexture0);
    f.bindTexture(kTexture2d, mixedSunTexture_);
    setSampling(f, Filter::Linear, Wrap::ClampToEdge);
    f.bindTexture(kTexture2d, sunTexture_);
    setSampling(f, Filter::Nearest, Wrap::ClampToEdge);
    paletteSet_ = mixedSunMade_ = false;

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

    for (GLuint* program : {&backdropProgram_, &smoothBackdropProgram_})
    {
        if (*program != 0)
        {
            f.deleteProgram(*program);
            *program = 0;
        }
    }

    if (sunProgram_ != 0)
    {
        f.deleteProgram(sunProgram_);
    }

    if (mixedSunProgram_ != 0)
    {
        f.deleteProgram(mixedSunProgram_);
    }

    if (mirrorProgram_ != 0)
    {
        f.deleteProgram(mirrorProgram_);
    }

    for (Target& target : mirrorTargets_)
    {
        deleteTarget(f, target);
        target = Target{};
    }

    deleteTarget(f, scaled_);
    deleteTarget(f, screen_.target);
    screen_ = KeptScreen{};

    if (starProgram_ != 0)
    {
        f.deleteProgram(starProgram_);
        starProgram_ = 0;
    }

    for (StreamBuffer* stream : {&backdropStream_, &sunStream_, &mirrorStream_})
    {
        stream->destroy(f);
    }

    for (GLuint* buffer : {&starBuffer_, &wholeBuffer_})
    {
        if (*buffer != 0)
        {
            f.deleteBuffers(1, buffer);
        }
    }

    for (GLuint* texture : {&sunTexture_, &mixedSunTexture_, &paletteTexture_})
    {
        if (*texture != 0)
        {
            f.deleteTextures(1, texture);
        }
    }

    sunProgram_ = sunTexture_ = paletteTexture_ = 0;
    mixedSunProgram_ = mixedSunTexture_ = 0;
    mirrorProgram_ = starBuffer_ = 0;
    mirrorSamples_ = {};
    sunWidth_ = sunHeight_ = 0;
    gl_ = nullptr;
}

void ModernRenderer::setTables(const data::PictureTables& tables)
{
    tables_ = tables;
    screenTables_ = tables;
    screenTables_.colourRamps = tables.radarColourRamps;
    screenTables_.rampsRemapped = true;
    screenScene_ = RadarScreenScene{&screenTables_, scene::kScreenCameraFlags, scene::kScreenAmbient,
                                    scene::kScreenSunLight, scene::kScreenSunDirection};
    haveTables_ = scene::horizonSkyBand(tables_) != nullptr;
    painter_.setTables(tables_);
    ground_.setTables(tables_);
}

void ModernRenderer::setObjectModels(const scene::ObjectModels* models, sim::MapFiles* map)
{
    painter_.setModels(models, modelsAsNeeded_);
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

    const Functions& f = *gl_;

    f.activeTexture(kTexture0);
    f.bindTexture(kTexture2d, sunTexture_);
    f.pixelStorei(kUnpackAlignment, 4);
    f.texImage2D(kTexture2d, 0, static_cast<GLint>(kRgba), picture.width, picture.height, 0, kRgba, kUnsignedByte,
                 nullptr);

    // Row by row: the whole picture is more than a thread's stack has on Symbian.
    const size_t wide = static_cast<size_t>(picture.width);
    std::array<uint8_t, static_cast<size_t>(kMaxSunSide) * 4> row{};

    for (size_t i = 0; i < pixels; ++i)
    {
        const size_t x = i % wide;

        row[x * 4] = picture.indices[i];
        row[x * 4 + 3] = picture.drawn[i] != 0 ? 255 : 0;

        if (x + 1 == wide)
        {
            f.texSubImage2D(kTexture2d, 0, 0, static_cast<GLint>(i / wide), picture.width, 1, kRgba, kUnsignedByte,
                            row.data());
        }
    }

    sunColours_ = {};

    for (size_t i = 0; i < pixels; ++i)
    {
        sunIndices_[i] = picture.indices[i];
        sunDrawn_[i] = picture.drawn[i];
        sunColours_[picture.indices[i]] = sunColours_[picture.indices[i]] || picture.drawn[i] != 0;
    }

    mixedSunMade_ = false;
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

void ModernRenderer::takeFade(const scene::FrameSnapshot& snapshot, const ModernCamera& camera)
{
    fade_ = Fade{};

    const double steps = motion_.report().smoothed ? static_cast<double>(motion_.momentSteps()) +
                                                         static_cast<double>(motion_.momentFraction()) / 65536.0
                                                   : static_cast<double>(snapshot.timeSteps);

    ground_.setMoment(snapshot.stepsPerSecond != 0 ? steps / snapshot.stepsPerSecond : 0.0);

    if (fades_ && pictureTimed_ && look_ == Look::Smooth)
    {
        const uint32_t view = static_cast<uint32_t>(snapshot.view) << 16 | snapshot.camera.subject.id;

        fade_ = eyes_.take(pictureUs_, camera, steps, view);
    }

    objects_.setFade(fade_);
    ground_.setFade(fade_, pictureUs_);
}

void ModernRenderer::draw(const scene::FrameSnapshot& snapshot, int64_t sinceStepUs, int32_t width, int32_t height)
{
    drawPicture(snapshot, sinceStepUs, width, height);
    pictureTimed_ = false;
}

void ModernRenderer::drawPicture(const scene::FrameSnapshot& snapshot, int64_t sinceStepUs, int32_t width,
                                 int32_t height)
{
    report_ = DrawReport{};

    // The objects' poses and the camera for the picture's moment (the snapshot's own with the smooth motion off).
    motion_.refresh(snapshot, sinceStepUs);

    if (gl_ == nullptr || width <= 0 || height <= 0)
    {
        return;
    }

    const Functions& f = *gl_;

    // The map and the clock: no world of their own here; their kept pictures (classic flat's) under the overlay.
    const bool flatView = snapshot.view == scene::ViewKind::Map || snapshot.view == scene::ViewKind::Clock;
    const data::Rgb sky = flatView ? data::Rgb{} : skyColour(snapshot);

    overlay_.setBackground(flatView ? background_ : std::span<const uint8_t>(), backgroundVersion_);

    ModernCamera camera;
    const bool placed = !flatView && haveTables_ && snapshot.viewDrawn &&
                        camera.place(motion_.camera(), CameraTarget{width, height, fieldOfView_, axis_});

    if (placed)
    {
        if (motion_.cameraMade())
        {
            camera.refine(motion_.cameraPose());
        }

        report_.placed = true;
        takeFade(snapshot, camera);
    }

    bool covered = false;

    marks_ = painter_.marked();

    if (apartFirst_ && overlayReady())
    {
        startMirrors();
        objects_.setLook(look_);

        ScreenScene screen(*this, snapshot, width, height);

        overlay_.prepare(*overlayList_, *overlayData_, snapshot.palette, width, height, &screen);
        covered = overlay_.covers();
    }

    f.viewport(0, 0, width, height);
    f.disable(kScissorTest);
    f.disable(kDepthTest);
    f.disable(kCullFace);
    f.disable(kBlend);
    f.colorMask(kTrue, kTrue, kTrue, kTrue);
    f.depthMask(kTrue);
    f.clearColor(static_cast<GLfloat>(sky.r) / 255.0f, static_cast<GLfloat>(sky.g) / 255.0f,
                 static_cast<GLfloat>(sky.b) / 255.0f, 1.0f);
    clearDepth(f, 1.0f);
    clearTarget(stencilBits_);

    if (!placed)
    {
        drawOverlay(nullptr, snapshot, width, height); // the overlay without a world (its HUD where the list has it)
        return;
    }

    GLint bound = 0;

    if (worldSamples_ != kWindowSamples)
    {
        f.getIntegerv(kSamples, &bound);
    }

    bool drawn = false;

    if (renderScale_ < 100 || samplesFor(bound) != bound)
    {
        GLint framebuffer = 0;

        f.getIntegerv(kFramebufferBinding, &framebuffer);

        ModernCamera smaller;

        if (startScaled(width, height) &&
            smaller.place(motion_.camera(),
                          CameraTarget{scaled_.width, scaled_.height, fieldOfView_,
                                       axis_ * static_cast<float>(scaled_.width) / static_cast<float>(width)}))
        {
            if (motion_.cameraMade())
            {
                smaller.refine(motion_.cameraPose());
            }

            clearTarget(scaled_.stencilBits);
            drawWorld(smaller, snapshot, scaled_.depthBits, scaled_.stencilBits);
            showScaled(static_cast<GLuint>(framebuffer), width, height);
            drawn = true;
        }
        else
        {
            f.bindFramebuffer(kFramebuffer, static_cast<GLuint>(framebuffer));
            f.viewport(0, 0, width, height);
            renderScale_ = 100;
            worldSamples_ = kWindowSamples;
        }
    }

    if (!drawn)
    {
        drawWorld(camera, snapshot, depthBits_, stencilBits_, covered);
    }

    // The 2D overlay over the world (the mirrors drawn and shown where their items stand).
    const uint64_t start = clock_ != nullptr ? clock_() : 0;

    drawOverlay(&camera, snapshot, width, height);

    if (clock_ != nullptr)
    {
        report_.overlayUs = static_cast<int64_t>(clock_() - start);
    }
}

GLint ModernRenderer::samplesFor(GLint bound) const
{
    // A capture has none, whatever the window and the world have.
    if (worldSamples_ == kWindowSamples || completeGround_ || !gl_->features.multisample)
    {
        return bound;
    }

    const GLint wanted = worldSamples_ > gl_->features.maxSamples ? gl_->features.maxSamples : worldSamples_;

    return wanted <= 1 && bound <= 1 ? bound : wanted;
}

bool ModernRenderer::startScaled(int32_t width, int32_t height)
{
    // As many samples as the picture it is shown in, unless the world has its own.
    const Functions& f = *gl_;
    GLint samples = 0;

    f.getIntegerv(kSamples, &samples);
    samples = samplesFor(samples);

    const int32_t w = scaledSide(width);
    const int32_t h = scaledSide(height);

    if (scaled_.width != w || scaled_.height != h || scaled_.texture == 0 || scaledSamples_ != samples)
    {
        scaledSamples_ = samples;

        if (!makeTarget(f, scaled_, w, h, samples, true))
        {
            scaled_ = Target{};
            return false;
        }

        f.activeTexture(kTexture0);
        f.bindTexture(kTexture2d, scaled_.texture);
        setSampling(f, Filter::Linear, Wrap::ClampToEdge);
        f.bindTexture(kTexture2d, 0);
    }

    f.bindFramebuffer(kFramebuffer, scaled_.framebuffer);
    f.viewport(0, 0, w, h);

    return true;
}

void ModernRenderer::showScaled(GLuint framebuffer, int32_t width, int32_t height)
{
    const Functions& f = *gl_;

    resolveTarget(f, scaled_);
    f.bindFramebuffer(kFramebuffer, framebuffer);
    f.viewport(0, 0, width, height);
    f.disable(kDepthTest);
    f.disable(kStencilTest);
    f.disable(kBlend);

    const auto w = static_cast<GLfloat>(width);
    const auto h = static_cast<GLfloat>(height);
    const std::array<GLfloat, 4 * 6> corners = {0.0f, h,    0.0f, 0.0f, w, h, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
                                                0.0f, 0.0f, 0.0f, 1.0f, w, h, 1.0f, 0.0f, w,    0.0f, 1.0f, 1.0f};

    f.useProgram(mirrorProgram_);
    f.uniform2f(mirrorSize_, w, h);
    f.activeTexture(kTexture0);
    f.bindTexture(kTexture2d, scaled_.texture);
    mirrorStream_.write(f, kArrayBuffer, static_cast<GLsizeiptr>(sizeof(corners)), corners.data(),
                        StreamBuffer::Data::Stays);
    f.enableVertexAttribArray(0);
    f.enableVertexAttribArray(1);
    f.vertexAttribPointer(0, 2, kFloat, kFalse, 4 * sizeof(GLfloat), mirrorStream_.at(0));
    f.vertexAttribPointer(1, 2, kFloat, kFalse, 4 * sizeof(GLfloat), mirrorStream_.at(2 * sizeof(GLfloat)));
    f.drawArrays(kTriangles, 0, 6);
    f.disableVertexAttribArray(0);
    f.disableVertexAttribArray(1);
    f.bindBuffer(kArrayBuffer, 0);
}

void ModernRenderer::drawWorld(const ModernCamera& camera, const scene::FrameSnapshot& snapshot, int32_t depthBits,
                               int32_t stencilBits, bool covered)
{
    const Functions& f = *gl_;

    // The backdrop, the stars and the sun, behind everything: no depth, but none where the cockpit hides them.
    if (covered)
    {
        overlay_.cover();
        f.depthFunc(kLequal);
        f.depthMask(kFalse);
    }

    drawBackdrop(camera, motion_.camera(), snapshot);
    drawStars(camera, snapshot);
    drawSun(camera, snapshot);

    if (covered)
    {
        f.disable(kDepthTest);
        f.depthMask(kTrue);
    }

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
    if (painter_.makeWaiting(1) != 0 && painter_.meshes().waiting() == 0)
    {
        objects_.forgetCells();
    }

    objects_.setLook(look_);
    objects_.build(snapshot, camera, &motion_);
    report_.objects = objects_.report();
    report_.modelsWaiting = painter_.meshes().waiting();

    const bool objects = !objects_.empty();

    if (objects)
    {
        setPalette(snapshot.palette);
    }

    const sim::TimeOfDayState& day = motion_.report().smoothed ? motion_.timeOfDay() : snapshot.timeOfDay;
    const ObjectPainter::Light light{static_cast<float>(day.ambient), static_cast<float>(day.sunLight)};

    if (objects)
    {
        painter_.gather(objects_, light, look_);
    }

    lap(report_.objectsUs);

    // The 3D world's depth passes, the farthest first, each with its own cleared depth: the ground, then the
    // objects.
    ground_.prepare(camera, motion_.camera(), snapshot, completeGround_);
    lap(report_.groundUs);
    report_.depthPasses = depthPasses(near_, far_, depthBits, report_.passes);

    for (size_t i = 0; i < report_.depthPasses; ++i)
    {
        if (i > 0)
        {
            forgetDepth();

            if (covered)
            {
                overlay_.cover();
            }
        }

        ground_.draw(camera, snapshot, report_.passes[i], covered);

        if (objects)
        {
            painter_.draw(objects_, camera, report_.passes[i], look_, light, paletteTexture_, stencilBits > 0);
            report_.objectDraws += painter_.drawn();
        }
    }

    painter_.gatheredDrawn();
    f.disable(kDepthTest);
    f.disable(kBlend);
    report_.ground = ground_.report();
    lap(report_.passesUs);
}

// The target a world is drawn into next cleared, all of it at once; its stencil only when the picture before had marks
// in one (by day, for the shadows): with several samples a pixel that clear is a quarter of a PC's picture.
void ModernRenderer::clearTarget(int32_t stencilBits)
{
    GLbitfield what = kColorBufferBit | kDepthBufferBit;
    const bool stencil = stencilBits > 0 && marks_;

    if (stencil)
    {
        gl_->stencilMask(0xFF);
        gl_->clearStencil(0);
        what |= kStencilBufferBit;
    }

    painter_.targetCleared(stencil);
    gl_->clear(what);
}

// Drawn, not cleared: a chip that draws in tiles ends them all at a clear in the middle of a picture and begins again.
void ModernRenderer::forgetDepth()
{
    const Functions& f = *gl_;

    f.colorMask(kFalse, kFalse, kFalse, kFalse);
    f.disable(kBlend);
    f.enable(kDepthTest);
    f.depthFunc(kAlways);
    f.depthMask(kTrue);
    depthRange(f, 1.0f, 1.0f);
    f.useProgram(smoothBackdropProgram_);
    f.uniform2f(smoothBackdropSize_, 1.0f, 1.0f);
    f.bindBuffer(kArrayBuffer, wholeBuffer_);
    f.enableVertexAttribArray(0);
    f.enableVertexAttribArray(1);
    f.vertexAttribPointer(0, 2, kFloat, kFalse, 5 * sizeof(GLfloat), nullptr);
    f.vertexAttribPointer(1, 3, kFloat, kFalse, 5 * sizeof(GLfloat), offsetPointer(2 * sizeof(GLfloat)));
    f.drawArrays(kTriangleStrip, 0, 4);
    f.disableVertexAttribArray(0);
    f.disableVertexAttribArray(1);
    depthRange(f, 0.0f, 1.0f);
    f.colorMask(kTrue, kTrue, kTrue, kTrue);
}

void ModernRenderer::startMirrors()
{
    mirrorsDrawn_ = {};
    screen_.shown = false;
    ++mirrorPicture_;

    // The picture's own samples (the window's antialiasing; one in a capture): the mirrors' pictures have as many, or
    // the world's own.
    samples_ = 0;
    gl_->getIntegerv(kSamples, &samples_);
}

bool ModernRenderer::drawMirror(const scene::FrameSnapshot& snapshot, size_t index, int32_t width, int32_t height)
{
    const scene::MirrorCamera& m = snapshot.mirrors[index];

    if (snapshot.view != scene::ViewKind::Cockpit || !m.made || m.file == nullptr)
    {
        return false;
    }

    // Its picture at the target's scale (and the render scale's share of it).
    const OverlayMapping mapping = overlayMapping(width, height);
    const int32_t w = scaledSide(static_cast<int32_t>(static_cast<float>(m.file->head.width) * mapping.scale + 0.5f));
    const int32_t h = scaledSide(static_cast<int32_t>(static_cast<float>(m.file->head.height) * mapping.scale + 0.5f));

    if (w <= 0 || h <= 0)
    {
        return false;
    }

    const Functions& f = *gl_;

    // The overlay's target, before a new picture's making binds its own.
    GLint framebuffer = 0;

    f.getIntegerv(kFramebufferBinding, &framebuffer);

    Target& target = mirrorTargets_[index];
    const GLint samples = samplesFor(samples_);

    if (target.width != w || target.height != h || target.texture == 0 || mirrorSamples_[index] != samples)
    {
        mirrorSamples_[index] = samples;

        if (!makeTarget(f, target, w, h, samples, true))
        {
            target = Target{};
            f.bindFramebuffer(kFramebuffer, static_cast<GLuint>(framebuffer));

            return false;
        }

        if (renderScale_ < 100)
        {
            f.activeTexture(kTexture0);
            f.bindTexture(kTexture2d, target.texture);
            setSampling(f, Filter::Linear, Wrap::ClampToEdge);
            f.bindTexture(kTexture2d, 0);
        }
    }
    else if (mirrorsInTurn_ && mirrorPicture_ % scene::kCockpitMirrors != index &&
             mirrorPicture_ - mirrorAt_[index] <= scene::kCockpitMirrors)
    {
        mirrorsDrawn_[index] = true; // another's turn, and this one was drawn a moment ago
        return true;
    }

    mirrorAt_[index] = mirrorPicture_;
    f.bindFramebuffer(kFramebuffer, target.framebuffer);
    drawMirrorWorld(snapshot, index, target);
    resolveTarget(f, target);

    // Back to the overlay's target and state (each of its draws sets its own program, buffers, blend and clip).
    f.bindFramebuffer(kFramebuffer, static_cast<GLuint>(framebuffer));
    f.viewport(0, 0, width, height);
    f.disable(kScissorTest);
    f.disable(kDepthTest);
    f.disable(kStencilTest);
    f.disable(kCullFace);
    f.disable(kBlend);
    f.colorMask(kTrue, kTrue, kTrue, kTrue);
    f.depthMask(kFalse);
    mirrorsDrawn_[index] = true;

    return true;
}

void ModernRenderer::drawMirrorWorld(const scene::FrameSnapshot& snapshot, size_t index, Target& target)
{
    const Functions& f = *gl_;
    const scene::MirrorCamera& m = snapshot.mirrors[index];

    f.viewport(0, 0, target.width, target.height);
    f.disable(kScissorTest);
    f.disable(kDepthTest);
    f.disable(kBlend);
    f.colorMask(kTrue, kTrue, kTrue, kTrue);
    f.depthMask(kTrue);

    const data::Rgb sky = skyColour(snapshot);

    f.clearColor(static_cast<GLfloat>(sky.r) / 255.0f, static_cast<GLfloat>(sky.g) / 255.0f,
                 static_cast<GLfloat>(sky.b) / 255.0f, 1.0f);
    clearDepth(f, 1.0f);
    clearTarget(target.stencilBits);

    // Its camera: the snapshot's, moved with the player's pose of the moment when the poses are smoothed.
    scene::ViewCamera view = m.camera;
    ModernCamera camera;

    if (!camera.place(view, CameraTarget{target.width, target.height, kFieldOfViewOriginal}))
    {
        return;
    }

    scene::smooth::SmoothPose moment;

    if (motion_.subjectCamera(snapshot, view.subject, moment))
    {
        camera.refine(moment);
    }

    drawBackdrop(camera, view, snapshot);
    drawStars(camera, snapshot);
    drawSun(camera, snapshot);

    // Its objects: the player's own aircraft where its file shows it.
    objects_.setHidden(true, m.showsPlayer ? uint16_t{0} : m.playerId);

    // They fade by the view's eye's way (the mirror is on the same aircraft), along the mirror's own axes.
    Fade fade = fade_;

    fade.axes = camera.axes;
    objects_.setFade(fade);
    objects_.build(snapshot, camera, &motion_);
    objects_.setFade(fade_);
    objects_.setHidden(false, 0);

    const bool objects = !objects_.empty();

    if (objects)
    {
        setPalette(snapshot.palette);
    }

    const sim::TimeOfDayState& day = motion_.report().smoothed ? motion_.timeOfDay() : snapshot.timeOfDay;
    const ObjectPainter::Light light{static_cast<float>(day.ambient), static_cast<float>(day.sunLight)};

    ground_.prepare(camera, view, snapshot, completeGround_);

    if (objects)
    {
        painter_.gatherView(objects_, light, look_);
    }

    std::array<DepthPass, 4> passes{};
    const size_t count = depthPasses(kNear, kFar, target.depthBits, passes);

    f.enable(kDepthTest);
    f.depthFunc(kLequal);

    for (size_t i = 0; i < count; ++i)
    {
        if (i > 0)
        {
            forgetDepth();
        }

        ground_.draw(camera, snapshot, passes[i]);

        if (objects)
        {
            painter_.draw(objects_, camera, passes[i], look_, light, paletteTexture_, target.stencilBits > 0);
        }
    }

    painter_.gatheredDrawn();
    f.disable(kDepthTest);
    f.disable(kBlend);
}

void ModernRenderer::showMirror(const scene::FrameSnapshot& snapshot, const scene::OverlayItem& item, int32_t width,
                                int32_t height)
{
    const size_t index = static_cast<size_t>(item.count);

    if (gl_ == nullptr || index >= mirrorsDrawn_.size() ||
        (!mirrorsDrawn_[index] && !drawMirror(snapshot, index, width, height)))
    {
        return;
    }

    const data::MirrorFile* file = snapshot.mirrors[index].file;

    if (file == nullptr || file->spanCount == 0)
    {
        return;
    }

    // Each span a rectangle of the box at the item's place, its part of the mirror's picture (the picture's first
    // row at the texture's top: its last row of GL's).
    const OverlayMapping mapping = overlayMapping(width, height);
    const float left = mapping.x(static_cast<float>(item.state.centreX));
    const float top = mapping.y(static_cast<float>(item.state.centreY));
    const float s = mapping.scale;
    const float w = static_cast<float>(file->head.width);
    const float h = static_cast<float>(file->head.height);
    size_t n = 0;

    for (size_t i = 0; i < file->spanCount && i < data::kMirrorSpansMax; ++i)
    {
        const data::MirrorSpan& span = file->spans[i];
        const float x0 = static_cast<float>(span.x1);
        const float x1 = static_cast<float>(span.x2) + 1.0f;
        const float y0 = static_cast<float>(span.y);
        const float y1 = y0 + 1.0f;
        const std::array<GLfloat, 4 * 6> corners = {
            left + x0 * s, top + y1 * s, x0 / w, 1.0f - y1 / h, left + x1 * s, top + y1 * s, x1 / w, 1.0f - y1 / h,
            left + x0 * s, top + y0 * s, x0 / w, 1.0f - y0 / h, left + x0 * s, top + y0 * s, x0 / w, 1.0f - y0 / h,
            left + x1 * s, top + y1 * s, x1 / w, 1.0f - y1 / h, left + x1 * s, top + y0 * s, x1 / w, 1.0f - y0 / h};

        for (const GLfloat v : corners)
        {
            mirrorQuads_[n++] = v;
        }
    }

    const Functions& f = *gl_;
    GLint blend = 0;

    f.getIntegerv(kBlend, &blend);
    f.disable(kBlend);
    f.disable(kScissorTest);
    f.useProgram(mirrorProgram_);
    f.uniform2f(mirrorSize_, static_cast<GLfloat>(width), static_cast<GLfloat>(height));
    f.activeTexture(kTexture0);
    f.bindTexture(kTexture2d, mirrorTargets_[index].texture);
    mirrorStream_.write(f, kArrayBuffer, static_cast<GLsizeiptr>(n * sizeof(GLfloat)), mirrorQuads_.data(),
                        StreamBuffer::Data::Stays);
    f.enableVertexAttribArray(0);
    f.enableVertexAttribArray(1);
    f.vertexAttribPointer(0, 2, kFloat, kFalse, 4 * sizeof(GLfloat), mirrorStream_.at(0));
    f.vertexAttribPointer(1, 2, kFloat, kFalse, 4 * sizeof(GLfloat), mirrorStream_.at(2 * sizeof(GLfloat)));
    f.drawArrays(kTriangles, 0, static_cast<GLsizei>(n / 4));
    f.disableVertexAttribArray(0);
    f.disableVertexAttribArray(1);

    if (blend != 0)
    {
        f.enable(kBlend);
    }
}

bool ModernRenderer::overlayReady() const
{
    return overlayList_ != nullptr && overlayData_ != nullptr && overlayData_->loaded;
}

void ModernRenderer::drawOverlay(const ModernCamera* camera, const scene::FrameSnapshot& snapshot, int32_t width,
                                 int32_t height)
{
    if (!overlayReady())
    {
        return;
    }

    if (!apartFirst_)
    {
        startMirrors();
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
                  width, height, &screen);
}

// The radar screen's camera picture where the overlay's marker stands (render-modern.md "The radar screen"): the kept
// one, or drawn straight into its box on the target; the overlay goes on where it left off.
void ModernRenderer::ScreenScene::drawScene(const scene::OverlayItem& item, const scene::RadarScreenCamera& camera)
{
    ModernRenderer& r = owner_;

    if (r.gl_ == nullptr || !camera.drawn)
    {
        return;
    }

    const ScreenPlace place = screenPlace(overlayMapping(width_, height_), item);

    if (r.screen_.shown)
    {
        r.overlay_.show(r.screen_.target.texture, place.box, place.seen);
        return;
    }

    r.overlay_.send();
    r.drawScreenWorld(snapshot_, camera, place, height_, r.depthBits_);
    r.gl_->viewport(0, 0, width_, height_);
}

void ModernRenderer::keepScreen(const scene::FrameSnapshot& snapshot, const scene::RadarScreenCamera& screen,
                                const ScreenPlace& place, int32_t width, int32_t height)
{
    const TargetBox& box = place.box;

    if (gl_ == nullptr || !screen.drawn || screen_.shown || samples_ > 0 || place.seen.empty())
    {
        return;
    }

    // The screen's camera moves with the steps of the simulation: between them the picture is the same.
    KeptScreen& kept = screen_;
    const core::fixed::Vector3i& at = screen.pose.position;
    const bool sized = kept.target.width == box.width && kept.target.height == box.height;
    const int32_t age = snapshot.timeSteps - kept.step;
    const bool same =
        age == 0 && kept.at.x == at.x && kept.at.y == at.y && kept.at.z == at.z && kept.palette == snapshot.palette;

    if (kept.drawn && sized && (same || (age >= 0 && age < screenSteps_ && screenSteps_ > 1)))
    {
        kept.shown = true;
        return;
    }

    kept.drawn = false;

    const Functions& f = *gl_;
    GLint framebuffer = 0;

    f.getIntegerv(kFramebufferBinding, &framebuffer);

    if (!sized && !makeTarget(f, kept.target, box.width, box.height, 0, true))
    {
        kept.target = Target{};
        f.bindFramebuffer(kFramebuffer, static_cast<GLuint>(framebuffer));

        return;
    }

    f.bindFramebuffer(kFramebuffer, kept.target.framebuffer);
    f.disable(kScissorTest);
    f.disable(kBlend);
    f.clearColor(0.0f, 0.0f, 0.0f, 0.0f);
    f.clear(kColorBufferBit);

    const TargetBox whole{0, 0, box.width, box.height};

    drawScreenWorld(snapshot, screen, ScreenPlace{whole, whole}, box.height, kept.target.depthBits);
    f.depthMask(kFalse);
    f.bindFramebuffer(kFramebuffer, static_cast<GLuint>(framebuffer));
    f.viewport(0, 0, width, height);
    kept.drawn = kept.shown = true;
    kept.step = snapshot.timeSteps;
    kept.at = at;
    kept.palette = snapshot.palette;
}

// The ground and the objects through the screen's own camera, at this renderer's own detail. The depth is cleared for
// it, the depth test and the scissor are off after it.
void ModernRenderer::drawScreenWorld(const scene::FrameSnapshot& snapshot, const scene::RadarScreenCamera& screen,
                                     const ScreenPlace& place, int32_t rows, int32_t depthBits)
{
    const scene::ViewCamera view = scene::radarScreenView(screen);
    const TargetBox& box = place.box;
    const TargetBox& seen = place.seen;
    ModernCamera camera;

    if (box.empty() || seen.empty() || !camera.place(view, CameraTarget{box.width, box.height, kFieldOfViewOriginal}))
    {
        return;
    }

    const Functions& f = *gl_;

    f.viewport(box.left, rows - box.top - box.height, box.width, box.height);
    f.enable(kScissorTest);
    f.scissor(seen.left, rows - seen.top - seen.height, seen.width, seen.height);
    f.enable(kDepthTest);
    f.depthFunc(kLequal);
    ground_.setFade(Fade{});
    ground_.setScreenLook(screen.scope ? &tables_.scopeGroundStyles : &tables_.tvGroundStyles);

    // Its ground is built as the view's own: a little at each picture in a flight (all at once it held the whole
    // picture up when the scope's point or the aircraft came over ground not built yet), whole where the view's is.
    ground_.prepare(camera, view, snapshot, completeGround_);

    // The cells' objects, which the original's terrain draws in its tree: through the screen's tables and light.
    screenScene_.corners = view.corners;
    screenScene_.distanceShift = screen.distanceShift;
    screenScene_.centre = screen.centre;
    objects_.setScreen(&screenScene_);
    objects_.build(snapshot, camera);
    objects_.setScreen(nullptr);

    const bool objects = !objects_.draws().empty() || !objects_.marks().empty();
    const ObjectPainter::Light light{static_cast<float>(scene::kScreenAmbient),
                                     static_cast<float>(scene::kScreenSunLight)};

    if (objects)
    {
        setPalette(snapshot.palette);
        painter_.gatherView(objects_, light, look_);
    }

    // The depth in the view's passes (the screen's camera looks at the ground from far: one pass would leave an
    // object on it behind the ground).
    std::array<DepthPass, 4> passes{};
    const size_t count = depthPasses(kNear, kFar, depthBits, passes);

    f.depthMask(kTrue);
    f.clear(kDepthBufferBit);

    for (size_t i = 0; i < count; ++i)
    {
        if (i > 0)
        {
            forgetDepth();
        }

        ground_.draw(camera, snapshot, passes[i]);

        if (objects)
        {
            painter_.draw(objects_, camera, passes[i], look_, light, paletteTexture_, false);
        }
    }

    painter_.gatheredDrawn();
    ground_.setScreenLook(nullptr);
    ground_.setFade(fade_, pictureUs_); // the view's again
    f.disable(kDepthTest);
    f.disable(kScissorTest);
}

void ModernRenderer::drawBackdrop(const ModernCamera& camera, const scene::ViewCamera& view,
                                  const scene::FrameSnapshot& snapshot)
{
    const size_t count = skyBackdrop(camera, view, tables_, snapshot.palette, look_, backdrop_);

    report_.backdropVertices = count;

    if (count == 0)
    {
        return;
    }

    const Functions& f = *gl_;
    const bool smooth = look_ == Look::Smooth;

    f.useProgram(smooth ? smoothBackdropProgram_ : backdropProgram_);
    f.uniform2f(smooth ? smoothBackdropSize_ : backdropSize_, static_cast<GLfloat>(camera.width),
                static_cast<GLfloat>(camera.height));
    backdropStream_.write(f, kArrayBuffer, static_cast<GLsizeiptr>(count * sizeof(BackdropVertex)), backdrop_.data(),
                          StreamBuffer::Data::Stays);

    const GLsizei stride = static_cast<GLsizei>(sizeof(BackdropVertex));

    const auto attribute = [&](GLuint index, GLint size, size_t offset)
    {
        f.enableVertexAttribArray(index);
        f.vertexAttribPointer(index, size, kFloat, kFalse, stride, backdropStream_.at(offset));
    };

    attribute(0, 2, offsetof(BackdropVertex, x));
    attribute(1, 3, offsetof(BackdropVertex, colour));

    if (!smooth)
    {
        attribute(2, 3, offsetof(BackdropVertex, colour2));
        attribute(3, 4, offsetof(BackdropVertex, rows));
    }

    f.drawArrays(kTriangles, 0, static_cast<GLsizei>(count));

    for (GLuint i = 0; i < 4; ++i)
    {
        f.disableVertexAttribArray(i);
    }
}

void ModernRenderer::drawStars(const ModernCamera& camera, const scene::FrameSnapshot& snapshot)
{
    if (!nightLights_ || look_ != Look::Smooth)
    {
        return;
    }

    const float strength = starStrength(snapshot, camera, tables_);

    if (strength <= 0.0f)
    {
        return;
    }

    const Functions& f = *gl_;
    std::array<float, 16> projection{};

    camera.matrix(kNear, kFar, projection);

    if (!f.es)
    {
        f.enable(kProgramPointSize);
    }

    f.useProgram(starProgram_);
    f.uniformMatrix4fv(starProjection_, 1, kFalse, projection.data());
    f.uniform4f(starLook_, strength, camera.scale, 0.0f, 0.0f);
    f.enable(kBlend);
    f.blendFunc(kSrcAlpha, kOne);
    f.bindBuffer(kArrayBuffer, starBuffer_);
    f.enableVertexAttribArray(0);
    f.enableVertexAttribArray(1);

    constexpr GLsizei kStride = static_cast<GLsizei>(sizeof(Star));

    f.vertexAttribPointer(0, 3, kFloat, kFalse, kStride, offsetPointer(offsetof(Star, direction)));
    f.vertexAttribPointer(1, 2, kFloat, kFalse, kStride, offsetPointer(offsetof(Star, brightness)));
    f.drawArrays(kPoints, 0, static_cast<GLsizei>(kStars));
    f.disableVertexAttribArray(0);
    f.disableVertexAttribArray(1);
    f.disable(kBlend);
}

// The smooth look's sun in the palette's colours, unless it is in them already.
void ModernRenderer::mixSun(const data::FramePalette& palette)
{
    bool same = mixedSunMade_;

    for (size_t i = 0; same && i < sunColours_.size(); ++i)
    {
        same = !sunColours_[i] || palette[i] == mixedSunPalette_[i];
    }

    if (same)
    {
        return;
    }

    const Functions& f = *gl_;
    const size_t pixels = static_cast<size_t>(sunWidth_) * static_cast<size_t>(sunHeight_);
    const SunPicture picture{std::span<const uint8_t>(sunIndices_).first(pixels),
                             std::span<const uint8_t>(sunDrawn_).first(pixels),
                             sunWidth_,
                             sunHeight_,
                             sunHotX_,
                             sunHotY_};
    const int32_t wide = sunWidth_ + 2 * kSunBorder;
    const int32_t high = sunHeight_ + 2 * kSunBorder;

    f.activeTexture(kTexture0);
    f.bindTexture(kTexture2d, mixedSunTexture_);
    f.pixelStorei(kUnpackAlignment, 4);

    if (!mixedSunMade_)
    {
        f.texImage2D(kTexture2d, 0, static_cast<GLint>(kRgba), wide, high, 0, kRgba, kUnsignedByte, nullptr);
    }

    std::array<uint8_t, static_cast<size_t>(kMaxSunSide + 2 * kSunBorder) * 4> row{};

    for (int32_t y = 0; y < high; ++y)
    {
        mixedSunRow(picture, palette, y - kSunBorder, row);
        f.texSubImage2D(kTexture2d, 0, 0, y, wide, 1, kRgba, kUnsignedByte, row.data());
    }

    mixedSunPalette_ = palette;
    mixedSunMade_ = true;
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
    const bool mixed = sunMixed_ && look_ == Look::Smooth;
    const float border = mixed ? static_cast<float>(kSunBorder) * s : 0.0f;
    const float left = snap(place.x - (static_cast<float>(sunHotX_) + 0.5f) * s) - border;
    const float top = snap(place.y - (static_cast<float>(sunHotY_) + 0.5f) * s) - border;
    const float right = left + static_cast<float>(sunWidth_) * s + 2.0f * border;
    const float bottom = top + static_cast<float>(sunHeight_) * s + 2.0f * border;

    if (right <= 0.0f || bottom <= 0.0f || left >= static_cast<float>(camera.width) ||
        top >= static_cast<float>(camera.height))
    {
        return;
    }

    report_.sunDrawn = true;

    if (mixed)
    {
        mixSun(snapshot.palette);
    }
    else
    {
        setPalette(snapshot.palette);
    }

    const std::array<GLfloat, 16> quad = {left, bottom, 0.0f, 1.0f, right, bottom, 1.0f, 1.0f,
                                          left, top,    0.0f, 0.0f, right, top,    1.0f, 0.0f};
    const Functions& f = *gl_;

    f.useProgram(mixed ? mixedSunProgram_ : sunProgram_);
    f.uniform2f(mixed ? mixedSunSize_ : sunSize_, static_cast<GLfloat>(camera.width),
                static_cast<GLfloat>(camera.height));

    if (mixed)
    {
        f.enable(kBlend);
        f.blendFunc(kOne, kOneMinusSrcAlpha);
    }
    else
    {
        f.activeTexture(kTexture0 + 1);
        f.bindTexture(kTexture2d, paletteTexture_);
    }

    f.activeTexture(kTexture0);
    f.bindTexture(kTexture2d, mixed ? mixedSunTexture_ : sunTexture_);
    sunStream_.write(f, kArrayBuffer, static_cast<GLsizeiptr>(sizeof quad), quad.data(), StreamBuffer::Data::Stays);
    f.enableVertexAttribArray(0);
    f.enableVertexAttribArray(1);
    f.vertexAttribPointer(0, 2, kFloat, kFalse, 4 * sizeof(GLfloat), sunStream_.at(0));
    f.vertexAttribPointer(1, 2, kFloat, kFalse, 4 * sizeof(GLfloat), sunStream_.at(2 * sizeof(GLfloat)));
    f.drawArrays(kTriangleStrip, 0, 4);
    f.disableVertexAttribArray(0);
    f.disableVertexAttribArray(1);

    if (mixed)
    {
        f.disable(kBlend);
    }
}

bool ModernRenderer::capture(const scene::FrameSnapshot& snapshot, int64_t sinceStepUs, int32_t width, int32_t height,
                             std::span<uint8_t> rgba, int32_t samples)
{
    if (gl_ == nullptr || width <= 0 || height <= 0 ||
        rgba.size() < static_cast<size_t>(width) * static_cast<size_t>(height) * 4)
    {
        return false;
    }

    const Functions& f = *gl_;
    Target target;

    if (!makeTarget(f, target, width, height, samples, true))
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
    f.bindFramebuffer(kFramebuffer, f.windowFramebuffer);
    deleteTarget(f, target);

    return f.getError() == kNoError;
}

} // namespace reborn::render::modern
