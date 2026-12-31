// The packets by which missions and recordings go from one device to another (.claude/docs/sharing.md "The packets").
// This program's own, on a port of its own: no original and no network game ever gets one. A packet has the network
// game's head (Packet.h) with the kind Share; what it says is written and read here, checked to its last byte.
#pragma once

#include "core/Types.h"
#include "data/SharedFile.h"
#include "net/Packet.h"
#include "net/ShortText.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>

namespace reborn::net
{

inline constexpr uint16_t kSharingPort = 10326;

// The file goes in pieces of this many bytes, the last one with the rest.
inline constexpr size_t kPieceBytes = 480;
inline constexpr size_t kMostPieces = (data::kMostSharedBytes + kPieceBytes - 1) / kPieceBytes;
static_assert(kMostPieces <= 0xFFFF);
// As many are asked for at once, a bit each.
inline constexpr size_t kPiecesAtOnce = 64;

using DeviceName = ShortText<48>;

// The file offered, as its sender tells of it.
struct SharedFile
{
    data::MissionFileKind kind = data::MissionFileKind::Mission;
    uint32_t size = 0;
    std::array<uint8_t, 32> digest{}; // its SHA-256
    ShortText<64> name;               // the file's, without its folders
    ShortText<120> title;             // the mission's

    friend bool operator==(const SharedFile&, const SharedFile&) = default;
};

constexpr size_t piecesOf(uint32_t size)
{
    return (size_t{size} + kPieceBytes - 1) / kPieceBytes;
}

enum class SharingKind : uint8_t
{
    WhoIsThere = 1, // token: whose menu is open?
    Here = 2,       // token, device, name: mine
    Offer = 3,      // share, name (the sender's), file; again and again until it ends
    Asked = 4,      // share: the person is being asked
    Want = 5,       // share, piece (the first), wanted (a bit each from it on): these pieces, please
    Piece = 6,      // share, piece, bytes
    End = 7,        // share, end: how it ended for the one who gets it
    GivenUp = 8,    // share: the one who sends gives it up
};

// Of a packet only what its kind has; the rest as here.
struct SharingPacket
{
    SharingKind kind = SharingKind::WhoIsThere;
    uint32_t token = 0;
    uint32_t device = 0;
    uint64_t share = 0;
    uint16_t piece = 0;
    uint64_t wanted = 0;
    data::ShareEnd end = data::ShareEnd::None;
    DeviceName name{};
    SharedFile file{};
    std::span<const uint8_t> bytes{}; // in the packet it was read from
};

void writeSharing(Packet& packet, const SharingPacket& says);
// What a whole packet's data say (Packet::data); nothing when a byte is missing, too many or out of its range.
std::optional<SharingPacket> readSharing(std::span<const uint8_t> data);

} // namespace reborn::net
