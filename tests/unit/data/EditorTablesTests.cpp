// The aircraft types of the original's editor read from a PE file written here, and refused when they are not there
// (src/data/EditorTables.h). The player's own SU27.EXE with REBORN_GAME_DIR.
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/EditorTables.h"

#include <doctest/doctest.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace reborn::data;

namespace
{
constexpr size_t kPe = 0x80;
constexpr uint32_t kSection = 0x45C000;
constexpr uint32_t kOffset = 0x400;

struct Exe
{
    std::vector<uint8_t> bytes = std::vector<uint8_t>(kOffset + 0x2000);

    void put(size_t at, uint32_t value, int size)
    {
        for (int i = 0; i < size; ++i)
        {
            bytes[at + static_cast<size_t>(i)] = static_cast<uint8_t>(value >> (8 * i));
        }
    }
    static size_t at(uint32_t address)
    {
        return kOffset + (address - kSection);
    }
    Exe()
    {
        put(0, 0x5A4D, 2);
        put(0x3C, kPe, 4);
        put(kPe, 0x4550, 4);
        put(kPe + 4, 0x14C, 2);
        put(kPe + 6, 1, 2);
        put(kPe + 20, 0xE0, 2);
        const size_t optional = kPe + 24;
        put(optional, 0x10B, 2);
        put(optional + 28, 0x400000, 4);
        const size_t section = optional + 0xE0;
        put(section + 8, 0x2000, 4);
        put(section + 12, kSection - 0x400000, 4);
        put(section + 16, 0x2000, 4);
        put(section + 20, kOffset, 4);
        for (uint32_t i = 0; i < kEditorAircraft; ++i)
        {
            const uint32_t record = kSection + 0x1000 + 0x40 * i;
            put(at(kEditorAircraftAddress + 4 * i), record, 4);
            const std::string name = "Type " + std::to_string(i);
            std::memcpy(&bytes[at(record)], name.data(), name.size());
            put(at(record) + 12, 200 + i, 2);
            put(at(record) + 26, 11000 + i, 4);
        }
    }
};
} // namespace

TEST_CASE("editor tables: the aircraft types from a file written here; not from one without them")
{
    Exe exe;
    const auto table = readEditorAircraft(exe.bytes);
    REQUIRE(table);
    CHECK((*table)[0].nameText() == "Type 0");
    CHECK((*table)[13].nameText() == "Type 13");
    CHECK((*table)[13].slowest == 213);
    CHECK((*table)[2].emptyKg == 11002);

    CHECK_FALSE(readEditorAircraft({}));
    exe.bytes[Exe::at(kSection + 0x1000)] = 0x07; // a name of no letters
    CHECK_FALSE(readEditorAircraft(exe.bytes));
    Exe other;
    other.put(Exe::at(kEditorAircraftAddress + 8), 0x12345678, 4); // a record outside the file
    CHECK_FALSE(readEditorAircraft(other.bytes));
}

TEST_CASE("editor tables (game): the player's own SU27.EXE")
{
#ifdef REBORN_GAME_DIR_STRING
    std::FILE* file = std::fopen((std::string(REBORN_GAME_DIR_STRING) + "/SU27.EXE").c_str(), "rb");
    REQUIRE(file != nullptr);
    std::vector<uint8_t> bytes(4 * 1024 * 1024);
    bytes.resize(std::fread(bytes.data(), 1, bytes.size(), file));
    std::fclose(file);
    const auto table = readEditorAircraft(bytes);
    REQUIRE(table);
    for (const EditorAircraft& type : *table)
    {
        CAPTURE(std::string(type.nameText()));
        CHECK(type.slowest < type.usualSpeed);
        CHECK(type.usualSpeed < type.fastest);
        CHECK(type.lowest < type.highest);
    }
#else
    MESSAGE("no game folder: not read");
#endif
}
