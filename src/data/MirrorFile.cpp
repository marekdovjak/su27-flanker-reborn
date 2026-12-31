#include "data/MirrorFile.h"

#include "data/PeImage.h"

#include <bit>

namespace reborn::data
{

namespace
{
template <typename Record>
Record recordAt(std::span<const uint8_t> bytes, size_t at)
{
    std::array<uint8_t, sizeof(Record)> plain{};

    for (size_t i = 0; i < plain.size(); ++i)
    {
        plain[i] = bytes[at + i];
    }

    return std::bit_cast<Record>(plain);
}
} // namespace

std::optional<MirrorFile> readMirrorFile(std::span<const uint8_t> file)
{
    if (file.size() < sizeof(MirrorHead))
    {
        return std::nullopt;
    }

    MirrorFile mirror;

    mirror.head = recordAt<MirrorHead>(file, 0);

    const MirrorHead& head = mirror.head;

    if (head.width <= 0 || head.height <= 0 || head.spanCount < 0 ||
        static_cast<size_t>(head.spanCount) > kMirrorSpansMax ||
        file.size() < kMirrorSpansAt + sizeof(MirrorSpan) * static_cast<size_t>(head.spanCount))
    {
        return std::nullopt;
    }

    mirror.spanCount = static_cast<size_t>(head.spanCount);

    for (size_t i = 0; i < mirror.spanCount; ++i)
    {
        mirror.spans[i] = recordAt<MirrorSpan>(file, kMirrorSpansAt + sizeof(MirrorSpan) * i);
    }

    return mirror;
}

std::optional<std::array<MirrorName, kMirrors>> readMirrorNames(std::span<const uint8_t> fsim)
{
    const std::optional<PeImage> image = PeImage::parse(fsim);

    if (!image)
    {
        return std::nullopt;
    }

    std::array<MirrorName, kMirrors> names{};

    for (size_t m = 0; m < kMirrors; ++m)
    {
        MirrorName& name = names[m];

        for (size_t i = 0;; ++i)
        {
            const std::optional<std::span<const uint8_t>> byte =
                image->bytesAt(kMirrorNameAddresses[m] + static_cast<uint32_t>(i), 1);

            if (!byte || i == name.bytes.size())
            {
                return std::nullopt;
            }

            if ((*byte)[0] == 0)
            {
                name.length = static_cast<uint8_t>(i);
                break;
            }

            name.bytes[i] = static_cast<char>((*byte)[0]);
        }
    }

    return names;
}

} // namespace reborn::data
