#include "render/modern/GatheredObjects.h"

#include <bit>
#include <new>

namespace reborn::render::modern
{

namespace
{
constexpr uint32_t kNowhere = 0xFFFF; // a vertex on the side that is not drawn

void mix(uint32_t& hash, uint32_t value)
{
    hash = (hash ^ value) * 0x01000193u;
    hash ^= hash >> 15;
}

void mix(uint32_t& hash, float value)
{
    mix(hash, std::bit_cast<uint32_t>(value));
}

void mix(uint32_t& hash, const Vec3& value)
{
    mix(hash, value.x);
    mix(hash, value.y);
    mix(hash, value.z);
}

bool near(float a, float b, float within)
{
    return a - b <= within && b - a <= within;
}
} // namespace

GatheredObjects::~GatheredObjects()
{
    close();
}

bool GatheredObjects::open()
{
    if (room_ == nullptr)
    {
        room_ = new (std::nothrow) Room();
    }

    return room_ != nullptr;
}

void GatheredObjects::close()
{
    forget();
    delete room_;
    room_ = nullptr;
}

void GatheredObjects::forget()
{
    if (room_ != nullptr)
    {
        for (Kept& kept : room_->meshes)
        {
            delete[] kept.vertices;
            delete[] kept.indices;
            kept = Kept{};
        }
    }

    keyCount_ = vertexCount_ = indexCount_ = 0;
    ranges_ = {};
    made_ = showing_ = false;
}

void GatheredObjects::keep(uint32_t gpu, std::span<const MeshVertex> vertices,
                           const std::array<std::span<const uint16_t>, kMeshLists>& indices)
{
    if (room_ == nullptr || gpu >= room_->meshes.size() || vertices.empty() || vertices.size() > room_->places.size())
    {
        return;
    }

    Kept& kept = room_->meshes[gpu];

    delete[] kept.vertices;
    delete[] kept.indices;
    kept = Kept{};

    size_t total = 0;

    for (size_t l = 0; l < kMeshLists; ++l)
    {
        kept.first[l] = static_cast<uint32_t>(total);
        total += indices[l].size();
    }

    kept.vertices = new (std::nothrow) MeshVertex[vertices.size()];
    kept.indices = new (std::nothrow) uint16_t[total + 1];

    if (kept.vertices == nullptr || kept.indices == nullptr)
    {
        delete[] kept.vertices;
        delete[] kept.indices;
        kept = Kept{};

        return;
    }

    kept.vertexCount = static_cast<uint32_t>(vertices.size());

    for (size_t i = 0; i < vertices.size(); ++i)
    {
        kept.vertices[i] = vertices[i];
    }

    for (size_t l = 0; l < kMeshLists; ++l)
    {
        for (size_t i = 0; i < indices[l].size(); ++i)
        {
            kept.indices[kept.first[l] + i] = indices[l][i];
        }
    }
}

// The corners the processor would count for the draw.
uint32_t GatheredObjects::cornersOf(const ModelDraw& draw, const ModelMeshes& meshes)
{
    const ModelMesh& mesh = meshes.mesh(draw.mesh);

    if (draw.shadow == ShadowMode::List)
    {
        return mesh.indexCount[kListShadow];
    }

    const MeshLevel& level = meshes.level(mesh, draw.level);
    uint32_t corners = level.ends[kListFaces] + level.ends[kListSheer];

    corners += (draw.levelFlags & data::kModelLevelDetail) != 0 ? level.ends[kListDetail] : 0;
    corners += (draw.levelFlags & data::kModelLevelLines) != 0 ? level.ends[kListLines] : 0;

    return corners;
}

// One that fades, has square lights or a marking drawn over what covers it is always drawn by itself; so is one whose
// see-through faces are drawn as soft puffs (a burst): gathered, they would be drawn as they are over the billow.
bool GatheredObjects::mayBeGathered(const ModelDraw& draw, const ModelMeshes& meshes) const
{
    if (draw.cutCount > 0 || draw.puffs) // (a shadow cut at the ground's edges has a program of its own)
    {
        return false;
    }

    const ModelMesh& mesh = meshes.mesh(draw.mesh);

    return draw.from == 0 && draw.to == 255 && draw.pointSize <= 0.0f && draw.coverCount == 0 &&
           mesh.gpu < room_->meshes.size() && room_->meshes[mesh.gpu].vertices != nullptr;
}

// All that the draw's corners are made of but the light.
uint32_t GatheredObjects::keyOf(const ModelDraw& draw, std::span<const ShadeEntry> entries)
{
    uint32_t hash = 0x811C9DC5u;

    mix(hash, static_cast<uint32_t>(draw.mesh));
    mix(hash, uint32_t{draw.level} << 16 | uint32_t{draw.levelFlags} << 8 | static_cast<uint32_t>(draw.shadow));
    mix(hash, static_cast<uint32_t>(draw.side));
    mix(hash, draw.layers);

    for (const Vec3& axis : draw.axes)
    {
        mix(hash, axis);
    }

    mix(hash, draw.origin);

    for (const ShadeEntry& entry : entries)
    {
        mix(hash, entry.kind);
        mix(hash, entry.base);
        mix(hash, entry.scale);

        if (entry.kind > 2.5f) // of a flat one the value is the light
        {
            mix(hash, entry.value);
        }
    }

    return hash;
}

// The parts of an object (its draws stand one after another) all in the list or none: along the seam of two parts, one
// placed by the processor and one by the GPU, single pixels of what is behind showed through. With `counted` all when
// the processor counts them sooner than the driver takes their draws. Its shadows and its markings, which have no such
// seam, each for itself; a part with nothing to draw is none.
void GatheredObjects::keepWhole(std::span<const ModelDraw> draws, const ModelMeshes& meshes, bool counted)
{
    std::array<bool, ModernObjects::kMaxDraws>& taken = room_->steady;
    const auto isPart = [&](size_t i)
    { return draws[i].shadow == ShadowMode::None && draws[i].coverCount == 0 && cornersOf(draws[i], meshes) != 0; };

    for (size_t first = 0; first < draws.size();)
    {
        size_t end = first;
        bool whole = true;
        uint64_t corners = 0;
        uint64_t parts = 0;

        for (; end < draws.size() && draws[end].object == draws[first].object; ++end)
        {
            if (isPart(end))
            {
                whole = whole && taken[end];
                corners += cornersOf(draws[end], meshes);
                ++parts;
            }
        }

        if (!whole || (counted && corners > moving_ * parts))
        {
            for (size_t i = first; i < end; ++i)
            {
                taken[i] = taken[i] && !isPart(i);
            }
        }

        first = end;
    }
}

bool GatheredObjects::gather(const ModernObjects& objects, const ModelMeshes& meshes, const Light& light,
                             std::span<const float> patternShares, float shadowShare)
{
    showing_ = false;

    if (room_ == nullptr)
    {
        return false;
    }

    Room& room = *room_;
    const std::span<const ModelDraw> draws = objects.draws();

    // The draws that may be gathered: those that stand still, with setMoving every one. Which of them are not the last
    // picture's? A few: they move by themselves, the others stay gathered. More: another view, everything begins anew
    // (with setMoving the small ones are put together at once).
    size_t looked = 0;
    size_t changed = 0;

    for (size_t i = 0; i < draws.size(); ++i)
    {
        const ModelDraw& d = draws[i];

        if (!d.still && moving_ == 0)
        {
            continue;
        }

        const uint32_t key = keyOf(d, objects.entries().subspan(d.firstEntry, d.entryCount));
        uint8_t& moved = room.moved[looked];

        if (looked >= keyCount_ || room.keys[looked] != key)
        {
            ++changed;
            moved = kRestPictures;
        }
        else if (moved != 0)
        {
            --moved;
        }

        room.keys[looked++] = key;
    }

    const bool few = looked == keyCount_ && (moving_ != 0 ? changed <= kFewMoving : changed * 8 < looked);

    keyCount_ = looked;

    if (!few)
    {
        room.moved.fill(0);
    }

    looked = 0;

    for (size_t i = 0; i < draws.size(); ++i)
    {
        const ModelDraw& d = draws[i];

        room.steady[i] = false;

        if (!d.still && moving_ == 0)
        {
            continue;
        }

        const bool rests = room.moved[looked++] == 0;
        const bool taken =
            few ? rests : moving_ != 0 && (d.shadow == ShadowMode::None || cornersOf(d, meshes) <= moving_);

        room.steady[i] = taken && mayBeGathered(d, meshes);
    }

    if (moving_ != 0)
    {
        keepWhole(draws, meshes, !few);
    }

    looked = 0;

    uint32_t set = 0x811C9DC5u;
    bool any = false;

    for (size_t i = 0; i < draws.size(); ++i)
    {
        if (!draws[i].still && moving_ == 0)
        {
            continue;
        }

        const uint32_t key = room.keys[looked++];

        if (room.steady[i])
        {
            any = true;
            mix(set, key);
            mix(set, static_cast<uint32_t>(i));
        }
    }

    if (!any)
    {
        return false;
    }

    const Vec3& sun = objects.sun();
    constexpr float kOne = 16384.0f;
    const bool lit = near(light.ambient, light_.ambient, kLightSlack * kOne) &&
                     near(light.sunLight, light_.sunLight, kLightSlack * kOne) && near(sun.x, sun_.x, kLightSlack) &&
                     near(sun.y, sun_.y, kLightSlack) && near(sun.z, sun_.z, kLightSlack);

    showing_ = true;

    if (made_ && madeSet_ == set && lit && shadowShare == shadowShare_)
    {
        return false;
    }

    light_ = light;
    sun_ = sun;
    shadowShare_ = shadowShare;
    make(objects, meshes, patternShares);
    made_ = true;
    madeSet_ = set;

    return true;
}

void GatheredObjects::make(const ModernObjects& objects, const ModelMeshes& meshes,
                           std::span<const float> patternShares)
{
    Room& room = *room_;
    const std::span<const ModelDraw> draws = objects.draws();

    vertexCount_ = indexCount_ = 0;

    for (size_t i = 0; i < draws.size(); ++i)
    {
        room.held[i] = room.steady[i];
    }

    for (const Part part : {kFaces, kLines, kShadows, kSheer})
    {
        ranges_[part].first = static_cast<uint32_t>(indexCount_);

        for (size_t i = 0; i < draws.size(); ++i)
        {
            const ModelDraw& d = draws[i];
            const bool shadow = d.shadow != ShadowMode::None;

            if (!room.held[i] || shadow != (part == kShadows))
            {
                continue;
            }

            const ModelMesh& mesh = meshes.mesh(d.mesh);
            const MeshLevel& level = meshes.level(mesh, d.level);
            const bool detail = (d.levelFlags & data::kModelLevelDetail) != 0;
            bool fits = true;

            if (part == kLines)
            {
                fits = (d.levelFlags & data::kModelLevelLines) == 0 ||
                       add(objects, d, mesh, kListLines, level.ends[kListLines], patternShares);
            }
            else if (part == kSheer)
            {
                fits = add(objects, d, mesh, kListSheer, level.ends[kListSheer], patternShares);
            }
            else if (d.shadow == ShadowMode::List)
            {
                fits = add(objects, d, mesh, kListShadow, mesh.indexCount[kListShadow], patternShares);
            }
            else
            {
                const size_t before = indexCount_;

                fits = add(objects, d, mesh, kListFaces, level.ends[kListFaces], patternShares) &&
                       (!detail || add(objects, d, mesh, kListDetail, level.ends[kListDetail], patternShares)) &&
                       (!shadow || add(objects, d, mesh, kListSheer, level.ends[kListSheer], patternShares));
                indexCount_ = fits ? indexCount_ : before;
            }

            // The list is full: this one by itself, its faces drawn twice at worst when only its lines or its sheer
            // ones did not fit.
            room.held[i] = fits;
        }

        ranges_[part].count = static_cast<uint32_t>(indexCount_) - ranges_[part].first;
    }
}

// The models' shader's work (ObjectPainter.cpp), a corner at a time.
bool GatheredObjects::add(const ModernObjects& objects, const ModelDraw& draw, const ModelMesh& mesh, MeshList list,
                          uint32_t count, std::span<const float> patternShares)
{
    Room& room = *room_;
    const Kept& kept = room.meshes[mesh.gpu];

    if (indexCount_ + count > room.indices.size())
    {
        return false;
    }

    if (mark_ >= 0xFFFFu)
    {
        room.places.fill(0);
        mark_ = 0;
    }

    ++mark_;

    const std::span<const ShadeEntry> entries = objects.entries().subspan(draw.firstEntry, draw.entryCount);
    const bool shadow = draw.shadow != ShadowMode::None;
    const size_t indicesBefore = indexCount_;
    const size_t corners = list == kListLines ? 2 : 3;

    const auto shareOf = [&](float pattern)
    {
        const size_t p = pattern > 0.0f ? static_cast<size_t>(pattern) : 0;

        return p < patternShares.size() ? patternShares[p] : 1.0f;
    };

    const auto shadeOf = [&](float index, float facing)
    {
        const size_t e = static_cast<size_t>(index);

        return e < entries.size() ? entryShade(entries[e], light_.ambient, light_.sunLight, facing, true) : 0.0f;
    };

    // The number of a mesh's vertex in the list, kNowhere when its face shows its other side.
    const auto placeOf = [&](uint16_t from) -> uint32_t
    {
        uint32_t& place = room.places[from];

        if (place >> 16 == mark_)
        {
            return place & 0xFFFFu;
        }

        const MeshVertex& v = kept.vertices[from];

        place = mark_ << 16 | kNowhere;

        GatheredVertex out;
        float layers = draw.layers + v.layer;

        if (shadow)
        {
            layers = kShadowLayers;
            out.shade = kShadowShade;
            out.second = -1.0f;
            out.share = shadowShare_;
        }
        else
        {
            const float facing = draw.eye.x * v.px + draw.eye.y * v.py + draw.eye.z * v.pz - v.pd;
            const float index = facing < 0.0f ? v.back : v.front;

            if (index < 0.0f || (draw.side >= 0 &&
                                 (static_cast<uint32_t>(v.sides + 0.5f) >> static_cast<uint32_t>(draw.side) & 1u) == 0))
            {
                return kNowhere;
            }

            const float along = v.nx * draw.sun.x + v.ny * draw.sun.y + v.nz * draw.sun.z;
            const float lit = facing < 0.0f ? -along : along;

            out.shade = shadeOf(index, lit);
            out.second = v.second >= 0.0f ? shadeOf(v.second, lit) : v.second;
            out.share = v.pattern >= 0.0f ? shareOf(v.pattern) : 1.0f;
        }

        const float pull = 1.0f - layers * kLayerShare;
        const std::array<Vec3, 3>& a = draw.axes;

        out.x = (a[0].x * v.x + a[1].x * v.y + a[2].x * v.z + draw.origin.x) * pull;
        out.y = (a[0].y * v.x + a[1].y * v.y + a[2].y * v.z + draw.origin.y) * pull;
        out.z = (a[0].z * v.x + a[1].z * v.y + a[2].z * v.z + draw.origin.z) * pull;

        if (vertexCount_ >= room.vertices.size())
        {
            full_ = true;
            return kNowhere;
        }

        room.vertices[vertexCount_] = out;
        place = mark_ << 16 | static_cast<uint32_t>(vertexCount_++);

        return place & 0xFFFFu;
    };

    full_ = false;

    const uint16_t* const from = kept.indices + kept.first[list];

    for (size_t i = 0; i + corners <= count && !full_; i += corners)
    {
        std::array<uint32_t, 3> at{};
        bool drawn = true;

        for (size_t c = 0; c < corners; ++c)
        {
            at[c] = placeOf(from[i + c]);
            drawn = drawn && at[c] != kNowhere;
        }

        for (size_t c = 0; drawn && c < corners; ++c)
        {
            room.indices[indexCount_++] = static_cast<uint16_t>(at[c]);
        }
    }

    if (full_)
    {
        indexCount_ = indicesBefore;
        return false;
    }

    return true;
}

} // namespace reborn::render::modern
