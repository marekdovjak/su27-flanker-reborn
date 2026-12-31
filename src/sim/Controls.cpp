#include "sim/Controls.h"

#include "core/X86.h"
#include "sim/Engines.h"
#include "sim/Input.h"
#include "sim/PlayerAircraft.h"

namespace reborn::sim
{

using namespace core;
using x86::add;
using x86::mul;
using x86::sar;
using x86::shl;
using x86::sub;

namespace
{
constexpr int32_t kTrimLimit = 0x800;
constexpr int32_t kLowestHeld = 0x640; // the altitude hold holds no lower than this
constexpr int32_t kReleaseStep = 3;    // the pitch trim's way back to 0 a step
constexpr int32_t kReleaseDone = 0x30; // below it the trim is 0 and the autopilot off
constexpr int32_t kBankChange = 0x40;  // the roll trim's change a step at most
constexpr int32_t kPitchChange = 0x30; // the pitch trim's
constexpr int32_t kPitchChangeFactor = 0x659;
constexpr int32_t kHeightError = 20000; // half the height's error held within this
constexpr int32_t kLeastCosine = 0x15E3;
constexpr int32_t kHighestPitch = 0x555;
constexpr int32_t kLowestPitch = -0x222;
constexpr int32_t kLowestPitchSpeed = 400; // from this speed the lowest pitch is -0x35520 / speed
constexpr int32_t kLowestPitchFactor = -0x35520;
constexpr int32_t kFailedThrottle = 0xDE8;

int32_t divide(int32_t a, int32_t b)
{
    return x86::idiv(x86::Dividend<int32_t>{a}, b).quotient;
}

// An angle's error mirrored beyond a quarter of the 16-bit circle's half.
int32_t fold(int32_t error)
{
    if (error > 0x2000)
    {
        return sub(int32_t{0x4000}, error);
    }

    if (error < -0x2000)
    {
        return sub(int32_t{-0x4000}, error);
    }

    return error;
}

// A trim moved by `change` in 16 bits, held within the trims' limit.
void moveTrim(int16_t& trim, int32_t change)
{
    const int16_t moved = static_cast<int16_t>(add(change, int32_t{trim}));

    if (moved < -kTrimLimit)
    {
        trim = static_cast<int16_t>(-kTrimLimit);
        return;
    }

    trim = moved >= kTrimLimit ? static_cast<int16_t>(kTrimLimit) : moved;
}

int32_t clampChange(int32_t change, int32_t limit)
{
    if (change < -limit)
    {
        return -limit;
    }

    return change >= limit ? limit : change;
}

// The value held within low..high as the original compares: below low it is low, else at most high.
int16_t holdWithin(int32_t value, int32_t low, int32_t high)
{
    if (value < low)
    {
        return static_cast<int16_t>(low);
    }

    return static_cast<int16_t>(value >= high ? high : value);
}
} // namespace

void Autopilot::reset()
{
    active = 0;
    bankGain = 3;
    pitchGain = 6;
    modes = kEngage | kRelease | kHoldAltitude;
}

void Autopilot::run(const PlayerAircraft& player, const fixed::TrigTables& trig, bool whole)
{
    const uint16_t running = modes & active;

    if (active == 0)
    {
        return;
    }

    if ((running & kEngage) != 0)
    {
        engage(player);
    }

    if ((running & kRelease) != 0)
    {
        release();
    }

    if ((running & kHoldAltitude) != 0)
    {
        holdAltitude(player, trig, whole);
    }

    if ((running & kHoldBank) != 0)
    {
        holdBank(player);
    }

    if ((running & kHoldPitch) != 0)
    {
        holdPitch(player);
    }
}

void Controls::update(PlayerAircraft& player, PlayerInput& input, const fixed::TrigTables& trig, bool whole)
{
    Autopilot& autopilot = player.autopilot;

    autopilot.run(player, trig, whole);

    const int32_t limit = (player.failures & kFailEngines) != 0 ? kFailedThrottle : 0x1000;
    const int32_t wanted = add(int32_t{autopilot.trimThrottle}, int32_t{input.throttle});

    throttle = wanted < 0 ? int16_t{0} : static_cast<int16_t>(limit < wanted ? limit : wanted);
    roll = holdWithin(add(int32_t{autopilot.trimRoll}, int32_t{input.roll}), -0x1000, 0x1000);
    rudder = holdWithin(add(int32_t{autopilot.trimRudder}, int32_t{input.rudder}), -0x11F8, 0x11F8);
    pitch = holdWithin(add(int32_t{autopilot.trimPitch}, int32_t{input.pitch}), -0x1000, 0x800);

    if (input.pitch >= 0x800)
    {
        input.pitch = 0x800;
    }
}

void Autopilot::engage(const PlayerAircraft& player)
{
    if ((player.lamps & kLampAltitudeHold) != 0)
    {
        const int32_t altitude = player.pose.position.y;

        active = kHoldAltitude;
        targetAltitude = altitude <= kLowestHeld ? kLowestHeld : altitude;
        trimRoll = 0;
        trimRudder = 0;

        return;
    }

    if ((player.lamps & kLampAuto) != 0)
    {
        active = kHoldBank | kHoldPitch;
    }
}

void Autopilot::release()
{
    const int16_t trim = trimPitch;

    trimRoll = 0;
    trimRudder = 0;

    // Its size in 16 bits: -0x8000 stays negative, so the autopilot goes off at once.
    const int16_t size = static_cast<int16_t>(trim < 0 ? x86::neg(int32_t{trim}) : int32_t{trim});

    if (size < kReleaseDone)
    {
        trimPitch = 0;
        active = 0;

        return;
    }

    trimPitch = static_cast<int16_t>(sub(int32_t{trim}, trim > 0 ? kReleaseStep : -kReleaseStep));
}

void Autopilot::holdBank(const PlayerAircraft& player)
{
    const int32_t error = fold(sub(player.bank, int32_t{targetBank}));
    const int32_t change = add(mul(int32_t{bankGain}, error), mul(int32_t{player.rates.x}, 8));

    moveTrim(trimRoll, clampChange(change, kBankChange));
}

void Autopilot::holdPitch(const PlayerAircraft& player)
{
    const int32_t error = fold(sub(player.pitch, int32_t{targetPitch}));
    const int32_t rate = add(player.alphaRate, divide(mul(int32_t{player.rates.z}, 9), 6));
    int32_t change =
        static_cast<int32_t>(static_cast<uint32_t>(add(shl(rate, 5), mul(int32_t{pitchGain}, error))) & ~uint32_t{7});

    change = sar(mul(change, kPitchChangeFactor), 14);
    moveTrim(trimPitch, clampChange(change, kPitchChange));
}

void Autopilot::holdAltitude(const PlayerAircraft& player, const fixed::TrigTables& trig, bool whole)
{
    const int32_t error = sub(player.pose.position.y, targetAltitude);
    int32_t half = 0;

    if (static_cast<int32_t>(static_cast<uint32_t>(error) & ~uint32_t{1}) < -2 * kHeightError)
    {
        half = -kHeightError;
    }
    else
    {
        half = sar(error, 1);

        if (half >= kHeightError)
        {
            half = kHeightError;
        }
    }

    const int32_t nearness = sub(kHeightError, half < 0 ? x86::neg(half) : half);

    // The climb's product with bits 12 and 13 cleared before the shift (the original's slip), or whole.
    const uint32_t kept = whole ? 0xFFFFFFFFu : 0xFFFFCFFFu;
    const int32_t climb =
        sar(static_cast<int32_t>(
                static_cast<uint32_t>(mul(sar(player.speedFine, 10), int32_t{player.fmPose.axes.axis[0].y})) & kept),
            12);

    half = add(half, divide(mul(divide(mul(climb, nearness), kHeightError), nearness), kHeightError));

    int32_t cosBank = static_cast<int16_t>(fixed::cosine(trig, player.bank));

    if (cosBank < kLeastCosine)
    {
        cosBank = kLeastCosine;
    }

    const int32_t target = sub(add(sar(sub(int32_t{0x4000}, cosBank), 4), int32_t{player.alpha}), half);
    const int32_t lowest = player.speed >= kLowestPitchSpeed ? divide(kLowestPitchFactor, player.speed) : kLowestPitch;

    if (lowest > target)
    {
        targetPitch = static_cast<int16_t>(lowest);
    }
    else
    {
        targetPitch = static_cast<int16_t>(target >= kHighestPitch ? kHighestPitch : target);
    }

    holdPitch(player);
}

} // namespace reborn::sim
