// The check of a capture (ctest, with the game): the BMP the program wrote equals the picture as data converts it,
// pixel for pixel through the frame's palette; or a window flight's capture equals a frame its headless twin wrote, the
// frame's indices through the frame's own palette; or the report key's files: the modern picture's PNG of the window's
// size, classic flat's PNG the frame's picture through its palette (.claude/docs/app.md "Tests").
//   reborn_capture_check <game folder> <picture: SWnn.IMG or SU27.PCX> <capture.bmp>
//   reborn_capture_check --frame <frame.bmp> <capture.bmp>
//   reborn_capture_check --near <one.png> <other.png>
//   reborn_capture_check --report <modern.png> <width> <height> <classic.png> <frame.bmp>
//   reborn_capture_check --unmarked <menu.bmp>
//   reborn_capture_check --beside <x> <one.bmp> <other.bmp>
// Its own readers, independent of the program's writers: the BMP a 24-bit BI_RGB file, the bottom row first; the PNG
// 8-bit RGB in stored deflate blocks (what the program writes), its CRCs and Adler-32 checked.
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/Frame.h"
#include "data/FsimTables.h"
#include "data/Library.h"
#include "data/Palette.h"
#include "data/Pcx.h"
#include "data/Picture.h"
#include "data/TimeOfDay.h"
#include "sim/TimeOfDay.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

using namespace reborn::data;

namespace
{
std::optional<std::vector<uint8_t>> readFile(const std::string& path)
{
    std::FILE* file = std::fopen(path.c_str(), "rb");

    if (file == nullptr)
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

uint32_t get32(const std::vector<uint8_t>& b, size_t at)
{
    return static_cast<uint32_t>(b[at]) | static_cast<uint32_t>(b[at + 1]) << 8 |
           static_cast<uint32_t>(b[at + 2]) << 16 | static_cast<uint32_t>(b[at + 3]) << 24;
}

uint16_t get16(const std::vector<uint8_t>& b, size_t at)
{
    return static_cast<uint16_t>(b[at] | b[at + 1] << 8);
}

struct Expected
{
    int32_t width = 0;
    int32_t height = 0;
    std::vector<Rgb> pixels; // row after row from the top
};

bool endsWithNoCase(const std::string& text, const char* end)
{
    const std::string tail(end);

    if (text.size() < tail.size())
    {
        return false;
    }

    for (size_t i = 0; i < tail.size(); ++i)
    {
        char c = text[text.size() - tail.size() + i];

        c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;

        if (c != tail[i])
        {
            return false;
        }
    }

    return true;
}
} // namespace

// A frame's final picture through its own palette.
bool frameExpected(const std::string& path, Expected& expected)
{
    const std::optional<std::vector<uint8_t>> bytes = readFile(path);
    FrameReader reader;

    if (!bytes || reader.open(*bytes) != FrameError::None)
    {
        std::fprintf(stderr, "%s: not a frame\n", path.c_str());
        return false;
    }

    expected.width = static_cast<int32_t>(reader.width());
    expected.height = static_cast<int32_t>(reader.height());

    for (uint32_t y = 0; y < reader.height(); ++y)
    {
        for (uint32_t x = 0; x < reader.width(); ++x)
        {
            expected.pixels.push_back(reader.colour(reader.frame().at(x, y)));
        }
    }

    return true;
}

namespace
{
uint32_t big32(const std::vector<uint8_t>& b, size_t at)
{
    return static_cast<uint32_t>(b[at]) << 24 | static_cast<uint32_t>(b[at + 1]) << 16 |
           static_cast<uint32_t>(b[at + 2]) << 8 | b[at + 3];
}

uint32_t crcOf(const uint8_t* bytes, size_t size)
{
    uint32_t c = 0xFFFFFFFFu;

    for (size_t i = 0; i < size; ++i)
    {
        c ^= bytes[i];

        for (int k = 0; k < 8; ++k)
        {
            c = (c & 1) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        }
    }

    return c ^ 0xFFFFFFFFu;
}

// A PNG as the program writes it (8-bit RGB, unfiltered rows in stored blocks), its pixels from the top; false with
// the reason printed.
bool readPng(const std::string& path, Expected& picture)
{
    const std::optional<std::vector<uint8_t>> file = readFile(path);
    static const uint8_t signature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};

    if (!file || file->size() < 8 || std::memcmp(file->data(), signature, 8) != 0)
    {
        std::fprintf(stderr, "%s: not a PNG\n", path.c_str());
        return false;
    }

    const std::vector<uint8_t>& b = *file;
    std::vector<uint8_t> stream;
    size_t at = 8;
    bool ended = false;

    while (at + 12 <= b.size() && !ended)
    {
        const uint32_t length = big32(b, at);

        if (at + 12 + length > b.size() || crcOf(&b[at + 4], 4 + size_t{length}) != big32(b, at + 8 + length))
        {
            std::fprintf(stderr, "%s: a chunk's CRC or length is wrong at %zu\n", path.c_str(), at);
            return false;
        }

        const std::string type(reinterpret_cast<const char*>(&b[at + 4]), 4);

        if (type == "IHDR")
        {
            picture.width = static_cast<int32_t>(big32(b, at + 8));
            picture.height = static_cast<int32_t>(big32(b, at + 12));

            if (b[at + 16] != 8 || b[at + 17] != 2 || b[at + 20] != 0)
            {
                std::fprintf(stderr, "%s: not 8-bit RGB without interlace\n", path.c_str());
                return false;
            }
        }
        else if (type == "IDAT")
        {
            stream.insert(stream.end(), b.begin() + static_cast<std::ptrdiff_t>(at + 8),
                          b.begin() + static_cast<std::ptrdiff_t>(at + 8 + length));
        }
        else if (type == "IEND")
        {
            ended = true;
        }

        at += 12 + length;
    }

    if (!ended || stream.size() < 6 || (stream[0] * 256 + stream[1]) % 31 != 0 || (stream[0] & 0x0F) != 8)
    {
        std::fprintf(stderr, "%s: no end, or not a zlib stream\n", path.c_str());
        return false;
    }

    std::vector<uint8_t> raw;
    size_t z = 2;

    for (bool last = false; !last;)
    {
        if (z + 5 > stream.size() || (stream[z] & 6) != 0)
        {
            std::fprintf(stderr, "%s: a block that is not stored\n", path.c_str());
            return false;
        }

        last = (stream[z] & 1) != 0;

        const size_t len = stream[z + 1] | size_t{stream[z + 2]} << 8;

        if (((stream[z + 3] | size_t{stream[z + 4]} << 8) ^ 0xFFFF) != len || z + 5 + len > stream.size())
        {
            std::fprintf(stderr, "%s: a stored block's length is wrong\n", path.c_str());
            return false;
        }

        raw.insert(raw.end(), stream.begin() + static_cast<std::ptrdiff_t>(z + 5),
                   stream.begin() + static_cast<std::ptrdiff_t>(z + 5 + len));
        z += 5 + len;
    }

    uint32_t a = 1;
    uint32_t s = 0;

    for (const uint8_t v : raw)
    {
        a = (a + v) % 65521;
        s = (s + a) % 65521;
    }

    const size_t rowBytes = static_cast<size_t>(picture.width) * 3 + 1;

    if (z + 4 > stream.size() || big32(stream, z) != (s << 16 | a) || raw.size() != rowBytes * picture.height)
    {
        std::fprintf(stderr, "%s: the Adler-32 or the rows' size is wrong\n", path.c_str());
        return false;
    }

    for (int32_t y = 0; y < picture.height; ++y)
    {
        const uint8_t* row = &raw[static_cast<size_t>(y) * rowBytes];

        if (row[0] != 0)
        {
            std::fprintf(stderr, "%s: a row filtered\n", path.c_str());
            return false;
        }

        for (int32_t x = 0; x < picture.width; ++x)
        {
            picture.pixels.push_back(Rgb{row[1 + 3 * x], row[2 + 3 * x], row[3 + 3 * x]});
        }
    }

    return true;
}

// The report key's files: the modern picture's PNG of the window's size, not of one colour; classic flat's the
// frame's final picture through its palette; the frame read.
int checkReport(char** argv)
{
    Expected modern;
    Expected classic;
    Expected frame;

    if (!readPng(argv[2], modern) || !readPng(argv[5], classic) || !frameExpected(argv[6], frame))
    {
        return 1;
    }

    const int32_t width = std::atoi(argv[3]);
    const int32_t height = std::atoi(argv[4]);
    size_t colours = 0;

    for (const Rgb& c : modern.pixels)
    {
        colours += c == modern.pixels[0] ? 0 : 1;
    }

    if (modern.width != width || modern.height != height || colours == 0)
    {
        std::fprintf(stderr, "%s: %d x %d (the window %d x %d), %zu pixels not the first's colour\n", argv[2],
                     modern.width, modern.height, width, height, colours);

        return 1;
    }

    size_t differ = 0;

    if (classic.width != frame.width || classic.height != frame.height)
    {
        std::fprintf(stderr, "%s: %d x %d, the frame %d x %d\n", argv[5], classic.width, classic.height, frame.width,
                     frame.height);

        return 1;
    }

    for (size_t i = 0; i < frame.pixels.size(); ++i)
    {
        differ += classic.pixels[i] == frame.pixels[i] ? 0 : 1;
    }

    std::printf("The report: the modern picture %d x %d; classic flat's %d x %d, %zu pixels differ from its frame\n",
                modern.width, modern.height, classic.width, classic.height, differ);

    return differ == 0 ? 0 : 1;
}
} // namespace

// Two pictures of the same moment drawn by another set of GL's objects: no channel farther apart than `kNear`, in at
// most `kNearPixels` pixels (a glyph's place in the atlas moves the rounding of its edges).
int checkNear(const std::string& one, const std::string& other)
{
    constexpr int kNear = 8;
    constexpr size_t kNearPixels = 1000;
    Expected a;
    Expected b;

    if (!readPng(one, a) || !readPng(other, b))
    {
        return 1;
    }

    if (a.width != b.width || a.height != b.height || a.pixels.size() != b.pixels.size())
    {
        std::fprintf(stderr, "the pictures' sizes differ\n");
        return 1;
    }

    size_t differ = 0;
    int most = 0;

    for (size_t i = 0; i < a.pixels.size(); ++i)
    {
        const Rgb& p = a.pixels[i];
        const Rgb& q = b.pixels[i];
        const int apart = std::max({std::abs(p.r - q.r), std::abs(p.g - q.g), std::abs(p.b - q.b)});

        differ += apart != 0 ? 1 : 0;
        most = std::max(most, apart);
    }

    std::printf("%zu pixels differ, by %d at most\n", differ, most);

    return most <= kNear && differ <= kNearPixels ? 0 : 1;
}

// The menu's aircraft without a country's marking: next to no pure blue, which every marking of the Su-27 has (the
// flag's stripe, the one colour, the display aircraft's paint; .claude/docs/menu.md "The live background").
int checkUnmarked(const char* path)
{
    constexpr size_t kMostBlue = 20; // the smallest marking has over 200 pixels at 1600 x 900, the pilot none so bright
    const std::optional<std::vector<uint8_t>> file = readFile(path);

    if (!file || file->size() < 54 || (*file)[0] != 'B' || (*file)[1] != 'M' || get16(*file, 28) != 24)
    {
        std::fprintf(stderr, "%s: not a BMP of 24 bits\n", path);
        return 1;
    }

    const std::vector<uint8_t>& b = *file;
    const size_t start = get32(b, 10);
    const size_t width = get32(b, 18);
    const size_t height = get32(b, 22);
    const size_t stride = (width * 3 + 3) / 4 * 4;

    if (width == 0 || width > 16384 || height == 0 || height > 16384 || b.size() < start + stride * height)
    {
        std::fprintf(stderr, "%s: cut short\n", path);
        return 1;
    }

    size_t blue = 0;

    for (size_t y = 0; y < height; ++y)
    {
        for (size_t x = 0; x < width; ++x)
        {
            const size_t at = start + y * stride + x * 3;

            blue += b[at] >= 160 && b[at + 1] < 48 && b[at + 2] < 48 ? 1 : 0;
        }
    }

    std::printf("%zu pixels of a marking's blue\n", blue);

    return blue <= kMostBlue ? 0 : 1;
}

// Two pictures from the column `from` on, beside what lies over their left side: 0 the same, 3 another in at least
// `kLeastOther` pixels, 1 neither (or not read).
int checkBeside(const char* from, const char* one, const char* other)
{
    constexpr size_t kLeastOther = 1000;
    const std::optional<std::vector<uint8_t>> a = readFile(one);
    const std::optional<std::vector<uint8_t>> b = readFile(other);

    if (!a || !b || a->size() != b->size() || a->size() < 54 || get16(*a, 28) != 24 ||
        !std::equal(a->begin(), a->begin() + 54, b->begin()))
    {
        std::fprintf(stderr, "%s, %s: not two BMPs of 24 bits and one size\n", one, other);
        return 1;
    }

    const size_t start = get32(*a, 10);
    const size_t width = get32(*a, 18);
    const size_t stride = (width * 3 + 3) / 4 * 4;
    size_t differ = 0;

    for (size_t row = start; row + stride <= a->size(); row += stride)
    {
        for (size_t x = static_cast<size_t>(std::atoi(from)); x < width; ++x)
        {
            differ += std::memcmp(a->data() + row + x * 3, b->data() + row + x * 3, 3) != 0 ? 1 : 0;
        }
    }

    std::printf("%zu pixels differ from the column %s on\n", differ, from);

    return differ == 0 ? 0 : differ >= kLeastOther ? 3 : 1;
}

int main(int argc, char** argv)
{
    if (argc == 5 && std::string(argv[1]) == "--beside")
    {
        return checkBeside(argv[2], argv[3], argv[4]);
    }

    if (argc == 3 && std::string(argv[1]) == "--unmarked")
    {
        return checkUnmarked(argv[2]);
    }

    if (argc == 4 && std::string(argv[1]) == "--near")
    {
        return checkNear(argv[2], argv[3]);
    }

    if (argc == 7 && std::string(argv[1]) == "--report")
    {
        return checkReport(argv);
    }

    if (argc != 4)
    {
        std::fprintf(stderr, "Usage: reborn_capture_check <game folder> <SWnn.IMG or SU27.PCX> <capture.bmp>\n"
                             "       reborn_capture_check --frame <frame.bmp> <capture.bmp>\n"
                             "       reborn_capture_check --report <modern.png> <width> <height> <classic.png> "
                             "<frame.bmp>\n"
                             "       reborn_capture_check --unmarked <menu.bmp>\n"
                             "       reborn_capture_check --beside <x> <one.bmp> <other.bmp>\n");

        return 2;
    }

    const std::string game = argv[1];
    const std::string name = argv[2];
    const std::optional<std::vector<uint8_t>> bmp = readFile(argv[3]);

    if (!bmp)
    {
        std::fprintf(stderr, "cannot read %s\n", argv[3]);
        return 1;
    }

    // The picture as data converts it, through the frame's palette; or the frame's.
    Expected expected;
    const std::optional<std::vector<uint8_t>> fsim =
        game == "--frame" ? std::optional<std::vector<uint8_t>>(std::vector<uint8_t>()) : readFile(game + "/FSIM.LBB");
    const std::optional<std::vector<uint8_t>> file =
        game == "--frame" ? std::optional<std::vector<uint8_t>>(std::vector<uint8_t>()) : readFile(game + "/" + name);

    if (!fsim || !file)
    {
        std::fprintf(stderr, "cannot read FSIM.LBB or %s\n", name.c_str());
        return 1;
    }

    const std::optional<GamePalette> palette = game == "--frame" ? std::nullopt : readGamePalette(*fsim);

    if (game != "--frame" && !palette)
    {
        std::fprintf(stderr, "no palette in FSIM.LBB\n");
        return 1;
    }

    if (game == "--frame")
    {
        if (!frameExpected(name, expected))
        {
            return 1;
        }
    }
    else if (endsWithNoCase(name, ".PCX"))
    {
        PcxPicture picture;
        std::array<Rgb, 256> colours{};
        std::vector<uint8_t> pixels;

        if (picture.open(*file) == PcxError::None)
        {
            pixels.resize(static_cast<size_t>(picture.width()) * picture.height());
        }

        if (pixels.empty() || picture.decode(pixels, colours) != PcxError::None)
        {
            std::fprintf(stderr, "%s does not decode\n", name.c_str());
            return 1;
        }

        const FramePalette frame = pcxFramePalette(colours);

        expected.width = picture.width();
        expected.height = picture.height();

        for (const uint8_t pixel : pixels)
        {
            expected.pixels.push_back(frame[pcxFrameIndex(pixel)]);
        }
    }
    else
    {
        std::vector<uint8_t> bytes = *file;
        Picture picture;

        if (picture.open(bytes) != PictureError::None)
        {
            std::fprintf(stderr, "%s does not open\n", name.c_str());
            return 1;
        }

        // A cockpit picture: its first mapping, then the cockpit's light by day; its gaps frame index 0. Its colours
        // with the day's colours at noon (the time of day's keys from FS.LBB).
        picture.remap(*palette, {});
        picture.remap(*palette, kCockpitDayLight);

        std::vector<uint8_t> pixels(static_cast<size_t>(picture.width()) * picture.height(), 0);

        picture.expand(pixels, {});

        const std::optional<std::vector<uint8_t>> fs = readFile(game + "/FS.LBB");
        const std::optional<TimeOfDayTables> tables = readTimeOfDayTables(*fsim);
        const std::optional<TrigTableData> trig = readTrigTables(*fsim);
        Library library;

        if (!fs || !tables || !trig || library.open(*fs) != LibraryError::None)
        {
            std::fprintf(stderr, "no time of day's tables in FSIM.LBB or no FS.LBB\n");
            return 1;
        }

        std::array<TimeKeyRecord, kTimeKeys> keys{};

        for (size_t i = 0; i < keys.size(); ++i)
        {
            const std::optional<LibraryEntry> entry = library.find(timeKeyName(tables->keys[i]));
            std::vector<uint8_t> keyBytes(entry ? entry->size : 0);
            const std::optional<TimeKeyRecord> key =
                entry && library.read(*entry, keyBytes) == LibraryRead::Ok ? readTimeKey(keyBytes) : std::nullopt;

            if (!key)
            {
                std::fprintf(stderr, "a key of the time of day is not in FS.LBB\n");
                return 1;
            }

            keys[i] = *key;
        }

        const FramePalette frame =
            reborn::sim::paletteAt(*palette, *tables, keys.data(), *trig, reborn::sim::kNoonSteps).framePalette();

        expected.width = picture.width();
        expected.height = picture.height();

        for (const uint8_t pixel : pixels)
        {
            expected.pixels.push_back(frame[pixel]);
        }
    }

    // The capture: 'BM', the pixels' offset, a BITMAPINFOHEADER of 24 bits, not compressed, the bottom row first.
    const std::vector<uint8_t>& b = *bmp;

    if (b.size() < 54 || b[0] != 'B' || b[1] != 'M' || get32(b, 2) != b.size() || get32(b, 14) != 40 ||
        get16(b, 26) != 1 || get16(b, 28) != 24 || get32(b, 30) != 0)
    {
        std::fprintf(stderr, "%s: not a BMP of 24 bits as the program writes it\n", argv[3]);
        return 1;
    }

    const int32_t width = static_cast<int32_t>(get32(b, 18));
    const int32_t height = static_cast<int32_t>(get32(b, 22));
    const size_t offset = get32(b, 10);
    const size_t rowBytes = (static_cast<size_t>(width) * 3 + 3) & ~static_cast<size_t>(3);

    if (width != expected.width || height != expected.height || offset + rowBytes * height != b.size())
    {
        std::fprintf(stderr, "%s: %d x %d, the picture is %d x %d\n", argv[3], width, height, expected.width,
                     expected.height);

        return 1;
    }

    size_t differ = 0;

    for (int32_t y = 0; y < height; ++y)
    {
        const size_t row = offset + static_cast<size_t>(height - 1 - y) * rowBytes;

        for (int32_t x = 0; x < width; ++x)
        {
            const Rgb shown{b[row + x * 3 + 2], b[row + x * 3 + 1], b[row + x * 3]};
            const Rgb& want = expected.pixels[static_cast<size_t>(y) * width + x];

            if (!(shown == want))
            {
                if (differ < 5)
                {
                    std::fprintf(stderr, "(%d, %d): %d %d %d, the picture's %d %d %d\n", x, y, shown.r, shown.g,
                                 shown.b, want.r, want.g, want.b);
                }

                ++differ;
            }
        }
    }

    std::printf("%s: %d x %d, %zu pixels differ from the converted picture\n", name.c_str(), width, height, differ);

    return differ == 0 ? 0 : 1;
}
