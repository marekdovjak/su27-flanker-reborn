// The game this program needs: Su-27 Flanker SCE 1.5, known by the SHA-256 of two of its files
// (.claude/docs/data.md "The game folder").
#pragma once

#include "data/Sha256.h"

#include <span>
#include <string_view>

namespace reborn::data
{

struct ExpectedFile
{
    std::string_view name; // as on the CD, in the game folder
    Sha256Digest sha256;
};

// The files whose hashes say the folder holds exactly SCE 1.5.
std::span<const ExpectedFile> sce15Files();

inline constexpr std::string_view kGameName = "Su-27 Flanker SCE 1.5";

} // namespace reborn::data
