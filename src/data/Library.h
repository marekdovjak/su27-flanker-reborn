// The game's libraries (*.LBB): a head, a directory hidden by XOR with the CRC-16 table, the files (hidden too in
// version 1.00), each file checked by its CRC-16; a name found by halving as the original finds it
// (.claude/docs/lbb.md). Reads the library's bytes given whole; reads no file itself.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::data
{

#pragma pack(push, 1)
// The head: the file's first 12 bytes, hidden from the key's byte 0.
struct REBORN_PACKED LibraryHeadRecord
{
    std::array<char, 6> magic;   // "BSGLIB"
    std::array<char, 4> version; // "1.00" (the files hidden too) or "2.00"
    uint16_t count;              // the directory's entries
};

// An entry of the directory, which follows the head; the directory is hidden from the key's byte 0 as a whole.
struct REBORN_PACKED LibraryEntryRecord
{
    std::array<char, 14> name; // lower case, ended by a 0 byte
    uint16_t size;             // the bytes the CRC covers, the file's size as the loader gives it
    uint16_t storedSize;       // the bytes stored at the offset
    uint16_t crc;              // the CRC-16 of the first `size` bytes
    int32_t offset;            // of the file's bytes in the library
};
#pragma pack(pop)

static_assert(sizeof(LibraryHeadRecord) == 12);
static_assert(offsetof(LibraryHeadRecord, magic) == 0);
static_assert(offsetof(LibraryHeadRecord, version) == 6);
static_assert(offsetof(LibraryHeadRecord, count) == 10);
static_assert(sizeof(LibraryEntryRecord) == 24);
static_assert(offsetof(LibraryEntryRecord, name) == 0);
static_assert(offsetof(LibraryEntryRecord, size) == 14);
static_assert(offsetof(LibraryEntryRecord, storedSize) == 16);
static_assert(offsetof(LibraryEntryRecord, crc) == 18);
static_assert(offsetof(LibraryEntryRecord, offset) == 20);

// The key that hides a library's parts: the CRC-16 table's 512 bytes (crc16TableByte), from the byte `start` on,
// wrapping at 512. The same XOR hides and shows.
void libraryXor(std::span<uint8_t> bytes, uint32_t start);

enum class LibraryVersion : uint8_t
{
    V100, // the files hidden by the key too
    V200,
};

enum class LibraryError : uint8_t
{
    None,
    NoHead,            // shorter than the head
    NotLibrary,        // no "BSGLIB"
    UnknownVersion,    // neither "1.00" nor "2.00"
    Empty,             // no entries
    DirectoryCutShort, // the file ends inside the directory
    EntryName,         // an entry's name without its 0 byte
    EntrySizes,        // an entry's CRC covers more than it stores
    EntryOutOfFile,    // an entry's bytes not all in the file
};

// The error in words, for a message.
std::string_view libraryErrorText(LibraryError error);

// An entry of the directory, shown.
struct LibraryEntry
{
    uint16_t index = 0;
    std::array<char, 14> name{};
    uint16_t size = 0;
    uint16_t storedSize = 0;
    uint16_t crc = 0;
    uint32_t offset = 0;

    std::string_view nameView() const;
};

enum class LibraryRead : uint8_t
{
    Ok,
    NotInFile,      // the library is closed, or the entry lies outside its bytes
    BufferTooSmall, // the buffer is shorter than the file's size
    WrongCrc,       // the file's bytes are damaged (the original ends the game: its fatal error 5)
};

class Library
{
public:
    static constexpr size_t kHeadSize = sizeof(LibraryHeadRecord);
    static constexpr size_t kEntrySize = sizeof(LibraryEntryRecord);
    static constexpr size_t kKeySize = 512;
    // The longest name an entry holds (its 14 bytes end with a 0 byte).
    static constexpr size_t kMaxName = 13;

    // The library in the bytes, every entry checked against them; on an error it stays closed and badEntry() names
    // the entry of an Entry... error. The bytes must live while the library is open.
    LibraryError open(std::span<const uint8_t> file);
    void close();

    bool isOpen() const
    {
        return count_ != 0;
    }

    LibraryVersion version() const
    {
        return version_;
    }

    uint16_t count() const
    {
        return count_;
    }

    uint16_t badEntry() const
    {
        return badEntry_;
    }

    // The entry at the index of the directory (index < count()).
    LibraryEntry entry(uint16_t index) const;

    // The entry of the name as the original finds it: the name in lower case (A to Z only), the directory halved as
    // if sorted (an unsorted one can miss a name it has); nothing when closed or not found.
    std::optional<LibraryEntry> find(std::string_view name) const;

    // The file's `size` bytes into the start of the buffer, shown, their CRC checked.
    LibraryRead read(const LibraryEntry& entry, std::span<uint8_t> into) const;

private:
    std::span<const uint8_t> file_;
    uint16_t count_ = 0;
    uint16_t badEntry_ = 0;
    LibraryVersion version_ = LibraryVersion::V200;
};

} // namespace reborn::data
