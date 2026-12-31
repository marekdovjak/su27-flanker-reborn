#include "net/SharingPackets.h"

#include "net/Bytes.h"

namespace reborn::net
{

namespace
{
// Before what every packet says; the number after it is of their form.
constexpr std::array<uint8_t, 6> kMark{'S', 'H', 'A', 'R', 'E', 1};
static_assert(sizeof(PacketHead) + kMark.size() + 1 + 8 + 2 + kPieceBytes <= kPacketBytes);

template <size_t N>
void putText(ByteWriter& out, const ShortText<N>& text)
{
    out.put<uint8_t>(static_cast<uint8_t>(text.view().size()));

    for (const char letter : text.view())
    {
        out.put<uint8_t>(static_cast<uint8_t>(letter));
    }
}

// False for one longer than its room: no such is ever sent.
template <size_t N>
bool getText(ByteReader& in, ShortText<N>& text)
{
    const uint8_t size = in.get<uint8_t>();
    const std::span<const uint8_t> bytes = in.take(size);

    text.set({reinterpret_cast<const char*>(bytes.data()), bytes.size()});

    return size <= N;
}
} // namespace

void writeSharing(Packet& packet, const SharingPacket& says)
{
    ByteWriter out(packet.dataRoom());

    out.bytes(kMark);
    out.put<uint8_t>(static_cast<uint8_t>(says.kind));

    if (says.kind == SharingKind::WhoIsThere || says.kind == SharingKind::Here)
    {
        out.put<uint32_t>(says.token);
    }
    else
    {
        out.put<uint64_t>(says.share);
    }

    switch (says.kind)
    {
    case SharingKind::WhoIsThere:
    case SharingKind::Asked:
    case SharingKind::GivenUp:
        break;

    case SharingKind::Here:
        out.put<uint32_t>(says.device);
        putText(out, says.name);
        break;

    case SharingKind::Offer:
        putText(out, says.name);
        out.put<uint8_t>(static_cast<uint8_t>(says.file.kind));
        out.put<uint32_t>(says.file.size);
        out.bytes(says.file.digest);
        putText(out, says.file.name);
        putText(out, says.file.title);
        break;

    case SharingKind::Want:
        out.put<uint16_t>(says.piece);
        out.put<uint64_t>(says.wanted);
        break;

    case SharingKind::Piece:
        out.put<uint16_t>(says.piece);
        out.bytes(says.bytes);
        break;

    case SharingKind::End:
        out.put<uint8_t>(static_cast<uint8_t>(says.end));
        break;
    }

    packet.size = static_cast<uint16_t>(sizeof(PacketHead) + out.size());
    packet.close(PacketKind::Share, false, 0);
}

std::optional<SharingPacket> readSharing(std::span<const uint8_t> data)
{
    ByteReader in(data);

    for (const uint8_t byte : kMark)
    {
        if (in.get<uint8_t>() != byte)
        {
            return std::nullopt;
        }
    }

    SharingPacket says;

    says.kind = static_cast<SharingKind>(in.get<uint8_t>());

    if (says.kind == SharingKind::WhoIsThere || says.kind == SharingKind::Here)
    {
        says.token = in.get<uint32_t>();
    }
    else
    {
        says.share = in.get<uint64_t>();
    }

    bool ok = true;

    switch (says.kind)
    {
    case SharingKind::WhoIsThere:
    case SharingKind::Asked:
    case SharingKind::GivenUp:
        break;

    case SharingKind::Here:
        says.device = in.get<uint32_t>();
        ok = getText(in, says.name);
        break;

    case SharingKind::Offer:
    {
        ok = getText(in, says.name);

        const uint8_t kind = in.get<uint8_t>();

        ok = ok && kind <= static_cast<uint8_t>(data::MissionFileKind::Track);
        says.file.kind = kind == static_cast<uint8_t>(data::MissionFileKind::Track) ? data::MissionFileKind::Track
                                                                                    : data::MissionFileKind::Mission;
        says.file.size = in.get<uint32_t>();

        const std::span<const uint8_t> digest = in.take(says.file.digest.size());

        for (size_t i = 0; i < digest.size(); ++i)
        {
            says.file.digest[i] = digest[i];
        }

        ok = getText(in, says.file.name) && ok;
        ok = getText(in, says.file.title) && ok;

        break;
    }

    case SharingKind::Want:
        says.piece = in.get<uint16_t>();
        says.wanted = in.get<uint64_t>();
        break;

    case SharingKind::Piece:
        says.piece = in.get<uint16_t>();
        says.bytes = in.take(in.left());
        ok = !says.bytes.empty() && says.bytes.size() <= kPieceBytes;
        break;

    case SharingKind::End:
    {
        const uint8_t end = in.get<uint8_t>();

        ok = data::isToldShareEnd(end);
        says.end = ok ? static_cast<data::ShareEnd>(end) : data::ShareEnd::None;

        break;
    }

    default:
        ok = false;
        break;
    }

    if (!ok || in.failed() || in.left() != 0)
    {
        return std::nullopt;
    }

    return says;
}

} // namespace reborn::net
