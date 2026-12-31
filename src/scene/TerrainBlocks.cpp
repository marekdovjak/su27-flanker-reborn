#include "scene/TerrainBlocks.h"

namespace reborn::scene
{

const data::MapRegion* TerrainBlocks::region(uint16_t z, uint16_t x)
{
    return find(regions_, z, x, data::MapLevel::Region);
}

const data::MapSubBlock* TerrainBlocks::subBlock(uint16_t z, uint16_t x)
{
    return find(subBlocks_, z, x, data::MapLevel::SubBlock);
}

bool TerrainBlocks::holdsSubBlock(uint16_t z, uint16_t x) const
{
    const uint16_t cornerZ = data::mapBlockCorner(z, data::MapLevel::SubBlock);
    const uint16_t cornerX = data::mapBlockCorner(x, data::MapLevel::SubBlock);

    for (const Kept<data::MapSubBlock>& entry : subBlocks_)
    {
        if (entry.used && entry.z == cornerZ && entry.x == cornerX)
        {
            return true;
        }
    }

    return false;
}

template <typename Block, size_t N>
const Block* TerrainBlocks::find(std::array<Kept<Block>, N>& kept, uint16_t z, uint16_t x, data::MapLevel level)
{
    const uint16_t cornerZ = data::mapBlockCorner(z, level);
    const uint16_t cornerX = data::mapBlockCorner(x, level);

    ++clock_;

    Kept<Block>* oldest = &kept[0];

    for (Kept<Block>& entry : kept)
    {
        if (entry.used && entry.z == cornerZ && entry.x == cornerX)
        {
            entry.lastUse = clock_;
            return entry.present ? &entry.block : nullptr;
        }

        if (!entry.used || (oldest->used && entry.lastUse < oldest->lastUse))
        {
            oldest = &entry;
        }
    }

    Kept<Block>& entry = *oldest;

    entry.used = true;
    entry.z = cornerZ;
    entry.x = cornerX;
    entry.lastUse = clock_;
    entry.present = false;

    const data::MapFileName name = data::mapFileName(cornerZ, cornerX, level);
    const std::span<const uint8_t> bytes = files_.mapFile(name.view());

    if (!bytes.empty())
    {
        const data::MapError error = entry.block.open(bytes);

        if (error == data::MapError::None)
        {
            entry.present = true;
        }
        else if (error_ == data::MapError::None)
        {
            error_ = error;
        }
    }

    return entry.present ? &entry.block : nullptr;
}

} // namespace reborn::scene
