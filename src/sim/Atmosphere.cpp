#include "sim/Atmosphere.h"

#include "core/X86.h"

namespace reborn::sim
{

using namespace core;

namespace
{
constexpr int32_t kTropopause = 11000;    // metres: the speed of sound falls up to it
constexpr int32_t kSoundFall = 0x2A8;     // below it: the factor (1 - h / 65536) times this
constexpr int32_t kSoundAbove = 0x235;    // above it
constexpr int32_t kDensityHeight = 25000; // the density (25000 - h) / (25000 + h)
constexpr int32_t kHighBandTop = 0x42680; // the turbulence's three bands (world units)
constexpr int32_t kHighBandBottom = 0x40D80;
constexpr int32_t kMidBandTop = 0x14500;
constexpr int32_t kMidBandBottom = 0x11300;
constexpr int32_t kLowBandTop = 0x640;
constexpr int32_t kLowBandBottom = 0x140;
constexpr int32_t kWindHighAbove = 0x8500; // the high wind above it, blended down to the low one
constexpr int32_t kWindLowAbove = 0x800;   // the low wind above it
constexpr int32_t kWindLowFull = 0x200;    // less below it

// a / b as the CPU divides (0 where it would fault: the original ends there).
int32_t divide(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

int16_t blend(int16_t low, int16_t high, int32_t by)
{
    const int32_t difference = static_cast<int16_t>(x86::sub(high, low));

    return static_cast<int16_t>(x86::add(low, static_cast<int16_t>(x86::sar(x86::mul(difference, by), 14))));
}
} // namespace

AirData airAt(const data::WeatherRecord& atmosphere, int32_t altitude, int32_t speed)
{
    int32_t factor = kSoundAbove;

    if (altitude < kTropopause)
    {
        factor = x86::sar(x86::mul(x86::sub(int32_t{0x1000}, x86::sar(altitude, 4)), kSoundFall), 12);
    }

    const int32_t sound = x86::sar(x86::mul(int32_t{atmosphere.soundSpeed}, factor), 14);
    AirData air;

    air.mach = static_cast<int16_t>(divide(x86::shl(speed, 12), sound));

    const int32_t ratio = divide(x86::shl(x86::sub(kDensityHeight, altitude), 12), x86::add(altitude, kDensityHeight));

    air.density = x86::sar(x86::mul(int32_t{atmosphere.density}, ratio), 14);

    return air;
}

Wind windAt(const data::WeatherRecord& atmosphere, int32_t height)
{
    Wind result;

    if (height > kHighBandTop)
    {
        result.turbulence = 0;
    }
    else if (height > kHighBandBottom)
    {
        result.turbulence = atmosphere.turbulenceHigh;
    }
    else if (height > kMidBandTop)
    {
        result.turbulence = 0;
    }
    else if (height > kMidBandBottom)
    {
        result.turbulence = atmosphere.turbulenceMid;
    }
    else if (height > kLowBandTop || height <= kLowBandBottom)
    {
        result.turbulence = 0;
    }
    else
    {
        result.turbulence = atmosphere.turbulenceLow;
    }

    if (height > kWindHighAbove)
    {
        result.wind = {atmosphere.windHighX, atmosphere.windHighY, atmosphere.windHighZ};
    }
    else if (height > kWindLowAbove)
    {
        const int32_t by = static_cast<int16_t>(x86::sar(height, 1));

        result.wind = {blend(atmosphere.windLowX, atmosphere.windHighX, by),
                       blend(atmosphere.windLowY, atmosphere.windHighY, by),
                       blend(atmosphere.windLowZ, atmosphere.windHighZ, by)};
    }
    else if (height > kWindLowFull)
    {
        result.wind = {atmosphere.windLowX, atmosphere.windLowY, atmosphere.windLowZ};
    }
    else
    {
        const int32_t scale = static_cast<int16_t>(x86::shl(height, 3));

        result.wind = {static_cast<int16_t>(x86::sar(x86::mul(int32_t{atmosphere.windLowX}, scale), 14)),
                       static_cast<int16_t>(x86::sar(x86::mul(int32_t{atmosphere.windLowY}, scale), 14)),
                       static_cast<int16_t>(x86::sar(x86::mul(int32_t{atmosphere.windLowZ}, scale), 14))};
    }

    return result;
}

} // namespace reborn::sim
