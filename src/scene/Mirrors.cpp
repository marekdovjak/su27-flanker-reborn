#include "scene/Mirrors.h"

#include "core/X86.h"
#include "sim/World.h"

namespace reborn::scene
{

namespace x86 = core::x86;
namespace fixed = core::fixed;

namespace
{
// Where the ground polygons' first style is drawn in the colour 0xFF while a mirror draws: below this height, within
// this distance of the place along each axis (Mirror_draw's).
constexpr int32_t kClearedLowest = 0x8C0;
constexpr int32_t kClearedX = 0x173180;
constexpr int32_t kClearedZ = 0x13F880;
constexpr int32_t kClearedReach = 96000;

// |v| as the original takes it: the sign's mask, XOR, less the mask (the wrapped sum's).
int32_t magnitude(int32_t v)
{
    const int32_t sign = x86::sar(v, 31);

    return x86::sub(v ^ sign, sign);
}
} // namespace

fixed::Pose mirrorEye(const data::MirrorFile& file, const fixed::TrigTables& trig)
{
    const data::MirrorHead& head = file.head;
    fixed::Pose eye{};

    eye.axes.axis[0] = {-0x4000, 0, 0};
    eye.axes.axis[1] = {0, -0x4000, 0};
    eye.axes.axis[2] = {0, 0, 0x4000};
    eye.position = {head.eyeX, head.eyeY, head.eyeZ};
    fixed::turnPitch(trig, eye.axes, head.pitch);
    fixed::turnHeading(trig, eye.axes, head.heading);

    return eye;
}

ViewCorners mirrorCorners(const data::MirrorFile& file, const std::array<int16_t, 2>& aspect)
{
    const data::MirrorHead& head = file.head;
    const int32_t width = head.width;
    const int32_t height = head.height;
    const auto divide = [](int32_t a, int32_t b) { return x86::idiv(int64_t{a}, b).quotient; };
    int16_t halfWidth = 0;
    int16_t halfHeight = 0;

    if (height < width)
    {
        halfWidth = head.halfSize;
        halfHeight = static_cast<int16_t>(
            divide(x86::mul(divide(x86::mul(height, int32_t{halfWidth}), width), int32_t{aspect[0]}), aspect[1]));
    }
    else
    {
        halfHeight = head.halfSize;
        halfWidth = static_cast<int16_t>(
            divide(x86::mul(divide(x86::mul(width, int32_t{halfHeight}), height), int32_t{aspect[1]}), aspect[0]));
    }

    ViewCorners corners;

    corners.left = static_cast<int16_t>(-halfWidth);
    corners.top = static_cast<int16_t>(-halfHeight);
    corners.right = halfWidth;
    corners.bottom = halfHeight;
    corners.distance = kMirrorCornerDistance;

    return corners;
}

void drawMirrors(const Views& views, const InstrumentState& instruments, sim::World& world, MirrorCameras& cameras)
{
    const bool cockpit = views.drawn && views.current == ViewKind::Cockpit &&
                         (world.player.cockpit & sim::kCockpitEjected) == 0 && world.mirrors;
    const fixed::Pose& drawn = world.player.drawn;
    const bool cleared = drawn.position.y < kClearedLowest &&
                         magnitude(x86::add(drawn.position.x, kClearedX)) < kClearedReach &&
                         magnitude(x86::add(drawn.position.z, kClearedZ)) < kClearedReach;

    for (size_t i = 0; i < cameras.size(); ++i)
    {
        MirrorCamera& out = cameras[i];
        const MirrorChoice& choice = instruments.mirrors[i];
        const std::optional<data::MirrorFile>& file = world.game.mirrors[i];

        out.made = cockpit && file.has_value();
        out.drawn = out.made && choice.shown;

        if (!out.made)
        {
            out.drawn = false;
            continue;
        }

        out.file = &*file;
        out.camera = ViewCamera{};

        // Camera_setPose takes the composed pose's axes the other way round: its axis 0 (ahead of the aircraft, here
        // behind it) the camera's axis 2, its axis 2 the camera's axis 0 (so the picture is mirrored).
        const fixed::Pose eye = mirrorEye(*file, world.game.trigTables());
        const fixed::Pose composed = fixed::compose(drawn, eye);

        out.camera.pose.position = composed.position;
        out.camera.pose.axes.axis[0] = composed.axes.axis[2];
        out.camera.pose.axes.axis[1] = composed.axes.axis[1];
        out.camera.pose.axes.axis[2] = composed.axes.axis[0];

        // The same in the player's axes, for a renderer that moves it with the player between the steps.
        out.camera.subject.id = world.player.id;
        out.camera.subject.turnsWithIt = true;
        out.camera.subject.offset = eye.position;
        out.camera.subject.look.axis[0] = eye.axes.axis[2];
        out.camera.subject.look.axis[1] = eye.axes.axis[1];
        out.camera.subject.look.axis[2] = eye.axes.axis[0];
        out.camera.rect.set(0, 0, file->head.width, file->head.height);
        out.camera.corners = mirrorCorners(*file, world.game.views.screenAspect);
        out.cameraFlags = choice.cameraFlags;
        out.sunDirection = choice.sunDirection;
        out.sunLight = choice.sunLight;
        out.ambient = choice.ambient;
        out.showsPlayer = file->head.showsPlayer != 0;
        out.firstStyleCleared = cleared;
        out.playerId = world.player.id;
        out.stride = file->stride();

        // Its scene: the player's own aircraft is no AI aircraft, so none is hidden from its drawing's switches.
        if (out.drawn)
        {
            moveDrawnSwitches(world, out.camera.pose, out.camera.corners, 0);
        }
    }
}

} // namespace reborn::scene
