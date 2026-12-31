// What the encyclopedia tells of, read of the game's files, and its models drawn by classic flat
// (.claude/docs/player.md "The menu"), in the flight's memory: all of it is good until that is freed. The desktop's is
// src/app/EncyclopediaView.cpp, whose models the modern renderer draws. Portable.
#pragma once

#include "FlightIo.h"
#include "PlayerBridge.h"

#include "data/ObjectKinds.h"
#include "data/PictureTables.h"
#include "menu/Encyclopedia.h"
#include "menu/EncyclopediaPage.h"
#include "render/classic/Rasteriser.h"
#include "render/classic/WorldDraw.h"
#include "scene/ObjectModels.h"
#include "sim/TimeOfDay.h"
#include "ui/Ui.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::player
{

class ModelBook
{
public:
    // Null without memory for it. A second or more on a phone.
    static ModelBook* read(bridge::Io& io);

    const menu::Encyclopedia& encyclopedia() const
    {
        return *encyclopedia_;
    }

    // Why there are no models; empty: there are.
    std::string_view problem() const
    {
        return problem_;
    }

    // The page's model over nothing, into `picture` (its pixels are this book's, good until the next); false: there
    // is none.
    bool draw(const menu::ModelShown& model, const ui::Ui& ui, PagePicture& picture);

    // Where a model's faces are seen, from its own origin: world units.
    struct Bounds
    {
        std::array<int32_t, 3> middle{}; // along its nose, up, to its right
        int32_t radius = 0;              // of the sphere around the middle that holds them; 0: nothing is seen
    };

    const Bounds& bounds(uint16_t kind);
    // The kind in the middle of width x height bytes (the frame's colours; kNothing where the model is not): looked at
    // from `heading` and `pitch` (degrees, ModelShown's), its sphere's radius so many pixels.
    void drawKind(uint16_t kind, float heading, float pitch, float radius, std::span<uint8_t> target, int32_t width,
                  int32_t height);
    static constexpr uint8_t kNothing = 0; // a system's colour of the frame, none of a model's

private:
    explicit ModelBook(bridge::Io& io) : io_(io) {}
    std::string_view readModels();
    void readNoon(const data::GamePalette& palette, const data::Library& library, std::span<const uint8_t> fsim);
    core::fixed::Axes axesFrom(float heading, float pitch) const;
    // The kind seen along the axes from so far, `across` world units there half the target's width.
    void drawFrom(uint16_t kind, const core::fixed::Axes& axes, const std::array<int32_t, 3>& middle, int32_t distance,
                  int32_t across, std::span<uint8_t> target, int32_t width, int32_t height);
    template <typename T, typename... Arguments>
    T* made(Arguments&&... arguments);

    bridge::Io& io_;
    menu::Encyclopedia* encyclopedia_ = nullptr;
    std::string_view problem_;
    scene::ObjectModels* models_ = nullptr;
    render::classic::WorldDraw* draw_ = nullptr;
    render::classic::Rasteriser raster_;
    const data::TrigTableData* trig_ = nullptr;
    std::array<uint32_t, 256> colours_{}; // 0xAARRGGBB
    std::array<Bounds, data::kObjectKinds> bounds_{};
    std::array<bool, data::kObjectKinds> measured_{};
    std::span<uint8_t> target_;
    std::span<unsigned> pixels_; // as the bridge has them
    menu::ModelShown last_;      // drawn into pixels_
};

} // namespace reborn::player
