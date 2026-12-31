#include "render/modern/ShadowGround.h"

#include "data/Map.h"

#include <new>

namespace reborn::render::modern
{

namespace
{
constexpr float kMetre = 32.0f;     // world units
constexpr size_t kMostCorners = 32; // of a face kept whole (one of more is kept as its triangles)
// A face's corners off its plane at most so far are one plane's: a shadow lies only a little over the ground.
constexpr float kOnePlane = 0.05f; // metres
// The part of the shadow's square (its area is 4) a face must take to get a piece, and what may be left without one.
constexpr float kLeastArea = 0.0004f;
constexpr float kWholeArea = 3.998f;

float larger(float a, float b)
{
    return a > b ? a : b;
}

Vec3 minus(const Vec3& a, const Vec3& b)
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3 crossed(const Vec3& a, const Vec3& b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

struct Flat
{
    float a = 0.0f;
    float b = 0.0f;
};

// The area of a convex or fanned outline within the square of -1 to 1 (Sutherland and Hodgman's cut, side by side).
float areaInside(std::span<const Flat> outline)
{
    constexpr size_t kRoom = 40;
    std::array<Flat, kRoom> now;
    std::array<Flat, kRoom> next;
    size_t count = outline.size() < kRoom - 8 ? outline.size() : kRoom - 8;

    for (size_t i = 0; i < count; ++i)
    {
        now[i] = outline[i];
    }

    for (int side = 0; side < 4 && count > 0; ++side)
    {
        const auto inside = [side](const Flat& p)
        {
            return 1.0f - (side == 0 ? p.a : side == 1 ? -p.a : side == 2 ? p.b : -p.b);
        };

        size_t made = 0;

        for (size_t i = 0; i < count; ++i)
        {
            const Flat& p = now[i];
            const Flat& q = now[(i + 1) % count];
            const float at = inside(p);
            const float then = inside(q);

            if (at >= 0.0f && made < kRoom)
            {
                next[made++] = p;
            }

            if ((at >= 0.0f) != (then >= 0.0f) && made < kRoom)
            {
                const float part = at / (at - then);

                next[made++] = {p.a + (q.a - p.a) * part, p.b + (q.b - p.b) * part};
            }
        }

        count = made;
        now = next;
    }

    float twice = 0.0f;

    for (size_t i = 0; i < count; ++i)
    {
        const Flat& p = now[i];
        const Flat& q = now[(i + 1) % count];

        twice += p.a * q.b - q.a * p.b;
    }

    return (twice < 0.0f ? -twice : twice) * 0.5f;
}
} // namespace

// One shadow's search. Places are relative to what throws it.
struct ShadowGround::Search
{
    Vec3 sun{};    // up at 1
    Vec3 origin{}; // what throws it, relative to the camera
    float radius = 0.0f;
    float ground = 0.0f; // the height its middle falls on
    float landX = 0.0f;  // and where
    float landZ = 0.0f;
    float alongX = 1.0f; // the sun's way over the ground, unit
    float alongZ = 0.0f;
    float drawn = 1.0f; // how much longer the shadow is along it
    // The box about it over the ground.
    float reachX = 0.0f;
    float reachZ = 0.0f;
    Vec3 centre{}; // the sub-block looked at: its centre at sea level
    std::span<ShadowPiece, kMaxPieces> pieces;
    size_t count = 0;
    float covered = 0.0f;

    // A place of the ground as the shadow's square has it: moved along the sun to the ground's height.
    Flat flat(const Vec3& p) const
    {
        const float up = p.y - ground;
        const float x = p.x - sun.x * up - landX;
        const float z = p.z - sun.z * up - landZ;

        return {(x * alongX + z * alongZ) / (radius * drawn), (z * alongX - x * alongZ) / radius};
    }
};

ShadowGround::~ShadowGround()
{
    setMap(nullptr);
}

void ShadowGround::setMap(sim::MapFiles* files)
{
    files_ = files;
    clock_ = 0;

    for (Slot& slot : slots_)
    {
        drop(slot);
    }
}

void ShadowGround::drop(Slot& slot)
{
    delete[] slot.faces;
    delete[] slot.corners;
    slot = Slot{};
}

const ShadowGround::Slot& ShadowGround::slot(uint16_t z, uint16_t x)
{
    ++clock_;

    Slot* oldest = &slots_[0];

    for (Slot& kept : slots_)
    {
        if (kept.used && kept.z == z && kept.x == x)
        {
            kept.lastUse = clock_;
            return kept;
        }

        if (!kept.used ? oldest->used : oldest->used && kept.lastUse < oldest->lastUse)
        {
            oldest = &kept;
        }
    }

    drop(*oldest);
    oldest->used = true;
    oldest->z = z;
    oldest->x = x;
    oldest->lastUse = clock_;
    read(*oldest);

    return *oldest;
}

// A sub-block's faces taken over: first only counted, then written.
struct ShadowGround::Taker
{
    Face* faces = nullptr; // null: counting
    Corner* corners = nullptr;
    size_t faceCount = 0;
    size_t cornerCount = 0;

    void put(std::span<const Corner> outline)
    {
        if (faces != nullptr)
        {
            Face& face = faces[faceCount];

            face.first = static_cast<uint32_t>(cornerCount);
            face.count = static_cast<uint32_t>(outline.size());
            face.low = {INT16_MAX, INT16_MAX, INT16_MAX};
            face.high = {INT16_MIN, INT16_MIN, INT16_MIN};

            for (size_t i = 0; i < outline.size(); ++i)
            {
                const Corner& c = outline[i];

                corners[cornerCount + i] = c;

                const std::array<int16_t, 3> at{c.x, c.y, c.z};

                for (size_t axis = 0; axis < 3; ++axis)
                {
                    face.low[axis] = at[axis] < face.low[axis] ? at[axis] : face.low[axis];
                    face.high[axis] = at[axis] > face.high[axis] ? at[axis] : face.high[axis];
                }
            }
        }

        ++faceCount;
        cornerCount += outline.size();
    }

    static bool flat(std::span<const Corner> outline)
    {
        Vec3 normal{};
        Vec3 middle{};
        const auto place = [](const Corner& c)
        { return Vec3{static_cast<float>(c.x), static_cast<float>(c.y), static_cast<float>(c.z)}; };

        for (size_t i = 0; i < outline.size(); ++i)
        {
            const Vec3 p = place(outline[i]);
            const Vec3 q = place(outline[(i + 1) % outline.size()]);

            normal = {normal.x + (p.y - q.y) * (p.z + q.z), normal.y + (p.z - q.z) * (p.x + q.x),
                      normal.z + (p.x - q.x) * (p.y + q.y)};
            middle = {middle.x + p.x, middle.y + p.y, middle.z + p.z};
        }

        const float size = squareRoot(dot(normal, normal));
        const float level = dot(normal, middle) / static_cast<float>(outline.size());

        for (const Corner& c : outline)
        {
            const float off = dot(normal, place(c)) - level;

            if (off > kOnePlane * size || off < -kOnePlane * size)
            {
                return false;
            }
        }

        return true;
    }
};

void ShadowGround::read(Slot& slot)
{
    if (files_ == nullptr)
    {
        return;
    }

    data::MapSubBlock block;
    const std::span<const uint8_t> file =
        files_->mapFile(data::mapFileName(slot.z, slot.x, data::MapLevel::SubBlock).view());

    if (file.empty() || block.open(file) != data::MapError::None)
    {
        return;
    }

    Taker taker;
    std::array<Corner, kMostCorners> outline;

    for (const bool counting : {true, false})
    {
        if (!counting)
        {
            if (taker.faceCount == 0)
            {
                return;
            }

            slot.faces = new (std::nothrow) Face[taker.faceCount];
            slot.corners = new (std::nothrow) Corner[taker.cornerCount];

            if (slot.faces == nullptr || slot.corners == nullptr)
            {
                return;
            }

            taker = Taker{slot.faces, slot.corners};
        }

        data::TerrainItemCursor items = block.tile().items();
        data::TerrainItem item;

        while (items.next(item))
        {
            if (item.classId != data::MapClass::Mesh)
            {
                continue;
            }

            const data::TerrainMesh mesh = item.mesh();

            for (int32_t f = mesh.head().faceEndFar; f < mesh.head().faceEnd; ++f)
            {
                const data::MeshFace face = mesh.face(f);
                const size_t triangles = cutter_.cutFace(mesh, face);

                const auto corner = [&](size_t k)
                {
                    const data::MapVertexRecord v = mesh.vertex(face.corner(static_cast<int32_t>(k)));

                    return Corner{v.x, v.y, v.z};
                };

                const size_t count = triangles > 0 ? static_cast<size_t>(face.count) : 0;

                if (count == 0)
                {
                    continue;
                }

                if (count <= outline.size() && !cutter_.turning)
                {
                    for (size_t k = 0; k < count; ++k)
                    {
                        outline[k] = corner(k);
                    }

                    if (Taker::flat({outline.data(), count}))
                    {
                        taker.put({outline.data(), count});
                        continue;
                    }
                }

                for (size_t t = 0; t < triangles; ++t)
                {
                    const std::array<uint16_t, 3>& three = cutter_.triangles[t];

                    taker.put(std::array<Corner, 3>{corner(three[0]), corner(three[1]), corner(three[2])});
                }
            }
        }
    }

    slot.faceCount = static_cast<uint32_t>(taker.faceCount);
}

void ShadowGround::add(Search& s, std::span<const Vec3> corners)
{
    if (s.count == s.pieces.size())
    {
        return;
    }

    // The outline's plane (Newell's sum), up.
    Vec3 normal{};
    std::array<Flat, kMostCorners> outline;
    Vec3 middle{};

    for (size_t i = 0; i < corners.size(); ++i)
    {
        const Vec3& p = corners[i];
        const Vec3& q = corners[(i + 1) % corners.size()];

        normal.x += (p.y - q.y) * (p.z + q.z);
        normal.y += (p.z - q.z) * (p.x + q.x);
        normal.z += (p.x - q.x) * (p.y + q.y);
        middle = {middle.x + p.x, middle.y + p.y, middle.z + p.z};
        outline[i] = s.flat(p);
    }

    const float area = areaInside({outline.data(), corners.size()});
    const float size = squareRoot(dot(normal, normal));

    if (!(area > kLeastArea) || !(size > 0.0f))
    {
        return;
    }

    const float up = normal.y < 0.0f ? -1.0f / size : 1.0f / size;

    normal = {normal.x * up, normal.y * up, normal.z * up};

    const float each = 1.0f / static_cast<float>(corners.size());

    middle = {middle.x * each, middle.y * each, middle.z * each};

    const float level = dot(normal, middle);

    s.covered += area;

    // Nothing above it (a hill between it and the sun), or a side the sun only grazes.
    const float facing = dot(normal, s.sun);

    if (level > s.radius || facing < kLeastFacing * squareRoot(dot(s.sun, s.sun)))
    {
        return;
    }

    ShadowPiece& piece = s.pieces[s.count];

    piece = ShadowPiece{};
    piece.normal = normal;
    piece.level = level + dot(normal, s.origin);

    // The edges the shadow reaches over: each a plane through the edge along the sun.
    float turn = 0.0f;

    for (size_t i = 0; i < corners.size(); ++i)
    {
        const Flat& p = outline[i];
        const Flat& q = outline[(i + 1) % corners.size()];

        turn += p.a * q.b - q.a * p.b;
    }

    const float side = turn < 0.0f ? -1.0f : 1.0f;

    for (size_t i = 0; i < corners.size() && piece.cutCount < ShadowPiece::kMaxCuts; ++i)
    {
        const Flat& p = outline[i];
        const Flat& q = outline[(i + 1) % corners.size()];
        const Flat way{(q.a - p.a) * side, (q.b - p.b) * side};

        if (way.a == 0.0f && way.b == 0.0f)
        {
            continue;
        }

        // How far inside the square's worst corner lies.
        const float middleIn = way.b * p.a - way.a * p.b;
        const float worst = middleIn - (way.a < 0.0f ? -way.a : way.a) - (way.b < 0.0f ? -way.b : way.b);

        if (worst >= 0.0f)
        {
            continue;
        }

        const Vec3& from = corners[i];
        const Vec3& to = corners[(i + 1) % corners.size()];
        Vec3 inward = crossed(minus(to, from), s.sun);

        if (dot(inward, minus(middle, from)) < 0.0f)
        {
            inward = {-inward.x, -inward.y, -inward.z};
        }

        const float length = squareRoot(dot(inward, inward));

        if (!(length > 0.0f))
        {
            continue;
        }

        inward = {inward.x / length, inward.y / length, inward.z / length};

        const Vec3 edge{from.x + s.origin.x, from.y + s.origin.y, from.z + s.origin.z};

        piece.cuts[piece.cutCount++] = ShadowCut{inward, dot(inward, edge)};
    }

    ++s.count;
}

void ShadowGround::take(Search& s, const Slot& slot)
{
    const float x = s.landX - s.centre.x;
    const float z = s.landZ - s.centre.z;

    for (uint32_t f = 0; f < slot.faceCount; ++f)
    {
        const Face& face = slot.faces[f];

        // The face's box, as far moved along the sun as its heights ask.
        const float below = static_cast<float>(face.low[1]) * kMetre + s.centre.y - s.ground;
        const float above = static_cast<float>(face.high[1]) * kMetre + s.centre.y - s.ground;
        const float off = larger(below < 0.0f ? -below : below, above < 0.0f ? -above : above);
        const float moveX = (s.sun.x < 0.0f ? -s.sun.x : s.sun.x) * off + s.reachX;
        const float moveZ = (s.sun.z < 0.0f ? -s.sun.z : s.sun.z) * off + s.reachZ;

        if (static_cast<float>(face.low[0]) * kMetre > x + moveX ||
            static_cast<float>(face.high[0]) * kMetre < x - moveX ||
            static_cast<float>(face.low[2]) * kMetre > z + moveZ ||
            static_cast<float>(face.high[2]) * kMetre < z - moveZ)
        {
            continue;
        }

        std::array<Vec3, kMostCorners> corners;

        for (uint32_t k = 0; k < face.count; ++k)
        {
            const Corner& c = slot.corners[face.first + k];

            corners[k] = {s.centre.x + static_cast<float>(c.x) * kMetre, s.centre.y + static_cast<float>(c.y) * kMetre,
                          s.centre.z + static_cast<float>(c.z) * kMetre};
        }

        add(s, {corners.data(), face.count});
    }
}

size_t ShadowGround::under(sim::Ground& ground, const core::fixed::Vector3i& camera, const Vec3& at, float radius,
                           const Vec3& sun, std::span<ShadowPiece, kMaxPieces> pieces)
{
    ShadowPiece sea;

    sea.level = -static_cast<float>(camera.y);
    pieces[0] = sea;

    if (!(sun.y > 0.0f) || !(radius > 0.0f) || files_ == nullptr)
    {
        return 1;
    }

    Search s{.pieces = pieces};

    s.sun = {sun.x / sun.y, 1.0f, sun.z / sun.y};
    s.origin = at;
    s.radius = radius;

    // Where its middle falls: from the ground under it on to the ground there, until the two are one (a slope gentler
    // than the sun is high brings it nearer each time).
    const auto worldOf = [](int32_t from, float by) { return static_cast<int32_t>(from + static_cast<int64_t>(by)); };

    const auto heightAt = [&](float x, float z)
    {
        const int64_t height = ground.height(worldOf(camera.z, at.z + z), worldOf(camera.x, at.x + x)).height;

        return static_cast<float>(height - camera.y) - at.y;
    };

    constexpr int kTries = 10;
    constexpr float kFound = 0.5f * kMetre;

    s.ground = heightAt(0.0f, 0.0f);

    for (int i = 0; i < kTries; ++i)
    {
        const float then = heightAt(s.sun.x * s.ground, s.sun.z * s.ground);
        const float off = then - s.ground;

        s.ground = i < 2 ? then : s.ground + 0.6f * off; // back and forth over a slope away from the sun

        if (off < kFound && off > -kFound)
        {
            break;
        }
    }

    s.landX = s.sun.x * s.ground;
    s.landZ = s.sun.z * s.ground;

    const float slant = squareRoot(s.sun.x * s.sun.x + s.sun.z * s.sun.z);

    s.alongX = slant > 0.0f ? s.sun.x / slant : 1.0f;
    s.alongZ = slant > 0.0f ? s.sun.z / slant : 0.0f;
    s.drawn = squareRoot(1.0f + slant * slant);

    const auto size = [](float v) { return v < 0.0f ? -v : v; };

    s.reachX = radius * (s.drawn * size(s.alongX) + size(s.alongZ));
    s.reachZ = radius * (s.drawn * size(s.alongZ) + size(s.alongX));

    // The sub-blocks it reaches into.
    std::array<std::array<uint16_t, 2>, 4> looked{};
    size_t count = 0;

    for (size_t i = 0; i < looked.size(); ++i)
    {
        const float x = s.landX + ((i & 1) != 0 ? s.reachX : -s.reachX);
        const float z = s.landZ + ((i & 2) != 0 ? s.reachZ : -s.reachZ);
        const uint16_t blockZ =
            data::mapBlockCorner(data::mapBlockOf(worldOf(camera.z, at.z + z)), data::MapLevel::SubBlock);
        const uint16_t blockX =
            data::mapBlockCorner(data::mapBlockOf(worldOf(camera.x, at.x + x)), data::MapLevel::SubBlock);
        bool again = false;

        for (size_t k = 0; k < count; ++k)
        {
            again = again || (looked[k][0] == blockZ && looked[k][1] == blockX);
        }

        if (again)
        {
            continue;
        }

        looked[count++] = {blockZ, blockX};

        const Slot& held = slot(blockZ, blockX);

        if (held.faceCount == 0)
        {
            continue;
        }

        s.centre = {
            static_cast<float>(int64_t{data::mapBlockCentre(blockX, data::MapLevel::SubBlock)} - camera.x) - at.x,
            sea.level - at.y,
            static_cast<float>(int64_t{data::mapBlockCentre(blockZ, data::MapLevel::SubBlock)} - camera.z) - at.z};
        take(s, held);
    }

    // The ground at sea level where no face is; under a face nobody sees it.
    if (s.covered < kWholeArea && s.count < pieces.size() && at.y + radius > sea.level)
    {
        pieces[s.count++] = sea;
    }

    return s.count;
}

} // namespace reborn::render::modern
