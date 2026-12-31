// A smoke plume drawn (.claude/docs/render-classic.md "The smoke plume"): the original's SmokePlume_draw, a column of
// puffs from the newest at its source on, each farther along, larger and in a thinner pattern, dark smoke first and
// then a thin grey one that sways; and a puff's own drawing, an eight-cornered polygon of its size. Every routine
// computes as the original's does, through core's x86 layer.
#include "render/classic/WorldDraw.h"

#include "core/FixedMath.h"
#include "core/X86.h"

namespace reborn::render::classic
{

namespace x86 = core::x86;
namespace fixed = core::fixed;
using core::fixed::Vector3i;

namespace
{
constexpr int32_t kAskPuff = 0xE;     // a puff's item's room
constexpr int16_t kLargestPuff = 540; // a puff's size at most, and at the eye
// A puff's two colours (the engine's, a nibble each: the pattern's set and clear bits; no second: transparent).
constexpr uint8_t kDark = 0xCE;
constexpr uint8_t kThin = 0x08;
// The puffs' count-down, which chooses their patterns, and what a dark puff takes of it.
constexpr int16_t kDenseFirst = 14;
constexpr int16_t kThinFirst = 12;
constexpr int16_t kStandingStep = 10;
constexpr int16_t kRisingStep = 4;
constexpr uint8_t kFillTwoColours = 1;
constexpr uint8_t kFillTransparent = 2;
// The puff's corners as 64ths of its size: the two half lengths of its sides' ends.
constexpr int32_t kFar = 0x3B;
constexpr int32_t kNear = 0x11;
constexpr int32_t kBevelAcross = 0x18;
constexpr int32_t kBevelDown = 0x2A;

int16_t low16(int32_t value)
{
    return static_cast<int16_t>(value);
}

int32_t magnitude(int32_t value)
{
    return value < 0 ? x86::neg(value) : value;
}

// A sphere against the view's pyramid, both scaled: -1 outside, 0 wholly in front (more than its radius before the
// eye), else 1.
int32_t cull(const Vector3i& at, int32_t radius)
{
    const int32_t reach = x86::add(at.z, radius);

    if (reach < 1 || reach < magnitude(at.y) || reach < magnitude(at.x))
    {
        return -1;
    }

    return x86::mul(radius, 2) < reach ? 0 : 1;
}

Vector3s scaled(const Vector3s& v, int16_t by)
{
    return {low16(fixed::mulShift14(int32_t{v.x}, int32_t{by})), low16(fixed::mulShift14(int32_t{v.y}, int32_t{by})),
            low16(fixed::mulShift14(int32_t{v.z}, int32_t{by}))};
}

Vector3s moved(const Vector3s& v, const Vector3s& by, int32_t sign)
{
    return {low16(int32_t{v.x} + sign * by.x), low16(int32_t{v.y} + sign * by.y), low16(int32_t{v.z} + sign * by.z)};
}
} // namespace

// SmokePlume_draw. The puffs are counted down from the age: after the first (the newest, at the source) the column
// goes on by the age's part of 8 steps and an eighth of the age is left as puffs. (The original's slip, kept: the count
// is the age's low 16 bits, so a plume older than 0x7FFF steps draws nothing.)
void WorldDraw::drawPlume(const scene::DrawnPlume& plume)
{
    if (plume.age < 0)
    {
        return;
    }

    Camera& c = camera_;
    Vector3i at = fixed::toOuter(c.current->pose, plume.position);

    at.z = fixed::mulShift14Wide(at.z, c.scale.z);

    if (x86::sar(at.z, 8) > plume.size)
    {
        return;
    }

    at.x = fixed::mulShift14Wide(at.x, c.scale.x);
    at.y = fixed::mulShift14Wide(at.y, c.scale.y);

    const int32_t whole = cull(at, x86::shl(int32_t{plume.size}, 5));

    if (whole < 0)
    {
        return;
    }

    // The column brought into 16 bits, and the shift from there to the list's depths.
    int16_t spread = plume.size;
    int16_t size = plume.size;
    const int32_t depth = x86::add(x86::mul(int32_t{plume.size}, 0x20), at.z);
    const int32_t down = fixed::highestSetBit(static_cast<uint32_t>(depth)) - 14;
    int32_t depthShift = 5;

    if (down > 0)
    {
        at = {x86::sar(at.x, down), x86::sar(at.y, down), x86::sar(at.z, down)};
        spread = low16(x86::sar(int32_t{spread}, down));
        size = low16(x86::sar(int32_t{size}, down));
        depthShift = 5 - down;

        if (depthShift < 0)
        {
            return;
        }
    }

    // From a puff to the next, what that grows by, and the two ways the thin smoke sways.
    Vector3s along{};
    Vector3s growth{};
    Vector3s sway{};
    Vector3s swayAcross{};
    int32_t growShift = 3;

    if (!plume.rising)
    {
        along = {0, spread, 0};
        spread = low16(x86::sar(int32_t{spread}, 2));
        growth = {0, spread, spread};
        sway = {spread, 0, 0};
        swayAcross = {0, 0, spread};
    }
    else
    {
        along = {x86::neg(plume.velocity.x), x86::neg(plume.velocity.y), x86::neg(plume.velocity.z)};
        fixed::normalize(along);
        along = scaled(along, spread);
        growth = {low16(x86::sar(int32_t{along.x}, 2)), low16(x86::sar(int32_t{along.y}, 2)),
                  low16(x86::sar(int32_t{along.z}, 2))};
        spread = low16(x86::sar(int32_t{spread}, 1));
        sway = scaled(plume.axes.axis[1], spread);
        swayAcross = scaled(plume.axes.axis[2], spread);
        growShift = 4;
    }

    fixed::Axes toCamera = c.current->pose.axes;

    for (Vector3s& axis : toCamera.axis)
    {
        axis = {low16(fixed::mulShift14(int32_t{axis.x}, int32_t{c.scale.x})),
                low16(fixed::mulShift14(int32_t{axis.y}, int32_t{c.scale.y})),
                low16(fixed::mulShift14(int32_t{axis.z}, int32_t{c.scale.z}))};
    }

    along = fixed::toOuter(toCamera, along);
    growth = fixed::toOuter(toCamera, growth);
    sway = fixed::toOuter(toCamera, sway);
    swayAcross = fixed::toOuter(toCamera, swayAcross);

    const int16_t pixels = low16(fixed::mulShift14(int32_t{c.scale.x}, int32_t{c.halfWidth}));
    uint8_t colours = kDark;
    int16_t dense = kDenseFirst;

    for (int16_t left = low16(plume.age); dense > 0 && left > 0; left = low16(int32_t{left} - 1))
    {
        Vector3s puff = {low16(at.x), low16(at.y), low16(at.z)};

        if (colours == kThin)
        {
            const int32_t turn = left & 3;

            puff = moved(puff, turn == 0 || turn == 3 ? sway : swayAcross, turn < 2 ? 1 : -1);
        }

        const int32_t seen = whole == 0 ? 0 : cull({puff.x, puff.y, puff.z}, size);

        if (seen >= 0)
        {
            Item item;

            item.kind = DrawItemKind::Smoke;
            item.size = kLargestPuff;
            item.colour = static_cast<uint8_t>(colours & 0xF);
            item.colour2 = static_cast<uint8_t>(colours >> 4);
            item.pattern = low16((dense & 0xC) + 2);

            int16_t puffDepth = 0;

            if (seen == 0)
            {
                const fixed::Quotient x = fixed::mulDiv(puff.x, c.halfWidth, puff.z);
                const fixed::Quotient y = fixed::mulDiv(puff.y, c.halfHeight, puff.z);
                const fixed::Quotient across = fixed::mulDiv(pixels, size, puff.z);

                if (x.faulted() || y.faulted() || across.faulted())
                {
                    report(WorldAnomaly::ObjectFault, "a smoke plume's puff: a division fault (the rest left out)");
                    return;
                }

                item.x = low16(x.value);
                item.y = low16(y.value);
                item.size = low16(across.value);
                puffDepth = low16(int32_t{puff.z} - int32_t{size} * 4);
                puffDepth = low16(x86::sar(int32_t{puffDepth}, depthShift));
            }

            if (!list_.allocate(kAskPuff))
            {
                return; // the pool is full: the plume ends
            }

            add(item, drawItemBytes(DrawItemKind::Smoke), puffDepth, {});
        }

        if (plume.age == left)
        {
            const int32_t part = left & 7;

            left = low16(x86::sar(int32_t{left}, 3));
            at = {x86::add(at.x, x86::sar(part * along.x, 3)), x86::add(at.y, x86::sar(part * along.y, 3)),
                  x86::add(at.z, x86::sar(part * along.z, 3))};
            size = low16(int32_t{size} + x86::sar(x86::sar(int32_t{size}, growShift) * part, 3));

            continue;
        }

        if (colours == kThin)
        {
            dense = low16(int32_t{dense} - 1);
        }
        else
        {
            const int16_t step = plume.rising ? kRisingStep : kStandingStep;

            if (dense < (plume.rising ? int16_t{6} : kDenseFirst))
            {
                colours = kThin;
                dense = kThinFirst;
            }
            else
            {
                dense = low16(int32_t{dense} - step);
            }
        }

        at = {x86::add(at.x, int32_t{along.x}), x86::add(at.y, int32_t{along.y}), x86::add(at.z, int32_t{along.z})};
        along = moved(along, growth, 1);
        size = low16(int32_t{size} + x86::sar(int32_t{size}, growShift));
    }
}

// SmokeItem_draw: the polygon around the puff's centre in its pattern: two colours, or the second transparent; the
// driver's smoke flag set before it (the smooth driver draws it as a fan).
void WorldDraw::drawPuff(const Item& item, Painter& painter)
{
    Rasteriser& raster = painter.rasteriser();
    const int32_t size = item.size > kLargestPuff ? kLargestPuff : item.size;
    const int16_t outer = low16(x86::sar(size * kFar, 6));
    const int16_t inner = low16(x86::sar(size * kNear, 6));
    const int16_t across = low16(x86::sar(size * kBevelAcross, 6));
    const int16_t down = low16(x86::sar(size * kBevelDown, 6));
    const std::array<Corner, 8> corners = {{{outer, inner},
                                            {across, down},
                                            {x86::neg(across), down},
                                            {x86::neg(outer), inner},
                                            {x86::neg(outer), x86::neg(inner)},
                                            {x86::neg(across), x86::neg(down)},
                                            {across, x86::neg(down)},
                                            {outer, x86::neg(inner)}}};

    painter.setPattern(tables_.fillPatterns[static_cast<size_t>(item.pattern)].data());
    raster.setColour(static_cast<uint8_t>(kColourBase + item.colour));

    if (item.colour2 == 0)
    {
        raster.setFillMode(kFillTransparent);
    }
    else
    {
        raster.setColour2(static_cast<uint8_t>(kColourBase + item.colour2));
        raster.setFillMode(kFillTwoColours);
    }

    const int16_t centreX = raster.viewCentreX();
    const int16_t centreY = raster.viewCentreY();

    raster.setViewCentre(x86::add(centreX, item.x), x86::add(centreY, item.y));
    painter.markSmoke(); // the driver's smoke flag: the smooth driver's fan
    painter.polygon(static_cast<int32_t>(corners.size()), corners);
    raster.setViewCentre(centreX, centreY);
}

} // namespace reborn::render::classic
