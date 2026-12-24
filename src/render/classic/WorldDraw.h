// The world's picture as the original's DrawScene makes it for the view camera (.claude/docs/render-classic.md "The
// sky, the sun and the ground"): the draw list filled by the sky's and the ground's bands, the sun, the tiles' tree
// around the camera (the tiles' polygons by their styles, points and meshes, the ground's dots, the cells' objects),
// the objects of the object list (a model near, a glyph farther, a pixel farthest), sorted far to near and drawn by the
// rasteriser through a Painter; a model's item draws its model then, face by face, its parts' tree with them. Every
// routine computes as the original's does, through core's x86 layer. Under the painter's smooth driver the scene makes
// the choices the original's scene makes under its OpenGL driver (render-classic.md "Classic smooth: the original's
// OpenGL driver": the corners' colours of the sky's bands, the meshes and the lit smooth faces, the shadows' fill, the
// smoke's flag).
#pragma once

#include "core/Pose.h"
#include "data/Map.h"
#include "data/PictureTables.h"
#include "render/classic/Camera.h"
#include "render/classic/ConvexTiles.h"
#include "render/classic/DrawList.h"
#include "render/classic/Primitives.h"
#include "render/classic/Rasteriser.h"
#include "scene/FrameSnapshot.h"
#include "scene/ModelColours.h"
#include "scene/ObjectModels.h"
#include "scene/PictureLooks.h"
#include "scene/TerrainBlocks.h"
#include "sim/Ground.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::render::classic
{

// TerrainOutcode: a point of camera space through the camera's scale against the view's pyramid (the signs of 32-bit
// sums): 0x10 nearer than 1, 1 left of -z, 2 right of z, 4 above -z, 8 below z.
uint32_t terrainOutcode(const Vector3s& scale, const Vector3s& point);

// What one picture of the world is drawn from: the view camera as the views placed it and the time of day.
struct WorldView
{
    core::fixed::Pose pose{}; // the camera in the world
    int16_t left = 0;         // the view's rectangle (right and bottom as the view keeps them)
    int16_t top = 0;
    int16_t width = 0;
    int16_t height = 0;
    int16_t right = 0;
    int16_t bottom = 0;
    int16_t cornerLeft = 0; // the view's corners at their distance
    int16_t cornerTop = 0;
    int16_t cornerRight = 0;
    int16_t cornerBottom = 0;
    int16_t cornerDistance = 0;
    uint16_t cameraFlags = 0; // the time of day's camera flags
    core::fixed::Vector3s sunDirection{};
    int16_t sunLight = 0;
    int16_t ambient = 0;
    int32_t sunHeight = 0; // the glare's most
    bool cloudLayer = false;
    int32_t cloudHeight = 0;
    // The objects of the object list in its order with their drawn poses and state words; the one whose cockpit is
    // shown is not drawn (its kind 0 while the cockpit's scene is drawn).
    std::span<const scene::DrawnObject> objects{};
    // The trails and the smoke plumes the objects name (DrawnObject::trail, ::plume), the cells the flight changed with
    // their objects and the units' state words (FrameSnapshot's).
    std::span<const scene::DrawnTrail> trails{};
    std::span<const scene::DrawnPlume> plumes{};
    std::span<const scene::DrawnCell> cells{};
    std::span<const scene::DrawnCellEntry> cellEntries{};
    std::span<const int16_t> unitWords{};
    uint16_t hiddenId = 0;    // 0: none
    uint32_t clock = 0;       // the simulation's steps (the scene's blink slots)
    int32_t objectDetail = 3; // the cells' objects kept: the settings' (su27.ini), else FSIM.LBB's
    // The radar screen's camera (`cameraFlags` with kFlagRadarMap): the point its tiles are centred on and which of
    // the screen's two looks' ground styles and ramps it draws with (scene.md "The radar screen").
    core::fixed::Vector3i radarCentre{};
    bool radarScope = false;
    int16_t distanceShift = 5; // the camera's (the radar screen's looks set their own)
    // A rear-view mirror's camera (scene.md "The mirrors"): the model of the object `keptId` (the player's) drawn in
    // the pose `kept` holds once `poseKept` is set, else that pose kept there and `poseKept` set (the mirror's parts);
    // and the ground polygons' first style drawn in the colour 0xFF.
    uint16_t keptId = 0;
    core::fixed::Pose* kept = nullptr;
    bool* poseKept = nullptr;
    bool firstStyleCleared = false;
};

// The radar screen's camera, the same at every picture (the original's Init_00483104): the terrain alone in its
// chain, its light, its sun from (0, 1, -1) normalised and the flag that says it is the screen's map
// (.claude/docs/scene.md "The radar screen").
inline constexpr uint16_t kScreenCameraFlags = 0x4000;
inline constexpr int16_t kScreenSunLight = 0x2333;
inline constexpr int16_t kScreenAmbient = 0x2999;
inline constexpr core::fixed::Vector3s kScreenSunDirection = []
{
    core::fixed::Vector3s v{0, 1, -1};
    core::fixed::normalize(v);
    return v;
}();

// Where the drawing met what the original does not survive, or what this code does not draw yet; each counted, the
// first of each kind logged.
enum class WorldAnomaly : uint8_t
{
    ClipDropped,  // a polygon the clipper drops where the original loops, overruns or reads past its input
    Fault,        // a division fault inside a tile's items: the rest of the tile left out (the original's catch)
    PoolNull,     // an item the full pool cannot give where the original writes through a null item
    TableIndex,   // a style, band or pattern past its table (the original reads on past it)
    VertexBuffer, // a mesh's vertices past the original's buffer on its stack, or a corner past those made
    RadarMap,     // the radar screen's map (camera flag 0x4000): planned (M6)
    CameraFault,  // a division fault of the camera's preparation or the sky's corners: nothing drawn
    ModelFault,   // a division fault inside a model's drawing: the rest of its item left out (the original's catch)
    ModelData,    // a model's colour, slot, pattern or vertex read past what this code holds (the original reads on)
    ObjectFault,  // a division fault in an object's item: the object left out (the original's catch)
    Count,
};

struct WorldDrawResult
{
    bool drawn = false;  // the view's rectangle was not empty
    int32_t glare = 0;   // the sun's glare as its drawing set it
    int32_t entries = 0; // the draw list's entries
    SortResult sort = SortResult::Sorted;
};

// The level of detail an object's own model was drawn at (-1: none), with its kind and the distance that chose it:
// told to a level function when one is set (the tests compare the modern renderer's choice with it).
struct ModelLevelChoice
{
    uint32_t kind = 0;
    int32_t level = -1;
    uint32_t lodDistance = 0;
};

class WorldDraw
{
public:
    using LogFunction = void (*)(void* context, std::string_view message);
    using LevelFunction = void (*)(void* context, const ModelLevelChoice& choice);

    // The tables (FSIM.LBB's, copied), the map's blocks and the sun's picture (its mapped bytes; empty: none); the
    // objects' kinds and models (none: no object drawn), which must live while it draws.
    WorldDraw(const data::PictureTables& tables, scene::TerrainBlocks& blocks, std::span<const uint8_t> sunPicture,
              const scene::ObjectModels* models = nullptr);
    WorldDraw(const WorldDraw&) = delete;
    WorldDraw& operator=(const WorldDraw&) = delete;

    void setLog(LogFunction log, void* context)
    {
        log_ = log;
        logContext_ = context;
    }
    void setLevelFunction(LevelFunction function, void* context)
    {
        levelFunction_ = function;
        levelContext_ = context;
    }
    uint32_t anomalies(WorldAnomaly kind) const
    {
        return anomalyCounts_[static_cast<size_t>(kind)];
    }

    // DrawScene of the view camera for the world: the clip rectangle narrowed to the view (and put back after), the
    // list filled (the sky, the sun, the ground), sorted and drawn through the painter. The painter's rasteriser holds
    // the frame's target, centre and clip rectangle as the picture found them; the painter's driver chooses the
    // scene's choices (the smooth driver's, or the software's).
    WorldDrawResult draw(const WorldView& view, Painter& painter);

    // The tables it draws with.
    const data::PictureTables& tables() const
    {
        return tables_;
    }

    // The drawing's random numbers from here on: those after the first `count` from FSIM.LBB's seed (they go on with
    // every picture drawn otherwise).
    void setRandomCount(uint32_t count);
    // How many were drawn since that seed (walked: for a picture or two).
    uint32_t randomCount() const;
    // The drawing's random generator as it is, and set again (a picture drawn twice from the same numbers).
    uint32_t randomSeed() const
    {
        return drawSeed_;
    }
    void setRandomSeed(uint32_t seed)
    {
        drawSeed_ = seed;
    }
    // The map's tiles as the original's OpenGL driver reads them (their polygons cut convex: classic smooth), or as the
    // files hold them (nullptr: classic flat).
    void setConvexTiles(ConvexTiles* tiles)
    {
        convexTiles_ = tiles;
    }

    // The camera as the last picture prepared it (its scale and half sizes are the frames' inputs).
    const Camera& camera() const
    {
        return camera_;
    }

private:
    // The tests reach the routines one by one (tests/unit/fsimcode/SmoothOriginalTests.cpp, against the original's).
    friend class WorldDrawProbe;

    struct Item
    {
        DrawItemKind kind = DrawItemKind::Polygon;
        uint8_t fill = 0;
        uint8_t extra = 0; // a polygon's bytes a corner beyond its two shorts: 1 with a colour each (smooth)
        uint8_t colour = 0;
        uint8_t colour2 = 0;
        uint8_t outline = 0xFF;
        int16_t pattern = 0;
        int16_t symbol = -1; // a points item's dot symbol, -1: markers
        int16_t count = 0;   // points, or dots
        int16_t x = 0;       // an image's, a glyph's or a pixel's place, a puff's centre
        int16_t y = 0;
        int16_t size = 0;   // a puff's
        uint32_t first = 0; // its points (x, y), then a smooth one's colours, or dots (symbol, x, y) in the arena; a
                            // model's item
    };

    // A model's item (ModelItem): the kind, the sphere test's result, the distance the levels of detail compare, the
    // pose in camera space, the state words (the room of 128, the rest 0).
    struct ModelItem
    {
        uint32_t kind = 0;
        int16_t clip = 0;
        int16_t lodDistance = 0;
        Pose pose{};
        int16_t stateCount = 0;
        std::array<uint8_t, 256> states{};
    };

    // The words a model's colour words and parts' commands read as its colour slots (scene's ColourWords).
    using ColourSlots = scene::ColourWords;

    static constexpr size_t kArena = 52000;            // the pool's bytes as shorts, and more
    static constexpr size_t kClipPoints = 0x400;       // a polygon item's room
    static constexpr size_t kMeshVertexBuffer = 0x100; // TerrainMesh_draw's corners on its stack
    static constexpr size_t kMeshVertices = 0x800;

    void report(WorldAnomaly kind, std::string_view message);
    bool add(const Item& item, int32_t bytes, int32_t depth, std::span<const int16_t> shorts);
    // A polygon's item, with a colour at each corner when `colours` holds them (as many as the points).
    bool addPolygon(const Item& head, std::span<const ScreenPoint> points, int32_t depth,
                    std::span<const uint8_t> colours = {});
    bool clipped(const ClipResult& result);

    void drawSky();
    void drawSun();
    void drawTerrain();
    void drawTileTree(int32_t visible);
    bool drawTile(const data::TerrainTile& tile);
    bool drawPolygon(const data::TerrainPolygon& polygon);
    bool drawPoints(const data::TerrainPoints& points);
    bool drawMesh(const data::TerrainMesh& mesh);
    bool drawMeshSmooth(const data::TerrainMesh& mesh, int32_t start, int32_t stop, size_t style, int16_t depth,
                        size_t count);
    void drawGroundDots();
    void drawItem(const Item& item, Painter& painter);

    // The objects (WorldObjects.cpp).
    void drawObjects(bool afterGround);
    void drawObject(const scene::DrawnObject& object);
    void drawCellObjects(const data::MapCell& cell, const scene::DrawnCell* changed);
    bool drawCellObject(int16_t z, int16_t x, int16_t y, uint16_t entryKind, int16_t heading,
                        std::span<const int16_t> states);
    const scene::DrawnCell* changedCell(uint16_t z, uint16_t x) const;
    bool changedInSubBlock(uint16_t z, uint16_t x) const;
    // Trail_draw (WorldTrails.cpp).
    void drawTrail(const scene::DrawnTrail& trail);
    // SmokePlume_draw and its items' drawing (WorldSmoke.cpp).
    void drawPlume(const scene::DrawnPlume& plume);
    void drawPuff(const Item& item, Painter& painter);
    void drawModelItem(const ModelItem& item, Painter& painter);
    // What a model's item holds past its state words when it is drawn: the original's pool's next item (scene.md "The
    // model's state words"), written where that item is a model's.
    void writePoolTails();
    void drawModel(const data::ModelShape& shape, const ColourSlots* colours, int32_t lod);
    void drawParts(const data::ModelShape& shape, const data::ModelFace& part, ColourSlots colours);
    void drawNested(const data::ModelShape& shape, const ColourSlots* colours);
    void drawPolygonSmooth(const data::ModelShape& shape, const data::ModelFace& face, const ColourSlots& colours,
                           uint8_t levelFlags);
    bool facePoints(const Transform& transform, const data::ModelFace& face, int32_t count, int32_t closed,
                    int16_t& made);
    void shadeFlat(uint16_t colour);
    void shadeLit(const Vector3s& normal, uint16_t colour);
    int32_t colourWord(const ColourSlots& colours, int32_t index);
    int32_t sceneSlot(int32_t index);
    uint16_t resolveColour(uint16_t colour, const ColourSlots& colours);
    void reportReads(const scene::SlotReads& reads);

    // The tables as the drawing keeps them (the bands' ground levels are written each picture; the symbols prepared
    // in place by their first drawing).
    data::PictureTables tables_;
    scene::SkyBands bands_;
    std::array<std::array<uint8_t, sizeof(data::DotSymbolBytes::bytes)>, data::kDotSymbols> symbols_{};
    scene::TerrainBlocks& blocks_;
    std::span<const uint8_t> sun_;

    Camera camera_;
    Transform root_{};
    Transform world_{};
    Transform terrain_{};
    DrawList list_;
    std::array<Item, kDrawListLength> items_{};
    std::array<int16_t, kArena> arena_{};
    size_t arenaUsed_ = 0;
    int32_t glare_ = 0;
    const WorldView* view_ = nullptr;

    // The tile tree's state (the original's globals).
    int32_t level_ = 0;
    uint16_t blockZ_ = 0;
    uint16_t blockX_ = 0;
    uint16_t tileDistance_ = 0;
    int16_t focus_ = 0;
    std::array<uint16_t, data::kTileLevels> reach_{};
    core::fixed::Vector3i edgeZ_{}; // a region's edge along the map's z in camera space
    core::fixed::Vector3i edgeX_{};
    core::fixed::Vector3i drop_{}; // 0x200 units along the up axis
    const data::MapSubBlock* subBlock_ = nullptr;
    data::MapSubBlock emptySubBlock_{}; // a sub-block the map has not, held by the flight's objects

    // Scratch.
    std::array<ScreenPoint, kClipPoints> clip_{};
    std::array<Vertex2, kClipPoints> vertices2_{};
    std::array<Vector3s, kMeshVertices> vertices3_{};
    std::array<ClipCorner, kMeshVertices> corners_{};
    std::array<ScreenPoint, kMeshVertices> projected_{};
    std::array<uint16_t, kClipPoints> indices_{};
    std::array<Corner, kClipPoints> drawCorners_{};

    // The objects' drawing.
    static constexpr size_t kModelItems = kDrawPoolBytes / 0x12A + 1; // the pool's room of model items
    static constexpr size_t kModelVertices = 1022;                    // DrawModel's corners on its stack
    static constexpr int32_t kModelDepth = 24;                        // the nesting followed (SCE 1.5: 6, the shadow)
    static constexpr size_t kSmoothCorners = 512;                     // DrawModel's corners' colours on its stack
    struct ModelBuffer
    {
        std::array<ClipCorner, kModelVertices> corners{};
        std::array<ScreenPoint, kModelVertices> points{};
        int32_t made = 0; // the vertices the last vertex function made
        // A smooth face's corners' colours: what a clipped face of more corners reads past those written is what the
        // faces before at this depth left there (the original's stack, kept from call to call here; 0 at first).
        std::array<uint8_t, kSmoothCorners> cornerColours{};
    };
    const scene::ObjectModels* models_ = nullptr;
    std::array<ModelItem, kModelItems> modelItems_{};
    size_t modelItemCount_ = 0;
    std::array<ModelBuffer, kModelDepth> modelBuffers_{};
    std::array<Vector3s, kModelVertices> modelSource_{};
    scene::SceneSlots slots_;
    int32_t depth_ = 0;          // the models' nesting being drawn
    uint32_t drawFlags_ = 0;     // the original's model draw flags: 1 the object's own model, 2 inside a part or the
                                 // shadow, 0x10 mirrored
    uint32_t modelDistance_ = 0; // the item's distance for the levels of detail
    uint32_t halfSize_ = 0;      // half the object's model's size (the light points)
    bool modelFault_ = false;    // a division fault: the rest of the item left out
    Painter* painter_ = nullptr;
    bool smooth_ = false;   // the scene's choices are the smooth driver's (the painter's)
    uint32_t drawSeed_ = 0; // the drawing's random generator
    ConvexTiles* convexTiles_ = nullptr;
    std::array<uint8_t, 2 * data::kModelColourSlots> defaultColours_{}; // the models' default colours as bytes

    LogFunction log_ = nullptr;
    void* logContext_ = nullptr;
    LevelFunction levelFunction_ = nullptr;
    void* levelContext_ = nullptr;
    uint32_t itemKind_ = 0; // the model's item being drawn
    std::array<uint32_t, static_cast<size_t>(WorldAnomaly::Count)> anomalyCounts_{};
};

} // namespace reborn::render::classic
