#include "render/modern/ModernRenderer.h"

#include "scene/FrameSnapshot.h"
#include "scene/PictureLooks.h"

namespace reborn::render::modern
{

using namespace gl;

bool ModernRenderer::create(const Functions& functions)
{
    gl_ = &functions;
    return true;
}

void ModernRenderer::destroy()
{
    gl_ = nullptr;
}

void ModernRenderer::setTables(const data::PictureTables& tables)
{
    tables_ = tables;
    haveSky_ = scene::horizonSkyBand(tables_) != nullptr;
}

data::Rgb ModernRenderer::skyColour(const scene::FrameSnapshot& snapshot) const
{
    if (!haveSky_ || !snapshot.viewDrawn)
    {
        return {};
    }
    return scene::bandColour(tables_, *scene::horizonSkyBand(tables_), snapshot.palette);
}

void ModernRenderer::draw(const scene::FrameSnapshot& snapshot, int64_t sinceStepUs, int32_t width,
                          int32_t height) const
{
    (void)sinceStepUs;
    if (gl_ == nullptr)
    {
        return;
    }
    const Functions& f = *gl_;
    const data::Rgb sky = skyColour(snapshot);
    f.viewport(0, 0, width, height);
    f.disable(kScissorTest);
    f.colorMask(kTrue, kTrue, kTrue, kTrue);
    f.depthMask(kTrue);
    f.clearColor(static_cast<GLfloat>(sky.r) / 255.0f, static_cast<GLfloat>(sky.g) / 255.0f,
                 static_cast<GLfloat>(sky.b) / 255.0f, 1.0f);
    clearDepth(f, 1.0f);
    f.clear(kColorBufferBit | kDepthBufferBit);
}

bool ModernRenderer::capture(const scene::FrameSnapshot& snapshot, int64_t sinceStepUs, int32_t width, int32_t height,
                             std::span<uint8_t> rgba) const
{
    if (gl_ == nullptr || width <= 0 || height <= 0 ||
        rgba.size() < static_cast<size_t>(width) * static_cast<size_t>(height) * 4)
    {
        return false;
    }
    const Functions& f = *gl_;
    Target target;
    if (!makeTarget(f, target, width, height))
    {
        return false;
    }
    f.bindFramebuffer(kFramebuffer, target.framebuffer);
    draw(snapshot, sinceStepUs, width, height);
    resolveTarget(f, target);
    f.pixelStorei(kPackAlignment, 4); // rows of R, G, B, A are whole words
    f.readPixels(0, 0, width, height, kRgba, kUnsignedByte, rgba.data());
    f.bindFramebuffer(kFramebuffer, 0);
    deleteTarget(f, target);
    return f.getError() == kNoError;
}

} // namespace reborn::render::modern
