// The check of a capture (ctest, with the game): the BMP the program wrote equals the picture as data converts it,
// pixel for pixel through the frame's palette; or a window flight's capture equals a frame its headless twin wrote, the
// frame's indices through the frame's own palette (.claude/docs/app.md "Tests").
//   reborn_capture_check <game folder> <picture: SWnn.IMG or SU27.PCX> <capture.bmp>
//   reborn_capture_check --frame <frame.bmp> <capture.bmp>
// Its own reader of the BMP, independent of the program's writer: a 24-bit BI_RGB file, the bottom row first.
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/Frame.h"
#include "data/FsimTables.h"
#include "data/Library.h"
#include "data/Palette.h"
#include "data/Pcx.h"
#include "data/Picture.h"
#include "data/TimeOfDay.h"
#include "sim/TimeOfDay.h"

#include <array>
#include <cstdint>
#include <cstdio>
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

int main(int argc, char** argv)
{
    if (argc != 4)
    {
        std::fprintf(stderr, "Usage: reborn_capture_check <game folder> <SWnn.IMG or SU27.PCX> <capture.bmp>\n"
                             "       reborn_capture_check --frame <frame.bmp> <capture.bmp>\n");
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
