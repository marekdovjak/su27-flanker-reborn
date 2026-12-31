// A mission whose player's flight comes later than it begins, or by chance (.claude/docs/app.md "A flight that comes
// later"). The words that say so, and what the modern picture shows while no view has anything to follow: the place
// the flight will begin at.
#pragma once

#include "scene/FrameSnapshot.h"
#include "sim/Ground.h"
#include "sim/World.h"

#include <array>
#include <cstddef>
#include <string_view>

namespace reborn::scene
{

class LateFlight
{
public:
    // The mission was just loaded: whether the player's flight is still to come (one there from the start, or none in
    // the mission: false).
    bool start(const sim::World& world);

    bool on() const
    {
        return on_;
    }

    // Before a picture: the words, empty once the player flies. `keys`: with those of the keyboard that do something.
    std::string_view look(const sim::World& world, bool keys);
    // Another aircraft is in the world and no view was chosen: true once, for the outside view (F2) to be taken.
    bool takesOutsideView(const sim::World& world, const FrameSnapshot& snapshot);

    // Whether `snapshot` is a picture of nothing, for the place where the flight begins to stand in.
    bool standsIn(const FrameSnapshot& snapshot) const
    {
        return on_ && !snapshot.viewDrawn;
    }

    // The place found, once, by the picture's own ground (not the simulation's); false: the route has none.
    bool findPlace(const sim::World& world, sim::Ground& ground);

    bool placed() const
    {
        return placed_;
    }

    // `snapshot` made to show it.
    void showPlace(FrameSnapshot& snapshot) const;

private:
    void say(std::string_view words);

    bool on_ = false;
    bool placed_ = false;
    bool outsideTaken_ = false;
    ViewCamera camera_{};
    std::array<char, 80> words_{};
    size_t length_ = 0;
};

} // namespace reborn::scene
