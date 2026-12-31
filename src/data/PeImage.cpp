#include "data/PeImage.h"

namespace reborn::data
{

namespace
{
// Little-endian fields; false when they do not lie in the bytes.
bool read16(std::span<const uint8_t> bytes, size_t offset, uint32_t& value)
{
    if (offset > bytes.size() || bytes.size() - offset < 2)
    {
        return false;
    }

    value = static_cast<uint32_t>(bytes[offset]) | static_cast<uint32_t>(bytes[offset + 1]) << 8;

    return true;
}

bool read32(std::span<const uint8_t> bytes, size_t offset, uint32_t& value)
{
    uint32_t low = 0;
    uint32_t high = 0;

    if (!read16(bytes, offset, low) || !read16(bytes, offset + 2, high))
    {
        return false;
    }

    value = low | high << 16;

    return true;
}

constexpr uint32_t kDosMagic = 0x5A4D;    // "MZ"
constexpr size_t kPeOffsetField = 0x3C;   // e_lfanew
constexpr uint32_t kPeMagic = 0x00004550; // "PE\0\0"
constexpr uint32_t kMachineI386 = 0x014C;
constexpr uint32_t kOptionalMagicPe32 = 0x010B;
constexpr size_t kFileHeaderSize = 20;
constexpr size_t kSectionHeaderSize = 40;
} // namespace

std::optional<PeImage> PeImage::parse(std::span<const uint8_t> file)
{
    uint32_t dosMagic = 0;
    uint32_t peOffset = 0;

    if (!read16(file, 0, dosMagic) || dosMagic != kDosMagic || !read32(file, kPeOffsetField, peOffset))
    {
        return std::nullopt;
    }

    uint32_t peMagic = 0;
    uint32_t machine = 0;
    uint32_t sectionCount = 0;
    uint32_t optionalSize = 0;
    const size_t fileHeader = static_cast<size_t>(peOffset) + 4;

    if (!read32(file, peOffset, peMagic) || peMagic != kPeMagic || !read16(file, fileHeader, machine) ||
        machine != kMachineI386 || !read16(file, fileHeader + 2, sectionCount) ||
        !read16(file, fileHeader + 16, optionalSize))
    {
        return std::nullopt;
    }

    const size_t optional = fileHeader + kFileHeaderSize;
    uint32_t optionalMagic = 0;
    PeImage image;

    if (!read16(file, optional, optionalMagic) || optionalMagic != kOptionalMagicPe32 ||
        !read32(file, optional + 28, image.imageBase_) || sectionCount > kMaxSections)
    {
        return std::nullopt;
    }

    image.file_ = file;

    const size_t sections = optional + optionalSize;

    for (uint32_t i = 0; i < sectionCount; ++i)
    {
        const size_t header = sections + i * kSectionHeaderSize;
        Section& section = image.sections_[i];
        uint32_t virtualSize = 0;
        uint32_t rawSize = 0;

        if (!read32(file, header + 8, virtualSize) || !read32(file, header + 12, section.address) ||
            !read32(file, header + 16, rawSize) || !read32(file, header + 20, section.offset))
        {
            return std::nullopt;
        }

        // The bytes in the file that the image holds: the smaller of the two sizes.
        section.size = virtualSize < rawSize ? virtualSize : rawSize;

        if (section.offset > file.size() || file.size() - section.offset < section.size)
        {
            return std::nullopt;
        }
    }

    image.sectionCount_ = sectionCount;

    return image;
}

std::optional<std::span<const uint8_t>> PeImage::bytesAt(uint32_t address, uint32_t size) const
{
    if (address < imageBase_)
    {
        return std::nullopt;
    }

    const uint32_t relative = address - imageBase_;

    for (size_t i = 0; i < sectionCount_; ++i)
    {
        const Section& section = sections_[i];

        if (relative >= section.address && relative - section.address <= section.size &&
            section.size - (relative - section.address) >= size)
        {
            return file_.subspan(section.offset + (relative - section.address), size);
        }
    }

    return std::nullopt;
}

} // namespace reborn::data
