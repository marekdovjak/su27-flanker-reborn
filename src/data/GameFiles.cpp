#include "data/GameFiles.h"

#include <array>

namespace reborn::data
{
namespace
{
constexpr Sha256Digest digest(std::string_view hex)
{
    // A wrong literal stops the build: *nullopt is not a constant expression.
    return *sha256FromHex(hex);
}

// FSIM.LBB: the simulator (a PE image under another name); SU27.EXE: the menu and the mission editor.
constexpr std::array<ExpectedFile, 2> kSce15Files = {{
    {"FSIM.LBB", digest("bb4725ce7e5a9a170a430bb5e9d46b3f7764bd412ec414fe1053957c6446d01a")},
    {"SU27.EXE", digest("2a2b35a5c9c543aeb818926e4c4d9dff4deb92efa82d36f2cf31e7509747341f")},
}};
} // namespace

std::span<const ExpectedFile> sce15Files()
{
    return kSce15Files;
}

} // namespace reborn::data
