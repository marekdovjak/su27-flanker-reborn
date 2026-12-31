#include "render/modern/ModelMeshes.h"

#include "scene/ObjectModels.h"

#include <new>

namespace reborn::render::modern
{

namespace
{
constexpr float kOne = 16384.0f; // a normal's 1.14

float magnitude(float v)
{
    return v < 0.0f ? -v : v;
}

// The vector of length 1 along v; false (and v unchanged) when it has no length.
bool normalise(Vec3& v)
{
    const float length = squareRoot(dot(v, v));

    if (!(length > 1e-6f))
    {
        return false;
    }

    v = {v.x / length, v.y / length, v.z / length};

    return true;
}

// The axis the normal is longest along (0 x, 1 y, 2 z): the plane is seen along it.
uint8_t dominantAxis(const Vec3& n)
{
    const float ax = magnitude(n.x);
    const float ay = magnitude(n.y);
    const float az = magnitude(n.z);

    if (ax >= ay && ax >= az)
    {
        return 0;
    }

    return ay >= az ? 1 : 2;
}

// A point's two coordinates in the plane seen along the axis, turned so that the normal's side is counterclockwise.
void planar(const Vec3& p, uint8_t axis, bool flip, float& u, float& v)
{
    switch (axis)
    {
    case 0:
        u = p.y;
        v = p.z;
        break;

    case 1:
        u = p.z;
        v = p.x;
        break;

    default:
        u = p.x;
        v = p.y;
        break;
    }

    if (flip)
    {
        v = -v;
    }
}

float area2(float ax, float ay, float bx, float by, float cx, float cy)
{
    return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
}
} // namespace

Vec3 newellNormal(std::span<const Vec3> corners)
{
    Vec3 n{};

    for (size_t i = 0; i < corners.size(); ++i)
    {
        const Vec3& a = corners[i];
        const Vec3& b = corners[(i + 1) % corners.size()];

        n.x += (a.y - b.y) * (a.z + b.z);
        n.y += (a.z - b.z) * (a.x + b.x);
        n.z += (a.x - b.x) * (a.y + b.y);
    }

    return n;
}

size_t triangulate(std::span<const Vec3> corners, const Vec3& normal, std::span<uint16_t> out)
{
    const size_t count = corners.size() < kMaxPolygonCorners ? corners.size() : kMaxPolygonCorners;

    if (count < 3)
    {
        return 0;
    }

    const uint8_t axis = dominantAxis(normal);
    const float along = axis == 0 ? normal.x : (axis == 1 ? normal.y : normal.z);
    std::array<float, kMaxPolygonCorners> u{};
    std::array<float, kMaxPolygonCorners> v{};

    for (size_t i = 0; i < count; ++i)
    {
        planar(corners[i], axis, along < 0.0f, u[i], v[i]);
    }

    // The corners left, a corner repeated (the same place as the one before) passed over.
    std::array<uint16_t, kMaxPolygonCorners> left{};
    size_t n = 0;

    for (size_t i = 0; i < count; ++i)
    {
        if (n > 0 && u[left[n - 1]] == u[i] && v[left[n - 1]] == v[i])
        {
            continue;
        }

        left[n++] = static_cast<uint16_t>(i);
    }

    while (n > 1 && u[left[n - 1]] == u[left[0]] && v[left[n - 1]] == v[left[0]])
    {
        --n;
    }

    // The winding as the plane is seen: the ears are the corners turning its way.
    float area = 0.0f;

    for (size_t i = 0; i < n; ++i)
    {
        const size_t j = (i + 1) % n;

        area += u[left[i]] * v[left[j]] - u[left[j]] * v[left[i]];
    }

    const float sense = area < 0.0f ? -1.0f : 1.0f;
    size_t made = 0;

    const auto emit = [&](uint16_t a, uint16_t b, uint16_t c)
    {
        if (3 * made + 3 <= out.size())
        {
            out[3 * made] = a;
            out[3 * made + 1] = b;
            out[3 * made + 2] = c;
            ++made;
        }
    };

    size_t guard = 0;
    size_t at = 0;

    while (n > 3 && guard < n * n * 2 + 16)
    {
        ++guard;

        const size_t ip = (at + n - 1) % n;
        const size_t in = (at + 1) % n;
        const uint16_t a = left[ip];
        const uint16_t b = left[at];
        const uint16_t c = left[in];
        const float turn = area2(u[a], v[a], u[b], v[b], u[c], v[c]) * sense;
        bool ear = turn > 0.0f;

        for (size_t k = 0; ear && k < n; ++k)
        {
            const uint16_t p = left[k];

            if (p == a || p == b || p == c || (u[p] == u[a] && v[p] == v[a]) || (u[p] == u[b] && v[p] == v[b]) ||
                (u[p] == u[c] && v[p] == v[c]))
            {
                continue;
            }

            const float d1 = area2(u[a], v[a], u[b], v[b], u[p], v[p]) * sense;
            const float d2 = area2(u[b], v[b], u[c], v[c], u[p], v[p]) * sense;
            const float d3 = area2(u[c], v[c], u[a], v[a], u[p], v[p]) * sense;

            if (d1 >= 0.0f && d2 >= 0.0f && d3 >= 0.0f)
            {
                ear = false;
            }
        }

        if (turn == 0.0f)
        {
            // On a line with its neighbours: dropped, no triangle.
            for (size_t k = at; k + 1 < n; ++k)
            {
                left[k] = left[k + 1];
            }

            --n;
            at = at % n;
            guard = 0;

            continue;
        }

        if (ear)
        {
            emit(a, b, c);

            for (size_t k = at; k + 1 < n; ++k)
            {
                left[k] = left[k + 1];
            }

            --n;
            at = at % n;
            guard = 0;

            continue;
        }

        at = (at + 1) % n;

        if (guard > 2 * n + 2)
        {
            break; // no ear left: crossing itself
        }
    }

    // What is left as a fan.
    for (size_t k = 1; k + 1 < n; ++k)
    {
        emit(left[0], left[k], left[k + 1]);
    }

    return made;
}

// The most models joined into one mesh (joinParts).
constexpr size_t kMaxPieces = 16;

// A model whose faces go into a joined mesh: the mesh's own, or a part's.
struct ModelMeshes::Piece
{
    ModelMesh mesh;
    uint16_t faceNumber = 0; // the part's in its model
    MeshCounts first{};      // where its indices begin in the scratch
    MeshCounts next{};       // and the first of them the joined lists do not have yet
};

struct ModelMeshes::Scratch
{
    std::array<Piece, kMaxPieces> pieces{};
    std::array<uint16_t, kScratchIndices> indices{};
    std::array<FaceSpan, 8192> faces;
    std::array<std::array<uint32_t, kMeshLists>, 8193> faceStarts{};
    std::array<uint32_t, 8192> faceSides{};
};

ModelMeshes::~ModelMeshes()
{
    delete scratch_;
    delete[] scratchVertices_;
}

bool ModelMeshes::makeScratch()
{
    if (scratch_ == nullptr)
    {
        scratch_ = new (std::nothrow) Scratch;
    }

    if (scratchVertices_ == nullptr)
    {
        scratchVertices_ = new (std::nothrow) MeshVertex[kScratchVertices];
    }

    return scratch_ != nullptr && scratchVertices_ != nullptr;
}

void ModelMeshes::clear()
{
    meshCount_ = 0;
    levelCount_ = 0;
    entryCount_ = 0;
    partCount_ = 0;
    faceCount_ = 0;
    lampCount_ = 0;
    kindMeshes_.fill(-1);
    waitingCount_ = 0;
    asNeeded_ = nullptr;
    errors = {};
    mostVertices = 0;
    mostEntries = 0;
    triangles = 0;
    vertices = 0;
}

void ModelMeshes::build(const scene::ObjectModels& models, UploadFunction upload, void* context)
{
    clear();

    for (size_t kind = 0; kind < data::kObjectKinds && kind < kindMeshes_.size(); ++kind)
    {
        if (const data::ModelShape* shape = models.shape(static_cast<uint32_t>(kind)))
        {
            kindMeshes_[kind] = add(*shape, upload, context);
        }
    }
}

void ModelMeshes::buildAsNeeded(const scene::ObjectModels& models)
{
    clear();
    asNeeded_ = &models;

    for (size_t kind = 0; kind < data::kObjectKinds && kind < kindMeshes_.size(); ++kind)
    {
        kindMeshes_[kind] = models.shape(static_cast<uint32_t>(kind)) != nullptr ? kNotBuilt : -1;
    }
}

size_t ModelMeshes::makeWaiting(size_t most, UploadFunction upload, void* context)
{
    const size_t count = most < waitingCount_ ? most : waitingCount_;

    for (size_t i = 0; i < count; ++i)
    {
        const size_t kind = waiting_[i];

        kindMeshes_[kind] = add(*asNeeded_->shape(static_cast<uint32_t>(kind)), upload, context);
    }

    for (size_t i = count; i < waitingCount_; ++i)
    {
        waiting_[i - count] = waiting_[i];
    }

    waitingCount_ -= count;

    return count;
}

int32_t ModelMeshes::find(const data::ModelShape& shape) const
{
    const uint8_t* file = shape.bytesFrom(static_cast<uint16_t>(data::kModelOffsetBase)).data();

    for (size_t i = 0; i < meshCount_; ++i)
    {
        const data::ModelShape& other = meshes_[i].shape;

        if (other.place() == shape.place() &&
            other.bytesFrom(static_cast<uint16_t>(data::kModelOffsetBase)).data() == file)
        {
            return static_cast<int32_t>(i);
        }
    }

    return -1;
}

int32_t ModelMeshes::add(const data::ModelShape& shape, UploadFunction upload, void* context)
{
    const int32_t found = find(shape);

    if (found >= 0)
    {
        return found;
    }

    // The nested models first: this mesh's parts name them, and the scratch is one.
    const uint16_t faceCount = shape.head().faces == 0 ? uint16_t{0} : shape.faceCount();

    for (int32_t f = 0; f < faceCount; ++f)
    {
        const data::ModelFace face = shape.face(f);

        if (face.kind() == data::ModelFaceKind::PartModel && face.part().reference != 0)
        {
            (void)add(shape.nested(face.part().reference), upload, context);
        }
    }

    if (meshCount_ >= meshes_.size() || !makeScratch())
    {
        return -1;
    }

    ModelMesh& mesh = meshes_[meshCount_];

    mesh = ModelMesh{};
    mesh.shape = shape;
    mesh.firstEntry = static_cast<uint32_t>(entryCount_);

    MeshScratch scratch;

    scratch.vertices = std::span<MeshVertex>(scratchVertices_, kScratchVertices);

    const size_t share = kScratchIndices / kMeshLists;

    for (size_t l = 0; l < kMeshLists; ++l)
    {
        scratch.indices[l] = std::span<uint16_t>(scratch_->indices.data() + l * share, share);
    }

    const MeshError error = buildOne(mesh, Vec3{}, scratch, mesh.indexCount);

    if (error != MeshError::None)
    {
        ++errors[static_cast<size_t>(error)];
    }

    MeshCounts first{};

    mesh.joined = partsStand(mesh) && joinParts(mesh, scratch, first);

    const MeshCounts& counts = mesh.indexCount;

    mostVertices = mesh.vertexCount > mostVertices ? mesh.vertexCount : mostVertices;
    mostEntries = mesh.entryCount > mostEntries ? mesh.entryCount : mostEntries;
    vertices += mesh.vertexCount;
    triangles += (counts[kListFaces] + counts[kListDetail] + counts[kListSheer]) / 3;

    if (upload != nullptr)
    {
        std::array<std::span<const uint16_t>, kMeshLists> lists;

        for (size_t l = 0; l < kMeshLists; ++l)
        {
            lists[l] = std::span<const uint16_t>(scratch.indices[l].data() + first[l], counts[l]);
        }

        mesh.gpu = upload(context, mesh, std::span<const MeshVertex>(scratch.vertices.data(), mesh.vertexCount), lists);
    }

    return static_cast<int32_t>(meshCount_++);
}

int32_t ModelMeshes::chooseLevel(const ModelMesh& mesh, float distance, bool nested) const
{
    if (!mesh.hasLevels)
    {
        return 0;
    }

    const auto above = [&](int32_t n)
    { return static_cast<float>(level(mesh, static_cast<size_t>(n)).distance) > distance; };
    int32_t n = 0;

    while (n < mesh.levelCount && above(n))
    {
        ++n;
    }

    return n > 0 || nested ? n - 1 : 0;
}

namespace
{
// Whether a level draws a list: one without its lines or its detail draws none of them.
bool levelDraws(uint8_t flags, uint8_t list)
{
    return (list != kListDetail || (flags & data::kModelLevelDetail) != 0) &&
           (list != kListLines || (flags & data::kModelLevelLines) != 0);
}

// Whether the polygons of a list are lit by their normals at a level that draws it.
bool listLit(const data::ModelShape& shape, uint8_t list)
{
    const int32_t levels = shape.head().levels == 0 ? 0 : shape.levelCount();
    bool lit = levels == 0;

    for (int32_t i = 0; i < levels; ++i)
    {
        const uint8_t flags = shape.level(i).flags;

        lit = lit || (levelDraws(flags, list) && (flags & data::kModelLevelLit) != 0);
    }

    return lit;
}
} // namespace

// Whether all the parts of a mesh only stand at their places in it (a group of trees): always there, not turned, moved
// or coloured by a command, plain models. What goes by the part's own model (its sides, its shadow, a marking's
// layers, the lamps' reach) keeps the parts apart, and so do lines of the mesh's own: a part's face that lies on one is
// drawn over it, but a joined mesh's lines come after all its faces.
bool ModelMeshes::partsStand(const ModelMesh& mesh) const
{
    if (mesh.partCount == 0 || mesh.partCount >= kMaxPieces || mesh.shape.head().sides != 0 || mesh.hasShadow ||
        mesh.indexCount[kListLines] != 0 || mesh.indexCount[kListLights] != 0)
    {
        return false;
    }

    for (size_t i = 0; i < mesh.partCount; ++i)
    {
        const MeshPart& p = part(mesh, i);
        const data::ModelPartRecord record = p.face.part();

        if (p.nested < 0 || record.visibility != 0)
        {
            return false;
        }

        for (int32_t c = 0; c < record.commandCount; ++c)
        {
            if (p.face.command(c).word != 0)
            {
                return false;
            }
        }

        const ModelMesh& nested = meshes_[static_cast<size_t>(p.nested)];

        if (nested.partCount != 0 || nested.joined || nested.shape.head().sides != 0 || nested.hasShadow ||
            nested.planar || nested.indexCount[kListLights] != 0)
        {
            return false;
        }
    }

    return true;
}

// The parts' faces into their model's mesh, so that all of it is one draw. Its levels are the steps between the
// distances at which the model or a part changes its own. Where its lists begin in the scratch in `first`. False, with
// the mesh as it was, where that cannot be.
bool ModelMeshes::joinParts(ModelMesh& mesh, MeshScratch& scratch, MeshCounts& first)
{
    const std::span<Piece> pieces(scratch_->pieces.data(), size_t{mesh.partCount} + 1);

    pieces[0] = Piece{};
    pieces[0].mesh = mesh;

    const int16_t shift = mesh.shape.head().shift;
    const float unit = shift > 0 && shift < 16 ? static_cast<float>(1u << shift) : 1.0f;
    MeshCounts built = mesh.indexCount;
    float radius = mesh.radius;

    for (size_t i = 1; i < pieces.size(); ++i)
    {
        const MeshPart& p = part(mesh, i - 1);
        const data::ModelPartRecord record = p.face.part();
        const ModelMesh& before = pieces[i - 1].mesh;
        Piece& piece = pieces[i];

        piece = Piece{};
        piece.faceNumber = p.faceNumber;
        piece.first = piece.next = built;
        piece.mesh.shape = mesh.shape.nested(record.reference);
        piece.mesh.firstEntry = mesh.firstEntry;
        piece.mesh.entryCount = before.entryCount;
        piece.mesh.vertexCount = before.vertexCount;

        const Vec3 at{record.pivot[0] * unit, record.pivot[1] * unit, record.pivot[2] * unit};

        if (buildOne(piece.mesh, at, scratch, built) != MeshError::None)
        {
            return false;
        }

        radius = piece.mesh.radius > radius ? piece.mesh.radius : radius;
    }

    // The farthest distance under `below` at which one of them changes its level (0: none).
    const auto changeUnder = [&](uint32_t below)
    {
        uint32_t farthest = 0;

        for (const Piece& piece : pieces)
        {
            for (size_t k = 0; piece.mesh.hasLevels && k < piece.mesh.levelCount; ++k)
            {
                const uint32_t distance = level(piece.mesh, k).distance;

                farthest = distance < below && distance > farthest ? distance : farthest;
            }
        }

        return farthest;
    };

    const uint32_t farthest = level(mesh, 0).distance;

    if (changeUnder(0x10000) > farthest)
    {
        return false; // a part seen from farther than its model
    }

    const size_t firstLevel = levelCount_;
    MeshCounts joined{};

    for (uint32_t distance = farthest; distance > 0;)
    {
        const uint32_t nearest = changeUnder(distance);
        MeshLevel step;

        if (levelCount_ >= levels_.size() ||
            !joinStep(pieces, static_cast<float>(nearest), scratch, built, joined, step))
        {
            return false;
        }

        step.distance = static_cast<uint16_t>(distance);
        levels_[levelCount_++] = step;
        distance = nearest;
    }

    mesh.firstLevel = static_cast<uint32_t>(firstLevel);
    mesh.levelCount = static_cast<uint16_t>(levelCount_ - firstLevel);
    mesh.hasLevels = mesh.hasLevels || mesh.levelCount > 1;
    mesh.entryCount = pieces.back().mesh.entryCount;
    mesh.vertexCount = pieces.back().mesh.vertexCount;
    mesh.radius = radius;
    mesh.partCount = 0;
    mesh.faceCount = 0;
    mesh.indexCount = joined;
    first = built;

    return true;
}

// A step of a joined mesh: what each piece draws at the distance, put after what the farther steps drew, with all the
// flags set (a list not drawn ends at 0). False where a piece draws less of a list than farther away beside others that
// draw it, or lights it at some of its levels only.
bool ModelMeshes::joinStep(std::span<Piece> pieces, float distance, MeshScratch& scratch, const MeshCounts& first,
                           MeshCounts& counts, MeshLevel& step) const
{
    std::array<const MeshLevel*, kMaxPieces> drawn{};

    for (size_t i = 0; i < pieces.size(); ++i)
    {
        const int32_t chosen = chooseLevel(pieces[i].mesh, distance, i > 0);
        const bool there = chosen >= 0 && (i == 0 || pieces[i].faceNumber < drawn[0]->faceCount);

        drawn[i] = there ? &level(pieces[i].mesh, static_cast<size_t>(chosen)) : nullptr;
    }

    step = *drawn[0];
    step.flags = data::kModelLevelDetail | data::kModelLevelLines | data::kModelLevelLit;

    for (uint8_t list = 0; list < kMeshLists; ++list)
    {
        bool any = false;
        bool less = false;

        for (size_t i = 0; i < pieces.size(); ++i)
        {
            Piece& piece = pieces[i];
            const uint32_t end =
                drawn[i] != nullptr && levelDraws(drawn[i]->flags, list) ? drawn[i]->ends[list] : piece.first[list];
            const bool shows = end > piece.first[list];

            if (shows && (list == kListFaces || list == kListDetail) &&
                ((drawn[i]->flags & data::kModelLevelLit) != 0) != listLit(piece.mesh.shape, list))
            {
                return false;
            }

            any = any || shows;
            less = less || end < piece.next[list];

            for (; piece.next[list] < end; ++piece.next[list])
            {
                const size_t to = size_t{first[list]} + counts[list];

                if (to >= scratch.indices[list].size())
                {
                    return false;
                }

                scratch.indices[list][to] = scratch.indices[list][piece.next[list]];
                ++counts[list];
            }
        }

        if (any && less)
        {
            return false;
        }

        step.ends[list] = any ? counts[list] : 0;
    }

    return true;
}

MeshError ModelMeshes::buildOne(ModelMesh& mesh, const Vec3& from, MeshScratch& scratch, MeshCounts& counts)
{
    const data::ModelShape& shape = mesh.shape;
    const data::ModelHeadRecord& head = shape.head();
    const float unit = head.shift > 0 && head.shift < 16 ? static_cast<float>(1u << head.shift) : 1.0f;
    const int32_t vertexTotal = head.vertices == 0 ? 0 : shape.vertexCount();
    int32_t faceTotal = head.faces == 0 ? 0 : shape.faceCount();
    MeshError error = MeshError::None;

    if (static_cast<size_t>(faceTotal) > scratch_->faces.size())
    {
        faceTotal = static_cast<int32_t>(scratch_->faces.size());
        error = MeshError::Indices;
    }

    const auto position = [&](int32_t index) -> Vec3
    {
        if (index < 0 || index >= vertexTotal)
        {
            return {};
        }

        const data::ModelVertexRecord v = shape.vertex(index);

        return {v.x * unit + from.x, v.y * unit + from.y, v.z * unit + from.z};
    };

    mesh.firstPart = static_cast<uint32_t>(partCount_);
    mesh.firstLamp = static_cast<uint32_t>(lampCount_);

    const auto entryOf = [&](uint16_t word, EntryUse use) -> float
    {
        for (uint16_t i = 0; i < mesh.entryCount; ++i)
        {
            const ColourEntry& e = entries_[mesh.firstEntry + i];

            if (e.word == word && e.use == use)
            {
                return static_cast<float>(i);
            }
        }

        if (mesh.entryCount >= kMaxEntries || entryCount_ >= entries_.size())
        {
            error = MeshError::Entries;
            return 0.0f;
        }

        entries_[entryCount_++] = ColourEntry{word, use};

        return static_cast<float>(mesh.entryCount++);
    };

    uint32_t made = mesh.vertexCount;

    const auto vertex = [&](const MeshVertex& v) -> bool
    {
        if (made >= scratch.vertices.size() || made >= 65536)
        {
            error = MeshError::Vertices;
            return false;
        }

        scratch.vertices[made++] = v;

        return true;
    };

    const auto index = [&](MeshList list, uint32_t value)
    {
        if (counts[list] >= scratch.indices[list].size())
        {
            error = MeshError::Indices;
            return;
        }

        scratch.indices[list][counts[list]++] = static_cast<uint16_t>(value);
    };

    const auto addPart = [&](uint16_t number, const data::ModelFace& face, bool inModel) -> MeshPart*
    {
        for (uint32_t i = mesh.firstPart; i < partCount_; ++i)
        {
            if (parts_[i].faceNumber == number)
            {
                return &parts_[i];
            }
        }

        if (partCount_ >= parts_.size())
        {
            return nullptr;
        }

        MeshPart& part = parts_[partCount_++];

        part = MeshPart{};
        part.faceNumber = number;
        part.face = face;
        part.inModel = inModel;
        part.sides = number < faceTotal ? scratch_->faceSides[number] : 0u;

        if (face.kind() == data::ModelFaceKind::PartModel && face.part().reference != 0)
        {
            part.nested = find(shape.nested(face.part().reference));
        }

        ++mesh.partCount;

        return &part;
    };

    std::array<Vec3, kMaxPolygonCorners> corners{};
    std::array<uint16_t, 3 * kMaxPolygonCorners> cut{};

    // A polygon's vertices and triangles: its corners (cut to kMaxPolygonCorners), each corner's normal, its plane.
    const auto polygon = [&](const data::ModelFace& face, MeshList list, int32_t cornerCount, bool smooth, Vec3 normal,
                             const MeshVertex& base, FaceSpan* span) -> bool
    {
        if (cornerCount > static_cast<int32_t>(kMaxPolygonCorners))
        {
            cornerCount = static_cast<int32_t>(kMaxPolygonCorners);
            error = MeshError::Corners;
        }

        if (cornerCount < 3)
        {
            return false;
        }

        for (int32_t i = 0; i < cornerCount; ++i)
        {
            corners[static_cast<size_t>(i)] = position(face.corner(i));
        }

        const std::span<const Vec3> points(corners.data(), static_cast<size_t>(cornerCount));
        Vec3 newell = newellNormal(points);

        if (!normalise(normal))
        {
            normal = newell;

            if (!normalise(normal))
            {
                return false; // no area
            }
        }

        if (!normalise(newell))
        {
            newell = normal;
        }

        const size_t count = triangulate(points, newell, cut);
        const uint32_t first = made;
        const float distance = dot(normal, corners[0]);

        for (int32_t i = 0; i < cornerCount; ++i)
        {
            MeshVertex v = base;
            const Vec3& p = corners[static_cast<size_t>(i)];

            v.x = p.x;
            v.y = p.y;
            v.z = p.z;

            Vec3 n = normal;

            if (smooth)
            {
                const data::ModelVertexRecord r = shape.vertex(face.corner(i) + 1);
                Vec3 own{static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.z)};

                if (normalise(own))
                {
                    n = own;
                }
            }

            v.nx = n.x;
            v.ny = n.y;
            v.nz = n.z;
            v.px = normal.x;
            v.py = normal.y;
            v.pz = normal.z;
            v.pd = distance;

            if (!vertex(v))
            {
                return false;
            }
        }

        const uint32_t firstIndex = counts[list];

        for (size_t t = 0; t < 3 * count; ++t)
        {
            index(list, first + cut[t]);
        }

        if (span != nullptr)
        {
            span->firstVertex = first;
            span->corners = static_cast<uint16_t>(cornerCount);
            span->firstIndex = firstIndex;
            span->indexCount = counts[list] - firstIndex;
            span->list = static_cast<uint8_t>(list);
            span->normal = normal;
            span->distance = distance;
            span->axis = dominantAxis(normal);

            for (int32_t i = 0; i < cornerCount; ++i)
            {
                float u = 0.0f;
                float w = 0.0f;

                planar(corners[static_cast<size_t>(i)], span->axis, false, u, w);

                if (i == 0 || u < span->minU)
                {
                    span->minU = u;
                }

                if (i == 0 || u > span->maxU)
                {
                    span->maxU = u;
                }

                if (i == 0 || w < span->minV)
                {
                    span->minV = w;
                }

                if (i == 0 || w > span->maxV)
                {
                    span->maxV = w;
                }
            }
        }

        return true;
    };

    // Lines through the corners (open, or closed), one colour.
    const auto lines = [&](const data::ModelFace& face, bool closed, float entry)
    {
        const int32_t n = face.cornerCount();
        const uint32_t first = made;

        for (int32_t i = 0; i < n; ++i)
        {
            MeshVertex v;
            const Vec3 p = position(face.corner(i));

            v.x = p.x;
            v.y = p.y;
            v.z = p.z;
            v.front = v.back = entry;

            if (!vertex(v))
            {
                return;
            }
        }

        for (int32_t i = 0; i + 1 < n; ++i)
        {
            index(kListLines, first + static_cast<uint32_t>(i));
            index(kListLines, first + static_cast<uint32_t>(i) + 1);
        }

        if (closed && n > 2)
        {
            index(kListLines, first + static_cast<uint32_t>(n) - 1);
            index(kListLines, first);
        }
    };

    // The sides that name each face (the original draws the faces of one side's list).
    for (int32_t f = 0; f < faceTotal; ++f)
    {
        scratch_->faceSides[f] = 0;
    }

    mesh.sideCount = 0;

    if (head.sides != 0 && shape.sideCount() > 0 && shape.sideCount() <= kMaxMeshSides)
    {
        mesh.sideCount = static_cast<uint8_t>(shape.sideCount());

        for (int32_t i = 0; i < static_cast<int32_t>(shape.sideCount()); ++i)
        {
            const data::ModelFaceList list = shape.sideFaces(i);

            for (int32_t k = 0; k < static_cast<int32_t>(list.count()); ++k)
            {
                const uint16_t number = list.face(k);

                if (number < faceTotal)
                {
                    scratch_->faceSides[number] |= uint32_t{1} << i;
                }
            }
        }
    }

    for (int32_t f = 0; f < faceTotal; ++f)
    {
        scratch_->faceStarts[static_cast<size_t>(f)] = counts;

        const uint32_t faceFirst = made;
        FaceSpan& span = scratch_->faces[static_cast<size_t>(f)];

        span = FaceSpan{};

        const data::ModelFace face = shape.face(f);

        switch (face.kind())
        {
        case data::ModelFaceKind::Line:
        case data::ModelFaceKind::Loop:
            lines(face, face.kind() == data::ModelFaceKind::Loop, entryOf(face.line().colour, EntryUse::Flat));
            break;

        case data::ModelFaceKind::Polygon:
        case data::ModelFaceKind::Detail:
        {
            const data::ModelPolygonRecord record = face.polygon();

            if (record.colour == data::kModelColourNone && record.backColour == data::kModelColourNone)
            {
                break;
            }

            const bool smooth = face.smooth();
            const MeshList list = face.kind() == data::ModelFaceKind::Detail ? kListDetail : kListFaces;
            const EntryUse use = listLit(shape, list) ? EntryUse::Polygon : EntryUse::Flat;
            MeshVertex base;

            base.front = record.colour == data::kModelColourNone ? -1.0f : entryOf(record.colour, use);
            base.back = record.backColour == data::kModelColourNone ? -1.0f : entryOf(record.backColour, use);

            const Vec3 normal{record.normal[0] / kOne, record.normal[1] / kOne, record.normal[2] / kOne};
            const int32_t count = smooth ? face.cornerCount() - 1 : face.cornerCount();

            (void)polygon(face, list, count, smooth, normal, base, &span);

            break;
        }

        case data::ModelFaceKind::Patterned:
        {
            const data::ModelPatternedRecord record = face.patterned();

            if (record.colour != data::kModelColourNone)
            {
                MeshVertex base;

                base.front = base.back = entryOf(record.colour, EntryUse::Flat);
                base.second = record.secondColour == data::kModelColourNone
                                  ? -1.0f
                                  : entryOf(record.secondColour, EntryUse::Flat);
                base.pattern = static_cast<float>(record.pattern);
                (void)polygon(face, base.second < 0.0f ? kListSheer : kListFaces, face.cornerCount(), false, Vec3{},
                              base, &span);
            }

            if (record.outlineColour != data::kModelColourNone)
            {
                lines(face, true, entryOf(record.outlineColour, EntryUse::Flat));
            }

            break;
        }

        case data::ModelFaceKind::Lights:
        {
            const float entry = entryOf(face.line().colour, EntryUse::Light);

            for (int32_t i = 0; i < face.cornerCount(); ++i)
            {
                MeshVertex v;
                const Vec3 p = position(face.corner(i));

                v.x = p.x;
                v.y = p.y;
                v.z = p.z;
                v.front = v.back = entry;

                const uint32_t at = made;

                if (vertex(v))
                {
                    index(kListLights, at);

                    if (lampCount_ < lamps_.size() && mesh.lampCount + 1 == counts[kListLights])
                    {
                        lamps_[lampCount_++] =
                            MeshLamp{p, static_cast<uint16_t>(entry), scratch_->faceSides[static_cast<size_t>(f)]};
                        ++mesh.lampCount;
                    }
                }
            }

            break;
        }

        case data::ModelFaceKind::PartModel:
        case data::ModelFaceKind::PartKind:
        case data::ModelFaceKind::PartSlotKind:
            (void)addPart(static_cast<uint16_t>(f), face, true);
            break;

        default:
            break;
        }

        for (uint32_t v = faceFirst; v < made; ++v)
        {
            scratch.vertices[v].sides = static_cast<float>(scratch_->faceSides[static_cast<size_t>(f)]);
        }
    }

    scratch_->faceStarts[static_cast<size_t>(faceTotal)] = counts;

    // The decals: a face lying in the plane of an earlier one it overlaps is drawn over it (one layer more).
    constexpr float kPlaneTolerance = 1.5f;
    constexpr float kEdge = 0.5f;

    for (int32_t f = 0; f < faceTotal; ++f)
    {
        FaceSpan& a = scratch_->faces[static_cast<size_t>(f)];

        if (!polygonList(a.list))
        {
            continue;
        }

        float layer = 0.0f;

        for (int32_t g = 0; g < f; ++g)
        {
            const FaceSpan& b = scratch_->faces[static_cast<size_t>(g)];

            if (!polygonList(b.list) || b.axis != a.axis)
            {
                continue;
            }

            const float along = dot(a.normal, b.normal);

            if (magnitude(along) < 0.999f ||
                magnitude(a.distance - (along < 0.0f ? -b.distance : b.distance)) > kPlaneTolerance)
            {
                continue;
            }

            if (a.minU < b.maxU - kEdge && b.minU < a.maxU - kEdge && a.minV < b.maxV - kEdge &&
                b.minV < a.maxV - kEdge && b.layer + 1.0f > layer)
            {
                layer = b.layer + 1.0f;
            }
        }

        a.layer = layer;

        for (uint32_t i = 0; i < a.corners; ++i)
        {
            scratch.vertices[a.firstVertex + i].layer = layer;
        }
    }

    // Where each polygon's triangles lie (a flat part's drawing over the faces under it asks).
    if (faceCount_ + static_cast<size_t>(faceTotal) <= faces_.size())
    {
        mesh.firstFace = static_cast<uint32_t>(faceCount_);
        mesh.faceCount = static_cast<uint32_t>(faceTotal);

        for (int32_t f = 0; f < faceTotal; ++f)
        {
            const FaceSpan& a = scratch_->faces[static_cast<size_t>(f)];

            faces_[faceCount_++] = MeshFace{a.firstIndex, static_cast<uint16_t>(a.indexCount), a.list};
        }
    }

    // Planar: every polygon in the first one's plane.
    {
        // The point of a face's plane at two coordinates of `planar`.
        const auto onPlane = [](const FaceSpan& face, float u, float v) -> Vec3
        {
            const Vec3& n = face.normal;

            switch (face.axis)
            {
            case 0:
                return {(face.distance - n.y * u - n.z * v) / n.x, u, v};
            case 1:
                return {v, (face.distance - n.z * u - n.x * v) / n.y, u};
            default:
                return {u, v, (face.distance - n.x * u - n.y * v) / n.z};
            }
        };

        const FaceSpan* first = nullptr;
        bool onePlane = true;

        for (int32_t f = 0; f < faceTotal && onePlane; ++f)
        {
            const FaceSpan& a = scratch_->faces[static_cast<size_t>(f)];

            if (!polygonList(a.list))
            {
                continue;
            }

            if (first == nullptr)
            {
                first = &a;
                continue;
            }

            const float along = dot(a.normal, first->normal);

            onePlane = magnitude(along) >= 0.999f &&
                       magnitude(a.distance - (along < 0.0f ? -first->distance : first->distance)) <= kPlaneTolerance;
        }

        mesh.planar = first != nullptr && onePlane;

        if (mesh.planar)
        {
            mesh.planeNormal = first->normal;
            mesh.planeDistance = first->distance;

            // The rectangle around its polygons, seen along the plane's longest axis.
            float low[2] = {first->minU, first->minV};
            float high[2] = {first->maxU, first->maxV};

            for (int32_t f = 0; f < faceTotal; ++f)
            {
                const FaceSpan& a = scratch_->faces[static_cast<size_t>(f)];

                for (uint32_t i = 0; polygonList(a.list) && i < a.corners; ++i)
                {
                    const MeshVertex& v = scratch.vertices[a.firstVertex + i];
                    float at[2] = {};

                    planar(Vec3{v.x, v.y, v.z}, first->axis, false, at[0], at[1]);

                    for (size_t k = 0; k < 2; ++k)
                    {
                        low[k] = at[k] < low[k] ? at[k] : low[k];
                        high[k] = at[k] > high[k] ? at[k] : high[k];
                    }
                }
            }

            mesh.planeCorners = {onPlane(*first, low[0], low[1]), onPlane(*first, high[0], low[1]),
                                 onPlane(*first, high[0], high[1]), onPlane(*first, low[0], high[1])};
        }
    }

    // The shadow: its polygons again as triangles of their own, its parts marked.
    if (shape.hasShadow())
    {
        const data::ModelShadowHead shadowHead = shape.shadow();

        mesh.hasShadow = true;
        mesh.shadowDistance = shadowHead.distance;

        const data::ModelFaceList list = shape.shadowFaces();

        for (int32_t i = 0; i < static_cast<int16_t>(shadowHead.faceCount); ++i)
        {
            const uint16_t number = list.face(i);

            if (number >= faceTotal)
            {
                continue;
            }

            const data::ModelFace face = shape.face(number);

            switch (face.kind())
            {
            case data::ModelFaceKind::Polygon:
            case data::ModelFaceKind::Detail:
            case data::ModelFaceKind::Patterned:
            {
                MeshVertex base;

                base.front = base.back = 0.0f;
                (void)polygon(face, kListShadow,
                              face.kind() == data::ModelFaceKind::Patterned || !face.smooth() ? face.cornerCount()
                                                                                              : face.cornerCount() - 1,
                              false, Vec3{}, base, nullptr);

                break;
            }

            case data::ModelFaceKind::PartModel:
            case data::ModelFaceKind::PartKind:
            case data::ModelFaceKind::PartSlotKind:
                if (MeshPart* part = addPart(number, face, false))
                {
                    part->inShadow = true;
                }

                break;

            default:
                break;
            }
        }
    }

    // The levels of detail as the lists' ends.
    mesh.firstLevel = static_cast<uint32_t>(levelCount_);

    const uint16_t levels = head.levels == 0 ? uint16_t{0} : shape.levelCount();

    const auto addLevel = [&](uint16_t distance, uint8_t flags, uint16_t faces)
    {
        if (levelCount_ >= levels_.size())
        {
            return;
        }

        MeshLevel& level = levels_[levelCount_++];

        level.distance = distance;
        level.flags = flags;
        level.own = static_cast<uint8_t>(mesh.levelCount);
        level.faceCount = static_cast<int32_t>(faces) > faceTotal ? static_cast<uint16_t>(faceTotal) : faces;
        level.ends = scratch_->faceStarts[level.faceCount];
        level.ends[kListShadow] = counts[kListShadow];
        ++mesh.levelCount;
    };

    if (levels == 0)
    {
        addLevel(0xFFFF, data::kModelLevelLines | data::kModelLevelLit, static_cast<uint16_t>(faceTotal));
    }
    else
    {
        mesh.hasLevels = true;

        for (int32_t i = 0; i < levels; ++i)
        {
            const data::ModelLevelRecord record = shape.level(i);

            addLevel(record.distance, record.flags, record.faceCount);
        }
    }

    float farthest = 0.0f;

    for (int32_t i = 0; i < vertexTotal; ++i)
    {
        const Vec3 p = position(i);
        const float d = dot(p, p);

        farthest = d > farthest ? d : farthest;
    }

    mesh.radius = squareRoot(farthest);
    mesh.vertexCount = made;

    return error;
}

} // namespace reborn::render::modern
