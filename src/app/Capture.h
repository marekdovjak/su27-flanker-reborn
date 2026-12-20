// The format of a capture: an uncompressed BMP of 24 bits (.claude/docs/app.md "The capture").
#pragma once

#include "app/CommandLine.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reborn::app
{

// A BMP file of width x height pixels from rows of R, G, B, A, the bottom row first (as GL reads them back): the
// file head (14 bytes), the info head (BITMAPINFOHEADER, 40 bytes), then the rows from the bottom, each pixel B, G,
// R, each row padded with zeros to a multiple of 4 bytes. Alpha is left out.
std::vector<uint8_t> bmpFromBottomUpRgba(std::span<const uint8_t> rgba, int32_t width, int32_t height);

// Where --capture writes (empty without it): an absolute path as it is, a relative name in the user's folder (--user's,
// made when missing, else the platform's); false when the folder cannot be had (logged).
bool capturePath(const Options& options, std::string& path);

} // namespace reborn::app
