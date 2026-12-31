#include "render/modern/Stars.h"

#include "core/X86.h"
#include "data/TimeOfDay.h"
#include "render/modern/SkyBackdrop.h"
#include "scene/FrameSnapshot.h"

namespace reborn::render::modern
{

namespace
{
constexpr uint32_t kSeed = 0x5EED27u;
constexpr float kFaintest = 0.1f;

// Marsaglia's 32-bit xorshift; 0 < value <= 1.
float next(uint32_t& state)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;

    return (static_cast<float>(state >> 8) + 1.0f) / 16777216.0f;
}
} // namespace

void makeStars(std::span<Star> out)
{
    uint32_t state = kSeed;

    for (Star& star : out)
    {
        // A point of the unit ball's upper half, put on the sphere: even over the directions.
        Vec3 at;
        float square = 0.0f;

        do
        {
            at = {next(state) * 2.0f - 1.0f, next(state), next(state) * 2.0f - 1.0f};
            square = dot(at, at);
        } while (square > 1.0f || square < 0.01f);

        const float length = squareRoot(square);

        star.direction = {at.x / length, at.y / length, at.z / length};

        // As many stars again and more with each step down in brightness: the power 3/8 of an even number, its root.
        const float even = next(state);
        const float fourth = squareRoot(squareRoot(even));
        const float bright = kFaintest / (fourth * squareRoot(fourth));

        star.brightness = bright > 1.0f ? 1.0f : bright;

        // Three in five white, the others to one side or the other.
        const float tint = next(state);

        star.warmth = tint < 0.6f ? 0.0f : (tint - 0.8f) * 5.0f;
    }
}

float starStrength(const scene::FrameSnapshot& snapshot, const ModernCamera& camera, const data::PictureTables& tables)
{
    if (snapshot.cloudLayer && camera.position.y < core::x86::add(snapshot.cloudHeight, kSunAboveClouds))
    {
        return 0.0f;
    }

    if (tables.skyBandCount() == 0)
    {
        return 0.0f;
    }

    // The day's colour itself, not the frame's palette: a blackout by day darkens that too, and brings out no stars.
    const size_t colour = tables.skyBands[0].colour;

    if (colour < data::kDayColoursFirst || colour >= data::kDayColoursFirst + data::kDayColours)
    {
        return 0.0f;
    }

    const uint8_t* const rgb = &snapshot.timeOfDay.dayColours[3 * (colour - data::kDayColoursFirst)];
    uint8_t strongest = rgb[0] > rgb[1] ? rgb[0] : rgb[1];

    strongest = rgb[2] > strongest ? rgb[2] : strongest;

    float share = (kStarsFrom - static_cast<float>(strongest)) / (kStarsFrom - kStarsWhole);

    share = share < 0.0f ? 0.0f : (share > 1.0f ? 1.0f : share);

    const int32_t fade = snapshot.fade < 0 ? -int32_t{snapshot.fade} : int32_t{snapshot.fade};
    const float left = 1.0f - static_cast<float>(fade) / 16384.0f;

    return left > 0.0f ? share * left : 0.0f;
}

} // namespace reborn::render::modern
