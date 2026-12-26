// A mission whose player's flight comes later than it begins, or by chance (.claude/docs/app.md "A flight that comes
// later"): until then the view draws nothing. The words that say so over the black picture.
#pragma once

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

private:
    void say(std::string_view words);

    bool on_ = false;
    std::array<char, 80> words_{};
    size_t length_ = 0;
};

} // namespace reborn::scene
