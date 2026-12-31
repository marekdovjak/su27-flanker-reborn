#include "render/modern/GroundCells.h"

#include <new>

namespace reborn::render::modern
{

namespace
{
constexpr size_t kLevels = 3;
constexpr size_t kPlaces = size_t{GroundCells::kCellsAcross} * GroundCells::kCellsAcross;
constexpr size_t kBuckets = kLevels * kPlaces; // of the triangles sorted at once: by the level, then the cell

float least(float a, float b)
{
    return a < b ? a : b;
}

float most(float a, float b)
{
    return a > b ? a : b;
}

int16_t steps(float metres, float step, bool up)
{
    const float at = metres / step;
    int32_t whole = static_cast<int32_t>(at);

    whole += up ? (static_cast<float>(whole) < at ? 1 : 0) : (static_cast<float>(whole) > at ? -1 : 0);

    return static_cast<int16_t>(whole < -32768 ? -32768 : (whole > 32767 ? 32767 : whole));
}

size_t place(float metres)
{
    const float at =
        (metres + 0.5f * GroundCells::kRegionMetres) * (GroundCells::kCellsAcross / GroundCells::kRegionMetres);
    const int32_t cell = at < 0.0f ? 0 : static_cast<int32_t>(at);

    return static_cast<size_t>(cell < GroundCells::kCellsAcross ? cell : GroundCells::kCellsAcross - 1);
}

size_t levelOf(const scene::GroundVertex& v)
{
    return v.levelOrRadius < 1.0f ? 0 : (v.levelOrRadius < 3.0f ? 1 : 2); // as the shader tells them apart
}

bool farSet(const scene::GroundVertex& v)
{
    return v.kind > 3.5f && v.kind < 5.5f;
}
} // namespace

bool GroundView::box(const Vec3& low, const Vec3& high) const
{
    for (const Side& side : sides)
    {
        // The corner of the box deepest inside this side.
        const Vec3 corner{side.normal.x > 0.0f ? low.x : high.x, side.normal.y > 0.0f ? low.y : high.y,
                          side.normal.z > 0.0f ? low.z : high.z};

        if (dot(side.normal, corner) > side.from)
        {
            return false;
        }
    }

    return true;
}

GroundView groundView(const ModernCamera& camera, const DepthPass& pass, const Vec3& offset, float slack)
{
    GroundView view;
    const Vec3& right = camera.axes[0];
    const Vec3& down = camera.axes[1];
    const Vec3& ahead = camera.axes[2];
    size_t n = 0;

    // Nothing is seen where dot(normal, the place from the camera in world units) is more than `beyond`.
    const auto side = [&](const Vec3& normal, float beyond)
    {
        // A metre more, for what the floats lose.
        view.sides[n++] = {normal, (beyond - dot(normal, offset)) / 32.0f + 1.0f};
    };

    const auto edge = [&](const Vec3& across, float tangent, float sign)
    {
        side(Vec3{sign * (across.x - tangent * ahead.x), sign * (across.y - tangent * ahead.y),
                  sign * (across.z - tangent * ahead.z)},
             0.0f);
    };

    edge(right, camera.tangentX(static_cast<float>(camera.width) + slack), 1.0f);
    edge(right, camera.tangentX(-slack), -1.0f);
    edge(down, camera.tangentY(static_cast<float>(camera.height) + slack), 1.0f);
    edge(down, camera.tangentY(-slack), -1.0f);
    side(Vec3{-ahead.x, -ahead.y, -ahead.z}, -pass.nearPlane);
    side(ahead, pass.farPlane);
    view.eye = Vec3{-offset.x / 32.0f, -offset.y / 32.0f, -offset.z / 32.0f};

    return view;
}

void GroundCells::clear()
{
    delete[] indices_;
    delete[] ranges_;
    indices_ = nullptr;
    ranges_ = nullptr;
    indexCount_ = rangeCount_ = 0;
}

bool GroundCells::make(std::span<const scene::GroundVertex> vertices, std::span<const uint16_t> indices, bool meshes)
{
    clear();

    const size_t triangles = indices.size() / 3;

    if (triangles == 0)
    {
        return true;
    }

    const auto first = [&](size_t t) -> const scene::GroundVertex& { return vertices[indices[3 * t]]; };

    const auto bucketOf = [&](size_t t)
    {
        const scene::GroundVertex& a = first(t);
        const scene::GroundVertex& b = vertices[indices[3 * t + 1]];
        const scene::GroundVertex& c = vertices[indices[3 * t + 2]];
        const size_t cell = place((a.z + b.z + c.z) / 3.0f) * kCellsAcross + place((a.x + b.x + c.x) / 3.0f);

        return (meshes ? (farSet(a) ? size_t{1} : size_t{0}) : levelOf(a)) * kPlaces + cell;
    };

    // The triangles sorted at once: the meshes' all (the depth sorts them out), at sea level a run of one kind and
    // style, which is one colour.
    const auto runEnd = [&](size_t from)
    {
        size_t t = from + 1;

        while (t < triangles && (meshes || (first(t).kind == first(from).kind && first(t).style == first(from).style)))
        {
            ++t;
        }

        return t;
    };

    // First how many ranges, then the ranges.
    std::array<uint32_t, kBuckets + 1> start{};

    const auto count = [&](size_t from, size_t to)
    {
        start.fill(0);

        for (size_t t = from; t < to; ++t)
        {
            ++start[bucketOf(t) + 1];
        }
    };

    size_t ranges = 0;

    for (size_t from = 0; from < triangles;)
    {
        const size_t to = runEnd(from);

        count(from, to);

        for (size_t b = 1; b <= kBuckets; ++b)
        {
            ranges += start[b] != 0 ? 1 : 0;
        }

        from = to;
    }

    indices_ = new (std::nothrow) uint16_t[3 * triangles];
    ranges_ = new (std::nothrow) Range[ranges];

    if (indices_ == nullptr || ranges_ == nullptr)
    {
        clear();
        return false;
    }

    indexCount_ = 3 * triangles;

    for (size_t from = 0; from < triangles;)
    {
        const size_t to = runEnd(from);

        count(from, to);

        for (size_t b = 1; b <= kBuckets; ++b)
        {
            start[b] += start[b - 1];
        }

        const float kind = first(from).kind;
        const What what = kind > 1.5f ? What::Point : (kind > 0.5f ? What::Dot : What::Polygon);

        for (size_t b = 0; b < kBuckets; ++b)
        {
            if (start[b] == start[b + 1])
            {
                continue;
            }

            Range& range = ranges_[rangeCount_++];

            range.first = static_cast<uint32_t>(3 * (from + start[b]));
            range.count = 3 * (start[b + 1] - start[b]);
            range.what = meshes ? (b >= kPlaces ? What::FarSet : What::Mesh) : what;
            range.level = meshes ? uint8_t{0} : static_cast<uint8_t>(b / kPlaces);
        }

        for (size_t t = from; t < to; ++t)
        {
            uint16_t* const triangle = indices_ + 3 * (from + start[bucketOf(t)]++);

            for (size_t k = 0; k < 3; ++k)
            {
                triangle[k] = indices[3 * t + k];
            }
        }

        from = to;
    }

    for (size_t r = 0; r < rangeCount_; ++r)
    {
        Range& range = ranges_[r];
        const scene::GroundVertex& one = vertices[indices_[range.first]];
        Vec3 low{one.x, one.y, one.z};
        Vec3 high = low;
        std::array<float, 4> centre{one.centreX, one.centreZ, one.centreX, one.centreZ};

        for (size_t i = range.first; i < range.first + range.count; ++i)
        {
            const scene::GroundVertex& v = vertices[indices_[i]];

            low = Vec3{least(low.x, v.x), least(low.y, v.y), least(low.z, v.z)};
            high = Vec3{most(high.x, v.x), most(high.y, v.y), most(high.z, v.z)};
            centre = {least(centre[0], v.centreX), least(centre[1], v.centreZ), most(centre[2], v.centreX),
                      most(centre[3], v.centreZ)};
        }

        range.low = {steps(low.x, kStep, false), steps(low.y, kStep, false), steps(low.z, kStep, false)};
        range.high = {steps(high.x, kStep, true), steps(high.y, kStep, true), steps(high.z, kStep, true)};
        range.centreLow = {steps(centre[0], kStep, false), steps(centre[1], kStep, false)};
        range.centreHigh = {steps(centre[2], kStep, true), steps(centre[3], kStep, true)};
    }

    return true;
}

bool GroundCells::seen(const GroundView& view, const Range& range)
{
    if ((range.what == What::Dot && !view.dots) || (range.what == What::Point && !view.points) ||
        (range.what == What::FarSet && !view.farSets))
    {
        return false;
    }

    // The nearest a centre may be to the eye, across the ground.
    const auto away = [](float at, int16_t low, int16_t high)
    {
        const float from = low * kStep;
        const float to = high * kStep;

        return at < from ? from - at : (at > to ? at - to : 0.0f);
    };

    const float x = away(view.eye.x, range.centreLow[0], range.centreHigh[0]);
    const float z = away(view.eye.z, range.centreLow[1], range.centreHigh[1]);
    const float reach =
        range.what == What::Mesh || range.what == What::FarSet ? view.meshReach : view.reach[range.level];

    if (x * x + z * z > reach * reach)
    {
        return false;
    }

    return view.box(Vec3{range.low[0] * kStep, range.low[1] * kStep, range.low[2] * kStep},
                    Vec3{range.high[0] * kStep, range.high[1] * kStep, range.high[2] * kStep});
}

// All its meshes' middles within `meshWhole` of the eye.
bool GroundCells::whole(const GroundView& view, const Range& range)
{
    const auto away = [](float at, float low, float high)
    {
        const float from = at > low ? at - low : low - at;
        const float to = at > high ? at - high : high - at;

        return from > to ? from : to;
    };

    const float x = away(view.eye.x, range.centreLow[0] * kStep, range.centreHigh[0] * kStep);
    const float y = away(view.eye.y, range.low[1] * kStep, range.high[1] * kStep);
    const float z = away(view.eye.z, range.centreLow[1] * kStep, range.centreHigh[1] * kStep);

    return view.meshWhole > 0.0f && x * x + y * y + z * z <= view.meshWhole * view.meshWhole;
}

size_t GroundCells::take(const Range& range, std::span<uint16_t> out, size_t count) const
{
    for (size_t i = 0; i < range.count; ++i)
    {
        out[count + i] = indices_[range.first + i];
    }

    return count + range.count;
}

size_t GroundCells::choose(const GroundView& view, std::span<uint16_t> out) const
{
    size_t count = 0;

    for (size_t r = 0; r < rangeCount_; ++r)
    {
        if (count + ranges_[r].count <= out.size() && seen(view, ranges_[r]))
        {
            count = take(ranges_[r], out, count);
        }
    }

    return count;
}

size_t GroundCells::chooseMeshes(const GroundView& view, std::span<uint16_t> out, size_t& whole) const
{
    size_t count = 0;

    for (const bool wholes : {true, false})
    {
        for (size_t r = 0; r < rangeCount_; ++r)
        {
            const Range& range = ranges_[r];

            if (GroundCells::whole(view, range) == wholes && count + range.count <= out.size() && seen(view, range))
            {
                count = take(range, out, count);
            }
        }

        whole = wholes ? count : whole;
    }

    return count;
}

} // namespace reborn::render::modern
