// data's PE reader and the trigonometric tables read from a PE file written here; every platform. The player's own
// FSIM.LBB: the x86 comparison (tests/unit/fsimcode/, Windows x86, with the game).
#include "data/FsimTables.h"
#include "data/PeImage.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>

using namespace reborn::core;
using namespace reborn::data;

namespace
{
// A small 32-bit PE file: one section of raw data at the file's offset 0x200 for the image's addresses 0x462000 on,
// as long as the file allows.
constexpr uint32_t kBase = 0x400000;
constexpr uint32_t kSectionAddress = 0x62000; // relative to the base
constexpr uint32_t kSectionOffset = 0x200;
constexpr uint32_t kSectionSize = 0x900;
constexpr size_t kPe = 0x80;

using File = std::array<uint8_t, kSectionOffset + kSectionSize>;

void put16(File& file, size_t offset, uint32_t value)
{
    file[offset] = static_cast<uint8_t>(value);
    file[offset + 1] = static_cast<uint8_t>(value >> 8);
}

void put32(File& file, size_t offset, uint32_t value)
{
    put16(file, offset, value & 0xFFFF);
    put16(file, offset + 2, value >> 16);
}

File peFile()
{
    File file{};

    put16(file, 0, 0x5A4D);
    put32(file, 0x3C, kPe);
    put32(file, kPe, 0x4550);
    put16(file, kPe + 4, 0x14C); // i386
    put16(file, kPe + 6, 1);     // one section
    put16(file, kPe + 20, 0xE0); // the optional header's size

    const size_t optional = kPe + 24;

    put16(file, optional, 0x10B); // PE32
    put32(file, optional + 28, kBase);

    const size_t section = optional + 0xE0;

    put32(file, section + 8, 0x10000); // virtual size: more than the file holds
    put32(file, section + 12, kSectionAddress);
    put32(file, section + 16, kSectionSize);
    put32(file, section + 20, kSectionOffset);

    return file;
}

size_t offsetOf(uint32_t address)
{
    return kSectionOffset + (address - kBase - kSectionAddress);
}

// The tables' entries: their index plus a mark of the table.
File fileWithTables()
{
    File file = peFile();

    for (uint32_t i = 0; i < fixed::TrigTables::kSineEntries; ++i)
    {
        put16(file, offsetOf(kSineTableAddress) + 2 * i, 0x1000 + i);
    }

    for (uint32_t i = 0; i < fixed::TrigTables::kArctangentEntries; ++i)
    {
        put16(file, offsetOf(kArctangentTableAddress) + 2 * i, 0x2000 + i);
    }

    return file;
}
} // namespace

TEST_CASE("pe: addresses of the image to bytes of the file")
{
    const File file = peFile();
    const std::optional<PeImage> image = PeImage::parse(file);

    REQUIRE(image.has_value());
    CHECK(image->imageBase() == kBase);

    const auto first = image->bytesAt(kBase + kSectionAddress, 4);

    REQUIRE(first.has_value());
    CHECK(first->data() == file.data() + kSectionOffset);
    CHECK(image->bytesAt(kBase + kSectionAddress + kSectionSize - 4, 4).has_value());
    CHECK_FALSE(image->bytesAt(kBase + kSectionAddress + kSectionSize - 3, 4).has_value()); // past the file's data
    CHECK_FALSE(image->bytesAt(kBase + kSectionAddress - 1, 1).has_value());                // before the section
    CHECK_FALSE(image->bytesAt(0x100, 1).has_value());                                      // below the base
}

TEST_CASE("pe: a file that is not a 32-bit PE file, or is cut short")
{
    File file = peFile();

    put16(file, 0, 0x5A4E);
    CHECK_FALSE(PeImage::parse(file).has_value());

    file = peFile();
    put16(file, kPe + 4, 0x8664); // x64
    CHECK_FALSE(PeImage::parse(file).has_value());

    file = peFile();
    put32(file, 0x3C, 0xFFFFFFF0u); // the PE header out of the file
    CHECK_FALSE(PeImage::parse(file).has_value());

    file = peFile();
    put32(file, kPe + 24 + 0xE0 + 20, sizeof(File) - 0x10); // the section's data past the file's end
    CHECK_FALSE(PeImage::parse(file).has_value());

    const File whole = peFile();

    CHECK_FALSE(PeImage::parse(std::span<const uint8_t>(whole).first(kPe + 10)).has_value());
}

TEST_CASE("fsim: the sine and arctangent tables")
{
    const File file = fileWithTables();
    const std::optional<TrigTableData> data = readTrigTables(file);

    REQUIRE(data.has_value());
    CHECK(data->sine[0] == 0x1000);
    CHECK(data->sine[257] == 0x1000 + 257);
    CHECK(data->arctangent[0] == 0x2000);
    CHECK(data->arctangent[256] == 0x2000 + 256);

    const fixed::TrigTables tables = data->tables();

    CHECK(tables.sine[1] == 0x1001);
    CHECK(tables.arctangent[2] == 0x2002);

    CHECK_FALSE(readTrigTables(std::span<const uint8_t>(file).first(offsetOf(kArctangentTableAddress) + 10))
                    .has_value()); // the second table cut short
}
