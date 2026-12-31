// The picture's side of a flight (.claude/docs/scene.md): the views, the palette and the cockpit's pictures, told of
// each picture by the frames' loop (sim::PictureListener), and the frame snapshot a renderer draws from.
#pragma once

#include "data/Palette.h"
#include "data/Picture.h"
#include "scene/FrameSnapshot.h"
#include "scene/Overlay.h"
#include "scene/Overlay2D.h"
#include "scene/OverlayData.h"
#include "scene/ScreenPalette.h"
#include "scene/Views.h"
#include "sim/HeadlessFlight.h"

#include <array>
#include <span>

namespace reborn::scene
{

// The cockpit's pictures as the cockpit's light maps them (the original's five cockpit pictures with the 7 kept
// colours, the ADI's tape with the first): each mapped first with no kept colour, then again whenever the time of
// day's cockpit light changes.
class CockpitPictures
{
public:
    static constexpr size_t kMax = 8;

    // A picture's bytes (the caller's copy, kept while the pictures are used): opened and mapped the first time.
    data::PictureError add(const data::GamePalette& palette, std::span<uint8_t> bytes, bool adiTape);
    // Mapped again when the light differs from the last (a light of 0: not yet set, nothing done). True when mapped.
    bool update(const data::GamePalette& palette, int32_t light);

    size_t count() const
    {
        return count_;
    }

    const data::Picture& picture(size_t i) const
    {
        return pictures_[i];
    }

    // A picture's bytes as the drawing takes them (mapped as the picture is).
    std::span<const uint8_t> bytes(size_t i) const
    {
        return bytes_[i];
    }

    int32_t light() const
    {
        return light_;
    }

private:
    std::array<data::Picture, kMax> pictures_{};
    std::array<std::span<uint8_t>, kMax> bytes_{};
    std::array<bool, kMax> adiTape_{};
    size_t count_ = 0;
    int32_t light_ = 0;
};

class Scene final : public sim::PictureListener
{
public:
    // The world's view keys to the views, the palette from the game's colours and the time of day's first refresh
    // (the load's). Call after the world's load; `snapshot` (the caller's, large) is filled at each picture, or none.
    void attach(sim::World& world, FrameSnapshot* snapshot);

    void firstPicture(sim::World& world) override;
    void picture(sim::World& world) override;
    void pictureEnd(sim::World& world, bool coloursChanged) override;
    // The step the next picture draws (its snapshot's step).
    uint32_t nextStep(const sim::World& world) const;
    // The radar screen's camera into the snapshot, as the overlay's drawing of the screen placed it: after each
    // picture's overlay is built (here when it is made in picture, else by the caller that builds it).
    void takeScreenCamera();

    Views views;
    ScreenPalette palette;
    CockpitPictures cockpitPictures;
    // The 2D overlay, made at each picture when both are set (the caller's: the list is large): its data loaded
    // (OverlayData::load adds the cockpit's pictures here), the drawing state the 3D world leaves to it.
    const OverlayData* overlayData = nullptr;
    OverlayList* overlay = nullptr;
    OverlayState overlayStart{};
    CockpitShown cockpitShown{};
    int32_t glare = 0;     // the sun's glare as the last picture's sun set it
    uint32_t pictures = 0; // the pictures since the flight's first step ended

private:
    FrameSnapshot* snapshot_ = nullptr;
    MirrorCameras mirrors_{}; // without a snapshot
    uint32_t loadClock_ = 0;
};

} // namespace reborn::scene
