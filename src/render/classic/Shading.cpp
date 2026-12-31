#include "render/classic/Shading.h"

#include "core/X86.h"
#include "data/PictureTables.h"
#include "scene/ModelColours.h"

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

// A shade and its ramp while the ramps are remapped (the radar screen's camera): the shade scaled by the ramp's own
// brightness (<< 6 a 0x4000 scale, in 16 bits as the original's) and the ramp taken through the table again.
int16_t remapped(const data::PictureTables& tables, uint8_t& ramp, int16_t shade)
{
    const size_t at = ramp & (data::kColourRamps - 1);
    const int32_t factor = low16(x86::shl(int32_t{tables.rampScale[at]}, 6));
    const int16_t scaled = low16(x86::sar(x86::mul(factor, int32_t{shade}), 14));

    ramp = tables.colourRamps[at];

    return scaled;
}

uint8_t flatColour(const data::PictureTables& tables, uint16_t colour, int16_t ambient, uint8_t base)
{
    scene::ColourShade shade = scene::flatShade(tables, colour);

    if (shade.own)
    {
        return static_cast<uint8_t>(base + shade.ramp);
    }

    int16_t light = low16(x86::sar(x86::mul(int32_t{ambient}, int32_t{shade.brightness}), 14));

    if (tables.rampsRemapped)
    {
        light = remapped(tables, shade.ramp, light);
    }

    return shadedColour(shade.ramp, light, base);
}

uint8_t litColour(const data::PictureTables& tables, uint16_t colour, const fixed::Vector3s& normal,
                  const fixed::Axes& current, const fixed::Vector3s& sunDirCamera, int16_t sunLight, int16_t ambient,
                  uint8_t base)
{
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

    scene::ColourShade shade = scene::litShade(tables, colour);
    int16_t lit = low16(x86::sar(x86::mul(int32_t{light}, int32_t{shade.brightness}), 14));

    if (tables.rampsRemapped)
    {
        lit = remapped(tables, shade.ramp, lit);
    }

    return shadedColour(shade.ramp, lit, base);
}

} // namespace reborn::render::classic
