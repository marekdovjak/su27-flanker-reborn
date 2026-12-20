#include "render/modern/OverlayLayout.h"

namespace reborn::render::modern
{

OverlayMapping overlayMapping(int32_t width, int32_t height)
{
    OverlayMapping m;
    m.width = width;
    m.height = height;
    m.scale = height > 0 ? static_cast<float>(height) / kOverlayHeight : 1.0f;
    m.left = (static_cast<float>(width) - kOverlayWidth * m.scale) * 0.5f;
    return m;
}

bool noseOnOverlay(const ModernCamera& camera, const OverlayMapping& mapping, const Vec3& nose, float& x, float& y)
{
    const Vec3 direction = nose;
    float px = 0.0f;
    float py = 0.0f;
    if (!(mapping.scale > 0.0f) || !camera.project(camera.toCamera(direction), px, py))
    {
        return false;
    }
    // The drawn horizon's convention (SkyBackdrop: a band's boundary half of the original's pixel above its line), so
    // the pitch line at 0 is centred on the horizon as drawn.
    x = (px - mapping.left) / mapping.scale;
    y = py / mapping.scale - 0.5f;
    return true;
}

HudShift hudShift(const scene::HudRecord& hud, float noseX, float noseY)
{
    if (!hud.drawn)
    {
        return {};
    }
    return HudShift{noseX - (static_cast<float>(hud.centreX) + 0.5f), noseY - (static_cast<float>(hud.centreY) + 0.5f)};
}

namespace
{

constexpr double kTurn = 16384.0; // the simulation's angles: 0x4000 a turn
constexpr double kPi = 3.14159265358979323846;

double units(double radians)
{
    return radians * (kTurn / (2.0 * kPi));
}

// An angle's difference brought into half a turn either way.
double shortest(double difference)
{
    while (difference >= kTurn / 2.0)
    {
        difference -= kTurn;
    }
    while (difference < -kTurn / 2.0)
    {
        difference += kTurn;
    }
    return difference;
}

} // namespace

HudAngles hudAngles(const scene::smooth::Axes3d& axes)
{
    namespace sm = scene::smooth;
    const sm::Vec3d& nose = axes[0];
    HudAngles a;
    a.heading = units(sm::arcTangent2(-nose.z, nose.x));
    a.bank = units(sm::arcTangent2(-axes[2].y, axes[1].y));
    a.pitch = units(sm::arcTangent2(nose.y, sm::squareRoot(nose.x * nose.x + nose.z * nose.z)));
    return a;
}

scene::HudAttitude attitudeAt(const scene::HudAttitude& step, const scene::smooth::Axes3d& stepAxes,
                              const scene::smooth::Axes3d& momentAxes)
{
    const HudAngles from = hudAngles(stepAxes);
    const HudAngles to = hudAngles(momentAxes);
    scene::HudAttitude a = step;
    a.heading += static_cast<float>(shortest(to.heading - from.heading));
    a.pitch += static_cast<float>(shortest(to.pitch - from.pitch));
    a.bank += static_cast<float>(shortest(to.bank - from.bank));
    return a;
}

} // namespace reborn::render::modern
