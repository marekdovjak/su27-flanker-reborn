// The menu's and the editor's letters (.claude/docs/ui.md "The letters"): this project's own drawing of them, each a
// few strokes of the same width with round bends, scaled to any size. ASCII, the Latin letters with their accents, a
// few signs. Portable, no GL.
#pragma once

#include "core/Types.h"

#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::ui
{

enum class Weight : uint8_t
{
    Regular,
    Strong, // buttons, names
    Bold,   // titles
};

// A straight piece of a letter's stroke, in the size of the letters (1: the font's size), from the letter's left
// edge and up from the line it stands on.
struct GlyphLine
{
    float x0 = 0.0f;
    float y0 = 0.0f;
    float x1 = 0.0f;
    float y1 = 0.0f;
};

// The most a letter with its accent takes.
inline constexpr size_t kMaxGlyphLines = 96;

// What a letter reaches above and below the line, in its size, its stroke's width included.
inline constexpr float kFontAbove = 0.96f;
inline constexpr float kFontBelow = 0.28f;
// A capital's height.
inline constexpr float kCapitalHeight = 0.7f;

// The next letter of a text in UTF-8, taken off its start; a byte that is no letter gives U+FFFD. 0 for an empty text.
char32_t nextLetter(std::string_view& text);
// The start of the letter before `at` in the text (0 at the start), and of the one after it.
size_t letterBefore(std::string_view text, size_t at);
size_t letterAfter(std::string_view text, size_t at);

// How far the pen moves after a letter, and the half of the strokes' width, in the letters' size.
float glyphAdvance(char32_t letter, Weight weight = Weight::Regular);
float strokeHalf(Weight weight);
// The letter's strokes; their count. A letter without a drawing is an empty box.
size_t glyphLines(char32_t letter, std::span<GlyphLine> out);

// A line of text's width at the size.
float textWidth(std::string_view text, float size, Weight weight = Weight::Regular);
// The most of the text's start that fits into the width: its bytes.
size_t textFitting(std::string_view text, float size, float width, Weight weight = Weight::Regular);

// The next line of a text broken into lines of the width at its spaces and "\n": the line's bytes (without the space
// or the end it breaks at), and in `next` where the line after it starts. A word longer than the width is cut.
size_t lineOfText(std::string_view text, float size, float width, size_t& next, Weight weight = Weight::Regular);

} // namespace reborn::ui
