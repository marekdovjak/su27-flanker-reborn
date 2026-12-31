// The map's own objects for the mission editor's map (.claude/docs/render-map.md "The objects"): the houses, trees,
// masts, bridges and runways the map's cells hold, each at the place, heading and size the flight shows it with. The
// shapes are the flight's own (render/modern's ModernObjects asked for each kind once, seen from above), cut into
// pieces by their size, so that what would be smaller than a pixel or two is left out. A cell's objects are made into
// one mesh when the cell is looked at. No GL here.
#pragma once

#include "data/Palette.h"
#include "data/PictureTables.h"
#include "render/modern/ModernObjects.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace reborn::sim
{
class MapFiles;
struct TimeOfDayState;
} // namespace reborn::sim

namespace reborn::render::map
{

// How a piece is drawn: whole faces, faces one looks through (a pattern with clear bits), lines.
enum class MapObjectList : uint8_t
{
    Solid,
    Clear,
    Lines,
};
inline constexpr size_t kMapObjectLists = 3;

// A colour of the models: fixed, or lit by the face's direction.
struct MapObjectShade
{
    modern::ShadeEntry lit{};
    bool byLight = false;
    uint8_t rgba[4] = {0, 0, 0, 255};
};

// A corner of a model in metres along its axes: x its nose, y up, z its right.
struct MapObjectCorner
{
    modern::Vec3 at{};
    modern::Vec3 normal{};
    uint32_t shade = 0;
};

// A part of a model (its hull, a tree of a wood) in one list; its corners' numbers count from its first corner.
struct MapObjectPiece
{
    MapObjectList list = MapObjectList::Solid;
    float size = 0.0f; // metres it is wide at most as seen from above, its height leaning included
    uint32_t firstCorner = 0;
    uint32_t corners = 0;
    uint32_t firstIndex = 0;
    uint32_t indices = 0;
};

struct MapObjectModel
{
    uint32_t firstPiece = 0;
    uint32_t pieces = 0;
    float reach = 0.0f; // the farthest corner from its middle, across
    float top = 0.0f;   // the highest corner
};

// An object of a cell: metres from the cell's centre (its height the sea's), the entry's heading (0x4000 a turn).
struct MapObject
{
    float north = 0.0f;
    float up = 0.0f;
    float east = 0.0f;
    uint16_t kind = 0;
    int16_t heading = 0;
};

struct MapObjectCell
{
    int32_t north = 0; // its centre in metres
    int32_t east = 0;
    uint32_t firstObject = 0;
    uint32_t objects = 0;
    float reach = 0.0f; // the farthest corner of its objects from its centre, across
};

struct MapObjectSet
{
    std::vector<MapObjectModel> models; // by the kind; no pieces: nothing of it is drawn
    std::vector<MapObjectPiece> pieces;
    std::vector<MapObjectCorner> corners;
    std::vector<uint16_t> indices;
    std::vector<MapObjectShade> shades;
    std::vector<MapObjectCell> cells;
    std::vector<MapObject> objects;
    data::FramePalette palette{};
    float ambient = 0.0f;
    float sunLight = 0.0f;
    float highest = 0.0f; // the top of the highest object, metres
};

// Every object of the map's cells the flight keeps at the objects' detail (0..3), and the models they use. `light` is
// the time of day the picture has (its ambient and its sun's strength; the sun itself stands in the north-west).
MapObjectSet makeMapObjects(sim::MapFiles& files, const scene::ObjectModels& models, const data::PictureTables& tables,
                            const data::FramePalette& palette, const sim::TimeOfDayState& light, int32_t detail);

// A corner of a cell's mesh: metres from the cell's centre, its colour, its piece's size.
struct MapObjectVertex
{
    float north = 0.0f;
    float up = 0.0f;
    float east = 0.0f;
    uint8_t rgba[4] = {0, 0, 0, 255};
    float size = 0.0f;
};

static_assert(sizeof(MapObjectVertex) == 20);

// The pieces of a list from the largest to the smallest: those at least so large end at this index.
struct MapObjectStep
{
    float size = 0.0f;
    uint32_t end = 0;
};

// A part of a cell's mesh: at most 65,536 corners.
struct MapCellPart
{
    MapObjectList list = MapObjectList::Solid;
    std::vector<MapObjectVertex> vertices;
    std::vector<uint16_t> indices;
    std::vector<MapObjectStep> steps;
};

// The cell's objects as triangles and lines, the lists in their order.
void makeMapCell(const MapObjectSet& set, const MapObjectCell& cell, std::vector<MapCellPart>& parts);

// How many of a part's indices the pieces of at least this size take.
uint32_t indicesFrom(const std::vector<MapObjectStep>& steps, float size);

} // namespace reborn::render::map
