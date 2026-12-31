// The objects of a modern picture (.claude/docs/render-modern.md "The objects"): from a frame snapshot, the object
// list's objects and the map cells' objects around the camera, each within its kind's draw distance times the
// objects' multiplier and in view, drawn as its model (its level of detail by its size on the target times the detail
// multiplier: at 640 x 480 with the original's field of view and 1 the original's choice) or, too small for it, as a
// mark; a model's parts posed from their commands (scene's PartCommands) with the object's state words, in floats;
// the colours of each draw resolved into the frame's ramps; the shadow by day flattened along the sun onto the ground
// under the object. Portable, no GL: the renderer draws what this makes.
#pragma once

#include "data/PictureTables.h"
#include "render/modern/CloudLook.h"
#include "render/modern/ModelMeshes.h"
#include "render/modern/ModernCamera.h"
#include "render/modern/PictureFade.h"
#include "render/modern/ShadowGround.h"
#include "render/modern/SkyBackdrop.h"
#include "render/modern/SmokeLook.h"
#include "render/modern/SmoothMotion.h"
#include "scene/ModelColours.h"
#include "scene/TerrainBlocks.h"
#include "sim/Ground.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace reborn::scene
{
struct FrameSnapshot;
struct DrawnObject;
struct DrawnTrail;
struct DrawnPlume;
struct DrawnCell;
struct ObjectModels;
} // namespace reborn::scene

namespace reborn::render::modern
{

// The objects' settings (the program's settings, app.md): the draw distance times the kind's, the level of detail by
// the size on the target times this, the cells' objects kept by their detail level (0..3; 3 all).
struct ObjectSettings
{
    uint32_t distance = 1;
    uint32_t detail = 1;
    int32_t cellDetail = 3;
};

// A colour entry resolved for one draw: what the shaders make of it (the frame index of its shade).
struct ShadeEntry
{
    float kind = 0.0f;  // 0 not drawn, 1 a fixed index (base), 2 flat (value the light), 3 lit by the normal
    float base = 0.0f;  // the ramp's first frame index, or the fixed index
    float scale = 0.0f; // the ramp's shades per unit of light (1/8: 32 shades, 1/16: 16)
    float value = 0.0f; // flat: the light (0..255); lit: the brightness over 1.14
};

// The frame index the engine's colours start at (classic's palette base of the models' colours).
inline constexpr uint8_t kEngineColourBase = 10;

// A face's resolved colour word as its entry: lit by the normal (`lit`: the word's scene bit and the level's lit flag,
// scene's colourLit), else flat by the ambient (its light computed as classic's) or the ramp's own index. With the
// tables' ramps remapped (the radar screen's camera, scene.md "The ramps remapped") the light is scaled by
// its ramp's brightness and the ramp taken through the table again, as classic's.
ShadeEntry shadeEntry(const data::PictureTables& tables, uint16_t word, bool lit, int16_t ambient);

// The radar screen's camera's scene (scene.md "The radar screen"): its tables (the radar's colour ramps in force,
// remapped), its camera's flags and its light, the same at every picture; then the picture's own: the camera's
// corners, the shift of a distance and the point its terrain is centred on.
struct RadarScreenScene
{
    const data::PictureTables* tables = nullptr;
    uint16_t flags = 0;
    int16_t ambient = 0;
    int16_t sunLight = 0;
    core::fixed::Vector3s sun{}; // its direction in the world (1.14)
    scene::ViewCorners corners{};
    int16_t distanceShift = 0;
    core::fixed::Vector3i centre{};
};

// The shade an entry gives where the face's normal meets the sun's direction by `facing` (their dot product; the light
// added only when above 0), as the models' shader makes it: a frame index, continuous in the smooth look (from the
// ramp's base to its top, base + 256 * scale - 1), in the original's whole steps in the flat one (classic's index).
float entryShade(const ShadeEntry& entry, float ambient, float sunLight, float facing, bool smooth);

// A layer's pull towards the camera, a share of the distance.
inline constexpr float kLayerShare = 1.0f / 2048.0f;
// A shadow: so many layers over the ground, its frame index and its pattern.
inline constexpr float kShadowLayers = 3.0f;
inline constexpr float kShadowShade = 10.0f;
inline constexpr float kShadowPattern = 8.0f;

enum class ShadowMode : uint8_t
{
    None,     // the model
    List,     // the shadow's own faces, flattened
    Flattened // a part's faces flattened inside a shadow (its model has no shadow of its own)
};

// One model drawn: its mesh at a level, its frame relative to the camera, the eye and the sun in its own frame, its
// colours.
struct ModelDraw
{
    int32_t mesh = -1;
    uint16_t level = 0;
    uint8_t levelFlags = 0;
    ShadowMode shadow = ShadowMode::None;
    bool still = false; // of a map cell's object without states of its own: GatheredObjects may take it
    bool puffs = false; // its see-through faces are drawn as soft puffs, not as they are
    float layers =
        0.0f; // drawn over what lies under it: a flat kind on the ground, a flat part (a marking) on its model
    std::array<Vec3, 3> axes{}; // the model's axes in the world (their lengths its scale), relative to the camera
    Vec3 origin{};
    Vec3 eye{};
    Vec3 sun{};
    uint32_t firstEntry = 0;
    uint16_t entryCount = 0;
    // The pixels it is drawn in while it fades (PictureFade.h): those whose number times 255 lies from `from` up to
    // `to`; 0 to 255 all of them.
    uint8_t from = 0;
    uint8_t to = 255;
    float depth = 0.0f;     // the origin along the camera's axis
    float radius = 0.0f;    // world units
    float pointSize = 0.0f; // the light points' size in the target's pixels; 0 by day
    uint32_t object = 0;    // its object's number in the picture
    int32_t side = -1;      // the side whose faces are drawn (a mesh with sides); -1 every face
    // A flat part (a marking) some of its model's faces before it stand above: that model's draw, and those faces
    // (`covers()`), where it is drawn over them; none: no face does.
    uint32_t under = 0;
    uint32_t firstCover = 0;
    uint32_t coverCount = 0;
    // A shadow on one face of the ground among several: the edges it is cut at (`cuts()`); 0: whole.
    uint32_t firstCut = 0;
    uint32_t cutCount = 0;
};

// An object too small for its model: a mark at its place, its side in the target's pixels.
struct MarkDraw
{
    Vec3 at{};
    float size = 1.0f;
    uint8_t colour = 0;  // a frame index
    uint8_t share = 255; // how much of it shows (below 255 while it fades)
};

// A light point at night as a glowing one (ModernObjects::setLamps): its place, its glow's side in the target's pixels,
// how much of its light arrives (0..1), its frame index.
struct LampDraw
{
    Vec3 at{};
    float size = 0.0f;
    float share = 0.0f;
    uint8_t colour = 0;
};

// The level of detail an object's model was given (the tests compare it with classic's).
struct LevelChoice
{
    uint32_t kind = 0;
    int32_t level = -1; // -1: none
    int32_t lodDistance = 0;
    bool cell = false;
};

// A corner of a trail's ribbon: its place relative to the camera, its colour (a frame index), its share of the
// pattern's set bits (the smooth look's opacity) and its piece's pattern (the flat look's).
struct TrailVertex
{
    Vec3 at{};
    float colour = 0.0f;
    float share = 0.0f;
    float pattern = 0.0f;
    // Of a smoke puff in the smooth look: the corner from the puff's middle (1 its edge), its opacity falling off
    // towards the edge; 0 of a ribbon and of a puff in the flat look (its shape its corners').
    float acrossX = 0.0f;
    float acrossY = 0.0f;
};

struct ObjectsReport
{
    uint32_t listObjects = 0; // of the object list, drawn as models
    uint32_t cellObjects = 0; // of the cells, drawn as models
    uint32_t marks = 0;
    uint32_t draws = 0;
    uint32_t shadows = 0;
    uint32_t shadowPieces = 0; // of them laid on the ground's shape: their draws
    uint32_t cells = 0;        // the cells looked at
    uint32_t cellsOut = 0;     // of them, skipped whole: no object in them, in the view or as near as it is drawn
    uint32_t cellsRead = 0;    // of them, read from the map into the cells' cache in this picture
    uint32_t trails = 0;       // trails drawn
    uint32_t puffs = 0;        // the smoke plumes' puffs drawn
    uint32_t lamps = 0;        // the light points drawn as glowing ones
    uint32_t leftOut = 0;      // past the tables' room
};

class ModernObjects
{
public:
    static constexpr size_t kMaxCovers = 4096;
    static constexpr size_t kMaxDraws = 8192;
    static constexpr size_t kMaxMarks = 16384;
    static constexpr size_t kMaxEntries = 131072;
    static constexpr size_t kMaxLevelChoices = 4096;
    static constexpr size_t kMaxLamps = 16384;
    // The glowing lamps of the cells' objects are drawn at least this far, times their kind's draw distance, whatever
    // the objects' multiplier.
    static constexpr uint32_t kLampDistance = 6;
    // The clouds are drawn at most this many times as far as the original draws them (30 km), whatever the objects'
    // multiplier.
    static constexpr uint32_t kMostCloudReach = 4;
    static constexpr size_t kMaxTrailVertices = 6 * 40 * 64 * 2; // every piece of 64 trails, and as many of smoke
    // A trail is drawn within this of the camera (world units: the original's, about 16 km) times the multiplier.
    static constexpr float kTrailReach = 524288.0f;
    // The cells' objects are looked for at most this far (world units: 64 km), the map's blocks a renderer keeps.
    static constexpr int32_t kMaxCellReach = 64000 * 32;
    // How far the original's tiles' tree has lowered a cell's tile when it measures its distance: 0x200 at level 0,
    // a quarter of it at level 2.
    static constexpr int32_t kTileLowered = 0x200 + 0x80;
    // A cell's object at the original's draw distance may measure 1 farther here than there (its eye's rounding).
    static constexpr float kCellDistanceSlack = 1.0f;
    // The cells' cache: a cell's kept objects read once from the map, their reach and their sphere; the slots a ring
    // of cells (more than the widest reach's cells across), the objects a pool emptied when full.
    static constexpr int32_t kCellSlotsSide = 64;
    static constexpr size_t kMaxCachedObjects = 65536;

    ModernObjects() = default;
    ModernObjects(const ModernObjects&) = delete;
    ModernObjects& operator=(const ModernObjects&) = delete;
    ~ModernObjects();

    // The kinds and models, their meshes and the picture's tables; they must live while this is used.
    void setModels(const scene::ObjectModels* models, const ModelMeshes* meshes, const data::PictureTables* tables);
    // The map's files the cells' objects and the ground under a shadow are read from (null: none).
    void setMap(sim::MapFiles* files);

    void setSettings(const ObjectSettings& settings)
    {
        if (settings.cellDetail != settings_.cellDetail)
        {
            forgetCells();
        }

        settings_ = settings;
    }

    // The cells' objects read again at the next picture: models built as they are needed came (ObjectPainter's
    // makeWaiting), which the cells read before left out.
    void forgetCells();

    // The look the picture is drawn in (a smoke puff's shape).
    void setLook(Look look)
    {
        look_ = look;
    }

    // The night's light points as glowing ones in the smooth look (render-modern.md "The night's lights"); off: as the
    // original's square dots. Turned on the first time it takes their list, a block of its own.
    void setLamps(bool on);
    // The smoke, the trails and the explosions as soft billows in the smooth look (render-modern.md "The soft smoke");
    // Off: as they are. Turned on the first time it takes its block; without the memory it stays off.
    void setSmoke(Smoke look);
    // The shadows laid on the ground's shape in the smooth look (render-modern.md "The shadows on the ground's shape");
    // off: flat at the ground's height under the object. Without the memory for it it stays off.
    void setGroundShadows(bool on);

    // The eye's way since the fade's beginning (render-modern.md "The fade"): in the smooth look the next builds'
    // objects and their levels of detail come and go by it; a Fade that is not on: at once.
    void setFade(const Fade& fade)
    {
        fade_ = fade;
    }

    // The level choices recorded while building (the tests), at most kMaxLevelChoices; null: none.
    void recordLevels(bool on)
    {
        recordLevels_ = on;
    }

    // The object the next builds leave out (a mirror's: the player's own aircraft, or none with 0) in place of the
    // cockpit view's subject; `use` false: the view's again.
    void setHidden(bool use, uint16_t id)
    {
        hiddenSet_ = use;
        hiddenId_ = id;
    }

    // The radar screen's camera's scene the next builds make (null: the view's again): the cells' objects alone (its
    // chain is the terrain, whose tree draws them; none of the list, no smoke), through its tables, flags and light,
    // the size factor by the screen camera's corners; the snapshot's step, never the smooth motion's moment.
    void setScreen(const RadarScreenScene* screen)
    {
        screen_ = screen;
    }

    // The objects of a picture of the snapshot through the camera; with the smooth motion's refresh made (its poses
    // smoothed), the list's objects at its poses and the scene's slots and the time of day at its moment.
    void build(const scene::FrameSnapshot& snapshot, const ModernCamera& camera, const SmoothMotion* motion = nullptr);

    // The drawing's generator (a part's flutter, a slot's random state) set back to where the last build began, so
    // that the same picture built again draws the same (the tests).
    void repeatDrawSeed()
    {
        seed_ = buildSeed_;
    }

    // The faces' triangles the draws' covers name (ModelDraw::firstCover, in the mesh of the draw under).
    std::span<const MeshFace> covers() const
    {
        return {covers_.data(), coverCount_};
    }

    std::span<const ModelDraw> draws() const
    {
        return {draws_.data(), drawCount_};
    }

    std::span<const MarkDraw> marks() const
    {
        return {marks_.data(), markCount_};
    }

    // Nothing of the picture's objects to draw.
    bool empty() const
    {
        return drawCount_ == 0 && markCount_ == 0 && trailVertexCount_ == 0 && lampCount_ == 0 &&
               (smoke_ == nullptr || smoke_->count() == 0);
    }

    std::span<const LampDraw> lamps() const
    {
        return {lamps_, lampCount_};
    }

    // The direction to the sun the last build lit the objects by (a unit vector in the world).
    const Vec3& sun() const
    {
        return sunWorld_;
    }

    std::span<const ShadeEntry> entries() const
    {
        return {entries_.data(), entryCount_};
    }

    // The smoke plumes' puffs, then the trails' ribbons: triangles, three corners each.
    std::span<const TrailVertex> trailVertices() const
    {
        return {trailVertices_.data(), trailVertexCount_};
    }

    // The edges the shadows' pieces are cut at (a draw's: cutCount of them from firstCut).
    std::span<const ShadowCut> cuts() const
    {
        return std::span<const ShadowCut>(cuts_.data(), cutCount_);
    }

    // The soft smoke's pieces and their light (null: none in this picture; the trails' vertices hold it all then).
    const SoftSmoke* smoke() const
    {
        return smoke_ != nullptr && smoke_->count() > 0 ? smoke_ : nullptr;
    }

    SmokeLight smokeLightOf(const ModernCamera& camera) const
    {
        return smokeLight(camera, sunWorld_, day_, smokeLook_);
    }

    std::span<const LevelChoice> levels() const
    {
        return {levels_.data(), levelCount_};
    }

    const ObjectsReport& report() const
    {
        return report_;
    }

    // The size of the target against the original's at 640 x 480, times the detail: the level of detail and the
    // model's reach are the original's at the distance over it.
    float sizeFactor() const
    {
        return sizeFactor_;
    }

private:
    struct Frame
    {
        std::array<Vec3, 3> axes{};
        Vec3 origin{};
        bool mirrored = false;
    };

    struct Item
    {
        float lodDistance = 0.0f; // the level of detail's distance over the size factor
        float lodBefore = 0.0f;   // the same at the fade's beginning
        float from = 0.0f;        // the pixels it is drawn in while it fades (ModelDraw's, 0 to 1)
        float to = 1.0f;
        float halfSize = 0.0f; // half the object's model's size (the light points)
        uint32_t object = 0;
        bool shadows = false; // by day
        float ground = 0.0f;  // the ground's height under it, relative to the camera
        float lamps = 1.0f;   // the share of its glowing lamps' light (none at their reach's end)
        float layers = 0.0f;  // the layers it is drawn over what lies under it
        bool flatten = false; // its draws flattened into a shadow
        bool still = false;   // ModelDraw's
        uint32_t under = 0;   // a flat part's: ModelDraw's
        uint32_t firstCover = 0;
        uint32_t coverCount = 0;
    };

    // An object within its kind's draw distance times `multiplier`.
    void listObject(const scene::DrawnObject& object, const scene::smooth::SmoothPose* pose, const ModernCamera& camera,
                    uint32_t multiplier);
    // The cloud layer's clouds around the camera.
    void cloudLayer(const scene::FrameSnapshot& snapshot, const ModernCamera& camera);
    void softCloud(const scene::DrawnObject& object, const ModernCamera& camera, uint32_t multiplier);

    // The clouds' models as soft shapes, each made when it is first drawn.
    struct CloudShapes
    {
        static constexpr size_t kKinds = 8;
        std::array<CloudShape, kKinds> shapes{};
        std::array<uint32_t, kKinds> kinds{};
        std::array<uint16_t, kKinds> top{}; // the two shades' colour words
        std::array<uint16_t, kKinds> under{};
        size_t count = 0;
    };

    size_t cloudShapeOf(uint32_t kind, int32_t mesh); // CloudShapes::kKinds: none

    // Where a trail begins: its offset's place on the object it follows as the picture draws it, relative to the
    // camera, and that object's way (world units a step).
    struct TrailStart
    {
        Vec3 at;
        Vec3 velocity;
    };

    static TrailStart trailStart(const scene::DrawnTrail& t, const scene::DrawnObject& object,
                                 const scene::smooth::SmoothPose* pose, const ModernCamera& camera);
    void trail(const scene::DrawnTrail& trail, const TrailStart* start, const ModernCamera& camera);
    void buildScene(const scene::FrameSnapshot& snapshot, const ModernCamera& camera, const SmoothMotion* motion);
    // A smoke plume's puffs; `steps` the picture's moment from the snapshot's step, `source` where it rises from on the
    // object it follows as the picture draws it.
    void plume(const scene::DrawnPlume& plume, float steps, const Vec3* source, const ModernCamera& camera);
    // One puff; `anyAtEye` false when the plume's sphere lies wholly before the eye (the original then draws none at
    // the eye).
    void puff(const Vec3& at, float radius, uint8_t colour, float share, float pattern, bool anyAtEye,
              const ModernCamera& camera);
    // The original's test of a sphere against its camera's view (classic WorldSmoke's cull, in that camera's scaled
    // space): -1 out of the view, 0 wholly before the eye, 1 reaching it.
    static int32_t originalSphereSeen(const ModernCamera& camera, const Vec3& centre, float radius);
    float patternShare(size_t pattern) const;
    // An effect's or a flame's colour word as the picture draws it.
    SmokeColour ownColour(uint16_t word, const scene::ColourWords& colours);
    // The mesh as a soft flame (FlameLook.h) in place of its faces; false when it is no flame.
    bool softFlame(int32_t mesh, const MeshLevel& level, const Frame& frame, const scene::ColourWords& colours,
                   const Item& item);

    // The picture's smoke is the soft one.
    bool softens() const
    {
        return smokeLook_ != Smoke::Off && smoke_ != nullptr && look_ == Look::Smooth && screen_ == nullptr;
    }

    // A frame index's colour in the picture's palette.
    SmokeColour colourOf(float index) const;
    // An effect whose model has round see-through faces (an explosion, a fire): each of them a puff, moving evenly
    // between the ages the model knows; what else it has is drawn as it is.
    void softEffect(const scene::DrawnObject& object, int32_t mesh, const Frame& frame, const Item& item);
    bool softMesh(int32_t mesh, int depth) const; // its model has such faces, its parts' too
    // A model's faces at a level as puffs; false in `others` when it has no other faces, true in `kept` when one of
    // the see-through ones is no puff.
    void addPuffs(const ModelMesh& mesh, const MeshLevel& level, const Frame& frame, const scene::ColourWords& colours,
                  const Item& item, bool& others, bool& kept);
    void cellObjects(const ModernCamera& camera);

    struct CellObject
    {
        core::fixed::Vector3i at{}; // its place in the world
        int32_t mesh = -1;
        uint16_t kind = 0;         // the low 9 bits
        int16_t heading = 0;       // the entry's
        uint16_t drawDistance = 0; // its kind's
        float reach = 0.0f;        // reachOf
        bool lamps = false;        // light points in its farthest level
    };

    struct CellSlot
    {
        bool used = false;
        bool present = false; // the map has its sub-block
        bool cached = false;  // its objects in the pool (else walked from the map: the pool was full)
        bool lamps = false;   // of them, some with lamps
        int32_t z = 0;
        int32_t x = 0;
        uint32_t first = 0;
        uint32_t count = 0;
        core::fixed::Vector3i centre{}; // its objects' spheres within `radius` of it
        float radius = 0.0f;
        core::fixed::Vector3i half{}; // their places within this of the centre, along each axis
        uint16_t drawDistance = 0;    // the farthest one's
    };

    // The slot of this cell's place, whichever cell it holds.
    CellSlot& slotAt(int32_t bz, int32_t bx);
    // The cell's slot, read from the map when it holds another cell.
    const CellSlot& cellSlot(int32_t bz, int32_t bx);
    // A cell's objects read from the map (its kept ones with a model), each given to `visit`.
    template <typename Visit>
    void readCell(int32_t bz, int32_t bx, const data::MapSubBlock& sub, Visit&& visit);
    // `shown`: how much of the cell shows (1 within the objects' reach, less while it fades); 0: it is past that
    // reach, only its objects' glowing lamps are drawn.
    void cellObject(const ModernCamera& camera, const CellObject& object, float fullMultiplier, float shown,
                    std::span<const int16_t> stateWords = {});
    void changedCellObjects(const ModernCamera& camera, const scene::DrawnCell& cell, int64_t centreZ, int64_t centreX,
                            float fullMultiplier, float shown);

    // The picture's things come and go softly (the smooth look, not the radar screen).
    bool fades() const
    {
        return fade_.on && look_ == Look::Smooth && screen_ == nullptr;
    }

    // The distance of a thing at the fade's beginning, as the original measures it now (`distance` without a fade):
    // the eye where it was, the thing as far back as its velocity (world units a step) says.
    int32_t distanceBefore(int32_t distance, const core::fixed::Vector3i& at,
                           const core::fixed::Vector3s& velocity) const;
    bool lampsFar(int32_t mesh) const; // light points in the mesh's farthest level

    // The picture's light points are glowing ones (at night, in the smooth look, not on the radar screen).
    bool glowing() const
    {
        return lampsOn_ && night_ && look_ == Look::Smooth && screen_ == nullptr;
    }

    // A mesh's first `count` light points as glowing ones; `side` the side drawn (-1: every).
    void addLamps(const ModelMesh& mesh, uint32_t count, const Frame& frame, int32_t side,
                  const scene::ColourWords& colours, float share);
    // The frame index of a light point's colour word.
    uint8_t lightColour(uint16_t word, const scene::ColourWords& colours);
    float reachOf(const data::ObjectKind& type, int32_t mesh) const;
    bool inView(const ModernCamera& camera, const Vec3& centre, float radius, float& depth) const;
    // The original's own test of an object's sphere (classic's sphereInView): in its camera's scaled space, in front
    // by the radius and within three radii of the view's wider sides.
    static bool inOriginalView(const ModernCamera& camera, const Vec3& centre, float radius);
    void mark(const Vec3& at, float pixels, const ModernCamera& camera, float share);
    void model(int32_t mesh, const Frame& frame, const scene::ColourWords* colours, bool nested, const Item& item,
               int depth);
    void modelAtLevel(int32_t mesh, int32_t level, const Frame& frame, const scene::ColourWords& colours,
                      const Item& item, int depth);
    void shadow(int32_t mesh, const Frame& frame, const scene::ColourWords& colours, const Item& item, int depth);

    // The flat parts a model drew, in its order: a later one in the plane of an earlier one is drawn a layer over it
    // (the original draws a model's faces and parts in order, the later over the earlier); and the model they lie on:
    // its draw, its frame, the side its faces are drawn by (-1: every face) and its level.
    struct FlatPart
    {
        Vec3 normal;
        float distance = 0.0f;
        float rank = 0.0f;
    };

    struct FlatParts
    {
        const ModelMesh& mesh;
        const Frame& frame;
        int32_t draw = -1; // -1: none (the draws full, or flattened into a shadow)
        int32_t side = -1;
        const MeshLevel& level;
        std::array<FlatPart, 32> parts{};
        size_t count = 0;
    };

    void childModel(const MeshPart& part, const Frame& posed, scene::ColourWords& moved, const Item& item, int depth,
                    bool inShadow, FlatParts* flat);
    float flatRank(int32_t mesh, const Frame& posed, FlatParts& flat) const;
    // The faces of its model drawn before a flat part that stand above it where they overlap, into the item's covers:
    // the depth would hide it there, the original draws it over them.
    void coverFlatPart(int32_t mesh, const MeshPart& part, const Frame& posed, const FlatParts& flat, Item& item);
    void flatten(ModelDraw& draw, const Item& item) const;
    // The draw just added as the shadow it throws: flattened (above), or with the ground's shape a draw for each face
    // it falls on, none when it falls on none.
    void layShadow(ModelDraw& draw, const Item& item);
    bool posePart(const ModelMesh& mesh, const MeshPart& part, const Frame& frame, scene::ColourWords& colours,
                  Frame& out);
    ModelDraw* addDraw(int32_t mesh, const Frame& frame, const Item& item);
    // `fixed`: the colours' bytes stay the same for the whole picture (a map cell's object without states).
    void resolveEntries(ModelDraw& draw, const ModelMesh& mesh, const scene::ColourWords& colours, bool fixed);
    scene::ColourWords ownColours(const data::ModelShape& shape) const;
    float groundUnder(int32_t x, int32_t z);
    float sine(int32_t angle) const;
    float cosine(int32_t angle) const;

    const scene::ObjectModels* models_ = nullptr;
    const ModelMeshes* meshes_ = nullptr;
    const data::PictureTables* tables_ = nullptr;
    ObjectSettings settings_{};
    std::optional<scene::TerrainBlocks> blocks_;
    std::optional<sim::Ground> ground_;
    bool groundShadows_ = false;
    ShadowGround* shadowGround_ = nullptr;
    sim::MapFiles* mapFiles_ = nullptr;
    static constexpr size_t kMaxCuts = 4096;
    std::array<ShadowCut, kMaxCuts> cuts_;
    size_t cutCount_ = 0;
    scene::SceneSlots slots_{};
    uint32_t seed_ = 0;
    uint32_t buildSeed_ = 0;           // seed_ when the last build began
    uint64_t seedMoment_ = UINT64_MAX; // the half step of the smooth motion the last build drew
    Look look_ = Look::Smooth;
    std::array<uint8_t, 2 * data::kModelColourSlots> defaultColours_{};
    bool hiddenSet_ = false;
    uint16_t hiddenId_ = 0;
    const RadarScreenScene* screen_ = nullptr;
    bool recordLevels_ = false;
    bool lampsOn_ = false;
    Fade fade_{};
    Smoke smokeLook_ = Smoke::Off;
    SoftSmoke* smoke_ = nullptr;
    CloudShapes* cloudShapes_ = nullptr; // null: the clouds stay faces

    // An effect being drawn softly: which of its two ages, its own number, the way to the part drawn (a digit a
    // level, so the parts' order is the numbers').
    struct EffectWalk
    {
        bool on = false;
        bool next = false; // the later age: its puffs alone
        uint32_t own = 0;
        uint64_t path = 0;
        float age = 0.0f;
        float share = 1.0f;
        float ground = kNoSmokeGround;
    };

    EffectWalk effect_{};
    std::array<uint8_t, 512> softKinds_{}; // whether a kind's model is drawn softly: 0 not known yet, 1 no, 2 yes
    // Whether a mesh is a flame: 0 not known yet, 1 no, 2 by itself, 3 only as a flame's part.
    std::array<uint8_t, ModelMeshes::kMaxMeshes> flames_{};
    std::array<float, data::kFillPatterns> patternShares_{};
    bool inFlame_ = false; // the parts of a flame being drawn
    float steps_ = 0.0f;   // the picture's moment from the snapshot's step

    // The picture's.
    const scene::FrameSnapshot* snapshot_ = nullptr;
    const ModernCamera* camera_ = nullptr;

    // The view's right, left, lower and upper side: its tangent, the length of (1, tangent) (inView).
    struct ViewSide
    {
        float tangent = 0.0f;
        float length = 1.0f;
    };

    std::array<ViewSide, 4> sides_{};
    uint32_t rootKind_ = 0; // the object being drawn (the level choices)
    bool rootCell_ = false;
    int32_t rootLod_ = 0;
    core::fixed::Vector3i cameraAt_{};
    Vec3 sunWorld_{};
    float ambient_ = 0.0f;
    float sunLight_ = 0.0f;
    bool day_ = false;
    bool night_ = false;
    float sizeFactor_ = 1.0f;
    float plumeFactor_ = 1.0f;  // the plumes' reach over the original's
    int32_t distanceShift_ = 5; // a distance's shift (the camera's units)
    float cameraScale_ = 1.0f;
    std::array<float, 3> lightSizes_{}; // the light points' symbols' sides (1 x 1, the middle, the largest)
    float markSize_ = 1.0f;

    // The large arrays without {}: each element has its own defaults; with it MSVC takes gigabytes (build.md
    // "Traps").
    std::array<ModelDraw, kMaxDraws> draws_;
    size_t drawCount_ = 0;
    std::array<MeshFace, kMaxCovers> covers_;
    size_t coverCount_ = 0;
    std::array<MarkDraw, kMaxMarks> marks_;
    size_t markCount_ = 0;
    LampDraw* lamps_ = nullptr; // kMaxLamps of them
    size_t lampCount_ = 0;
    std::array<ShadeEntry, kMaxEntries> entries_;
    size_t entryCount_ = 0;

    // Entries resolved in this picture, by the mesh (a slot for several of them), found again by all they come from.
    struct Resolved
    {
        int32_t mesh = -1;
        uint8_t levelFlags = 0;
        uint32_t seed = 0;
        const uint8_t* colours = nullptr;
        size_t size = 0;
        uint32_t first = 0;
    };

    std::array<Resolved, 64> resolved_{};
    size_t lastEntryFirst_ = 0; // the entries of the draw resolved last (a draw's equal ones share its range)
    size_t lastEntryCount_ = 0;
    std::array<LevelChoice, kMaxLevelChoices> levels_;
    size_t levelCount_ = 0;
    std::array<TrailVertex, kMaxTrailVertices> trailVertices_;
    size_t trailVertexCount_ = 0;

    // The cells' cache (kept from picture to picture).
    // Its slots and pool a block of its own on the heap, made with the map (build.md "Traps": Symbian B's large
    // blocks).
    struct CellCache;
    CellCache* cells_ = nullptr;
    ObjectsReport report_{};
};

} // namespace reborn::render::modern
