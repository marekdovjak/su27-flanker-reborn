// The game's sounds (.claude/docs/audio.md "The sounds' files"): snd00.snd .. snd16.snd, found as any data file
// (FS.LBB first, then the game folder; lbb.md "Finding a game file"), each the bare samples of a recording: 8 bits
// unsigned, one channel, 11,025 a second, no head; and the engine's two tables of FSIM.LBB (its pitch and its volume
// by the engines' rpm), read at their places. Nothing of the original is copied: the values are read from the
// player's files.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::data
{

// The sounds the original loads, by their number (the file snd<nn>.snd): 0 the engine, 1 .. 4 the warnings (the
// master warning, the caution, a radar locked on, a missile launched), 5 .. 9 the aircraft's own (the gear, the flaps,
// the air brake, the drag chute, the touchdown), 10 .. 16 the weapons', the decoys' and the hits' (M6c, M6d).
inline constexpr size_t kSoundCount = 17;
// The samples a second of every sound (and of the original's output).
inline constexpr uint32_t kSoundRate = 11025;
// The longest sound read: a library's file holds at most 65,535 bytes; a longer file of the game folder is refused (the
// original's engine sound would overflow its 32-bit arithmetic from 128 KB on).
inline constexpr size_t kMaxSoundBytes = 0xFFFF;

enum class SoundError : uint8_t
{
    None,
    Empty,   // no samples (the original's mixing of an empty sound never ends)
    TooLong, // more than kMaxSoundBytes
};

std::string_view soundErrorText(SoundError error);

// The file name of a sound by its number ("snd00.snd"); empty past kSoundCount.
std::string_view soundFileName(size_t number);

// Whether the bytes are a sound the program plays.
SoundError checkSound(std::span<const uint8_t> bytes);

// The places in SCE 1.5's FSIM.LBB.
inline constexpr uint32_t kEnginePitchTableAddress = 0x462B10;  // 6 pairs of 16-bit (rpm, pitch)
inline constexpr uint32_t kEngineVolumeTableAddress = 0x462B28; // 5 pairs of 16-bit (rpm, volume)
inline constexpr size_t kEnginePitchPairs = 6;
inline constexpr size_t kEngineVolumePairs = 5;

// The engine's tables: pairs of (rpm, value), the rpm rising; a value in 1/0x4000 (0x4000: the recording's pitch,
// its full volume).
struct SoundTables
{
    std::array<int16_t, 2 * kEnginePitchPairs> enginePitch{};
    std::array<int16_t, 2 * kEngineVolumePairs> engineVolume{};
};

// The tables from FSIM.LBB's bytes; nothing when a place is not in the file.
std::optional<SoundTables> readSoundTables(std::span<const uint8_t> fsim);

} // namespace reborn::data
