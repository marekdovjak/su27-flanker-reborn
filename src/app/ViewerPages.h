// The data viewer's pages: the game's palette, pictures and fonts, each as an 8-bit picture with the frame's palette
// it is shown with (.claude/docs/app.md "The data viewer").
#pragma once

#include "data/Palette.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reborn::app
{

struct ViewerPage
{
    std::string name;        // the file's name as the game has it ("SW00.IMG", "htan.img"), or "palette"
    std::string description; // where it is from and what it is, for the log
    int32_t width = 0;
    int32_t height = 0;
    std::vector<uint8_t> indices; // width x height frame indices, row after row from the top
    data::FramePalette palette{}; // the frame's colours while the page is shown
};

// The frame indices the viewer draws its own parts with: the grid between the palette's colours and the glyphs, and
// a glyph's pixels (Windows' static grey and white; data::systemColour), and the gaps of a picture (black).
inline constexpr uint8_t kGridIndex = 248;
inline constexpr uint8_t kGlyphIndex = 255;
inline constexpr uint8_t kGapIndex = 0;

struct ViewerPages
{
    std::vector<ViewerPage> pages;
    std::vector<std::string> problems; // a file that could not be read or converted, one line each (left out)
};

// Every page from the game folder (checked as SCE 1.5 before): the palette (FSIM.LBB), SU27.PCX, SW00.IMG..SW07.IMG,
// then every *.img and every *.fnt of the libraries (MAP.LBB, MAP0.LBB, FS.LBB, SHPLIB.LBB in this order). False with
// the reason in error when the palette or a library cannot be had.
bool loadViewerPages(const std::string& gameFolder, ViewerPages& pages, std::string& error);

// The page of the name, its case ignored; -1 when none has it.
int32_t findViewerPage(const std::vector<ViewerPage>& pages, std::string_view name);

} // namespace reborn::app
