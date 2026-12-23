// A trail drawn (.claude/docs/render-classic.md "The trails"): the original's Trail_draw, a ribbon of polygons along
// the trail's ring from its newest place, widening and thinning out with the age and along the ring, cut where it has
// faded. Every routine computes as the original's does, through core's x86 layer.
#include "render/classic/WorldDraw.h"

#include "render/classic/Shading.h"
#include "scene/ModelColours.h"
#include "sim/Trail.h"

#include "core/FixedMath.h"
#include "core/X86.h"

namespace reborn::render::classic
{

namespace x86 = core::x86;
namespace fixed = core::fixed;
using core::fixed::Vector3i;

namespace
{
constexpr uint32_t kAskPolygon = 0x100D;    // a polygon item's room (0x400 points)
constexpr uint8_t kNoColour = 0xFF;
constexpr uint8_t kTrailFill = 2;           // the pattern transparent where its bits are clear
constexpr uint8_t kTrailShift = 3;          // the ring's places are world units >> 3
constexpr uint8_t kNearUnits = 5;           // drawn only while the transform's unit is below this
constexpr int16_t kFaded = 0xF0;            // a place whose width's measure reaches this is the ring's end
constexpr int16_t kAlongStep = 4;           // the measure grows by this a place (the newest by its steps' part)
constexpr int16_t kLastPlace = 39;          // the ring's last place (40 used)
// The ribbon's quad: a place's two vertices, then the next place's in reverse.
constexpr std::array<uint16_t, 4> kRibbon = {0, 1, 3, 2};

int16_t low16(int32_t value)
{
    return static_cast<int16_t>(value);
}

// The ring's end as the drawing at `age` finds it: the place where the width's measure reaches kFaded, else the end
// the simulation keeps.
int16_t fadedEnd(const scene::DrawnTrail& trail, uint32_t age)
{
    int16_t along = low16(int32_t{low16(trail.width)} + low16(static_cast<int32_t>(age)));
    int16_t step = static_cast<int16_t>((trail.steps & 3) + 1);
    int16_t at = trail.head;
    for (int32_t count = 1; count < static_cast<int32_t>(scene::DrawnTrail::kPoints) && at != trail.tail; ++count)
    {
        along = low16(int32_t{along} + step);
        if (along >= kFaded)
        {
            return at;
        }
        step = kAlongStep;
        at = at == kLastPlace ? int16_t{0} : static_cast<int16_t>(at + 1);
    }
    return trail.tail;
}
} // namespace

// Trail_draw: a transform at the trail's position, prepared at shift 3, drawn only near (its unit below 5). Each place
// of the ring from the newest to its end gets two vertices either side of it across the line of sight (the trail's
// direction, half the way from the newest place to the end, crossed with the eye's, normalised), apart by the width's
// measure (the width plus the age, growing along the ring) shifted by the width's shift; the place where the measure
// reaches 0xF0 is the end. Every two neighbouring places make a polygon in the trail's flat shade, transparent in a
// pattern that thins out along it (a short trail ends where its pattern runs out), at the depth of its first vertex.
// The original also moves the trail's end in its ring to where it faded, and its next drawing takes the direction to
// that end: here the end the picture a step earlier found is worked out again (the simulation's trail is not touched).
// Only a trail let go fades: one still followed is too narrow for its 40 places.
void WorldDraw::drawTrail(const scene::DrawnTrail& trail)
{
    if (trail.steps == 0 || trail.tail == trail.head)
    {
        return;
    }
    if (trail.head < 0 || trail.head > kLastPlace || trail.tail < 0 || trail.tail > kLastPlace)
    {
        return;
    }
    Camera& c = camera_;
    Transform transform{};
    transform.beginFromCurrent(c);
    transform.pose.position = fixed::toOuter(transform.pose, trail.position);
    transform.clip = 0x1F;
    transform.prepare(kTrailShift);
    if (transform.unit >= kNearUnits)
    {
        transform.unlink();
        return;
    }

    const uint8_t shade = flatColour(tables_, scene::trailShade(trail.colour), c.ambient, kColourBase);
    const uint8_t fill = static_cast<uint8_t>(shade - kColourBase);

    // Across: the trail's direction (half the way from the newest place to the end) crossed with the way from the eye.
    const auto& points = trail.points;
    const Vector3s& newest = points[static_cast<size_t>(trail.head)];
    const int16_t endBefore = trail.age == 0 ? trail.tail : fadedEnd(trail, trail.age - 1);
    const Vector3s& end = points[static_cast<size_t>(endBefore)];
    const Vector3s half = {low16(x86::sar(low16(int32_t{end.x} - newest.x), 1)),
                           low16(x86::sar(low16(int32_t{end.y} - newest.y), 1)),
                           low16(x86::sar(low16(int32_t{end.z} - newest.z), 1))};
    const Vector3i fromEye = {
        x86::add(x86::sar(x86::sub(trail.position.x, c.pose.position.x), 3), int32_t{half.x}),
        x86::add(x86::sar(x86::sub(trail.position.y, c.pose.position.y), 3), int32_t{half.y}),
        x86::add(x86::sar(x86::sub(trail.position.z, c.pose.position.z), 3), int32_t{half.z})};
    Vector3s eye{};
    fixed::scaleTo14(fromEye, eye);
    Vector3s across = fixed::cross14(eye, half);
    fixed::normalize(across);

    // The vertices, two a place, from the newest place to the end.
    std::array<Vector3s, 2 * scene::DrawnTrail::kPoints> vertices{};
    int16_t count = 0;
    int16_t tail = endBefore;
    int16_t along = low16(int32_t{low16(trail.width)} + low16(static_cast<int32_t>(trail.age)));
    const int16_t first = static_cast<int16_t>((trail.steps & 3) + 1);
    for (int16_t i = trail.head;;)
    {
        const int32_t width = x86::sar(int32_t{along}, trail.widthShift & 0x1F);
        const Vector3s side = {low16(x86::sar(x86::mul(int32_t{across.x}, width), 14)),
                               low16(x86::sar(x86::mul(int32_t{across.y}, width), 14)),
                               low16(x86::sar(x86::mul(int32_t{across.z}, width), 14))};
        const Vector3s& p = points[static_cast<size_t>(i)];
        vertices[static_cast<size_t>(2 * count)] = {low16(int32_t{p.x} + side.x), low16(int32_t{p.y} + side.y),
                                                    low16(int32_t{p.z} + side.z)};
        vertices[static_cast<size_t>(2 * count + 1)] = {low16(int32_t{p.x} - side.x), low16(int32_t{p.y} - side.y),
                                                        low16(int32_t{p.z} - side.z)};
        ++count;
        along = low16(int32_t{along} + (i == trail.head ? first : kAlongStep));
        if (along >= kFaded)
        {
            tail = i;
        }
        if (tail == i || count == scene::DrawnTrail::kPoints)
        {
            break;
        }
        i = static_cast<int16_t>(i + 1);
        if (i > kLastPlace)
        {
            i = 0;
        }
    }

    std::array<ClipCorner, 2 * scene::DrawnTrail::kPoints> corners{};
    const size_t made = static_cast<size_t>(2 * count);
    const uint16_t codes = transform.corners(std::span<ClipCorner>(corners.data(), made),
                                             std::span<const Vector3s>(vertices.data(), made));
    if ((codes & 0xFF00) == 0)
    {
        int16_t measure = low16(static_cast<int32_t>(trail.age));
        const uint8_t depthShift = static_cast<uint8_t>((kNearUnits - transform.unit) & 0x1F);
        for (int16_t piece = 0; piece < count - 1; ++piece)
        {
            if (!list_.allocate(kAskPolygon))
            {
                break; // the pool is full: the trail ends (the original's null item)
            }
            const size_t at = static_cast<size_t>(2 * piece);
            const ClipResult result = transform.polygonFromVertices(
                clip_, std::span<const ClipCorner>(corners.data() + at, made - at), std::span<const ScreenPoint>{},
                std::span<const uint16_t>(kRibbon.data(), kRibbon.size()), true);
            if (result.status == ClipStatus::DivisionFault)
            {
                report(WorldAnomaly::ObjectFault, "a trail's polygon: a division fault (the rest of the trail)");
                break;
            }
            if (result.status != ClipStatus::Done)
            {
                report(WorldAnomaly::ClipDropped, "a trail's polygon dropped where the original's clipper fails");
            }
            else if (result.count > 0)
            {
                Item item;
                item.kind = DrawItemKind::Polygon;
                item.fill = kTrailFill;
                item.colour = fill;
                item.colour2 = kNoColour;
                item.outline = kNoColour;
                if ((trail.kind & sim::kTrailShort) == 0)
                {
                    item.pattern = low16(0xE - x86::sar(int32_t{measure}, 4));
                    if (item.pattern < 1)
                    {
                        item.pattern = 1;
                    }
                }
                else
                {
                    const int16_t pattern = low16(0xC - x86::sar(int32_t{measure}, 3));
                    if (pattern < 1)
                    {
                        break;
                    }
                    item.pattern = pattern;
                }
                const int32_t depth = x86::sar(int32_t{corners[at].z}, depthShift);
                addPolygon(item, std::span<const ScreenPoint>(clip_.data(), static_cast<size_t>(result.count)),
                           depth);
            }
            measure = low16(int32_t{measure} + (piece == 0 ? first : kAlongStep));
        }
    }
    transform.unlink();
}

} // namespace reborn::render::classic
