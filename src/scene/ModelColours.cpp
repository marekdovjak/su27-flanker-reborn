#include "scene/ModelColours.h"

#include "core/X86.h"

namespace reborn::scene
{

namespace x86 = core::x86;

namespace
{
constexpr uint16_t kFlagSun = 0x2;       // the camera's flag: the sun's window (5:00..21:00), no light points
constexpr uint16_t kFlagDusk = 0x40;     // slot 5
constexpr uint16_t kFlagTwilight = 0x80; // slot 6
// The last two slots are the drawing's random generator's seed, as it stands.
constexpr int32_t kSeedSlot = static_cast<int32_t>((data::kDrawSeedAddress - data::kSceneSlotsAddress) / 2);
static_assert(kSeedSlot + 2 == static_cast<int32_t>(data::kSceneSlots));

int16_t low16(int32_t value)
{
    return static_cast<int16_t>(value);
}
} // namespace

// ---- the scene's slots ----

void SceneSlots::set(const data::PictureTables& tables, uint16_t flags, uint32_t clock, uint16_t fraction)
{
    slots_ = tables.sceneSlots;
    slots_[0] = (flags & kFlagSun) != 0 ? int16_t{0} : int16_t{7};

    const int16_t steps = static_cast<int16_t>(clock);

    // A turn of so much a step at the moment: the whole steps' product, then the fraction's part (none at 0).
    const auto turning = [&](int32_t perStep)
    {
        const int32_t whole = x86::mul(int32_t{steps}, perStep);

        return low16(x86::add(whole, static_cast<int32_t>((int64_t{fraction} * perStep) >> 16)));
    };

    slots_[1] = turning(-0xCC);
    slots_[2] = turning(-0x155);

    // A swing up and back over `period` steps, in 1/65536 of a step (the original's at a fraction of 0).
    const auto swing = [&](uint32_t period, int32_t shift)
    {
        int64_t phase = (int64_t{clock % period} << 16) + fraction;
        const int64_t half = int64_t{period / 2} << 16;

        if (phase > half)
        {
            phase = (int64_t{period} << 16) - phase;
        }

        return static_cast<int32_t>((phase << shift) / half);
    };

    slots_[3] = low16(swing(0x60, 12) - 0x800);
    slots_[4] = low16(swing(0x30, 11));
    slots_[7] = (clock & 0x10) == 0 ? int16_t{0x1F} : int16_t{8};
    slots_[5] = (flags & kFlagDusk) != 0 ? int16_t{0x1E} : int16_t{0};
    slots_[6] = (flags & kFlagTwilight) != 0 ? int16_t{0x1F} : int16_t{0};
}

std::optional<int16_t> SceneSlots::word(int32_t index, uint32_t seed) const
{
    if (index < 0 || static_cast<size_t>(index) >= slots_.size())
    {
        return std::nullopt;
    }

    if (index == kSeedSlot)
    {
        return static_cast<int16_t>(seed);
    }

    if (index == kSeedSlot + 1)
    {
        return static_cast<int16_t>(seed >> 16);
    }

    return slots_[static_cast<size_t>(index)];
}

// ---- a model's colour words ----

std::optional<int16_t> ColourWords::word(int32_t index) const
{
    const size_t at = 2 * static_cast<size_t>(index);

    if (index < 0 || at + 2 > bytes.size())
    {
        return std::nullopt;
    }

    return static_cast<int16_t>(bytes[at] | bytes[at + 1] << 8);
}

void ColourWords::moveOn(int32_t words)
{
    const size_t on = 2 * static_cast<size_t>(words);

    bytes = words >= 0 && on <= bytes.size() ? bytes.subspan(on) : std::span<const uint8_t>();
}

int32_t readSlot(bool scene, int32_t index, const ColourWords& colours, const SceneSlots& slots, uint32_t seed,
                 SlotReads& reads)
{
    if (scene)
    {
        const std::optional<int16_t> word = slots.word(index, seed);

        if (!word)
        {
            ++reads.pastScene;
            return 0;
        }

        return *word;
    }

    const std::optional<int16_t> word = colours.word(index);

    if (!word)
    {
        ++reads.pastColours;
        return 0;
    }

    return *word;
}

uint16_t resolveColour(uint16_t colour, const ColourWords& colours, const SceneSlots& slots, uint32_t seed,
                       SlotReads& reads)
{
    if ((colour & data::kModelColourIndexed) == 0)
    {
        return colour;
    }

    return static_cast<uint16_t>(
        readSlot((colour & data::kModelColourScene) != 0, colour & 0x3FFF, colours, slots, seed, reads));
}

// ---- a colour's shade ----

ColourShade flatShade(const data::PictureTables& tables, uint16_t colour)
{
    ColourShade shade;

    shade.ramp = tables.colourRamps[colour & 0x1F];
    shade.brightness = static_cast<int16_t>((colour & 0xF00) >> 4);
    shade.own = (colour & 0x10) != 0 || shade.brightness == 0;

    return shade;
}

ColourShade litShade(const data::PictureTables& tables, uint16_t colour)
{
    ColourShade shade;

    shade.ramp = static_cast<uint8_t>(colour & 0x1F);
    shade.brightness = static_cast<int16_t>((colour & 0xF00) >> 4);

    if (shade.brightness == 0)
    {
        shade.brightness = tables.defaultBrightness[colour & 0xF];
        shade.ramp = tables.defaultRamps[colour & 0xF];
    }

    return shade;
}

// ---- the drawing's random numbers ----

int32_t drawRandom(uint32_t& seed, int32_t range)
{
    seed = seed * 0x15A4E35u + 1;

    const uint32_t bits = (seed & 0x7FFF0000u) >> 16;

    return x86::sar(static_cast<int32_t>(bits * static_cast<uint32_t>(range)), 15);
}

} // namespace reborn::scene
