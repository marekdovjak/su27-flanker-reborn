// The objects of the modern picture drawn with OpenGL (.claude/docs/render-modern.md "The objects"): every model's
// mesh in buffers of its own (built once), and each picture's draws (ModernObjects) in a depth pass: the faces with
// the z-buffer, each corner's shade from the draw's colour entries and the frame's palette (continuous between a
// ramp's shades in the smooth look, its steps in the flat one), the patterns, the lines, the light points, the
// shadows (translucent, or the original's pattern in the flat look), the marks, the trails.
#pragma once

#include "data/PictureTables.h"
#include "render/gl/Gl.h"
#include "render/modern/GatheredObjects.h"
#include "render/modern/ModelMeshes.h"
#include "render/modern/ModernCamera.h"
#include "render/modern/ModernObjects.h"
#include "render/modern/SkyBackdrop.h"
#include "render/modern/SmokePainter.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace reborn::render::modern
{

class ObjectPainter
{
public:
    // The GPU's buffers of the meshes this keeps.
    static constexpr size_t kMaxBuffers = ModelMeshes::kMaxMeshes;

    // In the current context; false when its programs cannot be made (the driver's log in `log`).
    // `defines`: ModernRenderer's kSmoothAlone or none.
    bool create(const gl::Functions& functions, char* log, size_t logSize, const char* defines = "");
    void destroy();

    // The fill patterns (FSIM.LBB's).
    void setTables(const data::PictureTables& tables);
    // Every kind's model built into meshes and buffers (none: the buffers freed); `asNeeded`: each only once it was
    // asked for, by makeWaiting (ModelMeshes::buildAsNeeded).
    void setModels(const scene::ObjectModels* models, bool asNeeded = false);
    size_t makeWaiting(size_t most);

    const ModelMeshes& meshes() const
    {
        return meshes_;
    }

    // The soft smoke's program and tile (ModernObjects::setSmoke makes its pieces); before create it is made with the
    // rest. False (`log` filled) when it cannot be had: it is off then.
    bool setSmoke(Smoke look, char* log = nullptr, size_t logSize = 0);

    Smoke smoke() const
    {
        return smokeLook_;
    }

    // The program of the shadows cut at the ground's edges (ModernObjects::setGroundShadows makes them); before create
    // it is made with the rest. False (`log` filled) when it cannot be had.
    bool setGroundShadows(GroundShadows shadows, char* log = nullptr, size_t logSize = 0);

    GroundShadows groundShadows() const
    {
        return groundShadows_;
    }

    // What the picture's objects need of the scene: the camera's light, the look, the depth's bits.
    struct Light
    {
        float ambient = 0.0f;
        float sunLight = 0.0f;
    };

    // The objects that stand still drawn together (GatheredObjects.h), before setModels; off (the default): each by
    // itself. False when it cannot be had.
    bool setGathering(bool on, uint32_t moving = 0);
    // Once a picture, before its passes are drawn.
    void gather(const ModernObjects& objects, const Light& light, Look look);

    // The same for another view of the picture (a mirror's, the radar screen's), where the draws that change are
    // gathered too; else each is drawn by itself.
    void gatherView(const ModernObjects& objects, const Light& light, Look look)
    {
        if (gathered_.moving())
        {
            gather(objects, light, look);
        }
    }

    // On (the default): the target's alpha becomes how much of a pixel is covered, for a picture shown over another;
    // off: whatever the last thing drawn leaves. The colours are the same.
    void setCovering(bool on)
    {
        covering_ = on;
    }

    // Once its passes are drawn: another view's objects are none of them.
    void gatheredDrawn()
    {
        gathering_ = false;
    }

    // The draws and marks within the pass, the palette's texture bound to unit 1. With `stencil` (the target has a
    // stencil buffer) the shadows darken each pixel once, wherever their triangles overlap, and a flat part is drawn
    // over the faces of its model that stand above it, by marks in the stencil (targetCleared).
    void draw(const ModernObjects& objects, const ModernCamera& camera, const DepthPass& pass, Look look,
              const Light& light, gl::GLuint paletteTexture, bool stencil);

    // The target drawn into next was cleared, its stencil at 0 too or as it was: then the first mark clears it.
    void targetCleared(bool stencil)
    {
        stencilMark_ = stencil ? 0 : 0xFF;
    }

    // Whether the stencil got a mark since this was asked last: a picture like the last one needs it clean or not.
    bool marked()
    {
        const bool was = marked_;

        marked_ = false;

        return was;
    }

    // The draws made in the last pass's drawing (the tests).
    size_t drawn() const
    {
        return drawn_;
    }

private:
    struct Buffers
    {
        gl::GLuint vertices = 0;
        gl::GLuint indices = 0;
        std::array<uint32_t, kMeshLists> first{}; // each list's first index in `indices`
    };

    static uint32_t upload(void* context, const ModelMesh& mesh, std::span<const MeshVertex> vertices,
                           const std::array<std::span<const uint16_t>, kMeshLists>& indices);
    void freeBuffers();
    // A model's lists that are not seen through, or the one that is.
    enum class Lists : uint8_t
    {
        Whole,
        Sheer
    };
    void drawModel(const ModernObjects& objects, const ModelDraw& draw, Lists lists);
    // drawModel's halves: its mesh's buffers and its values set, and its lists drawn.
    void useModel(const ModernObjects& objects, const ModelDraw& draw);
    void drawLists(const ModelDraw& draw, Lists lists);
    void drawGathered(GatheredObjects::Part part, const std::array<float, 16>& projection);
    void drawOverCovers(const ModernObjects& objects, const ModelDraw& draw, Lists lists);
    void drawLamps(const ModernObjects& objects, const ModernCamera& camera, const DepthPass& pass,
                   const std::array<float, 16>& projection);

    const gl::Functions* gl_ = nullptr;
    gl::GLuint program_ = 0;
    gl::GLint model_ = -1, projection_ = -1, eye_ = -1, sun_ = -1, light_ = -1, entries_ = -1, patterns_ = -1,
              shares_ = -1;
    gl::GLint pointSize_ = -1, shadowMode_ = -1, bias_ = -1, lookUniform_ = -1, side_ = -1, part_ = -1;
    gl::GLuint markProgram_ = 0;
    gl::GLint markProjection_ = -1;
    gl::StreamBuffer markStream_;
    gl::GLuint lampProgram_ = 0;
    gl::GLint lampProjection_ = -1;
    gl::GLuint trailProgram_ = 0;
    gl::GLint trailProjection_ = -1, trailPatterns_ = -1, trailLook_ = -1;
    Smoke smokeLook_ = Smoke::Off;
    SmokePainter smoke_;
    void bindModel(const ModelMesh& mesh);
    bool makeCutProgram(char* log, size_t logSize);
    void drawCutShadows(const ModernObjects& objects, const std::array<float, 16>& projection, const DepthPass& pass);
    void setShadowShare(float share);
    float shadowShare() const; // how dark the smooth look's shadows are
    GroundShadows groundShadows_ = GroundShadows::Off;
    gl::GLuint cutProgram_ = 0;
    gl::GLint cutModel_ = -1, cutProjection_ = -1, cutCuts_ = -1, cutPull_ = -1, cutPart_ = -1, cutShare_ = -1;
    std::array<float, 4 * data::kFillPatterns> patternValues_{};
    std::array<float, data::kFillPatterns> patternShares_{}; // the share of a pattern's pixels drawn
    ModelMeshes meshes_;
    GatheredObjects gathered_;
    bool gathering_ = false; // in the picture being drawn
    bool covering_ = true;
    gl::GLuint gatheredProgram_ = 0;
    gl::GLint gatheredProjection_ = -1;
    gl::StreamBuffer gatheredVertices_;
    gl::StreamBuffer gatheredIndices_;
    std::array<Buffers, kMaxBuffers> buffers_;
    size_t bufferCount_ = 0;
    std::array<float, 4 * 2048> markVertices_{};
    size_t drawn_ = 0;
    // The state a pass's draws left (set again only when it changes): the mesh's buffers bound and pointed at, the
    // per-draw values of the shadow, the layers and the light points.
    uint32_t boundBuffers_ = 0xFFFFFFFFu;
    float shadowValue_ = -1.0f;
    float biasValue_ = -1.0f;
    uint32_t partValue_ = 0xFFFFFFFFu; // the pixels' interval (ModelDraw's from and to), packed
    float sideValue_ = -2.0f;
    float pointValue_ = -1.0f;
    uint32_t entriesFirst_ = 0xFFFFFFFFu; // the colour entries given last (their range in the objects' entries)
    uint32_t entriesCount_ = 0;
    void nextStencilMark();
    bool marked_ = true;
    int32_t stencilMark_ = 0xFF; // the last mark in the target's stencil; the greatest: it is cleared before the next
};

} // namespace reborn::render::modern
