// The editor's map as it is looked at (.claude/docs/mission-editor.md "The map"): straight down, with perspective or
// without, from the page's points to the real ground and back. No GL: render/map draws the same view.
#pragma once

#include <functional>

namespace reborn::editor
{

struct MapPoint
{
    double north = 0.0; // metres
    double east = 0.0;
    double up = 0.0;
};

struct MapBounds
{
    double south = -500000.0;
    double north = 500000.0;
    double west = -500000.0;
    double east = 500000.0;
    double highest = 1600.0;
};

// The ground's height in metres under (north, east).
using GroundHeight = std::function<double(double north, double east)>;

class MapCamera
{
public:
    // The place on the page the map's middle lies at, and how wide and high the part of the page is that shows it.
    void setPlace(double x, double y, double wide, double high);

    void setBounds(const MapBounds& bounds)
    {
        bounds_ = bounds;
    }

    const MapBounds& bounds() const
    {
        return bounds_;
    }

    double north() const
    {
        return north_;
    }

    double east() const
    {
        return east_;
    }

    // Metres of the ground at sea level a point of the page is wide.
    double scale() const
    {
        return scale_;
    }

    double middleX() const
    {
        return x_;
    }

    double middleY() const
    {
        return y_;
    }

    bool perspective() const
    {
        return perspective_;
    }

    // The middle and the zoom stay.
    void setPerspective(bool on, const GroundHeight& ground);
    // Metres above the sea; 0 without perspective.
    double height() const;

    void look(double north, double east, double scale, const GroundHeight& ground);
    // All of the box with a little room around it.
    void show(double south, double north, double west, double east, const GroundHeight& ground);
    // Crimea across the page's part, its left side (so many points) covered by something.
    void showCrimea(double covered, const GroundHeight& ground);

    void toPage(const MapPoint& point, double& x, double& y) const;
    // The ground seen at the page's place: the first the look meets, over hills too.
    MapPoint toGround(double x, double y, const GroundHeight& ground) const;
    // The map moved so that the point is seen at the page's place.
    void put(const MapPoint& point, double x, double y, const GroundHeight& ground);
    // Closer (more than 1) or farther; the ground at the page's place stays there.
    void zoom(double times, double x, double y, const GroundHeight& ground);

private:
    void keepWithin(const GroundHeight& ground);
    // The middle so far south that the map's end north of Crimea is not seen.
    double belowNorthEnd(double middle, double scale) const;

    MapBounds bounds_;
    double x_ = 0.0;
    double y_ = 0.0;
    double wide_ = 1000.0;
    double high_ = 700.0;
    double north_ = 0.0;
    double east_ = 0.0;
    double scale_ = 500.0;
    bool perspective_ = true;
};

} // namespace reborn::editor
