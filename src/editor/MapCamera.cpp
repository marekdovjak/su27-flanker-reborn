#include "editor/MapCamera.h"

#include <algorithm>
#include <cmath>

namespace reborn::editor
{

namespace
{
constexpr double kHalfViewTangent = 0.5206; // of half of the original's map's 55 degrees across (editor.md "The map")
constexpr double kClosest = 1.0;            // metres a point
constexpr double kOverGround = 700.0;       // the camera stays so far above the ground under it
constexpr double kStep = 20.0;              // metres of the ground between two looks along a ray
} // namespace

void MapCamera::setPlace(double x, double y, double wide, double high)
{
    x_ = x;
    y_ = y;
    wide_ = std::max(wide, 1.0);
    high_ = std::max(high, 1.0);
}

double MapCamera::height() const
{
    return perspective_ ? scale_ * wide_ / 2.0 / kHalfViewTangent : 0.0;
}

void MapCamera::setPerspective(bool on, const GroundHeight& ground)
{
    perspective_ = on;
    keepWithin(ground);
}

void MapCamera::keepWithin(const GroundHeight& ground)
{
    const double farthest =
        std::max((bounds_.north - bounds_.south) / high_, (bounds_.east - bounds_.west) / wide_) * 1.25;

    north_ = std::clamp(north_, bounds_.south, bounds_.north);
    east_ = std::clamp(east_, bounds_.west, bounds_.east);

    double closest = kClosest;

    if (perspective_)
    {
        closest = std::max(closest, (ground(north_, east_) + kOverGround) * 2.0 * kHalfViewTangent / wide_);
    }

    scale_ = std::clamp(scale_, closest, std::max(farthest, closest));
}

void MapCamera::look(double north, double east, double scale, const GroundHeight& ground)
{
    north_ = north;
    east_ = east;
    scale_ = scale;
    keepWithin(ground);
}

double MapCamera::belowNorthEnd(double middle, double scale) const
{
    constexpr double kLandEnds = 160000.0; // the map's blocks end 163.8 km north of its middle, in steps
    constexpr double kMostHalf = 210000.0; // farther away the south's end would come in below
    const double half = scale * high_ / 2.0;

    return half <= kMostHalf ? std::min(middle, kLandEnds - half) : middle;
}

void MapCamera::show(double south, double north, double west, double east, const GroundHeight& ground)
{
    constexpr double kLeast = 4000.0; // a single thing is not looked at from too near
    constexpr double kNorthmost = 155000.0;
    const double high = std::max(north - south, kLeast);
    const double wide = std::max(east - west, kLeast);
    const double scale = std::max(high / high_, wide / wide_) * 1.25;
    const double middle = (south + north) / 2.0;

    look(north < kNorthmost ? belowNorthEnd(middle, scale) : middle, (west + east) / 2.0, scale, ground);
}

void MapCamera::showCrimea(double covered, const GroundHeight& ground)
{
    // The peninsula with the sea around it, in metres from the map's middle.
    constexpr double kSouth = -62000.0;
    constexpr double kNorth = 122000.0;
    constexpr double kWest = -104000.0;
    constexpr double kEast = 176000.0;
    const double scale = std::max((kNorth - kSouth) / high_, (kEast - kWest) / std::max(wide_ - covered, 1.0));

    look(belowNorthEnd((kSouth + kNorth) / 2.0, scale), (kWest + kEast) / 2.0 - scale * covered / 2.0, scale, ground);
}

void MapCamera::toPage(const MapPoint& point, double& x, double& y) const
{
    const double away = perspective_ ? std::max(1.0 - point.up / height(), 0.01) : 1.0;

    x = x_ + (point.east - east_) / (scale_ * away);
    y = y_ - (point.north - north_) / (scale_ * away);
}

MapPoint MapCamera::toGround(double x, double y, const GroundHeight& ground) const
{
    const double east = (x - x_) * scale_;
    const double north = (y_ - y) * scale_;

    if (!perspective_)
    {
        return {north_ + north, east_ + east, ground(north_ + north, east_ + east)};
    }

    // Down the ray from the highest ground there can be: at the height h it is so much of the way out.
    const double camera = height();

    const auto at = [&](double h)
    {
        const double share = 1.0 - h / camera;

        return MapPoint{north_ + north * share, east_ + east * share, h};
    };

    const double top = std::min(bounds_.highest + 1.0, camera * 0.95);
    const double way = std::hypot(north, east) * top / camera;
    const int steps = std::clamp(static_cast<int>(way / kStep) + 1, 1, 400);
    double above = top;

    for (int i = 1; i <= steps; ++i)
    {
        const double h = top * (1.0 - static_cast<double>(i) / steps);
        const MapPoint point = at(h);

        if (ground(point.north, point.east) < h)
        {
            above = h;
            continue;
        }

        double low = h;

        for (int k = 0; k < 24; ++k)
        {
            const double middle = (low + above) / 2.0;
            const MapPoint half = at(middle);

            (ground(half.north, half.east) < middle ? above : low) = middle;
        }

        return at(low);
    }

    return at(0.0);
}

void MapCamera::put(const MapPoint& point, double x, double y, const GroundHeight& ground)
{
    const double away = perspective_ ? std::max(1.0 - point.up / height(), 0.01) : 1.0;

    east_ = point.east - (x - x_) * scale_ * away;
    north_ = point.north - (y_ - y) * scale_ * away;
    keepWithin(ground);
}

void MapCamera::zoom(double times, double x, double y, const GroundHeight& ground)
{
    if (!(times > 0.0))
    {
        return;
    }

    const MapPoint point = toGround(x, y, ground);

    scale_ /= times;
    keepWithin(ground);
    put(point, x, y, ground);
}

} // namespace reborn::editor
