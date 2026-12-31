// What the 2D overlay draws with (.claude/docs/scene.md "The 2D overlay"), read from the player's game files once:
// FSIM.LBB's overlay tables, the HUD's layout hsu27hud.dat, the gun's range rings hrdist.dat and the helmet's glyph
// hhelmet.dat (copies: the rasteriser prepares their glyphs in place), the instruments' tables of FSIM.LBB with their
// glyphs (heye.dat, hkurs.dat, hminihud.dat), the map's and the clock's glyphs, the three fonts converted (the 8 x 8,
// the 8 x 16 and the status line's), and the cockpit's five pictures and the attitude ball's tape, mapped with the
// cockpit's light as the original loads them. The memory is the host's.
#pragma once

#include "data/HudLayout.h"
#include "data/InstrumentTables.h"
#include "data/MapTables.h"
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
    Tables,      // FSIM.LBB holds not the overlay's tables
    NoFile,      // a file cannot be had (file() names it)
    HudLayout,   // hsu27hud.dat, hrdist.dat or hhelmet.dat is damaged
    Instruments, // an instrument's glyph or hkurs.dat is damaged
    Font,        // a font is damaged
    Picture,     // a cockpit picture is damaged, or its size is not its file's (the original's fatal error 5)
    NoMemory,    // the host gave no memory
};

std::string_view overlayDataErrorText(OverlayDataError error);

class OverlayData
{
public:
    // Everything read; the cockpit's pictures added to `pictures` (mapped then, and again with its light): with the
    // rear-view mirrors the set that has them (its name's last digit from 3: sw03.img .. sw07.img, the original's
    // LoadCockpitFiles). On an error file() names the file.
    OverlayDataError load(sim::GameFiles& files, const sim::GameData& game, sim::FlightHost& host,
                          CockpitPictures& pictures, bool mirrors = false);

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
    // The instruments': their tables, the attitude ball's picture (its index in CockpitPictures), copies of their
    // glyphs.
    data::InstrumentTables instruments{};
    size_t attitudeTape = 0;
    std::span<uint8_t> hsiBytes;    // hkurs.dat
    std::span<uint8_t> screenBytes; // tv.dat: the radar screen's glyphs (a copy, as the layout's)
    data::HsiLayout hsi;
    std::span<uint8_t> compassGlyph;
    std::span<uint8_t> readoutsGlyph;
    std::span<uint8_t> slipBall;
    std::span<uint8_t> attitudeSlipBall;
    std::span<uint8_t> attitudeScale;
    // The map's and the clock's glyphs (copies of data::MapTables's): its symbols, the aircraft's by class and heading,
    // the clock's big digits.
    std::array<std::span<uint8_t>, data::kMapSymbols> mapSymbols{};
    std::array<std::span<uint8_t>, data::kMapAircraftClasses * data::kMapHeadings> mapAircraftSymbols{};
    std::array<std::span<uint8_t>, data::kBigDigits> bigDigits{};
    bool loaded = false;

    // A glyph of the HUD's layout by its offset (not 0): its bytes in the copy.
    std::span<uint8_t> glyph(uint16_t offset) const;
    // The same of the HSI's file.
    std::span<uint8_t> hsiGlyph(uint16_t offset) const;
    // The gun's range ring `index` (0 no arc .. kRangeRings - 1 the whole circle); empty when the file has it not.
    // A glyph of the radar screen's file by its index in tv.dat's offsets (scene.md "The radar screen").
    std::span<uint8_t> screenGlyph(size_t index) const;
    std::span<uint8_t> rangeRing(size_t index) const;
    std::span<const uint8_t> font(OverlayFont which) const;

private:
    std::string_view file_;
};

} // namespace reborn::scene
