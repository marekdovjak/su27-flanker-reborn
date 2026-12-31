#include "scene/MenuScene.h"

#include "scene/FrameSnapshot.h"

namespace reborn::scene
{

namespace
{
constexpr size_t kClockAt = 8;     // the file's u32: the time of day in 1/16 s
constexpr size_t kBareKindAt = 17; // the head's "bare kind" flag: the display aircraft's own paint

// The view, in degrees and in parts of the original's distance: from ahead and to the left, low.
constexpr double kHeading = -72.0;
constexpr double kPitch = -12.0;
constexpr double kDistance = 0.59;
constexpr double kFarthest = 1.6;
// The aircraft seen so, in parts of the picture's height at kDistance: its width with some air, and how far its middle
// lies left of the view's axis.
constexpr float kWide = 0.98f;
constexpr float kLeftOfAxis = 0.095f;

// The game's nights are darker than an aircraft can be seen in: this one has a moon and the airfield's lamps, the light
// on the objects never below these, the sky's and the ground's colours lightened together until their mean is this
// (0..255). From dusk to dawn alone: the day is above all of them.
constexpr int16_t kNightAmbient = 5600;
constexpr int16_t kNightLight = 9800;
constexpr int32_t kNightMean = 24;
constexpr size_t kDayFirst = 170; // the frame's colours that darken with the time of day
constexpr size_t kDayLast = 223;
} // namespace

bool setMenuScene(std::span<uint8_t> mission, int64_t msOfDay)
{
    if (mission.size() <= kBareKindAt)
    {
        return false;
    }

    const uint32_t clock = static_cast<uint32_t>(msOfDay * 16 / 1000);

    for (size_t i = 0; i < 4; ++i)
    {
        mission[kClockAt + i] = static_cast<uint8_t>(clock >> (8 * i));
    }

    mission[kBareKindAt] = 0;

    return true;
}

MenuSceneShot menuSceneShot(float width, float height, float left, float right)
{
    const float needs = kWide * height;
    const float has = right - left;
    double farther = has > 0.0f && has < needs ? static_cast<double>(needs / has) : 1.0;

    farther = farther * kDistance > kFarthest ? kFarthest / kDistance : farther;

    MenuSceneShot shot;

    shot.look.heading = kHeading / 360.0 * kAngleTurn;
    shot.look.pitch = kPitch / 360.0 * kAngleTurn;
    shot.look.zoom = kDistance * farther;
    shot.axis = (left + right - width) / 2.0f + kLeftOfAxis * height / static_cast<float>(farther);

    return shot;
}

void lightenMenuNight(FrameSnapshot& snapshot)
{
    sim::TimeOfDayState& day = snapshot.timeOfDay;

    day.ambient = day.ambient < kNightAmbient ? kNightAmbient : day.ambient;
    day.sunLight = day.sunLight < kNightLight ? kNightLight : day.sunLight;

    int32_t sum = 0;

    for (size_t i = kDayFirst; i < kDayLast; ++i)
    {
        const data::Rgb& colour = snapshot.palette[i];

        sum += colour.r + colour.g + colour.b;
    }

    constexpr int32_t kWanted = kNightMean * 3 * static_cast<int32_t>(kDayLast - kDayFirst);

    if (sum <= 0 || sum >= kWanted)
    {
        return;
    }

    const auto lighter = [sum](uint8_t part)
    {
        const int32_t value = part * kWanted / sum;

        return static_cast<uint8_t>(value > 255 ? 255 : value);
    };

    for (size_t i = kDayFirst; i < kDayLast; ++i)
    {
        data::Rgb& colour = snapshot.palette[i];

        colour = {lighter(colour.r), lighter(colour.g), lighter(colour.b)};
    }
}

} // namespace reborn::scene
