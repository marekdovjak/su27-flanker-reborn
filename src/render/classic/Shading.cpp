#include "render/classic/Shading.h"

#include "core/X86.h"

namespace reborn::render::classic
{

namespace x86 = core::x86;
namespace fixed = core::fixed;

namespace
{
int16_t low16(int32_t value)
{
    return static_cast<int16_t>(value);
}
} // namespace

uint8_t shadedColour(uint32_t ramp, int32_t light, uint8_t base)
{
    uint32_t r = 7;
    if (ramp != 0xE)
    {
        r = ramp & 7;
        if (r == 7)
        {
            r = 0;
        }
    }
    if (light < 0)
    {
        light = 0;
    }
    else if (light >= 0xFF)
    {
        light = 0xFF;
    }
    const int32_t index = r == 0 ? (light >> 3) + 0x10 : (light >> 4) + static_cast<int32_t>((r + 2) << 4);
    return static_cast<uint8_t>(index + base);
}

uint8_t flatColour(const data::PictureTables& tables, uint16_t colour, int16_t ambient, uint8_t base)
{
    const uint8_t ramp = tables.colourRamps[colour & 0x1F];
    const int16_t brightness = static_cast<int16_t>((colour & 0xF00) >> 4);
    if ((colour & 0x10) != 0 || brightness == 0)
    {
        return static_cast<uint8_t>(base + ramp);
    }
    return shadedColour(ramp, low16(x86::sar(x86::mul(int32_t{ambient}, int32_t{brightness}), 14)), base);
}

uint8_t litColour(const data::PictureTables& tables, uint16_t colour, const fixed::Vector3s& normal,
                  const fixed::Axes& current, const fixed::Vector3s& sunDirCamera, int16_t sunLight,
                  int16_t ambient, uint8_t base)
{
    uint32_t ramp = colour & 0x1F;
    int16_t light = ambient;
    if (sunLight != 0)
    {
        const fixed::Vector3s world = fixed::toOuter(current, normal);
        const fixed::Vector3s& sun = sunDirCamera;
        int16_t facing = x86::add(low16(x86::sar(x86::mul(int32_t{sun.y}, int32_t{world.y}), 14)),
                                  low16(x86::sar(x86::mul(int32_t{sun.z}, int32_t{world.z}), 14)));
        facing = x86::add(low16(x86::sar(x86::mul(int32_t{sun.x}, int32_t{world.x}), 14)), facing);
        if (facing > 0)
        {
            light = x86::add(light, low16(x86::sar(x86::mul(int32_t{sunLight}, int32_t{facing}), 14)));
        }
    }
    int16_t brightness = static_cast<int16_t>((colour & 0xF00) >> 4);
    if (brightness == 0)
    {
        brightness = tables.defaultBrightness[colour & 0xF];
        ramp = tables.defaultRamps[colour & 0xF];
    }
    return shadedColour(ramp, low16(x86::sar(x86::mul(int32_t{light}, int32_t{brightness}), 14)), base);
}

int32_t drawRandom(uint32_t& seed, int32_t range)
{
    seed = seed * 0x15A4E35u + 1;
    const uint32_t bits = (seed & 0x7FFF0000u) >> 16;
    return x86::sar(static_cast<int32_t>(bits * static_cast<uint32_t>(range)), 15);
}

} // namespace reborn::render::classic
