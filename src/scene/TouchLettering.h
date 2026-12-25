// The touch controls' own lettering (.claude/docs/touch.md "The labels"): capitals, digits and a few signs as strokes,
// drawn by this project and scaled without a texture.
#pragma once

#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::scene
{

// A stroke from one point to another, in the text's own units: a capital's height is 1, the text's middle (0, 0).
struct TouchStroke
{
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
};

// The signs beyond the printable characters.
inline constexpr char kTouchSignMenu = '\x01';
inline constexpr char kTouchSignPause = '\x02';
inline constexpr char kTouchSignDown = '\x03';
inline constexpr char kTouchSignPlay = '\x04';

// A text's width, its first stroke's left edge to its last one's right.
float touchTextWidth(std::string_view text);
// The text's strokes about its middle; their count. Small letters are drawn as capitals, a character without a
// drawing as a space.
size_t touchText(std::string_view text, std::span<TouchStroke> strokes);

} // namespace reborn::scene
