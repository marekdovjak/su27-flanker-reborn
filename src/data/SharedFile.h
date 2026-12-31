// A mission or a recording that comes from another device (.claude/docs/sharing.md): how large it may be, the name it
// may have here, how the sharing of it can end. What it holds is read as any mission is (MissionSummary). Portable.
#pragma once

#include "core/Types.h"
#include "data/MissionSummary.h"

#include <array>
#include <cstddef>
#include <string_view>

namespace reborn::data
{

// The largest file shared or taken. The game's own largest recording has 1 MB; an hour of a recorded network game has
// several.
inline constexpr size_t kMostSharedBytes = size_t{16} * 1024 * 1024;

// A file's name made of what another device sent: letters A to Z, digits, space, "-", "_", "(", ")" and "'" of the
// name's last part, any other sign an "_"; no folder, no name a system keeps for itself (CON, COM1, ...), never
// empty; the extension by the kind, whatever the sent name had.
struct SafeFileName
{
    static constexpr size_t kMostStem = 48;

    std::array<char, kMostStem + 8> bytes{};
    size_t size = 0;

    // With its extension: "DAWN.MIS".
    std::string_view name() const
    {
        return {bytes.data(), size};
    }

    // Without it.
    std::string_view stem() const
    {
        return name().substr(0, size - 4);
    }
};

SafeFileName safeFileName(std::string_view sent, MissionFileKind kind);

// How the sharing of one file ended. The numbers go over the network (net/SharingPackets.h).
enum class ShareEnd : uint8_t
{
    None = 0,       // it goes on
    Kept = 1,       // written into the other's folder
    No = 2,         // the person said no
    NoAnswer = 3,   // the person said nothing in time
    Busy = 4,       // the other device is asked by another, or takes another's file
    Stopped = 5,    // the one who gets it stopped it
    NotSound = 6,   // what came is no mission or recording that could be flown or played
    NotWritten = 7, // it cannot be written there
    Broken = 8,     // what came is not what was offered
    TooLarge = 9,
    // Never told, only found out here:
    GivenUp = 32, // the one who sends gave it up
    Gone = 33,    // the other device is not heard any more
};

// Whether the other device can say it.
constexpr bool isToldShareEnd(uint8_t end)
{
    return end >= static_cast<uint8_t>(ShareEnd::Kept) && end <= static_cast<uint8_t>(ShareEnd::TooLarge);
}

} // namespace reborn::data
