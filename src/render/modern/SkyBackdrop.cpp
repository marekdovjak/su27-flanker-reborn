#include "render/modern/SkyBackdrop.h"

#include "core/FixedMath.h"
#include "core/X86.h"
#include "scene/FrameSnapshot.h"

#include <utility>

namespace reborn::render::modern
{

namespace
{
namespace x86 = core::x86;
namespace fixed = core::fixed;

constexpr float kHuge = 1.0e9f;
constexpr int32_t kThinBand = 0x200; // a band below the horizon thinner than this is skipped (the original's)

int16_t low16(int32_t value)
{
    return static_cast<int16_t>(static_cast<uint16_t>(static_cast<uint32_t>(value)));
}

int32_t clamp16(float value)
{
    const float rounded = value < 0.0f ? value - 0.5f : value + 0.5f;

    if (rounded <= -32768.0f)
    {
        return -32768;
    }

    if (rounded >= 32767.0f)
    {
        return 32767;
    }

    return static_cast<int32_t>(rounded);
}

// A corner of a polygon over the target and its elevation.
struct Corner
{
    float x = 0.0f;
    float y = 0.0f;
    float e = 0.0f;
};

// The target's rectangle clipped to the elevations from `bottom` to `top`: the polygon's corners (at most 6).
size_t clipToBand(const SkyElevation& elevation, float width, float height, float top, float bottom,
                  std::array<Corner, 8>& out)
{
    std::array<Corner, 8> a{};
    size_t count = 0;

    for (const auto& [x, y] : {std::array<float, 2>{0.0f, 0.0f}, std::array<float, 2>{width, 0.0f},
                               std::array<float, 2>{width, height}, std::array<float, 2>{0.0f, height}})
    {
        a[count++] = Corner{x, y, elevation(x, y)};
    }

    // Sutherland and Hodgman by the two half planes e <= top, e >= bottom.
    for (int side = 0; side < 2; ++side)
    {
        const auto inside = [&](const Corner& c) { return side == 0 ? top - c.e : c.e - bottom; };
        std::array<Corner, 8> b{};
        size_t kept = 0;

        for (size_t i = 0; i < count; ++i)
        {
            const Corner& p = a[i];
            const Corner& q = a[(i + 1) % count];
            const float fp = inside(p);
            const float fq = inside(q);

            if (fp >= 0.0f && kept < b.size())
            {
                b[kept++] = p;
            }

            if ((fp >= 0.0f) != (fq >= 0.0f) && kept < b.size())
            {
                const float t = fp / (fp - fq);

                b[kept++] = Corner{p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t, p.e + (q.e - p.e) * t};
            }
        }

        a = b;
        count = kept;

        if (count < 3)
        {
            return 0;
        }
    }

    out = a;

    return count;
}

std::array<float, 3> colourOf(const data::Rgb& rgb)
{
    return {rgb.r / 255.0f, rgb.g / 255.0f, rgb.b / 255.0f};
}

// A part of the backdrop: its elevations and its colours at both ends (the same at an open end).
struct Piece
{
    float top = kHuge;
    float bottom = -kHuge;
    std::array<float, 3> colourTop{};
    std::array<float, 3> colourBottom{};
    std::array<float, 3> colour2{};
    std::array<float, 4> rows{15.0f, 15.0f, 15.0f, 15.0f};
};

// A piece's triangles into out from `count`; the new count.
size_t addPiece(const SkyElevation& elevation, const ModernCamera& camera, const Piece& piece,
                std::span<BackdropVertex> out, size_t count)
{
    std::array<Corner, 8> corners{};
    const size_t n = clipToBand(elevation, static_cast<float>(camera.width), static_cast<float>(camera.height),
                                piece.top, piece.bottom, corners);

    const auto vertex = [&](const Corner& c)
    {
        BackdropVertex v;

        v.x = c.x;
        v.y = c.y;

        float t = 0.0f;

        if (piece.top < kHuge && piece.bottom > -kHuge && piece.top > piece.bottom)
        {
            t = (c.e - piece.bottom) / (piece.top - piece.bottom);
            t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
        }

        for (size_t i = 0; i < 3; ++i)
        {
            v.colour[i] = piece.colourBottom[i] + (piece.colourTop[i] - piece.colourBottom[i]) * t;
        }

        v.colour2 = piece.colour2;
        v.rows = piece.rows;

        return v;
    };

    for (size_t i = 1; i + 1 < n && count + 3 <= out.size(); ++i)
    {
        out[count++] = vertex(corners[0]);
        out[count++] = vertex(corners[i]);
        out[count++] = vertex(corners[i + 1]);
    }

    return count;
}

} // namespace

SkyElevation skyElevation(const ModernCamera& camera, const scene::ViewCamera& view, bool dipped)
{
    SkyElevation result;
    const core::fixed::Pose& pose = view.pose;

    // The original's numbers (the classic renderer's sky): the dip, the corners' offsets at the bottom and the right.
    const uint32_t root = fixed::squareRoot(static_cast<uint32_t>(x86::sar(pose.position.y, 5)));
    const auto dip = x86::idiv(int64_t{x86::shl(int32_t{static_cast<int16_t>(root)}, 14)}, int32_t{1500});
    const int32_t distance = view.corners.distance <= 0 ? -1 : view.corners.distance;
    const auto dy = x86::idiv(int64_t{x86::mul(int32_t{view.corners.bottom}, int32_t{pose.axes.axis[1].y})}, distance);
    const auto dx = x86::idiv(int64_t{x86::mul(int32_t{view.corners.right}, int32_t{pose.axes.axis[0].y})}, distance);

    if (dip.faulted() || dy.faulted() || dx.faulted())
    {
        return result;
    }

    result.centre = x86::add(dipped ? low16(dip.quotient) : int16_t{0}, pose.axes.axis[2].y);
    result.dy = low16(dy.quotient);
    result.dx = low16(dx.quotient);

    // e = centre + dx * (the tangent across over the right corner's) + dy * (down over the bottom corner's).
    const float perTangentX = static_cast<float>(result.dx) / camera.cornerTangentX;
    const float perTangentY = static_cast<float>(result.dy) / camera.cornerTangentY;

    result.perX = perTangentX / camera.pixelsX;
    result.perY = perTangentY / camera.pixelsY;
    result.at = static_cast<float>(result.centre) - result.perX * camera.centreX - result.perY * camera.centreY;

    // The original fills the pixels its polygons' edges run through, and the lower slice is drawn after the upper
    // one: a boundary lies half of its pixel higher than the line (measured: the most pixels of classic flat's).
    result.at += result.perY * 0.5f * camera.scale;

    // The corners the original takes: half its pixel beyond the target's sides, as multiples of its own corners
    // (exactly them at the original's size).
    const float w = static_cast<float>(camera.width);
    const float h = static_cast<float>(camera.height);
    const float extentX =
        (camera.centreX > w - camera.centreX ? camera.centreX : w - camera.centreX) + 0.5f * camera.scale;
    const float extentY =
        (camera.centreY > h - camera.centreY ? camera.centreY : h - camera.centreY) + 0.5f * camera.scale;
    const float ratioX = extentX / (camera.pixelsX * camera.cornerTangentX);
    const float ratioY = extentY / (camera.pixelsY * camera.cornerTangentY);
    const int32_t offsetX = clamp16(static_cast<float>(result.dx) * ratioX);
    const int32_t offsetY = clamp16(static_cast<float>(result.dy) * ratioY);
    const std::array<float, 4> at = {
        static_cast<float>(result.centre - offsetY - offsetX), static_cast<float>(result.centre - offsetY + offsetX),
        static_cast<float>(result.centre + offsetY + offsetX), static_cast<float>(result.centre + offsetY - offsetX)};

    result.highest = clamp16(at[0]);
    result.lowest = result.highest;

    for (const float a : at)
    {
        const int32_t v = clamp16(a);

        result.highest = v > result.highest ? v : result.highest;
        result.lowest = v < result.lowest ? v : result.lowest;
    }

    result.ok = true;

    return result;
}

size_t sliceBands(const scene::SkyBands& bands, int32_t highest, int32_t lowest, std::span<BandSlice> out)
{
    size_t count = 0;
    int32_t b = 0;

    while (bands.band(b) != nullptr && bands.band(b)->level >= highest)
    {
        ++b;
    }

    const data::SkyBandRecord* band = bands.band(b);

    if (band == nullptr || out.empty())
    {
        return 0;
    }

    if (highest == lowest)
    {
        out[count++] = BandSlice{b, highest, lowest};
        return count;
    }

    int32_t cut = highest + 1;

    if (cut <= lowest)
    {
        return 0;
    }

    do
    {
        if (band->level < 0)
        {
            while (cut - band->level < kThinBand)
            {
                band = bands.band(++b);

                if (band == nullptr)
                {
                    return count;
                }
            }
        }

        const int32_t top = cut;

        cut = band->level > lowest ? band->level : lowest;

        if (count < out.size())
        {
            out[count++] = BandSlice{b, top, cut};
        }

        ++b;

        if (cut > lowest)
        {
            band = bands.band(b);

            if (band == nullptr)
            {
                return count;
            }
        }
    } while (cut > lowest);

    return count;
}

size_t skyBackdrop(const ModernCamera& camera, const scene::ViewCamera& view, const data::PictureTables& tables,
                   const data::FramePalette& palette, Look look, std::span<BackdropVertex> out)
{
    const SkyElevation elevation = skyElevation(camera, view, look == Look::Flat);

    if (!elevation.ok)
    {
        return 0;
    }

    scene::SkyBands bands(tables);

    bands.setGroundLevels(view.pose.position.y);

    size_t count = 0;

    if (look == Look::Flat)
    {
        // The bands as the original slices them, each in its two colours and its pattern.
        std::array<BandSlice, data::kSkyBandsMax> slices{};
        const size_t n = sliceBands(bands, elevation.highest, elevation.lowest, slices);

        for (size_t i = 0; i < n; ++i)
        {
            const data::SkyBandRecord& band = *bands.band(slices[i].band);
            Piece piece;

            piece.top = i == 0 ? kHuge : static_cast<float>(slices[i].top);
            piece.bottom = i + 1 == n ? -kHuge : static_cast<float>(slices[i].bottom);
            piece.colourTop = colourOf(palette[static_cast<uint8_t>(band.colour + data::kGameColourBase)]);
            piece.colourBottom = piece.colourTop;
            piece.colour2 = colourOf(palette[static_cast<uint8_t>(band.colour2 + data::kGameColourBase)]);

            const size_t pattern = band.pattern < tables.fillPatterns.size() ? band.pattern : 0;

            for (size_t row = 0; row < 4; ++row)
            {
                piece.rows[row] = static_cast<float>(tables.fillPatterns[pattern][row] & 0x0F);
            }

            count = addPiece(elevation, camera, piece, out, count);
        }

        return count;
    }

    // Smooth: the sky from band to band, each band's colour (its two mixed by its pattern) at its level (its bottom),
    // the first's above it; the ground from the horizon down, each band's colour at its top (the bands the original
    // skips as thin merged into the next), the last's below; the horizon between them sharp.
    const int32_t groundFirst = tables.skyBandsHead.groundFirst;
    const int32_t total = bands.count();

    if (groundFirst <= 0 || groundFirst > total)
    {
        return 0;
    }

    const auto mixed = [&](int32_t index) { return colourOf(scene::bandColour(tables, *bands.band(index), palette)); };
    Piece piece;

    piece.top = kHuge;

    float lastLevel = kHuge;
    std::array<float, 3> lastColour = mixed(0);

    for (int32_t i = 0; i < groundFirst; ++i)
    {
        const float level = static_cast<float>(bands.band(i)->level);

        if (!(level < lastLevel))
        {
            continue;
        }

        piece.top = lastLevel;
        piece.bottom = level;
        piece.colourBottom = mixed(i);
        piece.colourTop = lastLevel >= kHuge ? piece.colourBottom : lastColour;
        piece.colour2 = piece.colourBottom;
        count = addPiece(elevation, camera, piece, out, count);
        lastLevel = level;
        lastColour = piece.colourBottom;
    }

    const float horizon = lastLevel;

    // The ground's anchors: (the top of an effective band, its colour).
    std::array<std::pair<float, std::array<float, 3>>, data::kSkyBandsMax> anchors{};
    size_t anchorCount = 0;
    float top = horizon;

    for (int32_t g = groundFirst; g < total; ++g)
    {
        const int32_t level = bands.band(g)->level;

        if (!(static_cast<float>(level) < top) || (level < 0 && top - static_cast<float>(level) < kThinBand))
        {
            continue;
        }

        anchors[anchorCount++] = {top, mixed(g)};
        top = static_cast<float>(level);
    }

    if (anchorCount == 0)
    {
        anchors[anchorCount++] = {horizon, mixed(total - 1)};
    }

    for (size_t a = 0; a < anchorCount; ++a)
    {
        piece.top = anchors[a].first;
        piece.bottom = a + 1 < anchorCount ? anchors[a + 1].first : -kHuge;
        piece.colourTop = anchors[a].second;
        piece.colourBottom = a + 1 < anchorCount ? anchors[a + 1].second : anchors[a].second;
        piece.colour2 = piece.colourTop;
        count = addPiece(elevation, camera, piece, out, count);
    }

    return count;
}

int32_t horizonLevel(const data::PictureTables& tables)
{
    const scene::SkyBands bands(tables);
    int32_t level = 0x7FFF;

    for (int32_t i = 0; i < tables.skyBandsHead.groundFirst && bands.band(i) != nullptr; ++i)
    {
        level = bands.band(i)->level < level ? bands.band(i)->level : level;
    }

    return level;
}

data::Rgb groundHorizonColour(const scene::ViewCamera& view, const data::PictureTables& tables,
                              const data::FramePalette& palette)
{
    scene::SkyBands bands(tables);

    bands.setGroundLevels(view.pose.position.y);

    const int32_t groundFirst = tables.skyBandsHead.groundFirst;
    const int32_t total = bands.count();

    if (groundFirst <= 0 || groundFirst > total)
    {
        return {};
    }

    // As skyBackdrop's smooth ground: the first band below the horizon that is not skipped as thin.
    const float horizon = static_cast<float>(horizonLevel(tables));

    for (int32_t g = groundFirst; g < total; ++g)
    {
        const int32_t level = bands.band(g)->level;

        if (!(static_cast<float>(level) < horizon) || (level < 0 && horizon - static_cast<float>(level) < kThinBand))
        {
            continue;
        }

        return scene::bandColour(tables, *bands.band(g), palette);
    }

    return scene::bandColour(tables, *bands.band(total - 1), palette);
}

std::array<float, 3> farHillColour(const std::array<float, 3>& colour, const data::Rgb& ground)
{
    const auto lightness = [](float r, float g, float b) { return 0.299f * r + 0.587f * g + 0.114f * b; };
    const float own = lightness(colour[0], colour[1], colour[2]);
    const float most = kFarHillLighter * lightness(ground.r / 255.0f, ground.g / 255.0f, ground.b / 255.0f);

    if (own <= most)
    {
        return colour;
    }

    const float share = most / own;

    return {colour[0] * share, colour[1] * share, colour[2] * share};
}

bool sunSeen(int32_t eyeY, const scene::FrameSnapshot& snapshot)
{
    return (snapshot.timeOfDay.cameraFlags & kCameraFlagSun) != 0 &&
           !(snapshot.cloudLayer && eyeY < x86::add(snapshot.cloudHeight, kSunAboveClouds));
}

SunPlace sunPlace(const ModernCamera& camera, const scene::FrameSnapshot& snapshot)
{
    SunPlace place;

    if (!sunSeen(camera.position.y, snapshot))
    {
        return place;
    }

    const core::fixed::Vector3s& sun = snapshot.timeOfDay.sunDirection;
    const Vec3 direction = camera.toCamera(Vec3{sun.x / 16384.0f, sun.y / 16384.0f, sun.z / 16384.0f});

    // At least about 5 degrees short of a right angle off the axis: farther the picture lies far off any target.
    if (!(direction.z > 0.1f))
    {
        return place;
    }

    place.shown = camera.project(direction, place.x, place.y);

    return place;
}

void mixedSunRow(const SunPicture& picture, const data::FramePalette& palette, int32_t row, std::span<uint8_t> rgba)
{
    const int32_t wide = picture.width + 2 * kSunBorder;

    if (rgba.size() < static_cast<size_t>(wide) * 4)
    {
        return;
    }

    for (int32_t column = 0; column < wide; ++column)
    {
        std::array<uint32_t, 4> sum{};

        for (int32_t dy = -1; dy <= 1; ++dy)
        {
            for (int32_t dx = -1; dx <= 1; ++dx)
            {
                const int32_t x = column - kSunBorder + dx;
                const int32_t y = row + dy;

                if (x < 0 || y < 0 || x >= picture.width || y >= picture.height)
                {
                    continue;
                }

                const size_t at = static_cast<size_t>(y) * static_cast<size_t>(picture.width) + static_cast<size_t>(x);

                if (picture.drawn[at] == 0)
                {
                    continue;
                }

                const uint32_t share = (dx == 0 ? 2u : 1u) * (dy == 0 ? 2u : 1u);
                const data::Rgb& colour = palette[picture.indices[at]];

                sum[0] += share * colour.r;
                sum[1] += share * colour.g;
                sum[2] += share * colour.b;
                sum[3] += share * 255;
            }
        }

        for (size_t i = 0; i < sum.size(); ++i)
        {
            rgba[static_cast<size_t>(column) * 4 + i] = static_cast<uint8_t>((sum[i] + 8) / 16);
        }
    }
}

} // namespace reborn::render::modern
