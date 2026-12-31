// The map's blocks the picture reads (.claude/docs/scene.md "The picture's shared data"): each renderer keeps its own
// cache of them, apart from the simulation's (the original shares one cache: its effect on which blocks are kept is
// M6's, .claude/docs/sim.md "What the simulation reads from the picture"). Which blocks are kept never changes a
// picture.
#pragma once

#include "data/Map.h"
#include "sim/Ground.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace reborn::scene
{

class TerrainBlocks
{
public:
    explicit TerrainBlocks(sim::MapFiles& files) : files_(files) {}

    // The block of the block coordinates (rounded to its level); nothing when the map has no file of it or it is
    // damaged. A pointer stays valid until kSubBlocks other sub-blocks (kRegions regions) were asked for.
    const data::MapRegion* region(uint16_t z, uint16_t x);
    const data::MapSubBlock* subBlock(uint16_t z, uint16_t x);
    // Asked for now it is there at once, not read from the map.
    bool holdsSubBlock(uint16_t z, uint16_t x) const;

    data::MapError error() const
    {
        return error_;
    }

    static constexpr size_t kRegions = 32;
    static constexpr size_t kSubBlocks = 96;

private:
    template <typename Block>
    struct Kept
    {
        bool used = false;
        bool present = false;
        uint16_t z = 0;
        uint16_t x = 0;
        uint32_t lastUse = 0;
        Block block;
    };

    template <typename Block, size_t N>
    const Block* find(std::array<Kept<Block>, N>& kept, uint16_t z, uint16_t x, data::MapLevel level);

    sim::MapFiles& files_;
    std::array<Kept<data::MapRegion>, kRegions> regions_{};
    std::array<Kept<data::MapSubBlock>, kSubBlocks> subBlocks_{};
    uint32_t clock_ = 0;
    data::MapError error_ = data::MapError::None;
};

} // namespace reborn::scene
