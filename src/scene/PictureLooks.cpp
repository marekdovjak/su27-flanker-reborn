#include "scene/PictureLooks.h"

#include "core/X86.h"

namespace reborn::scene
{

namespace x86 = core::x86;

namespace
{
constexpr int16_t kBelowEverything = static_cast<int16_t>(0x8201);
} // namespace

uint32_t SkyBands::setGroundLevels(int32_t y)
{
    uint32_t past = 0;
    const auto setLevel = [&](int32_t index, int16_t level)
    {
        if (index < 0 || index >= count_)
        {
            ++past;
            return;
        }
        bands_[static_cast<size_t>(index)].level = level;
    };
    int16_t left = x86::sub(head_.groundCount, int16_t{1});
    int32_t index = int32_t{head_.groundFirst} + left;
    int32_t level = x86::neg(x86::sar(y, 1));
    setLevel(index, kBelowEverything);
    --index;
    for (left = x86::sub(left, int16_t{1}); left >= 0; left = x86::sub(left, int16_t{1}), --index)
    {
        setLevel(index, level >= -0x4000 ? static_cast<int16_t>(level) : kBelowEverything);
        level = x86::sub(level, x86::sar(level, 2));
    }
    return past;
}

int32_t meshFarStyle(int16_t beyond)
{
    const int16_t steps = beyond >= 0x36B0 ? int16_t{7} : static_cast<int16_t>(int32_t{beyond} / 0x6D6);
    return int32_t{steps} + 1;
}

} // namespace reborn::scene
