// A line of words over the flight's picture, of any renderer (.claude/docs/network.md "Who is there"): where it lies,
// so that it is over no control for fingers and over nothing the pilot reads, and its shapes for the touch controls'
// painter.
#pragma once

#include "scene/TouchControls.h"

#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::scene
{

// The place of the words' box in the window. With the touch controls (`controls`) in their top row, between the menu's
// button and the next one, or under the menu's button where the row is too narrow and there is room; without them
// (null) in the picture's left upper corner, under the radio's boxes.
TouchBox noticeBox(std::string_view words, const TouchArea& area, const TouchLayout* controls);

// The shapes, back to front; their count. `strong`: something just happened, on a darker ground.
size_t noticeShapes(std::string_view words, bool strong, const TouchArea& area, const TouchLayout* controls,
                    std::span<TouchShape> out);

} // namespace reborn::scene
