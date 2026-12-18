// A 32-bit PE file read as data: where an address of its loaded image lies in the file (.claude/docs/data.md
// "FSIM.LBB as data"). Only the headers are checked; nothing is loaded or run.
#pragma once

#include "core/Types.h"

#include <array>
#include <optional>
#include <span>

namespace reborn::data
{

class PeImage
{
public:
    // The image's headers and sections; nothing when the bytes are not a 32-bit PE file whose sections lie in them.
    static std::optional<PeImage> parse(std::span<const uint8_t> file);

    uint32_t imageBase() const
    {
        return imageBase_;
    }

    // The bytes of the file that the loaded image holds from the address on (an address of the image, base
    // included): nothing when they are not all in one section's data in the file.
    std::optional<std::span<const uint8_t>> bytesAt(uint32_t address, uint32_t size) const;

private:
    struct Section
    {
        uint32_t address; // relative to the image's base
        uint32_t size;    // in the file
        uint32_t offset;  // in the file
    };

    static constexpr size_t kMaxSections = 32;

    std::span<const uint8_t> file_;
    uint32_t imageBase_ = 0;
    std::array<Section, kMaxSections> sections_{};
    size_t sectionCount_ = 0;
};

} // namespace reborn::data
