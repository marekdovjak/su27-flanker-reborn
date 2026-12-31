// The objects that stand still drawn together (.claude/docs/render-modern.md "The objects gathered"): the models of the
// map cells' objects whose draws are the same from picture to picture (the camera does not move: the menu's scene)
// put into one list of triangles, each corner's place and shades counted here once as the models' shader counts them,
// so that hundreds of draws become one. For a graphics driver that takes its time over every draw (Symbian's phones:
// about 0.1 ms). With setMoving also while it moves: the small draws, put together anew for every picture, where the
// processor counts their corners sooner than the driver takes the draw. In the smooth look only. Portable, no GL:
// ObjectPainter draws what this makes.
#pragma once

#include "data/PictureTables.h"
#include "render/modern/ModelMeshes.h"
#include "render/modern/ModernObjects.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace reborn::render::modern
{

// A corner: its place relative to the camera (its layer's pull in it), its shade, the second colour's (below 0: none,
// as the models' shader has it) and the pattern's share.
struct GatheredVertex
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float shade = 0.0f;
    float second = 0.0f;
    float share = 1.0f;
};

static_assert(sizeof(GatheredVertex) == 6 * sizeof(float));

class GatheredObjects
{
public:
    static constexpr size_t kMaxVertices = 40960;
    static constexpr size_t kMaxIndices = 98304;
    // The light may change so far from the one the corners were shaded by (of 1) before they are shaded again.
    static constexpr float kLightSlack = 1.0f / 128.0f;

    // A draw that changed while most others did not (a turning aerial) stays out of the list until it has been the same
    // in so many pictures.
    static constexpr uint8_t kRestPictures = 255;
    // With setMoving: more draws that changed than these cost the driver more than the whole list made anew.
    static constexpr size_t kFewMoving = 8;

    // The parts of the list, in the order they are drawn: the faces, the lines, the shadows, the faces seen through.
    enum Part : uint8_t
    {
        kFaces,
        kLines,
        kShadows,
        kSheer,
        kParts
    };

    struct Range
    {
        uint32_t first = 0;
        uint32_t count = 0;
    };

    struct Light
    {
        float ambient = 0.0f; // 1.14's numbers, as the shader's
        float sunLight = 0.0f;
    };

    GatheredObjects() = default;
    GatheredObjects(const GatheredObjects&) = delete;
    GatheredObjects& operator=(const GatheredObjects&) = delete;
    ~GatheredObjects();

    // Takes its memory (false: none left, then nothing is ever gathered) or gives all of it back.
    bool open();
    void close();

    bool isOpen() const
    {
        return room_ != nullptr;
    }

    // An object whose parts have at most so many corners each on the average is gathered though it changes from picture
    // to picture, one of its own states too, and a shadow of at most so many; 0: only what stands still.
    void setMoving(uint32_t corners)
    {
        moving_ = corners;
    }

    bool moving() const
    {
        return moving_ != 0;
    }

    // A mesh's vertices and lists as they go to the GPU, kept by its handle (without memory for it its draws stay
    // drawn one by one); all of them forgotten.
    void keep(uint32_t gpu, std::span<const MeshVertex> vertices,
              const std::array<std::span<const uint16_t>, kMeshLists>& indices);
    void forget();

    // Looks at a picture's draws: true when the list was made anew (to be handed to the GPU). `patternShares`: the
    // share of each pattern's pixels drawn, `shadowShare` how dark a shadow is.
    bool gather(const ModernObjects& objects, const ModelMeshes& meshes, const Light& light,
                std::span<const float> patternShares, float shadowShare);

    // Whether the picture's draw of this number is in the list.
    bool holds(size_t draw) const
    {
        return showing_ && draw < ModernObjects::kMaxDraws && room_->held[draw];
    }

    // The list as it is to be drawn (nothing while the draws change).
    Range range(Part part) const
    {
        return showing_ ? ranges_[part] : Range{};
    }

    std::span<const GatheredVertex> vertices() const
    {
        return room_ == nullptr ? std::span<const GatheredVertex>{} : std::span(room_->vertices.data(), vertexCount_);
    }

    std::span<const uint16_t> indices() const
    {
        return room_ == nullptr ? std::span<const uint16_t>{} : std::span(room_->indices.data(), indexCount_);
    }

private:
    struct Kept
    {
        MeshVertex* vertices = nullptr;
        uint16_t* indices = nullptr;
        uint32_t vertexCount = 0;
        std::array<uint32_t, kMeshLists> first{};
    };

    struct Room
    {
        std::array<GatheredVertex, kMaxVertices> vertices;
        std::array<uint16_t, kMaxIndices> indices{};
        std::array<uint32_t, ModernObjects::kMaxDraws> keys{}; // of the last picture's draws looked at, in their order
        std::array<uint8_t, ModernObjects::kMaxDraws> moved{}; // beside it: the pictures it stays out of the list yet
        std::array<bool, ModernObjects::kMaxDraws> steady{};   // by the draw's number: as in the last picture
        std::array<bool, ModernObjects::kMaxDraws> held{};
        std::array<Kept, ModelMeshes::kMaxMeshes> meshes;
        // A mesh's vertex in the list: the draw's mark above, its number below.
        std::array<uint32_t, ModelMeshes::kScratchVertices> places{};
    };

    static uint32_t cornersOf(const ModelDraw& draw, const ModelMeshes& meshes);
    bool mayBeGathered(const ModelDraw& draw, const ModelMeshes& meshes) const;
    void keepWhole(std::span<const ModelDraw> draws, const ModelMeshes& meshes, bool counted);
    static uint32_t keyOf(const ModelDraw& draw, std::span<const ShadeEntry> entries);
    void make(const ModernObjects& objects, const ModelMeshes& meshes, std::span<const float> patternShares);
    bool add(const ModernObjects& objects, const ModelDraw& draw, const ModelMesh& mesh, MeshList list, uint32_t count,
             std::span<const float> patternShares);

    Room* room_ = nullptr;
    size_t keyCount_ = 0;
    size_t vertexCount_ = 0;
    size_t indexCount_ = 0;
    std::array<Range, kParts> ranges_{};
    uint32_t moving_ = 0;
    uint32_t mark_ = 0;
    uint32_t madeSet_ = 0; // the draws of the list, one number
    bool made_ = false;
    bool showing_ = false;
    bool full_ = false; // the list has no room for the draw being added
    Light light_{};
    float shadowShare_ = 0.0f;
    Vec3 sun_{};
};

} // namespace reborn::render::modern
