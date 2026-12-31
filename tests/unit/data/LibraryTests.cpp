// data's CRC-16, the libraries (*.LBB) and the lookup of a game file, on libraries written here, whole and damaged;
// every platform. The game's own libraries: LibraryGameTests.cpp (the desktop, with the game).
#include "data/Crc16.h"
#include "data/FileLookup.h"
#include "data/Library.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>

using namespace reborn::data;

namespace
{
constexpr size_t kCapacity = 4096;

struct TestFile
{
    std::string_view name;
    std::string_view text; // the file's bytes
};

// A library written by the test: plain first (so a test can damage its fields), then hidden (hide()).
struct Written
{
    std::array<uint8_t, kCapacity> bytes{};
    size_t size = 0;
    uint16_t count = 0;
    bool version100 = false;

    std::span<const uint8_t> span() const
    {
        return std::span<const uint8_t>(bytes.data(), size);
    }

    void put16(size_t offset, uint32_t value)
    {
        bytes[offset] = static_cast<uint8_t>(value);
        bytes[offset + 1] = static_cast<uint8_t>(value >> 8);
    }

    void put32(size_t offset, uint32_t value)
    {
        put16(offset, value & 0xFFFF);
        put16(offset + 2, value >> 16);
    }

    size_t entryAt(size_t index) const
    {
        return Library::kHeadSize + index * Library::kEntrySize;
    }

    // The head, the directory with the entries in the order given, the files one after another with their CRCs.
    void write(std::string_view version, std::span<const TestFile> files)
    {
        const std::string_view magic = "BSGLIB";

        for (size_t i = 0; i < 6; ++i)
        {
            bytes[i] = static_cast<uint8_t>(magic[i]);
        }

        for (size_t i = 0; i < 4; ++i)
        {
            bytes[6 + i] = static_cast<uint8_t>(version[i]);
        }

        count = static_cast<uint16_t>(files.size());
        put16(10, count);
        version100 = version == "1.00";

        size_t offset = entryAt(count);

        for (size_t i = 0; i < files.size(); ++i)
        {
            const TestFile& file = files[i];
            const size_t entry = entryAt(i);

            for (size_t c = 0; c < file.name.size(); ++c)
            {
                bytes[entry + c] = static_cast<uint8_t>(file.name[c]);
            }

            const std::span<uint8_t> data(bytes.data() + offset, file.text.size());

            for (size_t c = 0; c < file.text.size(); ++c)
            {
                data[c] = static_cast<uint8_t>(file.text[c]);
            }

            put16(entry + 14, static_cast<uint32_t>(data.size()));
            put16(entry + 16, static_cast<uint32_t>(data.size()));
            put16(entry + 18, crc16(data));
            put32(entry + 20, static_cast<uint32_t>(offset));
            offset += data.size();
        }

        size = offset;
    }

    // Hides the head and the directory, and in version 1.00 each file, as the original's libraries are.
    void hide()
    {
        for (size_t i = 0; version100 && i < count; ++i)
        {
            const size_t entry = entryAt(i);
            const uint32_t stored = bytes[entry + 16] | bytes[entry + 17] << 8;
            const uint32_t offset = bytes[entry + 20] | bytes[entry + 21] << 8 | bytes[entry + 22] << 16;

            libraryXor(std::span<uint8_t>(bytes.data() + offset, stored), 0);
        }

        libraryXor(std::span<uint8_t>(bytes.data(), Library::kHeadSize), 0);
        libraryXor(std::span<uint8_t>(bytes.data() + Library::kHeadSize, count * Library::kEntrySize), 0);
    }
};

constexpr std::array<TestFile, 5> kFiles = {{
    {"a.bin", "first"},
    {"font8x8.fnt", "the font's bytes"},
    {"m.map", "map"},
    {"snd00.snd", "a sound, longer than the others, to see its size"},
    {"z_last.dat", "last"},
}};

Written library(std::string_view version)
{
    Written written;

    written.write(version, kFiles);
    written.hide();

    return written;
}

bool sameText(std::span<const uint8_t> bytes, std::string_view text)
{
    if (bytes.size() != text.size())
    {
        return false;
    }

    for (size_t i = 0; i < text.size(); ++i)
    {
        if (bytes[i] != static_cast<uint8_t>(text[i]))
        {
            return false;
        }
    }

    return true;
}

// The file of the name read whole from the library: its bytes equal the text.
bool reads(const Library& library, std::string_view name, std::string_view text)
{
    const std::optional<LibraryEntry> entry = library.find(name);

    if (!entry)
    {
        return false;
    }

    std::array<uint8_t, 256> buffer{};

    return library.read(*entry, buffer) == LibraryRead::Ok && sameText(std::span(buffer).first(entry->size), text);
}

std::span<const uint8_t> text(std::string_view value)
{
    return std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(value.data()), value.size());
}
} // namespace

TEST_CASE("crc16: the polynomial 0x1021 from 0")
{
    CHECK(kCrc16Table[0] == 0);
    CHECK(kCrc16Table[1] == 0x1021);
    CHECK(kCrc16Table[128] == 0x9188);
    CHECK(kCrc16Table[255] == 0x1EF0);
    CHECK(crc16(text("123456789")) == 0x31C3); // the check value of CRC-16 with this polynomial from 0
    CHECK(crc16(text("")) == 0);
    CHECK(crc16(text("56789"), crc16(text("1234"))) == 0x31C3); // in parts

    // The table's bytes as the original keeps them: each entry little-endian.
    CHECK(crc16TableByte(2) == 0x21);
    CHECK(crc16TableByte(3) == 0x10);
    CHECK(crc16TableByte(511) == 0x1E);
}

TEST_CASE("lbb: the key from a byte on, wrapping at 512")
{
    std::array<uint8_t, 4> bytes{};

    libraryXor(bytes, 510);
    CHECK(bytes[0] == crc16TableByte(510));
    CHECK(bytes[1] == crc16TableByte(511));
    CHECK(bytes[2] == crc16TableByte(0));
    CHECK(bytes[3] == crc16TableByte(1));
    libraryXor(bytes, 510 + 512);
    CHECK(bytes == std::array<uint8_t, 4>{});
}

TEST_CASE("lbb: a library of version 2.00 and one of 1.00")
{
    for (const std::string_view version : {std::string_view("2.00"), std::string_view("1.00")})
    {
        const Written written = library(version);
        Library library;

        REQUIRE(library.open(written.span()) == LibraryError::None);
        CHECK(library.isOpen());
        CHECK(library.version() == (version == "1.00" ? LibraryVersion::V100 : LibraryVersion::V200));
        CHECK(library.count() == kFiles.size());

        for (const TestFile& file : kFiles)
        {
            CHECK(reads(library, file.name, file.text));
        }

        const LibraryEntry second = library.entry(1);

        CHECK(second.index == 1);
        CHECK(second.nameView() == "font8x8.fnt");
        CHECK(second.size == kFiles[1].text.size());
        CHECK(second.storedSize == second.size);
        CHECK(second.offset == Library::kHeadSize + kFiles.size() * Library::kEntrySize + kFiles[0].text.size());
    }
}

TEST_CASE("lbb: names found as the original finds them")
{
    const Written written = library("2.00");
    Library library;

    REQUIRE(library.open(written.span()) == LibraryError::None);
    CHECK(reads(library, "FONT8X8.FNT", "the font's bytes")); // A to Z lowered
    CHECK(reads(library, "Z_Last.Dat", "last"));
    CHECK_FALSE(library.find("font8x8").has_value());
    CHECK_FALSE(library.find("font8x8.fnt2").has_value());
    CHECK_FALSE(library.find("").has_value());
    CHECK_FALSE(library.find("0.bin").has_value());                       // before the first
    CHECK_FALSE(library.find("zz").has_value());                          // after the last
    CHECK(reads(library, std::string_view("m.map\0ignored", 13), "map")); // a C string: up to its 0 byte
    CHECK_FALSE(library.find("abcdefghijklmn").has_value());              // longer than an entry holds

    // One entry: straight to the last comparison.
    constexpr std::array<TestFile, 1> one = {{{"only.bin", "1"}}};
    Written single;

    single.write("2.00", one);
    single.hide();

    Library small;

    REQUIRE(small.open(single.span()) == LibraryError::None);
    CHECK(reads(small, "only.bin", "1"));
    CHECK_FALSE(small.find("other.bin").has_value());

    // Bytes above 0x7F sort after the letters (compared unsigned), and are not lowered.
    constexpr std::array<TestFile, 3> high = {{{"a", "1"}, {"b", "2"}, {"\xC4.bin", "3"}}};
    Written unsignedOrder;

    unsignedOrder.write("2.00", high);
    unsignedOrder.hide();

    Library third;

    REQUIRE(third.open(unsignedOrder.span()) == LibraryError::None);
    CHECK(reads(third, "\xC4.bin", "3"));
    CHECK(reads(third, "B", "2"));
}

TEST_CASE("lbb: an unsorted directory is halved as if sorted")
{
    // The halving looks at the middle entry first ("m"): "b" is looked for on the left and "z" on the right, where
    // neither is.
    constexpr std::array<TestFile, 3> unsorted = {{{"z", "1"}, {"m", "2"}, {"b", "3"}}};
    Written written;

    written.write("2.00", unsorted);
    written.hide();

    Library library;

    REQUIRE(library.open(written.span()) == LibraryError::None);
    CHECK(reads(library, "m", "2"));
    CHECK_FALSE(library.find("b").has_value());
    CHECK_FALSE(library.find("z").has_value());
}

TEST_CASE("lbb: damaged libraries")
{
    const Written whole = library("2.00");
    Library library;

    CHECK(library.open(whole.span().first(11)) == LibraryError::NoHead);
    CHECK_FALSE(library.isOpen());
    CHECK(library.open(whole.span().first(Library::kHeadSize + 2 * Library::kEntrySize)) ==
          LibraryError::DirectoryCutShort);

    // Cut inside the files: the first entry whose bytes are not all there.
    CHECK(library.open(whole.span().first(whole.size - 1)) == LibraryError::EntryOutOfFile);
    CHECK(library.badEntry() == kFiles.size() - 1);
    CHECK_FALSE(library.find("a.bin").has_value()); // a failed open leaves it closed

    Written plain;

    plain.write("2.00", kFiles);
    plain.bytes[0] = 'X';
    plain.hide();
    CHECK(library.open(plain.span()) == LibraryError::NotLibrary);

    plain = {};
    plain.write("2.00", kFiles);
    library = {};
    CHECK(library.open(plain.span()) == LibraryError::NotLibrary); // not hidden

    plain = {};
    plain.write("3.00", kFiles);
    plain.hide();
    CHECK(library.open(plain.span()) == LibraryError::UnknownVersion);

    plain = {};
    plain.write("2.00", std::span<const TestFile>());
    plain.hide();
    CHECK(library.open(plain.span()) == LibraryError::Empty);

    plain = {};
    plain.write("2.00", kFiles);
    plain.put32(plain.entryAt(2) + 20, 0xFFFFFFF0u); // a negative offset
    plain.hide();
    CHECK(library.open(plain.span()) == LibraryError::EntryOutOfFile);
    CHECK(library.badEntry() == 2);

    plain = {};
    plain.write("2.00", kFiles);
    plain.put32(plain.entryAt(1) + 20, static_cast<uint32_t>(plain.size)); // starts at the end, stores bytes
    plain.hide();
    CHECK(library.open(plain.span()) == LibraryError::EntryOutOfFile);
    CHECK(library.badEntry() == 1);

    plain = {};
    plain.write("2.00", kFiles);
    plain.put16(plain.entryAt(3) + 16, 0xFFFF); // stores more than the file has
    plain.put16(plain.entryAt(3) + 14, 0xFFFF);
    plain.hide();
    CHECK(library.open(plain.span()) == LibraryError::EntryOutOfFile);
    CHECK(library.badEntry() == 3);

    plain = {};
    plain.write("2.00", kFiles);
    plain.put16(plain.entryAt(0) + 14, 6); // checks more than it stores
    plain.hide();
    CHECK(library.open(plain.span()) == LibraryError::EntrySizes);
    CHECK(library.badEntry() == 0);

    plain = {};
    plain.write("2.00", kFiles);

    for (size_t i = 0; i < 14; ++i)
    {
        plain.bytes[plain.entryAt(4) + i] = 'x'; // a name without its end
    }

    plain.hide();
    CHECK(library.open(plain.span()) == LibraryError::EntryName);
    CHECK(library.badEntry() == 4);
    CHECK(libraryErrorText(LibraryError::EntryName) == "an entry's name has no end");
}

TEST_CASE("lbb: a file whose CRC does not match, a buffer too small")
{
    for (const std::string_view version : {std::string_view("2.00"), std::string_view("1.00")})
    {
        Written written = library(version);
        const size_t fontAt = Library::kHeadSize + kFiles.size() * Library::kEntrySize + kFiles[0].text.size();

        written.bytes[fontAt + 3] ^= 0x01;

        Library library;

        REQUIRE(library.open(written.span()) == LibraryError::None);

        const std::optional<LibraryEntry> font = library.find("font8x8.fnt");

        REQUIRE(font.has_value());

        std::array<uint8_t, 256> buffer{};

        CHECK(library.read(*font, buffer) == LibraryRead::WrongCrc);
        CHECK(reads(library, "a.bin", "first")); // the others still read
        CHECK(library.read(*font, std::span(buffer).first(font->size - 1)) == LibraryRead::BufferTooSmall);
        library.close();
        CHECK(library.read(*font, buffer) == LibraryRead::NotInFile);
    }
}

TEST_CASE("lbb: the CRC covers the first `size` bytes of those stored")
{
    Written plain;

    plain.write("1.00", kFiles);
    plain.put16(plain.entryAt(3) + 14, 8); // "a sound,"
    plain.put16(plain.entryAt(3) + 18, crc16(text("a sound,")));
    plain.hide();

    Library library;

    REQUIRE(library.open(plain.span()) == LibraryError::None);
    CHECK(reads(library, "snd00.snd", "a sound,"));
    CHECK(library.find("snd00.snd")->storedSize == kFiles[3].text.size());
}

TEST_CASE("lookup: the libraries slot by slot, then the game folder")
{
    constexpr std::array<TestFile, 2> mapFiles = {{{"0000000.map", "map"}, {"shared.bin", "from the map"}}};
    constexpr std::array<TestFile, 2> fsFiles = {{{"font8x8.fnt", "font"}, {"shared.bin", "from fs"}}};
    Written mapBytes;

    mapBytes.write("2.00", mapFiles);
    mapBytes.hide();

    Written fsBytes;

    fsBytes.write("1.00", fsFiles);
    fsBytes.hide();

    Library map;
    Library fs;

    REQUIRE(map.open(mapBytes.span()) == LibraryError::None);
    REQUIRE(fs.open(fsBytes.span()) == LibraryError::None);

    FileLookup lookup;

    CHECK(lookup.find("font8x8.fnt").library == nullptr); // no libraries: the folder
    lookup.setSlot(FileLookup::kMapSlot, &map);
    lookup.setSlot(FileLookup::kFsSlot, &fs);
    CHECK(lookup.slot(FileLookup::kFsSlot) == &fs);

    FileLookup::Found found = lookup.find("SHARED.BIN");

    CHECK(found.library == &map); // the first slot first
    CHECK(found.entry.nameView() == "shared.bin");
    found = lookup.find("font8x8.fnt");
    CHECK(found.library == &fs);
    CHECK(reads(fs, "font8x8.fnt", "font"));
    CHECK(lookup.find("su27.pcx").library == nullptr); // in no library: the folder

    Library closed; // a library that did not open finds nothing

    lookup.setSlot(FileLookup::kMapSlot, &closed);
    CHECK(lookup.find("shared.bin").library == &fs);
    lookup.setSlot(FileLookup::kMapSlot, nullptr);
    CHECK(lookup.find("0000000.map").library == nullptr);
}
