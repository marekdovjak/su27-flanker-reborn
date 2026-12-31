#include "data/Library.h"

#include "data/Crc16.h"

#include <bit>

namespace reborn::data
{

namespace
{
constexpr std::array<char, 6> kMagic = {'B', 'S', 'G', 'L', 'I', 'B'};
constexpr std::array<char, 4> kVersion100 = {'1', '.', '0', '0'};
constexpr std::array<char, 4> kVersion200 = {'2', '.', '0', '0'};

// A record's bytes from the file, shown with the key from the byte `start` on, as the record.
template <typename Record>
Record showRecord(std::span<const uint8_t> bytes, uint32_t start)
{
    std::array<uint8_t, sizeof(Record)> plain;

    for (size_t i = 0; i < plain.size(); ++i)
    {
        plain[i] = bytes[i];
    }

    libraryXor(plain, start);

    return std::bit_cast<Record>(plain);
}

bool hasEnd(const std::array<char, 14>& name)
{
    for (const char c : name)
    {
        if (c == 0)
        {
            return true;
        }
    }

    return false;
}

// The directory's order: the bytes compared unsigned up to the first 0 byte (-1, 0, 1).
int compareNames(const std::array<char, 14>& entry, const std::array<char, Library::kMaxName + 1>& name)
{
    for (size_t i = 0; i < entry.size(); ++i)
    {
        const uint8_t a = static_cast<uint8_t>(entry[i]);
        const uint8_t b = static_cast<uint8_t>(name[i]);

        if (a != b)
        {
            return a < b ? -1 : 1;
        }

        if (a == 0)
        {
            return 0;
        }
    }

    return 0; // not reached: every entry's name ends within its 14 bytes (open checks it)
}
} // namespace

void libraryXor(std::span<uint8_t> bytes, uint32_t start)
{
    size_t index = start % Library::kKeySize;

    for (uint8_t& byte : bytes)
    {
        byte = static_cast<uint8_t>(byte ^ crc16TableByte(index));
        index = index + 1 == Library::kKeySize ? 0 : index + 1;
    }
}

std::string_view libraryErrorText(LibraryError error)
{
    switch (error)
    {
    case LibraryError::None:
        return "no error";
    case LibraryError::NoHead:
        return "shorter than a library's head";
    case LibraryError::NotLibrary:
        return "not a library (no BSGLIB)";
    case LibraryError::UnknownVersion:
        return "a library of an unknown version";
    case LibraryError::Empty:
        return "a library without files";
    case LibraryError::DirectoryCutShort:
        return "the directory is cut short";
    case LibraryError::EntryName:
        return "an entry's name has no end";
    case LibraryError::EntrySizes:
        return "an entry's checked size is larger than its stored size";
    case LibraryError::EntryOutOfFile:
        return "an entry's bytes lie outside the file";
    }

    return "unknown error";
}

std::string_view LibraryEntry::nameView() const
{
    size_t length = 0;

    while (length < name.size() && name[length] != 0)
    {
        ++length;
    }

    return std::string_view(name.data(), length);
}

LibraryError Library::open(std::span<const uint8_t> file)
{
    close();

    if (file.size() < kHeadSize)
    {
        return LibraryError::NoHead;
    }

    const LibraryHeadRecord head = showRecord<LibraryHeadRecord>(file, 0);

    if (head.magic != kMagic)
    {
        return LibraryError::NotLibrary;
    }

    LibraryVersion version = LibraryVersion::V200;

    if (head.version == kVersion100)
    {
        version = LibraryVersion::V100;
    }
    else if (head.version != kVersion200)
    {
        return LibraryError::UnknownVersion;
    }

    const uint16_t count = head.count;

    if (count == 0)
    {
        return LibraryError::Empty;
    }

    if ((file.size() - kHeadSize) / kEntrySize < count)
    {
        return LibraryError::DirectoryCutShort;
    }

    file_ = file;

    for (uint16_t i = 0; i < count; ++i)
    {
        const LibraryEntryRecord record = showRecord<LibraryEntryRecord>(file.subspan(kHeadSize + i * kEntrySize),
                                                                         static_cast<uint32_t>(i * kEntrySize));
        LibraryError error = LibraryError::None;

        if (!hasEnd(record.name))
        {
            error = LibraryError::EntryName;
        }
        else if (record.size > record.storedSize)
        {
            error = LibraryError::EntrySizes;
        }
        else if (record.offset < 0 || static_cast<size_t>(record.offset) > file.size() ||
                 file.size() - static_cast<size_t>(record.offset) < record.storedSize)
        {
            error = LibraryError::EntryOutOfFile;
        }

        if (error != LibraryError::None)
        {
            file_ = {};
            badEntry_ = i;

            return error;
        }
    }

    count_ = count;
    version_ = version;

    return LibraryError::None;
}

void Library::close()
{
    file_ = {};
    count_ = 0;
    badEntry_ = 0;
    version_ = LibraryVersion::V200;
}

LibraryEntry Library::entry(uint16_t index) const
{
    const LibraryEntryRecord record = showRecord<LibraryEntryRecord>(file_.subspan(kHeadSize + index * kEntrySize),
                                                                     static_cast<uint32_t>(index * kEntrySize));
    LibraryEntry entry;

    entry.index = index;
    entry.name = record.name;
    entry.size = record.size;
    entry.storedSize = record.storedSize;
    entry.crc = record.crc;
    entry.offset = static_cast<uint32_t>(record.offset);

    return entry;
}

std::optional<LibraryEntry> Library::find(std::string_view name) const
{
    if (!isOpen())
    {
        return std::nullopt;
    }

    // The name as a C string: up to its first 0 byte, in lower case. Longer than an entry holds: in no entry.
    std::array<char, kMaxName + 1> lower{};

    for (size_t i = 0; i < name.size() && name[i] != 0; ++i)
    {
        if (i == kMaxName)
        {
            return std::nullopt;
        }

        const char c = name[i];

        lower[i] = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    }

    // The original's halving: the upper bound is the last entry, and the last candidate is compared after the loop.
    int32_t low = 0;
    int32_t high = static_cast<int32_t>(count_) - 1;

    while (low < high)
    {
        const int32_t middle = (low + high) >> 1;
        const LibraryEntry candidate = entry(static_cast<uint16_t>(middle));
        const int order = compareNames(candidate.name, lower);

        if (order == 0)
        {
            return candidate;
        }

        if (order < 0)
        {
            low = middle + 1;
        }
        else
        {
            high = middle;
        }
    }

    const LibraryEntry last = entry(static_cast<uint16_t>(low));

    if (compareNames(last.name, lower) != 0)
    {
        return std::nullopt;
    }

    return last;
}

LibraryRead Library::read(const LibraryEntry& entry, std::span<uint8_t> into) const
{
    if (!isOpen() || entry.offset > file_.size() || file_.size() - entry.offset < entry.size)
    {
        return LibraryRead::NotInFile;
    }

    if (into.size() < entry.size)
    {
        return LibraryRead::BufferTooSmall;
    }

    const std::span<uint8_t> bytes = into.first(entry.size);
    const std::span<const uint8_t> stored = file_.subspan(entry.offset, entry.size);

    for (size_t i = 0; i < bytes.size(); ++i)
    {
        bytes[i] = stored[i];
    }

    if (version_ == LibraryVersion::V100)
    {
        libraryXor(bytes, 0);
    }

    return crc16(bytes) == entry.crc ? LibraryRead::Ok : LibraryRead::WrongCrc;
}

} // namespace reborn::data
