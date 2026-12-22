// What the 2D overlay draws with (.claude/docs/scene.md "The 2D overlay"), read from the player's game files once:
// FSIM.LBB's overlay tables, the HUD's layout hsu27hud.dat, the gun's range rings hrdist.dat and the helmet's glyph
// hhelmet.dat (copies: the rasteriser prepares their glyphs in place), the
// three fonts converted (the 8 x 8, the 8 x 16 and the status line's), and the cockpit's five pictures, mapped with
// the cockpit's light as the original loads them. The memory is the host's.
#pragma once

#include "data/HudLayout.h"
#include "data/OverlayTables.h"
#include "scene/Overlay.h"
#include "sim/GameData.h"
#include "sim/HeadlessFlight.h"

#include <array>
#include <span>
#include <string_view>

namespace reborn::scene
{

class CockpitPictures;

enum class OverlayDataError : uint8_t
{
    None,
    Tables,    // FSIM.LBB holds not the overlay's tables
    NoFile,    // a file cannot be had (file() names it)
    HudLayout, // hsu27hud.dat, hrdist.dat or hhelmet.dat is damaged
    Font,      // a font is damaged
    Picture,   // a cockpit picture is damaged, or its size is not its file's (the original's fatal error 5)
    NoMemory,  // the host gave no memory
};

std::string_view overlayDataErrorText(OverlayDataError error);

class OverlayData
{
public:
    // Everything read; the cockpit's pictures added to `pictures` (mapped then, and again with its light). On an
    // error file() names the file.
    OverlayDataError load(sim::GameFiles& files, const sim::GameData& game, sim::FlightHost& host,
                          CockpitPictures& pictures);
    std::string_view file() const
    {
        return file_;
    }

    data::OverlayTables tables{};
    data::HudLayout hud;
    std::span<uint8_t> hudBytes;    // the layout's copy: its glyphs are drawn from here
    std::span<uint8_t> ringBytes;   // the gun's range rings' file (a copy, as the layout's)
    std::span<uint8_t> helmetGlyph; // the helmet's sight's glyph (a copy)
    std::span<const uint8_t> font8x8;
    std::span<const uint8_t> font8x16;
    std::span<const uint8_t> statusFont;
    std::array<size_t, kCockpitPictureCount> cockpitPicture{}; // their indices in CockpitPictures
    std::array<int16_t, 2> screenAspect{100, 100};             // the views' tables' screen aspect
    bool loaded = false;

    // A glyph of the HUD's layout by its offset (not 0): its bytes in the copy.
    std::span<uint8_t> glyph(uint16_t offset) const;
    // The gun's range ring `index` (0 no arc .. kRangeRings - 1 the whole circle); empty when the file has it not.
    std::span<uint8_t> rangeRing(size_t index) const;
    std::span<const uint8_t> font(OverlayFont which) const;

private:
    std::string_view file_;
};

} // namespace reborn::scene
