// The map's own objects drawn over the editor's map (.claude/docs/render-map.md "The objects"): while the map is near,
// the cells in view as meshes of their own (MapObjectSet's), a few made each picture and kept in the GPU while they are
// looked at; a piece smaller than two pixels is left out and one a little larger comes in by degrees. The same view as
// MapGround's, with its depth. OpenGL ES 2.0's features only.
#pragma once

#include "render/gl/Gl.h"
#include "render/map/MapGround.h"
#include "render/map/MapObjectSet.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace reborn::render::map
{

class MapObjects
{
public:
    // The objects are drawn while the target shows less ground than this across (metres): 20 km high the camera with
    // perspective. From kWhole on they are there whole, between the two they come in.
    static constexpr double kFarthest = 20000.0;
    static constexpr double kWhole = 16000.0;
    // A piece's pixels: none below the first, whole from the second on.
    static constexpr double kLeastPixels = 2.0;
    static constexpr double kFullPixels = 4.0;
    // The corners made for new cells in one picture, at least one cell; the cells kept.
    static constexpr size_t kCornersAtOnce = 40000;
    static constexpr size_t kMostCells = 96;

    MapObjects() = default;
    MapObjects(const MapObjects&) = delete;
    MapObjects& operator=(const MapObjects&) = delete;
    ~MapObjects();

    bool create(const gl::Functions& functions, char* log, size_t logSize);
    void destroy();
    // What is drawn; it must live while this is used (null: nothing).
    void setObjects(const MapObjectSet* set);

    // Over the ground just drawn of the same view, `highest` the ground's (MapGround::highest). True: cells in view
    // are still to be made, another picture shows more; `whole` makes them all at once.
    bool draw(const MapView& view, int32_t width, int32_t height, float highest, bool whole = false);

    size_t cellsDrawn() const
    {
        return drawn_;
    }

private:
    struct Part
    {
        MapObjectList list = MapObjectList::Solid;
        gl::GLuint vertices = 0;
        gl::GLuint indices = 0;
        std::vector<MapObjectStep> steps;
    };

    struct Cell
    {
        bool made = false;
        uint64_t shown = 0; // the last picture it was in
        std::vector<Part> parts;
    };

    size_t makeCell(size_t index); // the corners made
    void freeCell(Cell& cell);
    void freeOld();

    const gl::Functions* gl_ = nullptr;
    gl::GLuint program_ = 0;
    gl::GLint offset_ = -1;
    gl::GLint scale_ = -1;
    gl::GLint depth_ = -1;
    gl::GLint middle_ = -1;
    gl::GLint share_ = -1;
    const MapObjectSet* set_ = nullptr;
    std::vector<Cell> cells_; // as the set's
    std::vector<size_t> inView_;
    std::vector<MapCellPart> making_;
    size_t madeCells_ = 0;
    uint64_t picture_ = 0;
    size_t drawn_ = 0;
};

} // namespace reborn::render::map
