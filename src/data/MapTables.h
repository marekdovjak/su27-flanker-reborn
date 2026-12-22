// The map's and the clock's tables of the player's FSIM.LBB (.claude/docs/scene.md "The map and the clock"): the fixed
// palette both show, the map's symbols (a guided body, the cursor, the ships' and the ground units' marks, the aircraft
// by their class and heading), the big digits of the clock, the clock's face (a BMP the program holds), the picked
// object's label formats. Nothing of the original is copied: each is read at its place; the fixed palette is written
// by the original's code itself, one byte at a time, so its bytes are read from that code's instructions.
#pragma once

#include "core/Types.h"
#include "data/OverlayTables.h"
#include "data/Palette.h"

#include <array>
#include <optional>
#include <span>

namespace reborn::data
{

// The places in SCE 1.5's FSIM.LBB.
inline constexpr uint32_t kFixedPaletteCodeAddress = 0x434E50;   // the routine that writes the fixed palette
inline constexpr uint32_t kFixedPaletteCodeEnd = 0x43643E;       // its last instruction that writes a byte of it
inline constexpr uint32_t kBigDigitsAddress = 0x468FF0;          // 10 addresses: the digits' glyphs
inline constexpr uint32_t kMapAircraftSymbolsAddress = 0x469018; // 6 x 8 addresses: by class (from 1), by heading
inline constexpr uint32_t kMapSymbolsAddress = 0x469CC0;         // the map's glyphs, kMapGlyphStride apart
inline constexpr uint32_t kStampPictureAddress = 0x47BB6A;       // the clock's face: a BMP file's bytes
inline constexpr uint32_t kMapLabelNameAddress = 0x463CEC;       // the label's lines: " %s" (the name)
inline constexpr uint32_t kMapLabelSideAddress = 0x463CF0;       //                    " %s" (me, friend, enemy)
inline constexpr uint32_t kMapLabelSide2Address = 0x463CF4;      //                    " %s" (the same, again)
inline constexpr uint32_t kMapLabelHeadingAddress = 0x464320;    // " Hdg: %d"
inline constexpr uint32_t kMapLabelSpeedAddress = 0x464330;      // " Spd: %d"
inline constexpr uint32_t kMapLabelAltitudeAddress = 0x464340;   // " Alt: %ld"
inline constexpr uint32_t kMapLabelClimbAddress = 0x464350;      // " Clm: %d"

inline constexpr uint32_t kMapGlyphStride = 0x3F8;
inline constexpr size_t kMapSymbols = 72; // 0 a guided body, 1 the cursor, 60..67 the ships' and the units' marks
inline constexpr size_t kMapAircraftClasses = 6;
inline constexpr size_t kMapHeadings = 8;
inline constexpr size_t kBigDigits = 10;

// The map's symbols by their place in the glyphs.
enum MapSymbol : uint8_t
{
    kMapSymbolGuidedBody = 0,
    kMapSymbolCursor = 1,
    kMapSymbolAirDefence = 60, // a unit with its own radar and weapons
    kMapSymbolRadar = 61,      // a radar station
    kMapSymbolSamRadar = 62,   // a launcher system's radar
    kMapSymbolLauncher = 63,   // its launcher
    kMapSymbolManpads = 64,    // a soldier's launcher
    kMapSymbolLargeShip = 66,  // the larger ships
    kMapSymbolBoat = 67,       // the boats
};

// The clock's face's picture: a BMP of 8-bit indices, bottom-up rows of `width` bytes (a multiple of 4), 0xFF the
// transparent index.
inline constexpr uint8_t kStampTransparent = 0xFF;

struct MapTables
{
    std::array<Rgb, GamePalette::kColours> fixedColours{}; // the frame's entries 10..245
    // The glyphs: each a symbol's head and rows, a view of the file's bytes.
    std::array<std::span<const uint8_t>, kMapSymbols> symbols{};
    std::array<std::span<const uint8_t>, kMapAircraftClasses * kMapHeadings> aircraftSymbols{};
    std::array<std::span<const uint8_t>, kBigDigits> digits{};
    // The clock's face: its pixels' rows (bottom-up), its size.
    std::span<const uint8_t> stampPixels;
    int16_t stampWidth = 0;
    int16_t stampHeight = 0;
    // The label's formats, by the lines' order.
    OverlayText labelName;
    OverlayText labelSide;
    OverlayText labelSide2;
    OverlayText labelHeading;
    OverlayText labelSpeed;
    OverlayText labelAltitude;
    OverlayText labelClimb;
};

// The tables from FSIM.LBB's bytes (the spans view them: they must live as long as the tables); nothing when a place
// is not in the file, a glyph or the picture is damaged, or the code does not write every byte of the palette.
std::optional<MapTables> readMapTables(std::span<const uint8_t> fsim);

// The fixed palette's bytes as a routine of 32-bit x86 code writes them into its stack frame: its instructions from
// its start to `end` read as the original's compiler wrote them (sub esp, push, xor of a register with itself, mov of
// an 8- or 32-bit register's immediate, mov of a byte register or an immediate byte into [esp + displacement]; it stops
// at any other instruction); the frame's bytes from the esp after its sub. False when a byte of the first `out.size()`
// is not written, or written twice.
bool fixedPaletteFromCode(std::span<const uint8_t> code, std::span<uint8_t> out);

} // namespace reborn::data
