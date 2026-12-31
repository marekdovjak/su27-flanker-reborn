// data's object kinds from a shape list written here, the models found by a lookup of the test's; every platform. The
// game's own shplib.bin: tests/unit/sim/WorldGameTests.cpp (with the game).
#include "data/ObjectKinds.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <string_view>

using namespace reborn::data;

namespace
{
constexpr size_t kMaxRecords = 400;
std::array<uint8_t, kMaxRecords * sizeof(ShapeListRecord) + 1> gList{}; // static: large for a phone's stack

void put16(uint32_t offset, uint32_t value)
{
    gList[offset] = static_cast<uint8_t>(value);
    gList[offset + 1] = static_cast<uint8_t>(value >> 8);
}

// Record n (kind n + 1): its name, its numbers made from n.
void putRecord(uint32_t n, std::string_view name)
{
    const uint32_t at = n * static_cast<uint32_t>(sizeof(ShapeListRecord));

    for (size_t i = 0; i < 9; ++i)
    {
        gList[at + i] = i < name.size() ? static_cast<uint8_t>(name[i]) : 0;
    }

    put16(at + 0x9, 10 + n);
    put16(at + 0xB, 20 + n);
    put16(at + 0xD, 30 + n);
    put16(at + 0xF, 40 + n);
    put16(at + 0x11, 50 + n);
    put16(at + 0x13, 60 + n);
    put16(at + 0x15, 0x8000 | n);
    put16(at + 0x17, 70 + n);
    gList[at + 0x19] = 0xEE;
    gList[at + 0x1A] = 0xDD; // the model's byte 7 takes its place
    put16(at + 0x1B, 80 + n);
}

// Finds every model but "missing.ssh"; "broken.ssh" is damaged; byte 7 is the name's length. Counts the names asked.
class Lookup final : public ShapeLookup
{
public:
    Result find(std::string_view fileName, uint8_t& byte7) override
    {
        ++asked;
        lastSize = fileName.size() < last.size() ? fileName.size() : last.size();

        for (size_t i = 0; i < lastSize; ++i)
        {
            last[i] = fileName[i];
        }

        if (fileName == "missing.ssh")
        {
            return Result::Missing;
        }

        if (fileName == "broken.ssh")
        {
            return Result::Damaged;
        }

        byte7 = static_cast<uint8_t>(fileName.size());

        return Result::Found;
    }

    size_t asked = 0;
    std::array<char, 16> last{}; // the last name asked (the reader's own buffer does not last)
    size_t lastSize = 0;
};

ObjectKindTable gKinds{};
} // namespace

TEST_CASE("object kinds: the records up to the 0 byte, the models found kept")
{
    gList = {};
    putRecord(0, "su27");
    putRecord(1, "missing");
    putRecord(2, "pod.shp"); // an extension of its own

    // record 3 starts with 0: the end
    Lookup lookup;
    const ObjectKindsResult result = readObjectKinds(std::span<const uint8_t>(gList).first(0x80), lookup, gKinds);

    CHECK(result.error == ObjectKindsError::None);
    CHECK(result.records == 3);
    CHECK(result.kept == 2);
    CHECK(lookup.asked == 3);
    CHECK(std::string_view(lookup.last.data(), lookup.lastSize) == "pod.shp");
    CHECK_FALSE(gKinds[0].hasShape);

    const ObjectKind& su27 = gKinds[1];

    CHECK(su27.hasShape);
    CHECK(su27.halfLength == 10);
    CHECK(su27.halfHeight == 20);
    CHECK(su27.halfWidth == 30);
    CHECK(su27.radius == 40);
    CHECK(su27.height == 50);
    CHECK(su27.drawDistance == 60);
    CHECK(su27.flags == 0x8000);
    CHECK(su27.health == 70);
    CHECK(su27.shapeFlags == 8); // "su27.ssh"
    CHECK(su27.wreck == 80);
    CHECK_FALSE(gKinds[2].hasShape);
    CHECK(gKinds[2].health == 0);
    CHECK(gKinds[3].hasShape);
    CHECK(gKinds[3].shapeFlags == 7); // "pod.shp"
    CHECK_FALSE(gKinds[4].hasShape);
}

TEST_CASE("object kinds: at most kind 362, whatever follows")
{
    gList = {};

    for (uint32_t n = 0; n < kMaxRecords; ++n)
    {
        putRecord(n, "a");
    }

    Lookup lookup;
    const ObjectKindsResult result = readObjectKinds(gList, lookup, gKinds);

    CHECK(result.error == ObjectKindsError::None);
    CHECK(result.records == kObjectKinds - 1);
    CHECK(gKinds[kObjectKinds - 1].hasShape);
}

TEST_CASE("object kinds: a damaged model, a list cut short or without its end, a name without its end")
{
    Lookup lookup;

    gList = {};
    putRecord(0, "a");
    putRecord(1, "broken");

    ObjectKindsResult result = readObjectKinds(gList, lookup, gKinds);

    CHECK(result.error == ObjectKindsError::ShapeDamaged);
    CHECK(result.badRecord == 1);

    gList = {};
    putRecord(0, "a");
    putRecord(1, "b");
    result = readObjectKinds(std::span<const uint8_t>(gList).first(sizeof(ShapeListRecord) + 5), lookup, gKinds);
    CHECK(result.error == ObjectKindsError::CutShort);
    CHECK(result.badRecord == 1);
    result = readObjectKinds(std::span<const uint8_t>(gList).first(2 * sizeof(ShapeListRecord)), lookup, gKinds);
    CHECK(result.error == ObjectKindsError::CutShort); // no 0 byte after the last record
    CHECK(result.badRecord == 2);

    gList = {};
    putRecord(0, "123456789");
    result = readObjectKinds(gList, lookup, gKinds);
    CHECK(result.error == ObjectKindsError::NameTooLong);
    CHECK(result.badRecord == 0);
}
