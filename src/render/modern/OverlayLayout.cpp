#include "render/modern/OverlayLayout.h"

#include "scene/RadarScreenInputs.h"

namespace reborn::render::modern
{

namespace
{

// A few items sorted in place (no <algorithm> in the portable libraries: architecture.md "The language and the
// rules of the code").
template <typename T, typename Less>
void sortFew(T* items, size_t count, Less less)
{
    for (size_t i = 1; i < count; ++i)
    {
        const T item = items[i];
        size_t k = i;

        for (; k > 0 && less(item, items[k - 1]); --k)
        {
            items[k] = items[k - 1];
        }

        items[k] = item;
    }
}

template <typename T>
T lesser(T a, T b)
{
    return b < a ? b : a;
}

template <typename T>
T greater(T a, T b)
{
    return a < b ? b : a;
}

// The nearest whole number.
int32_t wholeOf(float v)
{
    return static_cast<int32_t>(v < 0.0f ? v - 0.5f : v + 0.5f);
}

// What both boxes cover; without a common part an empty one.
TargetBox common(const TargetBox& a, const TargetBox& b)
{
    const int32_t left = greater(a.left, b.left);
    const int32_t top = greater(a.top, b.top);
    const int32_t right = lesser<int32_t>(a.left + a.width, b.left + b.width);
    const int32_t bottom = lesser<int32_t>(a.top + a.height, b.top + b.height);

    return right > left && bottom > top ? TargetBox{left, top, right - left, bottom - top} : TargetBox{};
}

} // namespace

OverlayMapping overlayMapping(int32_t width, int32_t height)
{
    OverlayMapping m;

    m.width = width;
    m.height = height;
    m.scale = height > 0 ? static_cast<float>(height) / kOverlayHeight : 1.0f;
    m.left = (static_cast<float>(width) - kOverlayWidth * m.scale) * 0.5f;

    return m;
}

ScreenPlace screenPlace(const OverlayMapping& mapping, const scene::OverlayItem& marker)
{
    // The box from the overlay's pixels x1 .. x2 and y1 .. y2, both included.
    const auto boxOf = [&mapping](int32_t x1, int32_t y1, int32_t x2, int32_t y2)
    {
        TargetBox box;

        box.left = wholeOf(mapping.x(static_cast<float>(x1)));
        box.top = wholeOf(mapping.y(static_cast<float>(y1)));
        box.width = wholeOf(mapping.x(static_cast<float>(x2) + 1.0f)) - box.left;
        box.height = wholeOf(mapping.y(static_cast<float>(y2) + 1.0f)) - box.top;

        return box;
    };

    const int32_t x = marker.state.centreX;
    const int32_t y = marker.state.centreY;
    const scene::OverlayClip& clip = marker.state.clip;
    ScreenPlace place;

    place.box = boxOf(x - scene::kRadarScreenHalfX, y - scene::kRadarScreenHalfY, x + scene::kRadarScreenHalfX,
                      y + scene::kRadarScreenHalfY);

    const TargetBox within = boxOf(clip.x1, clip.y1, clip.x2, clip.y2);
    const TargetBox target{0, 0, mapping.width, mapping.height};

    place.seen = common(common(place.box, within), target);

    return place;
}

bool overlayBox(std::span<const scene::OverlayCorner> corners)
{
    if (corners.empty())
    {
        return false;
    }

    int32_t x1 = corners[0].x;
    int32_t x2 = x1;
    int32_t y1 = corners[0].y;
    int32_t y2 = y1;

    for (const scene::OverlayCorner& c : corners)
    {
        x1 = lesser<int32_t>(x1, c.x);
        x2 = greater<int32_t>(x2, c.x);
        y1 = lesser<int32_t>(y1, c.y);
        y2 = greater<int32_t>(y2, c.y);
    }

    for (size_t i = 0; i < corners.size(); ++i)
    {
        const scene::OverlayCorner& a = corners[i];
        const scene::OverlayCorner& b = corners[(i + 1) % corners.size()];

        if ((a.x != x1 && a.x != x2) || (a.y != y1 && a.y != y2) || (a.x != b.x && a.y != b.y))
        {
            return false;
        }
    }

    return true;
}

size_t overlayTrapezoids(std::span<const scene::OverlayCorner> corners,
                         std::array<OverlayTrapezoid, kMaxOverlayTrapezoids>& out)
{
    // The sides that are not across, from their upper corner: x at the upper corner's row's middle, its change a row.
    struct Side
    {
        float top = 0.0f;
        float bottom = 0.0f;
        float x = 0.0f;
        float slope = 0.0f;

        float at(float y) const
        {
            return x + (y - top - 0.5f) * slope;
        }
    };

    constexpr size_t kMaxSides = scene::OverlayItem::kMaxCorners;
    std::array<Side, kMaxSides> sides{};
    size_t sideCount = 0;
    constexpr size_t kMaxHeights = kMaxSides + kMaxSides * (kMaxSides - 1) / 2; // the corners' and the crossings'
    std::array<float, kMaxHeights> heights{};
    size_t heightCount = 0;
    const size_t n = lesser(corners.size(), kMaxSides);

    for (size_t i = 0; i < n; ++i)
    {
        const scene::OverlayCorner& a = corners[i];
        const scene::OverlayCorner& b = corners[(i + 1) % n];

        heights[heightCount++] = static_cast<float>(a.y);

        if (a.y == b.y)
        {
            continue;
        }

        const scene::OverlayCorner& upper = a.y < b.y ? a : b;
        const scene::OverlayCorner& lower = a.y < b.y ? b : a;
        Side& s = sides[sideCount++];

        s.top = static_cast<float>(upper.y);
        s.bottom = static_cast<float>(lower.y);
        s.x = static_cast<float>(upper.x);
        s.slope = static_cast<float>(lower.x - upper.x) / static_cast<float>(lower.y - upper.y);
    }

    // Where two sides cross between both their rows' middles, a height more: the pairs change order there. (Half a
    // row above a side's first middle its line may cross a neighbour's that starts at the same corner: no row's span
    // lies there.)
    for (size_t i = 0; i < sideCount; ++i)
    {
        for (size_t k = i + 1; k < sideCount; ++k)
        {
            const Side& a = sides[i];
            const Side& b = sides[k];

            if (a.slope == b.slope)
            {
                continue;
            }

            // a.x + (y - a.top - 0.5) a.slope = b.x + (y - b.top - 0.5) b.slope
            const float y = (b.x - b.slope * (b.top + 0.5f) - a.x + a.slope * (a.top + 0.5f)) / (a.slope - b.slope);
            const float from = greater(a.top, b.top) + 0.5f;
            const float to = lesser(a.bottom, b.bottom) - 0.5f;

            if (y > from && y < to)
            {
                heights[heightCount++] = y;
            }
        }
    }

    sortFew(heights.data(), heightCount, [](float a, float b) { return a < b; });

    size_t count = 0;

    for (size_t h = 0; h + 1 < heightCount; ++h)
    {
        const float top = heights[h];
        const float bottom = heights[h + 1];

        if (!(bottom > top))
        {
            continue;
        }

        const float middle = (top + bottom) * 0.5f;
        std::array<const Side*, kMaxSides> active{};
        size_t activeCount = 0;

        for (size_t i = 0; i < sideCount; ++i)
        {
            if (sides[i].top <= top && sides[i].bottom >= bottom)
            {
                active[activeCount++] = &sides[i];
            }
        }

        sortFew(active.data(), activeCount,
                [&](const Side* a, const Side* b) { return a->at(middle) < b->at(middle); });

        for (size_t i = 0; i + 1 < activeCount && count < out.size(); i += 2)
        {
            OverlayTrapezoid& t = out[count++];

            t.top = top;
            t.bottom = bottom;
            t.leftTop = active[i]->at(top);
            t.leftBottom = active[i]->at(bottom);
            t.rightTop = active[i + 1]->at(top) + 1.0f;
            t.rightBottom = active[i + 1]->at(bottom) + 1.0f;
        }
    }

    return count;
}

bool noseOnOverlay(const ModernCamera& camera, const OverlayMapping& mapping, const Vec3& nose, float& x, float& y)
{
    const Vec3 direction = nose;
    float px = 0.0f;
    float py = 0.0f;

    if (!(mapping.scale > 0.0f) || !camera.project(camera.toCamera(direction), px, py))
    {
        return false;
    }

    // The drawn horizon's convention (SkyBackdrop: a band's boundary half of the original's pixel above its line), so
    // the pitch line at 0 is centred on the horizon as drawn.
    x = (px - mapping.left) / mapping.scale;
    y = py / mapping.scale - 0.5f;

    return true;
}

HudShift hudShift(const scene::HudRecord& hud, float noseX, float noseY)
{
    if (!hud.drawn)
    {
        return {};
    }

    return HudShift{noseX - (static_cast<float>(hud.centreX) + 0.5f), noseY - (static_cast<float>(hud.centreY) + 0.5f)};
}

namespace
{

constexpr double kTurn = 16384.0; // the simulation's angles: 0x4000 a turn
constexpr double kPi = 3.14159265358979323846;

double units(double radians)
{
    return radians * (kTurn / (2.0 * kPi));
}

// An angle's difference brought into half a turn either way.
double shortest(double difference)
{
    while (difference >= kTurn / 2.0)
    {
        difference -= kTurn;
    }

    while (difference < -kTurn / 2.0)
    {
        difference += kTurn;
    }

    return difference;
}

} // namespace

HudAngles hudAngles(const scene::smooth::Axes3d& axes)
{
    namespace sm = scene::smooth;
    const sm::Vec3d& nose = axes[0];
    HudAngles a;

    a.heading = units(sm::arcTangent2(-nose.z, nose.x));
    a.bank = units(sm::arcTangent2(-axes[2].y, axes[1].y));
    a.pitch = units(sm::arcTangent2(nose.y, sm::squareRoot(nose.x * nose.x + nose.z * nose.z)));

    return a;
}

scene::HudAttitude attitudeAt(const scene::HudAttitude& step, const scene::smooth::Axes3d& stepAxes,
                              const scene::smooth::Axes3d& momentAxes)
{
    const HudAngles from = hudAngles(stepAxes);
    const HudAngles to = hudAngles(momentAxes);
    scene::HudAttitude a = step;

    a.heading += static_cast<float>(shortest(to.heading - from.heading));
    a.pitch += static_cast<float>(shortest(to.pitch - from.pitch));
    a.bank += static_cast<float>(shortest(to.bank - from.bank));

    return a;
}

} // namespace reborn::render::modern
