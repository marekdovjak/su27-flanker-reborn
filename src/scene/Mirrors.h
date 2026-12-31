// The original's rear-view mirrors (.claude/docs/scene.md "The mirrors"): with the flight's option, three items of the
// cockpit, each a camera of its own at the player's drawn pose and the eye of its file, looking back, whose picture
// of the world is copied through the file's spans onto the cockpit. Here: a mirror's eye and corners from its file,
// and each picture's cameras of the mirrors that draw, whose drawing moves the AI aircraft's parts in their view on.
#pragma once

#include "core/Pose.h"
#include "data/MirrorFile.h"
#include "scene/InstrumentInputs.h"
#include "scene/Views.h"

#include <array>

namespace reborn::sim
{
class World;
} // namespace reborn::sim

namespace reborn::scene
{

// A mirror's corners' distance (Mirror_load's).
inline constexpr int16_t kMirrorCornerDistance = 0x43A8;

// What a picture draws a mirror from: its camera (the pose of the player's drawn pose and the eye, its axes 0 and 2
// swapped as Camera_setPose is given them: the picture mirrored; the view rectangle
// its own picture, 0, 0, width, height; its corners), the light, the sun and the flags its choice synced, whether it
// shows the player's own aircraft, and whether the ground polygons' first style is drawn in the colour 0xFF (the
// original's, near one place low over the ground). `id` is the player's (whose model a mirror keeps in the pose of its
// first drawing). `drawn`: the original's choice shows it (classic draws it, the AI aircraft in its view have their
// parts moved on); `made`: its camera is made, for every mirror in the cockpit view (the modern renderer shows those
// its window shows, in a window wider than 4:3 those in the cockpit's sides too).
struct MirrorCamera
{
    bool drawn = false;
    bool made = false;
    ViewCamera camera{};
    uint16_t cameraFlags = 0;
    core::fixed::Vector3s sunDirection{};
    int16_t sunLight = 0;
    int16_t ambient = 0;
    bool showsPlayer = false;
    bool firstStyleCleared = false;
    uint16_t playerId = 0;
    int32_t stride = 0; // a row of its own picture: the width rounded up to 4
    const data::MirrorFile* file = nullptr;
};

using MirrorCameras = std::array<MirrorCamera, kCockpitMirrors>;

// The eye in the aircraft's axes (Mirror_load): looking back (axis 0 -x, axis 1 -y, axis 2 +z), turned by the file's
// pitch, then its heading; at the file's offset.
core::fixed::Pose mirrorEye(const data::MirrorFile& file, const core::fixed::TrigTables& trig);
// The corners at kMirrorCornerDistance (Mirror_load): the longer side's half the file's, the shorter in proportion,
// scaled by the screen's aspect (`aspect[0] / aspect[1]` of the height); the 32-bit integer divisions of the original.
ViewCorners mirrorCorners(const data::MirrorFile& file, const std::array<int16_t, 2>& aspect);

// The mirrors this picture draws (the cockpit view F1 with the cockpit shown, a mirror chosen): each one's camera
// (Mirror_draw: its pose of the player's drawn pose and its eye), and its drawing's part of the world: the AI aircraft
// it draws have their parts moved on (moveDrawnSwitches). Every other mirror's `drawn` false; in the cockpit view
// every mirror's camera is made all the same (`made`), with no part moved.
void drawMirrors(const Views& views, const InstrumentState& instruments, sim::World& world, MirrorCameras& cameras);

} // namespace reborn::scene
