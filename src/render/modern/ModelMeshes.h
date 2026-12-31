// The models as meshes for the GPU (.claude/docs/render-modern.md "The objects"): each model of the objects' kinds and
// each model nested in one built once: its faces as triangles (concave polygons too, up to 128 corners), each corner
// with its normal (a smooth face's own, Gouraud) and its face's plane (the eye's side chooses the front or the back
// colour), the lines and the light points; its levels of detail as ranges of each list (a level draws the faces
// before its count); its colour words as entries resolved each picture; its parts in the order of their faces; its
// shadow's faces. A decal (a face lying on an earlier one, the markings) gets a layer that draws it over. No GL here.
#pragma once

#include "data/Model.h"
#include "render/modern/ModernCamera.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::scene
{
struct ObjectModels;
}

namespace reborn::render::modern
{

// A vertex of a model's mesh: in world units (the model's vertex << its shift) along the model's axes.
struct MeshVertex
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float nx = 0.0f, ny = 0.0f, nz = 0.0f;             // the normal Gouraud shades by (a smooth face's corner's)
    float px = 0.0f, py = 0.0f, pz = 0.0f, pd = -1.0f; // the face's plane (normal, distance); lines and lights none
    float front = -1.0f, back = -1.0f;                 // the colour entries (-1: not drawn on that side)
    float second = kNoSecond;                          // a patterned face's second colour (-1: its clear bits clear)
    float pattern = -1.0f;                             // the fill pattern (-1: solid)
    float layer = 0.0f;                                // a decal's layer over the faces under it
    float sides = 0.0f; // the sides whose face lists name its face, a bit each (a mesh with sides, ModelMesh)

    static constexpr float kNoSecond = -2.0f; // a plain face
};

static_assert(sizeof(MeshVertex) == 16 * sizeof(float));

// The lists of a mesh's indices (16-bit, into its vertices).
enum MeshList : uint8_t
{
    kListFaces,  // the polygons (kinds 2 and 3) as triangles, but the sheer ones
    kListDetail, // the polygons of kind 4, at the levels with the detail flag
    kListLines,  // the lines (kinds 0 and 1) and the patterned faces' outlines as segments, at the levels with lines
    kListLights, // the light points (kind 6), drawn at night
    kListShadow, // the shadow's polygons as triangles
    kListSheer,  // the patterned faces whose clear bits are clear (kind 3): seen through, drawn after all that is not
    kMeshLists,
};

// Whether a list holds the model's own polygons, whatever level or sort.
constexpr bool polygonList(uint8_t list)
{
    return list == kListFaces || list == kListDetail || list == kListSheer;
}

// How a colour word is drawn: a polygon's (lit by its normal when the word and the level say so), flat (a patterned
// face's, a line's), or a light point's.
enum class EntryUse : uint8_t
{
    Polygon,
    Flat,
    Light,
};

struct ColourEntry
{
    uint16_t word = 0;
    EntryUse use = EntryUse::Polygon;
};

// A level of detail: drawn while the object is nearer than its distance; the faces before its count, so each list's
// indices up to its end.
struct MeshLevel
{
    uint16_t distance = 0;
    uint8_t flags = 0;
    uint8_t own = 0; // the model's own level it is a step of (a joined mesh has more), else its number
    uint16_t faceCount = 0;
    std::array<uint32_t, kMeshLists> ends{};
};

// A part of a mesh: its face (number, record), the mesh of a nested model (kind 0x10), and whether the shadow's list
// names it.
struct MeshPart
{
    uint16_t faceNumber = 0;
    data::ModelFace face{};
    int32_t nested = -1;
    bool inModel = false;  // among the model's faces
    bool inShadow = false; // among the shadow's faces
    uint32_t sides = 0;    // the sides whose face lists name it, a bit each (a mesh with sides)
};

// Where a polygon's triangles lie in a mesh's list (no indices: a face of another kind, or not drawn).
struct MeshFace
{
    uint32_t firstIndex = 0;
    uint16_t indexCount = 0;
    uint8_t list = kMeshLists;
};

// A light point of a mesh, in the light points' list's order: its place (model units), its colour entry and the sides
// whose face lists name it.
struct MeshLamp
{
    Vec3 at{};
    uint16_t entry = 0;
    uint32_t sides = 0;
};

// A built mesh's description (its vertices and indices are handed to the GPU, not kept).
struct ModelMesh
{
    data::ModelShape shape{};
    uint32_t vertexCount = 0;
    std::array<uint32_t, kMeshLists> indexCount{};
    uint32_t firstLevel = 0;
    uint16_t levelCount = 0;
    bool hasLevels = false;
    uint32_t firstEntry = 0;
    uint16_t entryCount = 0;
    uint32_t firstPart = 0;
    uint16_t partCount = 0;
    bool joined = false;    // its parts' faces are among its own (ModelMeshes::joinParts): it has no parts
    uint32_t firstFace = 0; // its faces' triangles, by their numbers
    uint32_t faceCount = 0; // 0: none kept (the table full)
    uint32_t firstLamp = 0; // its light points kept (as many as the list's, fewer with the table full)
    uint32_t lampCount = 0;
    bool hasShadow = false;
    uint16_t shadowDistance = 0;
    float radius = 0.0f; // the farthest vertex from the model's origin (world units)
    bool planar = false; // its polygons all in one plane (a marking drawn over the model it lies on)
    Vec3 planeNormal{};  // a planar mesh's plane (model units): its unit normal and its distance from the origin
    float planeDistance = 0.0f;
    std::array<Vec3, 4> planeCorners{}; // and the corners, in turn, of the rectangle in it that holds its polygons
    // Its sides (models.md "The tables"): a draw shows only the faces of the side the eye is most in front of (each
    // vertex's `sides`), none while no side faces the eye; 0: every face (no sides, or more than kMaxMeshSides).
    uint8_t sideCount = 0;
    uint32_t gpu = 0; // the GPU's handle (the renderer's)
};

// The most sides a mesh chooses its faces by (a vertex's bits, exact in a float).
inline constexpr size_t kMaxMeshSides = 24;

// Why a mesh could not be built whole.
enum class MeshError : uint8_t
{
    None,
    Vertices, // more vertices than 16-bit indices reach (or the scratch holds)
    Indices,  // more indices than the scratch holds
    Entries,  // more colour words than a draw's entries (the rest drawn in the first)
    Corners,  // a polygon of more corners than kMaxPolygonCorners (cut there)
};

// The most corners of a polygon cut into triangles (the original's models: up to 128).
inline constexpr size_t kMaxPolygonCorners = 128;
// The most colour entries one draw resolves (the vertex shader's uniforms: OpenGL ES 2.0 guarantees 128 vectors).
inline constexpr size_t kMaxEntries = 64;

// A polygon's corners (a plane's points seen along its normal) cut into triangles: ear clipping in the plane
// (concave ones too; a corner repeated or on a line with its neighbours passed over), a fan where no ear is left (a
// polygon crossing itself). Three corner numbers a triangle in `out` (room for 3 * (count - 2)); the count of
// triangles.
size_t triangulate(std::span<const Vec3> corners, const Vec3& normal, std::span<uint16_t> out);

// The normal of a polygon's corners by Newell's sum (any winding, concave too), its length twice their area.
Vec3 newellNormal(std::span<const Vec3> corners);

// So many indices of each list.
using MeshCounts = std::array<uint32_t, kMeshLists>;

// What a mesh is built into: the scratch of its vertices and of each list's indices.
struct MeshScratch
{
    std::span<MeshVertex> vertices;
    std::array<std::span<uint16_t>, kMeshLists> indices;
};

// The meshes of every kind's model and the models nested in them, built once.
class ModelMeshes
{
public:
    static constexpr size_t kMaxMeshes = 4096;
    static constexpr size_t kMaxLevels = 8192;
    static constexpr size_t kMaxEntryTable = kMaxMeshes * 16;
    static constexpr size_t kMaxParts = 32768;
    static constexpr size_t kMaxFaces = 65536;
    static constexpr size_t kMaxLamps = 2048;         // SCE 1.5's models have 744 in all
    static constexpr size_t kScratchVertices = 32768; // 2 MB (the original's largest model has 1,404)
    static constexpr size_t kScratchIndices = 196608;

    ModelMeshes() = default;
    ModelMeshes(const ModelMeshes&) = delete;
    ModelMeshes& operator=(const ModelMeshes&) = delete;
    ~ModelMeshes();

    // Called with each mesh built: its vertices and lists, to keep (the GPU's buffers); returns its handle.
    using UploadFunction = uint32_t (*)(void* context, const ModelMesh& mesh, std::span<const MeshVertex> vertices,
                                        const std::array<std::span<const uint16_t>, kMeshLists>& indices);

    // Every kind's model with a model, and the models they nest, through `upload` (null: built and counted only).
    // The models must live while this is used.
    void build(const scene::ObjectModels& models, UploadFunction upload, void* context);
    // Nothing built at once: a kind's model waits from the first time its mesh is asked for (kindMesh) until
    // makeWaiting builds it, up to `most` of them a call (returned: how many). For a device on which all of them take
    // too long.
    void buildAsNeeded(const scene::ObjectModels& models);
    size_t makeWaiting(size_t most, UploadFunction upload, void* context);

    size_t waiting() const
    {
        return waitingCount_;
    }

    // One model (and those it nests) built; its mesh's number, -1 when the tables are full.
    int32_t add(const data::ModelShape& shape, UploadFunction upload, void* context);
    void clear();

    // The mesh of a kind's model (-1: none, or it waits to be built).
    int32_t kindMesh(uint32_t kind) const
    {
        const size_t index = kind & 0x1FF;
        const int32_t mesh = index < kindMeshes_.size() ? kindMeshes_[index] : -1;

        if (mesh == kNotBuilt)
        {
            kindMeshes_[index] = kWaits;
            waiting_[waitingCount_++] = static_cast<uint16_t>(index);
        }

        return mesh < 0 ? -1 : mesh;
    }

    const ModelMesh& mesh(int32_t index) const
    {
        return meshes_[static_cast<size_t>(index)];
    }

    size_t meshCount() const
    {
        return meshCount_;
    }

    const MeshLevel& level(const ModelMesh& mesh, size_t index) const
    {
        return levels_[mesh.firstLevel + index];
    }

    // A level of detail of a mesh for a distance (the original's: the last of the leading levels whose distance is
    // above it; none of them: the first, or none when `nested` asks for none then), -1 when none.
    int32_t chooseLevel(const ModelMesh& mesh, float distance, bool nested) const;

    const ColourEntry& entry(const ModelMesh& mesh, size_t index) const
    {
        return entries_[mesh.firstEntry + index];
    }

    const MeshPart& part(const ModelMesh& mesh, size_t index) const
    {
        return parts_[mesh.firstPart + index];
    }

    const MeshLamp& lamp(const ModelMesh& mesh, size_t index) const
    {
        return lamps_[mesh.firstLamp + index];
    }

    // The triangles of a polygon of the mesh by its face's number.
    MeshFace face(const ModelMesh& mesh, size_t number) const
    {
        return number < mesh.faceCount ? faces_[mesh.firstFace + number] : MeshFace{};
    }

    // What the building met: the meshes not whole (by MeshError), the most vertices, triangles and entries of one.
    std::array<uint32_t, 5> errors{};
    uint32_t mostVertices = 0;
    uint32_t mostEntries = 0;
    uint64_t triangles = 0;
    uint64_t vertices = 0;

private:
    int32_t find(const data::ModelShape& shape) const;
    struct Piece;
    // The model's faces, its origin at `from`, after the vertices, the indices and the colour entries there are.
    MeshError buildOne(ModelMesh& mesh, const Vec3& from, MeshScratch& scratch, MeshCounts& counts);
    bool partsStand(const ModelMesh& mesh) const;
    bool joinParts(ModelMesh& mesh, MeshScratch& scratch, MeshCounts& first);
    bool joinStep(std::span<Piece> pieces, float distance, MeshScratch& scratch, const MeshCounts& first,
                  MeshCounts& counts, MeshLevel& step) const;

    std::array<ModelMesh, kMaxMeshes> meshes_;
    size_t meshCount_ = 0;
    // A kind's mesh, -1 (none), or as needed: not asked for yet, then waiting (each kind once).
    static constexpr int32_t kNotBuilt = -2;
    static constexpr int32_t kWaits = -3;
    mutable std::array<int32_t, 512> kindMeshes_{};
    mutable std::array<uint16_t, 512> waiting_{};
    mutable size_t waitingCount_ = 0;
    const scene::ObjectModels* asNeeded_ = nullptr;
    std::array<MeshLevel, kMaxLevels> levels_;
    size_t levelCount_ = 0;
    std::array<ColourEntry, kMaxEntryTable> entries_;
    size_t entryCount_ = 0;
    std::array<MeshPart, kMaxParts> parts_;
    size_t partCount_ = 0;
    std::array<MeshFace, kMaxFaces> faces_;
    size_t faceCount_ = 0;
    std::array<MeshLamp, kMaxLamps> lamps_;
    size_t lampCount_ = 0;

    // The scratch of one mesh (its vertices, its lists' indices) and of its faces while it is built: blocks of their
    // own on the heap, made at the first mesh, so no block is larger than a few MB (build.md "Traps": Symbian B).
    bool makeScratch();

    struct FaceSpan
    {
        uint32_t firstVertex = 0;
        uint16_t corners = 0;
        uint32_t firstIndex = 0; // in its list
        uint32_t indexCount = 0;
        uint8_t list = kMeshLists;
        Vec3 normal{};
        float distance = 0.0f;
        float layer = 0.0f;
        float minU = 0.0f, maxU = 0.0f, minV = 0.0f, maxV = 0.0f; // its extent in its plane
        uint8_t axis = 0;
    };

    struct Scratch;
    Scratch* scratch_ = nullptr;
    MeshVertex* scratchVertices_ = nullptr; // kScratchVertices of them
};

} // namespace reborn::render::modern
