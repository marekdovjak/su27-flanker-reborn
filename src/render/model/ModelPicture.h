// One object's model to look at (.claude/docs/encyclopedia.md "The picture"): the modern renderer's own model of a
// kind in its greatest detail, turned around its middle and made to fit its room at every angle, lit from the
// viewer's upper left. Nothing of a flight is needed, only the models, the picture's tables and a palette.
#pragma once

#include "data/ObjectKinds.h"
#include "data/Palette.h"
#include "data/PictureTables.h"
#include "render/gl/Gl.h"
#include "render/modern/ModernCamera.h"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace reborn::scene
{
struct ObjectModels;
}

namespace reborn::render::model
{

// From where it is seen: degrees.
struct ModelLook
{
    float heading = 0.0f; // 0: from before its nose, 90: from its right
    float pitch = 0.0f;   // from above: over 0
    float nearer = 1.0f;  // 1: the whole of it fits at every angle
};

struct PixelBox
{
    float left = 0.0f; // from the target's top left
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;
};

// Where on the target.
struct ModelRoom
{
    int32_t width = 0; // the target's
    int32_t height = 0;
    PixelBox fit; // the model is in its middle and fits into it
    PixelBox cut; // nothing is drawn outside it, however near the model is
    int32_t stencilBits = 0;
};

// 0x4000 is a white face's full brightness: the two together a little more, so that every shape keeps its shades.
struct ModelLight
{
    int16_t ambient = 0x2000;
    int16_t sun = 0x2800; // of a face turned to it
};

// Where a model's faces lie, in the world's units (32 a metre) from its own origin.
struct ModelBounds
{
    modern::Vec3 middle{};
    modern::Vec3 size{}; // along its nose, up, to its right
    float radius = 0.0f; // of the sphere around the middle that holds them; 0: there are none
};

class ModelPicture
{
public:
    ModelPicture();
    ~ModelPicture();
    ModelPicture(const ModelPicture&) = delete;
    ModelPicture& operator=(const ModelPicture&) = delete;

    // The models, which must live while this is used, with the colours and the light they are shown in.
    void setModels(const scene::ObjectModels& models, const data::PictureTables& tables,
                   const data::FramePalette& palette, const ModelLight& light = {});

    // After setModels, in the current context; false when its programs cannot be made (the driver's log in `log`).
    bool create(const gl::Functions& functions, char* log, size_t logSize);
    void destroy();

    bool made() const
    {
        return gl_ != nullptr;
    }

    // Made of its faces the first time a kind is asked for; needs the meshes create() builds.
    const ModelBounds& bounds(size_t kind);
    // Over what the framebuffer bound holds, whose depth in the room is lost; false when the kind has no model.
    bool draw(size_t kind, const ModelLook& look, const ModelRoom& room);

private:
    struct Parts;
    bool build(size_t kind, const modern::Vec3& eye, const modern::Vec3& middle, float distance);

    std::unique_ptr<Parts> parts_;
    const gl::Functions* gl_ = nullptr;
};

} // namespace reborn::render::model
