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

bool noseOnOverlay(const ModernCamera& camera, const OverlayMapping& mapping, const core::fixed::Vector3s& nose,
                   float& x, float& y)
{
    const Vec3 direction{static_cast<float>(nose.x), static_cast<float>(nose.y), static_cast<float>(nose.z)};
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

} // namespace reborn::render::modern
