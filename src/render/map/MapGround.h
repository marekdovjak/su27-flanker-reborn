// The mission editor's map (.claude/docs/render-map.md): the whole ground of the game's map seen straight from above,
// with perspective or without. Every region is made into triangles once (scene's GroundChunkBuilder), its colours and
// its light worked out then, and stays in the GPU: nothing is read or left out while the map moves. The making needs no
// GL and may run on a thread of its own. OpenGL ES 2.0's features only.
#pragma once

#include "data/Palette.h"
#include "data/PictureTables.h"
#include "render/gl/Gl.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace reborn::sim
{
class MapFiles;
}

namespace reborn::render::map
{

// A corner of the ground: metres from its region's centre (north, up, east) and its colour.
struct MapVertex
{
    float north = 0.0f;
    float up = 0.0f;
    float east = 0.0f;
    uint8_t rgba[4] = {0, 0, 0, 255};
};

static_assert(sizeof(MapVertex) == 16);

// A part of a region: at most 65,536 corners.
struct MapPart
{
    int32_t north = 0; // the region's centre in metres
    int32_t east = 0;
    bool relief = false; // drawn with depth, after everything at sea level
    std::vector<MapVertex> vertices;
    std::vector<uint16_t> indices;
};

struct MapMesh
{
    std::vector<MapPart> parts;
    uint8_t sea[3] = {0, 0, 0}; // past the last regions
    float highest = 0.0f;       // metres
    // The regions' bounds in metres.
    int32_t south = 0;
    int32_t north = 0;
    int32_t west = 0;
    int32_t east = 0;
};

// All the regions of `files`; `palette` the colours by day. No parts: no map there.
MapMesh makeMapMesh(sim::MapFiles& files, const data::PictureTables& tables, const data::FramePalette& palette);

// What is seen: the metres under the target's middle, how many a pixel is at sea level, the camera's height in metres
// (0: no perspective).
struct MapView
{
    double north = 0.0;
    double east = 0.0;
    double metresPerPixel = 100.0;
    double height = 0.0;
    // Where on the target that middle lies: pixels right of and above its own.
    double right = 0.0;
    double above = 0.0;
};

// A view as the map's programs take it, the ground's and the objects' alike, so that both lie in one depth.
struct MapLens
{
    double halfNorth = 0.0; // metres from the target's middle to its edges at sea level
    double halfEast = 0.0;
    double asideNorth = 0.0; // how far the view's middle lies from the target's
    double asideEast = 0.0;
    float over = 0.0f; // 1 over the camera's height; 0 without perspective
    float depthAtSea = 0.0f;
    float depthUp = 0.0f; // what a metre up adds
    float middleX = 0.0f; // the view's middle on the target, in clip units
    float middleY = 0.0f;

    // Whether something so far from the view's middle that reaches so far around it could be seen. What stands high
    // leans outwards with perspective, never inwards.
    bool sees(double north, double east, double reach) const;
    // Into a program in use: `scale` clip units a metre (north, east) and `over`; `depth`; `middle`.
    void set(const gl::Functions& functions, gl::GLint scale, gl::GLint depth, gl::GLint middle) const;
};

// `highest`: the ground's highest place in metres.
MapLens lensOf(const MapView& view, int32_t width, int32_t height, float highest);

class MapGround
{
public:
    MapGround() = default;
    MapGround(const MapGround&) = delete;
    MapGround& operator=(const MapGround&) = delete;
    ~MapGround();

    bool create(const gl::Functions& functions, char* log, size_t logSize);
    void destroy();
    // The ground handed to the GPU; `mesh` is not needed after it.
    void setMesh(const MapMesh& mesh);

    bool hasMesh() const
    {
        return !parts_.empty();
    }

    // Over the whole bound framebuffer, which has a depth.
    void draw(const MapView& view, int32_t width, int32_t height);

    size_t partsDrawn() const
    {
        return drawn_;
    }

    float highest() const
    {
        return highest_;
    }

private:
    struct Part
    {
        gl::GLuint vertices = 0;
        gl::GLuint indices = 0;
        int32_t count = 0;
        double north = 0.0;
        double east = 0.0;
        float reach = 0.0f; // the farthest corner from the centre, across
        bool relief = false;
    };

    void freeParts();

    const gl::Functions* gl_ = nullptr;
    gl::GLuint program_ = 0;
    gl::GLint offset_ = -1;
    gl::GLint scale_ = -1;
    gl::GLint depth_ = -1;
    gl::GLint middle_ = -1;
    std::vector<Part> parts_;
    float sea_[3] = {0.0f, 0.0f, 0.0f};
    float highest_ = 0.0f;
    size_t drawn_ = 0;
};

} // namespace reborn::render::map
