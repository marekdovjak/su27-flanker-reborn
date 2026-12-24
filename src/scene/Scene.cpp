#include "scene/Scene.h"

#include "scene/RadarScreen.h"

#include "sim/World.h"

namespace reborn::scene
{

namespace
{
constexpr int32_t kStrongHitFade = -0x200;
} // namespace

data::PictureError CockpitPictures::add(const data::GamePalette& palette, std::span<uint8_t> bytes, bool adiTape)
{
    if (count_ == kMax)
    {
        return data::PictureError::NoHead;
    }
    data::Picture& picture = pictures_[count_];
    const data::PictureError error = picture.open(bytes);
    if (error != data::PictureError::None)
    {
        return error;
    }
    picture.remap(palette, data::PictureLight{});
    bytes_[count_] = bytes.first(picture.size());
    adiTape_[count_] = adiTape;
    ++count_;
    if (light_ != 0)
    {
        const data::PictureLight light{light_, static_cast<uint8_t>(adiTape ? 1 : data::GamePalette::kKeptColours)};
        picture.remap(palette, light);
    }
    return data::PictureError::None;
}

bool CockpitPictures::update(const data::GamePalette& palette, int32_t light)
{
    if (light == 0 || light == light_)
    {
        return false;
    }
    light_ = light;
    for (size_t i = 0; i < count_; ++i)
    {
        const data::PictureLight pictureLight{light,
                                              static_cast<uint8_t>(adiTape_[i] ? 1 : data::GamePalette::kKeptColours)};
        pictures_[i].remap(palette, pictureLight);
    }
    return true;
}

void Scene::attach(sim::World& world, FrameSnapshot* snapshot)
{
    snapshot_ = snapshot;
    world.viewKeys = &views;
    loadClock_ = world.clock;
    if (snapshot != nullptr)
    {
        snapshot->stepClock = world.clock;
        snapshot->playerShownClock = world.clock;
    }
    palette.start(world.game.palette);
    palette.fixedColours = world.game.map.fixedColours;
    views.pictureEnds = this;
    // The load's refresh of the time of day (the flight's first picture places the sun first).
    palette.update(world.timeOfDay.state, true, 0, glare);
    cockpitPictures.update(world.game.palette, world.timeOfDay.state.cockpitLight);
}

void Scene::firstPicture(sim::World& world)
{
    views.frame(world);
}

void Scene::picture(sim::World& world)
{
    if (world.player.shake.strongHit)
    {
        // A strong hit in the cockpit: the palette far toward the red at once, from where it fades back.
        if (views.current == ViewKind::Cockpit)
        {
            palette.fadeLevel = kStrongHitFade;
        }
        world.player.shake.strongHit = false;
    }
    views.frame(world);
    if (views.worldDrawn)
    {
        // The sun's drawing sets the glare whenever the scene is drawn.
        glare = sunGlare(views.camera.pose.axes, views.camera.pose.position.y, world.timeOfDay.state, world.cloudLayer,
                         world.atmosphere.cloudHeight);
    }
    if (snapshot_ != nullptr)
    {
        takeSnapshot(world, views, glare, nextStep(world), pictures, *snapshot_);
    }
    // The cockpit's items chosen at every picture, drawn or not: what the radar screen leaves the steps.
    chooseCockpitItems(views, cockpitShown, world);
    if (overlay != nullptr && overlayData != nullptr)
    {
        buildOverlay(*overlay, overlayStart, *overlayData, cockpitPictures, views, cockpitShown, world);
        takeScreenCamera();
    }
    // The mirrors drawn after the radar screen's choice, each moving the AI aircraft in its view on.
    drawMirrors(views, cockpitShown.instruments, world, snapshot_ != nullptr ? snapshot_->mirrors : mirrors_);
    world.radarScreenShown = radarScreenShown(views, cockpitShown, world);
    if (world.radarScreenShown)
    {
        // The screen's drawing clamps the keys' zoom, as the original clamps its own (scene.md "The radar screen").
        clampRadarZoom(world);
    }
    ++pictures;
}

void Scene::takeScreenCamera()
{
    if (snapshot_ == nullptr)
    {
        return;
    }
    // The radar screen's camera, which this picture's drawing of the screen placed: the renderers draw its world at
    // the list's marker.
    const RadarScreenCamera& screen = cockpitShown.instruments.screen.camera;
    snapshot_->screenDrawn = screen.drawn;
    snapshot_->screenScope = screen.scope;
    snapshot_->screenCamera.pose = screen.pose;
    snapshot_->screenCamera.rect.set(screen.left, screen.top, kRadarScreenCameraWidth, kRadarScreenCameraHeight);
    snapshot_->screenCamera.corners = {screen.cornerLeft, screen.cornerTop, screen.cornerRight, screen.cornerBottom,
                                       screen.cornerDistance};
    snapshot_->screenCentre = screen.centre;
    snapshot_->screenDistanceShift = screen.distanceShift;
}

uint32_t Scene::nextStep(const sim::World& world) const
{
    return static_cast<uint32_t>(world.clock - loadClock_ - 1u);
}

void Scene::pictureEnd(sim::World& world, bool coloursChanged)
{
    palette.update(world.timeOfDay.state, coloursChanged, views.gLoad, glare);
    cockpitPictures.update(world.game.palette, world.timeOfDay.state.cockpitLight);
    if (snapshot_ != nullptr)
    {
        snapshot_->timeOfDayAfter = world.timeOfDay.state;
        snapshot_->fadeLevel = palette.fadeLevel;
        snapshot_->fade = palette.fade;
        snapshot_->palette = palette.framePalette();
    }
}

} // namespace reborn::scene
