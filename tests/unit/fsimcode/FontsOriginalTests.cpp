// data's fonts against the original's own conversion, run from the player's FSIM.LBB (Windows x86, with the game folder
// given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): every font of the game and fonts made here,
// whole and damaged, byte for byte (.claude/docs/pictures.md "Tests"). The original's conversion allocates and frees
// through its own operator new and delete; in the image mapped here they jump to the test's.
#include "data/Font.h"
#include "data/Library.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

using namespace reborn::data;
using reborn::test::OriginalImage;

namespace
{
// The places in SCE 1.5's FSIM.LBB.
constexpr uint32_t kFontConvert = 0x45C116;    // cdecl (the file's bytes, its size), the font or 0 in eax
constexpr uint32_t kOperatorNew = 0x432030;    // cdecl (size), the block in eax
constexpr uint32_t kOperatorDelete = 0x432040; // cdecl (block)

void* lastFreed = nullptr;

extern "C" void* __cdecl testNew(uint32_t size)
{
    return std::malloc(size == 0 ? 1 : size);
}

extern "C" void __cdecl testDelete(void* block)
{
    lastFreed = block;
    std::free(block);
}

// `mov eax, target; jmp eax` over the routine's first bytes.
void redirect(OriginalImage& image, uint32_t routine, void* target)
{
    uint8_t* code = image.bytesAt(routine);
    const uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(target));

    code[0] = 0xB8;
    std::memcpy(code + 1, &address, 4);
    code[5] = 0xFF;
    code[6] = 0xE0;
}

std::optional<std::vector<uint8_t>> readFile(const std::string& path)
{
    std::FILE* file = nullptr;

    if (fopen_s(&file, path.c_str(), "rb") != 0 || file == nullptr)
    {
        return std::nullopt;
    }

    std::vector<uint8_t> bytes;
    uint8_t buffer[65536];
    size_t got = 0;

    while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
    {
        bytes.insert(bytes.end(), buffer, buffer + got);
    }

    std::fclose(file);

    return bytes;
}

class Random
{
public:
    uint32_t next()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;

        return state_;
    }

private:
    uint32_t state_ = 0x2545F491u;
};

struct GameFont
{
    std::string name;
    std::vector<uint8_t> bytes;
};

struct Original
{
    OriginalImage image;
    std::vector<GameFont> fonts;
    std::string error;
};

Original& original()
{
    static Original* loaded = []
    {
        Original* o = new Original;
        const std::string folder = reborn::test::gameFolder();

        if (folder.empty())
        {
            o->error = "no game folder (REBORN_GAME_DIR)";
            return o;
        }

        if (!o->image.load(folder + "/FSIM.LBB"))
        {
            o->error = o->image.error();
            return o;
        }

        redirect(o->image, kOperatorNew, reinterpret_cast<void*>(&testNew));
        redirect(o->image, kOperatorDelete, reinterpret_cast<void*>(&testDelete));

        const std::optional<std::vector<uint8_t>> fs = readFile(folder + "/FS.LBB");
        Library library;

        if (!fs || library.open(*fs) != LibraryError::None)
        {
            o->error = "FS.LBB cannot be read";
            return o;
        }

        for (uint16_t i = 0; i < library.count(); ++i)
        {
            const LibraryEntry entry = library.entry(i);
            const std::string_view name = entry.nameView();

            if (name.size() > 4 && name.substr(name.size() - 4) == ".fnt")
            {
                std::vector<uint8_t> bytes(entry.size);

                library.read(entry, bytes);
                o->fonts.push_back({std::string(name), std::move(bytes)});
            }
        }

        return o;
    }();

    return *loaded;
}

bool available()
{
    if (!original().error.empty())
    {
        MESSAGE("skipped: " << original().error);
        return false;
    }

    return true;
}

// What became of one file.
struct Compared
{
    bool same = true;          // both refused, or both converted to the same bytes
    bool takenRefused = false; // the original took a font data refuses
    FontError ours = FontError::None;
    std::string difference;
};

// The drawing form's size as the original computes it, in 32 bits.
uint32_t wrappedSize(const std::vector<uint8_t>& bytes)
{
    const uint32_t width = bytes[2] | bytes[3] << 8;
    const uint32_t height = bytes[4] | bytes[5] << 8;

    return (height * ((width + 7) >> 3) << 8) + 6;
}

Compared compare(const OriginalImage& image, const std::vector<uint8_t>& bytes)
{
    Compared result;
    Font font;

    result.ours = font.open(bytes);

    std::vector<uint8_t> ours;

    if (result.ours == FontError::None)
    {
        ours.resize(font.convertedSize());
        font.convert(ours);
    }

    // The original reads its head whatever the size: its copy has room for it, zeros after the file.
    uint8_t* data = static_cast<uint8_t*>(std::malloc(bytes.size() + 8));

    std::memset(data, 0, bytes.size() + 8);
    std::memcpy(data, bytes.data(), bytes.size());
    lastFreed = nullptr;

    const uint32_t args[2] = {static_cast<uint32_t>(reinterpret_cast<uintptr_t>(data)),
                              static_cast<uint32_t>(bytes.size())};
    const reborn::test::OriginalResult call = image.callStack(kFontConvert, args, 2);
    uint8_t* theirs = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(call.eax));

    if (call.exception != 0)
    {
        result.same = false;
        result.difference = "the original faulted";

        return result;
    }

    if (theirs == nullptr)
    {
        if (lastFreed != data)
        {
            std::free(data);
        }

        result.same = result.ours != FontError::None;

        if (!result.same)
        {
            result.difference = "refused by the original, converted here";
        }

        return result;
    }

    // In place (the drawing form), or a new block of size + 3 (the older form; the file freed).
    const size_t theirSize = theirs == data ? bytes.size() : bytes.size() + 3;

    if (theirs != data && lastFreed != data)
    {
        result.difference = "the file not freed";
        result.same = false;
    }

    if (result.ours != FontError::None)
    {
        // Taken by the original, refused here: only a font without rows or columns, or one whose head's size wraps.
        result.takenRefused = true;
        result.same = result.ours == FontError::Empty || (result.ours == FontError::WrongSize && bytes.size() >= 6 &&
                                                          bytes[0] != 0 && wrappedSize(bytes) == bytes.size());

        if (!result.same)
        {
            result.difference =
                std::string("converted by the original, refused here: ") + std::string(fontErrorText(result.ours));
        }
    }
    else if (ours.size() != theirSize)
    {
        result.same = false;
        result.difference = "sizes " + std::to_string(theirSize) + ", ours " + std::to_string(ours.size());
    }
    else
    {
        for (size_t i = 0; i < ours.size(); ++i)
        {
            if (theirs[i] != ours[i])
            {
                result.same = false;
                result.difference = "byte " + std::to_string(i) + " is " + std::to_string(theirs[i]) + ", ours " +
                                    std::to_string(ours[i]);

                break;
            }
        }
    }

    std::free(theirs);

    return result;
}

void put16(std::vector<uint8_t>& bytes, size_t at, uint32_t value)
{
    bytes[at] = static_cast<uint8_t>(value);
    bytes[at + 1] = static_cast<uint8_t>(value >> 8);
}

void fill(std::vector<uint8_t>& bytes, size_t from, Random& random)
{
    for (size_t i = from; i < bytes.size(); ++i)
    {
        bytes[i] = static_cast<uint8_t>(random.next());
    }
}

std::vector<uint8_t> rowsFont(Random& random, int32_t height)
{
    std::vector<uint8_t> bytes(3 + 256 * static_cast<size_t>(height));

    put16(bytes, 1, static_cast<uint32_t>(height));
    fill(bytes, 3, random);
    bytes[0] = 0;

    return bytes;
}

std::vector<uint8_t> glyphsFont(Random& random, uint32_t width, uint32_t height)
{
    std::vector<uint8_t> bytes(6 + 256 * ((width + 7) / 8) * height);

    fill(bytes, 0, random);
    bytes[0] = static_cast<uint8_t>(1 + random.next() % 255);
    put16(bytes, 2, width);
    put16(bytes, 4, height);

    return bytes;
}

// A file made here: whole fonts of both forms, sizes a little off, the forms' bytes 0 swapped, random heads.
std::vector<uint8_t> madeFont(Random& random, int kind)
{
    switch (kind)
    {
    case 0:
        return rowsFont(random, static_cast<int32_t>(1 + random.next() % 40));

    case 1:
        return glyphsFont(random, 1 + random.next() % 40, 1 + random.next() % 32);

    case 2:
    case 3:
    {
        std::vector<uint8_t> bytes = kind == 2 ? rowsFont(random, static_cast<int32_t>(1 + random.next() % 20))
                                               : glyphsFont(random, 1 + random.next() % 24, 1 + random.next() % 20);
        const uint32_t change = 1 + random.next() % 3;

        if (random.next() % 2 == 0)
        {
            bytes.resize(bytes.size() - change);
        }
        else
        {
            bytes.resize(bytes.size() + change, static_cast<uint8_t>(random.next()));
        }

        return bytes;
    }

    case 4:
    {
        std::vector<uint8_t> bytes = glyphsFont(random, 1 + random.next() % 24, 1 + random.next() % 20);

        bytes[0] = 0;

        return bytes;
    }

    case 5:
    {
        std::vector<uint8_t> bytes = rowsFont(random, static_cast<int32_t>(1 + random.next() % 20));

        bytes[0] = static_cast<uint8_t>(1 + random.next() % 255);

        return bytes;
    }

    default:
    {
        std::vector<uint8_t> bytes(random.next() % 3000);

        fill(bytes, 0, random);

        return bytes;
    }
    }
}
} // namespace

TEST_CASE("original: every font of the game converts the same")
{
    if (!available())
    {
        return;
    }

    CHECK(original().fonts.size() == 5);

    for (const GameFont& game : original().fonts)
    {
        const Compared result = compare(original().image, game.bytes);

        CHECK_MESSAGE(result.ours == FontError::None, game.name << ": " << fontErrorText(result.ours));
        CHECK_MESSAGE(result.same, game.name << ": " << result.difference);
    }
}

TEST_CASE("original: fonts made here, whole and damaged")
{
    if (!available())
    {
        return;
    }

    const OriginalImage& image = original().image;
    Random random;
    int converted = 0;
    int refused = 0;
    int takenRefused = 0;
    int different = 0;
    std::string first;

    auto run = [&](const std::vector<uint8_t>& bytes, const std::string& what)
    {
        const Compared result = compare(image, bytes);

        converted += result.ours == FontError::None ? 1 : 0;
        refused += result.ours != FontError::None ? 1 : 0;
        takenRefused += result.takenRefused ? 1 : 0;

        if (!result.same && different++ == 0)
        {
            first = what + ": " + result.difference;
        }
    };

    for (int i = 0; i < 3000; ++i)
    {
        const int kind = static_cast<int>(random.next() % 7);

        run(madeFont(random, kind), "font " + std::to_string(i) + " of kind " + std::to_string(kind));
    }

    // Every size up to 8 bytes with either byte 0.
    for (size_t size = 0; size <= 8; ++size)
    {
        for (const uint8_t zero : {uint8_t{0}, uint8_t{1}})
        {
            std::vector<uint8_t> bytes(size, 0);

            if (size > 0)
            {
                bytes[0] = zero;
            }

            run(bytes, std::to_string(size) + " bytes");
        }
    }

    // What the original takes and data refuses: no rows, no columns, a head whose 32-bit size wraps to the file's.
    run(rowsFont(random, 0), "the older form without rows");

    std::vector<uint8_t> empty = glyphsFont(random, 0, 4);

    run(empty, "the drawing form without columns");
    empty = glyphsFont(random, 8, 0);
    run(empty, "the drawing form without rows");

    for (const uint32_t width : {0xFFF9u, 0xFFFFu, 0x7FF9u})
    {
        std::vector<uint8_t> wrapped = glyphsFont(random, 1, 1);

        wrapped.resize(6);
        put16(wrapped, 2, width);
        put16(wrapped, 4, width >= 0xFFF9u ? 0x800 : 0x1000);
        run(wrapped, "the wrapped head of width " + std::to_string(width));
    }

    std::vector<uint8_t> large = glyphsFont(random, 1, 1);

    put16(large, 2, 0xFFFF);
    put16(large, 4, 0x801);
    large.resize(wrappedSize(large), 0x5A);
    run(large, "a head that wraps to 2 MB");
    MESSAGE("fonts made here: " << converted << " converted, " << refused << " refused, " << takenRefused
                                << " of them taken by the original");
    CHECK(converted > 500);
    CHECK(refused > 500);
    CHECK(takenRefused == 9);
    CHECK_MESSAGE(different == 0, different << " differ, the first: " << first);
}
