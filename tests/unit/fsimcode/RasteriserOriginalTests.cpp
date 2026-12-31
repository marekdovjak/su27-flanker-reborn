// render/classic's rasteriser against the original's software driver, its routines run from the player's FSIM.LBB
// (Windows x86, with the game folder given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): every
// drawing routine with its drawing state set by the test, over millions of random calls, the frames compared byte
// for byte (.claude/docs/render-classic.md "Tests").
//
// Each worker thread maps an image of its own (the routines keep their state in the image's globals) and draws into
// a frame of its own inside a reservation without access, so that a write of the original far outside the frame
// faults instead of landing elsewhere. Calls run in batches; after each batch the two frames are compared.
#include "data/Font.h"
#include "data/Library.h"
#include "render/classic/Rasteriser.h"
#include "unit/fsimcode/OriginalImage.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

using namespace reborn::render::classic;
using reborn::test::OriginalImage;
using reborn::test::OriginalResult;

extern "C" size_t __cdecl rebornTestStrlen(const char* text)
{
    return std::strlen(text);
}

namespace
{
// The software driver's routines in SCE 1.5's FSIM.LBB, all cdecl.
constexpr uint32_t kPixel = 0x45BE85;         // (x, y, colour)
constexpr uint32_t kReadPixel = 0x45BE96;     // (x, y), the pixel in eax
constexpr uint32_t kLine = 0x45BEA3;          // (x1, y1, x2, y2), the target's pixels, unclipped
constexpr uint32_t kLineClipped = 0x45BEEB;   // (x1, y1, x2, y2)
constexpr uint32_t kPolygon = 0x45BEB8;       // (count, corners)
constexpr uint32_t kSymbol = 0x45BEC5;        // (symbol, x, y)
constexpr uint32_t kText = 0x45BED6;          // (x, y, characters, count)
constexpr uint32_t kPolyline = 0x45B6DD;      // (count, points, closed)
constexpr uint32_t kThickLine = 0x45B776;     // (x1, y1, x2, y2, width)
constexpr uint32_t kRectangle = 0x45B85B;     // (x1, y1, x2, y2)
constexpr uint32_t kTextBox = 0x45B8B5;       // (x, y, characters, length)
constexpr uint32_t kClipRect = 0x45BABC;      // (x1, y1, x2, y2), not empty in eax
constexpr uint32_t kPicture = 0x45BB6B;       // (picture, x, y)
constexpr uint32_t kSmoothPolygon = 0x43AD02; // (count, corners, colours)
constexpr uint32_t kPoints = 0x43AD23;        // (count, points, symbol)
constexpr uint32_t kMarkers = 0x43AD7A;       // (count, points, colour)
// The drawing state.
constexpr uint32_t kTargetAddress = 0x47E290;
constexpr uint32_t kStrideAddress = 0x47E298;
constexpr uint32_t kCentreXAddress = 0x47E2A2;
constexpr uint32_t kCentreYAddress = 0x47E2A4;
constexpr uint32_t kClipAddress = 0x47E2A6;
constexpr uint32_t kColourAddress = 0x47E2AE;
constexpr uint32_t kColour2Address = 0x47E2AF;
constexpr uint32_t kBitmapModeAddress = 0x47E2B0;
constexpr uint32_t kFillModeAddress = 0x47E2B2;
constexpr uint32_t kPatternAddress = 0x47E2B4;
constexpr uint32_t kFontAddress = 0x47E2B8;
constexpr uint32_t kStrlenImport = 0x51C49C;

class Random
{
public:
    explicit Random(uint32_t seed) : state_(seed != 0 ? seed : 0x9E3779B9u) {}
    uint32_t next()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;

        return state_;
    }

    // lo..hi inclusive.
    int32_t range(int32_t lo, int32_t hi)
    {
        return lo + static_cast<int32_t>(next() % static_cast<uint32_t>(hi - lo + 1));
    }

    bool chance(uint32_t percent)
    {
        return next() % 100 < percent;
    }

    uint32_t state() const
    {
        return state_;
    }

private:
    uint32_t state_;
};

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

constexpr size_t kPadding = 1024; // zero bytes after every symbol, picture, text and font: the original reads past
// Zero bytes before and after each font: after a glyph wider than 32 pixels the original's next glyphs advance their
// rows by less than a row, even backwards, and read before the font (render-classic.md "Symbols and text").
constexpr size_t kFontMargin = 65536;

// The game's converted fonts and its pictures, read once.
struct GameData
{
    std::vector<std::vector<uint8_t>> fonts;
    std::vector<std::vector<uint8_t>> pictures;
    std::string error;
};

const GameData& gameData()
{
    static const GameData* loaded = []
    {
        GameData* data = new GameData;
        const std::string folder = reborn::test::gameFolder();

        if (folder.empty())
        {
            data->error = "no game folder (REBORN_GAME_DIR)";
            return data;
        }

        for (int i = 0; i < 8; ++i)
        {
            std::optional<std::vector<uint8_t>> bytes = readFile(folder + "/SW0" + std::to_string(i) + ".IMG");

            if (!bytes)
            {
                data->error = "SW0" + std::to_string(i) + ".IMG cannot be read";
                return data;
            }

            bytes->resize(bytes->size() + kPadding);
            data->pictures.push_back(std::move(*bytes));
        }

        const std::optional<std::vector<uint8_t>> fs = readFile(folder + "/FS.LBB");
        reborn::data::Library library;

        if (!fs || library.open(*fs) != reborn::data::LibraryError::None)
        {
            data->error = "FS.LBB cannot be read";
            return data;
        }

        for (uint16_t i = 0; i < library.count(); ++i)
        {
            const reborn::data::LibraryEntry entry = library.entry(i);
            const std::string_view name = entry.nameView();

            if (name.size() <= 4)
            {
                continue;
            }

            std::vector<uint8_t> bytes(entry.size);

            library.read(entry, bytes);

            if (name.substr(name.size() - 4) == ".img")
            {
                bytes.resize(bytes.size() + kPadding);
                data->pictures.push_back(std::move(bytes));
            }
            else if (name.substr(name.size() - 4) == ".fnt")
            {
                reborn::data::Font font;

                if (font.open(bytes) == reborn::data::FontError::None)
                {
                    std::vector<uint8_t> drawing(font.convertedSize() + kPadding);

                    if (font.convert(drawing) == reborn::data::FontError::None)
                    {
                        data->fonts.push_back(std::move(drawing));
                    }
                }
            }
        }

        if (data->fonts.size() != 5)
        {
            data->error = "FS.LBB's five fonts not found";
        }

        return data;
    }();

    return *loaded;
}

// A font made here: random glyph bits, of any width and height (0 too: the original's division by the width).
std::vector<uint8_t> makeFont(Random& random, uint16_t width, uint16_t height)
{
    const size_t rowBytes = (size_t{width} + 7) / 8;
    std::vector<uint8_t> font(6 + 256 * rowBytes * height + kPadding);

    font[0] = 1;
    font[2] = static_cast<uint8_t>(width);
    font[3] = static_cast<uint8_t>(width >> 8);
    font[4] = static_cast<uint8_t>(height);
    font[5] = static_cast<uint8_t>(height >> 8);

    for (size_t i = 6; i + kPadding < font.size(); ++i)
    {
        font[i] = static_cast<uint8_t>(random.next());
    }

    return font;
}

enum class Kind : uint8_t
{
    Pixel,
    ReadPixel,
    Line,
    LineClipped,
    Polyline,
    ThickLine,
    Polygon,
    Rectangle,
    SmoothPolygon,
    Points,
    Markers,
    Symbol,
    Text,
    TextBox,
    Picture,
    ClipRect,
};

const char* kindName(Kind kind)
{
    static const char* const names[] = {"pixel",   "readPixel", "line",          "lineClipped", "polyline", "thickLine",
                                        "polygon", "rectangle", "smoothPolygon", "points",      "markers",  "symbol",
                                        "text",    "textBox",   "picture",       "clipRect"};

    return names[static_cast<size_t>(kind)];
}

// The drawing state of a call; the target's stride and height are the batch's.
struct State
{
    int16_t centreX = 0;
    int16_t centreY = 0;
    ClipRect clip;
    uint8_t colour = 0;
    uint8_t colour2 = 0;
    uint16_t bitmapMode = 0;
    bool setFillMode = true;
    uint8_t fillMode = 0;
    std::array<uint8_t, 8> pattern{};
    int font = 0; // the worker's font
};

struct Call
{
    Kind kind = Kind::Pixel;
    State state;
    std::array<int32_t, 5> a{};
    std::vector<Corner> corners;
    std::vector<uint8_t> bytes; // a symbol, a picture or a text, with padding
};

// What a kind of call draws: its arguments made from the random generator.
using Generator = void (*)(Random& random, Call& call, uint16_t width, uint16_t height, size_t fonts);

int16_t coordinate(Random& random, int32_t extent, int32_t centre)
{
    // Mostly near the frame, sometimes far (up to the 16-bit sums the original does not wrap).
    if (random.chance(80))
    {
        return static_cast<int16_t>(random.range(-40, extent + 40) - centre);
    }

    if (random.chance(80))
    {
        return static_cast<int16_t>(random.range(-1000, extent + 1000) - centre);
    }

    return static_cast<int16_t>(random.range(-15000, 15000) - centre);
}

void makeState(Random& random, State& state, uint16_t width, uint16_t height, size_t fonts)
{
    state.centreX = random.chance(50) ? int16_t{320} : static_cast<int16_t>(random.range(-100, width + 100));
    state.centreY = random.chance(50) ? int16_t{240} : static_cast<int16_t>(random.range(-100, height + 100));

    const uint32_t shape = random.next() % 100;

    if (shape < 25)
    {
        state.clip = {0, 0, static_cast<int16_t>(width - 1), static_cast<int16_t>(height - 1)};
    }
    else if (shape < 90)
    {
        const int16_t x1 = static_cast<int16_t>(random.range(-16, width - 1));
        const int16_t y1 = static_cast<int16_t>(random.range(0, height - 1));

        state.clip = {x1, y1, static_cast<int16_t>(random.range(x1, width + 15)),
                      static_cast<int16_t>(random.range(y1, height + 15))};
    }
    else
    {
        // Thin, empty or inverted.
        const int16_t x1 = static_cast<int16_t>(random.range(-16, width + 15));
        const int16_t y1 = static_cast<int16_t>(random.range(0, height + 15));

        state.clip = {x1, y1, static_cast<int16_t>(x1 + random.range(-3, 3)),
                      static_cast<int16_t>(std::max(0, y1 + random.range(-3, 3)))};
    }

    state.colour = static_cast<uint8_t>(random.next());
    state.colour2 = random.chance(20) ? state.colour : static_cast<uint8_t>(random.next());
    state.bitmapMode = random.chance(70) ? uint16_t{0} : static_cast<uint16_t>(random.next() & 0xFFFF);
    state.setFillMode = random.chance(90);
    state.fillMode = random.chance(85) ? static_cast<uint8_t>(random.range(0, 7)) : static_cast<uint8_t>(random.next());

    const uint32_t patternKind = random.next() % 4;

    for (uint8_t& row : state.pattern)
    {
        row = patternKind == 0 ? uint8_t{0} : patternKind == 1 ? uint8_t{0xFF} : static_cast<uint8_t>(random.next());
    }

    state.font = fonts == 0 ? 0 : static_cast<int>(random.next() % fonts);
}

void makeCorners(Random& random, Call& call, int32_t count, uint16_t width, uint16_t height)
{
    const State& s = call.state;

    call.corners.clear();

    // Around a point, within a radius; some corners repeated, on a row or a column.
    const int32_t radius = std::array<int32_t, 6>{3, 12, 60, 250, 900, 6000}[random.next() % 6];
    const int32_t centreX = random.range(-radius / 2, width + radius / 2) - s.centreX;
    const int32_t centreY = random.range(-radius / 2, height + radius / 2) - s.centreY;

    for (int32_t i = 0; i < count; ++i)
    {
        Corner corner{static_cast<int16_t>(centreX + random.range(-radius, radius)),
                      static_cast<int16_t>(centreY + random.range(-radius, radius))};

        if (!call.corners.empty() && random.chance(10))
        {
            const Corner& before = call.corners.back();

            corner = random.chance(50) ? before
                                       : (random.chance(50) ? Corner{corner.x, before.y} : Corner{before.x, corner.y});
        }

        call.corners.push_back(corner);
    }
}

void makeSymbol(Random& random, std::vector<uint8_t>& bytes)
{
    const uint16_t width = static_cast<uint16_t>(random.chance(80) ? random.range(1, 40) : random.range(1, 200));
    const uint16_t height = static_cast<uint16_t>(random.chance(90) ? random.range(1, 30) : random.range(0, 80));
    const uint16_t rowBytes = static_cast<uint16_t>((width + 7) / 8 + (random.chance(80) ? 0 : random.range(0, 5)));
    const bool prepared = random.chance(30);

    bytes.assign(10 + size_t{height} * rowBytes + kPadding, 0);

    const auto put16 = [&](size_t at, uint16_t value)
    {
        bytes[at] = static_cast<uint8_t>(value);
        bytes[at + 1] = static_cast<uint8_t>(value >> 8);
    };

    put16(0, width);
    put16(2, static_cast<uint16_t>(height | (prepared ? 0x8000 : 0)));
    put16(4, static_cast<uint16_t>(random.range(-10, width + 10)));
    put16(6, static_cast<uint16_t>(random.range(-10, height + 10)));
    put16(8, rowBytes);

    const uint32_t density = random.next() % 4;

    for (size_t i = 10; i + kPadding < bytes.size(); ++i)
    {
        const uint32_t value = random.next();

        bytes[i] = static_cast<uint8_t>(density == 0 ? 0xFF : density == 1 ? (value & (value >> 8)) : value);
    }
}

void makePicture(Random& random, std::vector<uint8_t>& bytes)
{
    const uint32_t form = random.chance(95) ? random.next() % 3 : random.next() % 6;
    const uint16_t width = static_cast<uint16_t>(random.chance(85) ? random.range(1, 80) : random.range(0, 300));
    const uint16_t height = static_cast<uint16_t>(random.chance(85) ? random.range(1, 60) : random.range(0, 200));
    const uint16_t colours = static_cast<uint16_t>(random.chance(95) ? random.range(0, 20) : random.range(250, 300));

    bytes.clear();

    const auto put16 = [&](uint16_t value)
    {
        bytes.push_back(static_cast<uint8_t>(value));
        bytes.push_back(static_cast<uint8_t>(value >> 8));
    };

    const auto put32 = [&](size_t at, uint32_t value)
    {
        for (int i = 0; i < 4; ++i)
        {
            bytes[at + i] = static_cast<uint8_t>(value >> (8 * i));
        }
    };

    put16(static_cast<uint16_t>((random.chance(97) ? 0x49 : random.range(0, 255)) | (form << 8)));
    put16(width);
    put16(height);

    if (form != 0)
    {
        put16(static_cast<uint16_t>(random.range(-20, width + 20)));
        put16(static_cast<uint16_t>(random.range(-20, height + 20)));
        put16(colours);

        for (uint32_t i = 0; i < (colours < 256 ? colours : 0u) * 4; ++i)
        {
            bytes.push_back(static_cast<uint8_t>(random.next()));
        }
    }

    if (form == 0 || form == 1)
    {
        for (uint32_t i = 0; i < uint32_t{width} * height; ++i)
        {
            bytes.push_back(static_cast<uint8_t>(random.next()));
        }
    }
    else if (form == 2)
    {
        const size_t table = bytes.size();

        bytes.resize(table + (size_t{height} + 1) * 4);

        for (uint32_t row = 0; row < height; ++row)
        {
            put32(table + row * 4, static_cast<uint32_t>(bytes.size()));

            const size_t runsAt = bytes.size();

            put16(0);

            uint16_t runs = 0;
            int32_t x = 0;
            const int32_t wanted = random.range(0, 5);

            for (int32_t r = 0; r < wanted; ++r)
            {
                // Mostly inside the width, sometimes past it (the original cuts them there).
                const int32_t limit = random.chance(90) ? std::max(0, width - x) : width + 20;
                const uint16_t gap = static_cast<uint16_t>(random.range(0, std::max(0, limit / 2)));
                const uint16_t length = static_cast<uint16_t>(random.range(0, std::max(0, limit - gap)));

                put16(gap);
                put16(length);

                for (uint16_t i = 0; i < length; ++i)
                {
                    bytes.push_back(static_cast<uint8_t>(random.next()));
                }

                x += gap + length;
                ++runs;
            }

            bytes[runsAt] = static_cast<uint8_t>(runs);
            bytes[runsAt + 1] = static_cast<uint8_t>(runs >> 8);
        }

        put32(table + size_t{height} * 4, static_cast<uint32_t>(bytes.size()));
    }

    bytes.resize(bytes.size() + kPadding, 0);
}

// The frames of a worker: the original's inside a reservation without access around it.
class Frames
{
public:
    static constexpr size_t kReserve = 12u << 20;
    static constexpr size_t kFrameAt = 4u << 20;
    static constexpr size_t kBefore = 1u << 20;
    static constexpr size_t kAfter = 4u << 20;
    static constexpr size_t kMax = 1024u * 512u;

    bool create()
    {
        region_ = static_cast<uint8_t*>(VirtualAlloc(nullptr, kReserve, MEM_RESERVE, PAGE_NOACCESS));

        if (region_ == nullptr ||
            VirtualAlloc(region_ + kFrameAt - kBefore, kBefore + kAfter, MEM_COMMIT, PAGE_READWRITE) == nullptr)
        {
            return false;
        }

        mine_.assign(kMax, 0);

        return true;
    }

    ~Frames()
    {
        if (region_ != nullptr)
        {
            VirtualFree(region_, 0, MEM_RELEASE);
        }
    }

    uint8_t* original()
    {
        return region_ + kFrameAt;
    }

    uint8_t* mine()
    {
        return mine_.data();
    }

private:
    uint8_t* region_ = nullptr;
    std::vector<uint8_t> mine_;
};

struct Failures
{
    std::mutex mutex;
    std::vector<std::string> messages;
    std::atomic<uint64_t> calls{0};

    void add(std::string message)
    {
        std::lock_guard<std::mutex> lock(mutex);

        if (messages.size() < 10)
        {
            messages.push_back(std::move(message));
        }
    }

    bool any()
    {
        std::lock_guard<std::mutex> lock(mutex);

        return !messages.empty();
    }
};

std::string describe(const Call& call)
{
    char line[512];
    const State& s = call.state;

    std::snprintf(line, sizeof line,
                  "%s(%d, %d, %d, %d, %d) corners %zu bytes %zu; centre (%d, %d) clip (%d, %d)..(%d, %d) colours %u %u "
                  "bitmap %u fill %s%u pattern %02X%02X%02X%02X%02X%02X%02X%02X font %d",
                  kindName(call.kind), call.a[0], call.a[1], call.a[2], call.a[3], call.a[4], call.corners.size(),
                  call.bytes.size(), s.centreX, s.centreY, s.clip.x1, s.clip.y1, s.clip.x2, s.clip.y2, s.colour,
                  s.colour2, s.bitmapMode, s.setFillMode ? "" : "kept ", s.fillMode, s.pattern[0], s.pattern[1],
                  s.pattern[2], s.pattern[3], s.pattern[4], s.pattern[5], s.pattern[6], s.pattern[7], s.font);

    std::string text = line;

    for (size_t i = 0; i < call.corners.size() && i < 64; ++i)
    {
        std::snprintf(line, sizeof line, " (%d,%d)", call.corners[i].x, call.corners[i].y);
        text += line;
    }

    return text;
}

class Worker
{
public:
    Worker(uint32_t seed, const GameData& game) : random_(seed), game_(game) {}

    bool create(const std::string& fsim, std::string& error)
    {
        if (!image_.load(fsim))
        {
            error = image_.error();
            return false;
        }

        if (!frames_.create())
        {
            error = "no memory for the frames";
            return false;
        }

        const uint32_t strlenAddress = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&rebornTestStrlen));

        std::memcpy(image_.bytesAt(kStrlenImport), &strlenAddress, 4);

        std::vector<std::vector<uint8_t>> fonts = game_.fonts;

        for (int i = 0; i < 12; ++i)
        {
            const uint16_t width = static_cast<uint16_t>(i < 4 ? random_.range(1, 16) : random_.range(1, 48));

            fonts.push_back(makeFont(random_, width, static_cast<uint16_t>(random_.range(1, 20))));
        }

        for (const std::vector<uint8_t>& font : fonts)
        {
            std::vector<uint8_t> margins(kFontMargin + font.size() + kFontMargin, 0);

            std::memcpy(margins.data() + kFontMargin, font.data(), font.size());
            fonts_.push_back(std::move(margins));
        }

        return true;
    }

    // `calls` calls made by the generator, in batches; false after a difference.
    bool run(Generator generate, uint64_t calls, Failures& failures)
    {
        uint64_t done = 0;
        uint32_t batch = 0;

        while (done < calls && !failures.any())
        {
            // The batch's target.
            const uint32_t shape = random_.next() % 100;

            stride_ = shape < 70   ? uint16_t{640}
                      : shape < 80 ? uint16_t{644}
                      : shape < 90 ? uint16_t{1000}
                                   : uint16_t{321};
            height_ = shape < 85 ? uint16_t{480} : static_cast<uint16_t>(random_.range(1, 480));

            const uint32_t previousSize = frameSize_;

            frameSize_ = uint32_t{stride_} * height_;

            if (frameSize_ > previousSize)
            {
                // Past the last batch's target the original wrote and this rasteriser did not: the same again.
                std::memcpy(frames_.mine() + previousSize, frames_.original() + previousSize,
                            frameSize_ - previousSize);
            }

            if (batch % 32 == 0)
            {
                Random noise(random_.next());

                for (uint32_t i = 0; i < Frames::kMax; ++i)
                {
                    frames_.original()[i] = static_cast<uint8_t>(noise.next() >> 24);
                }

                std::memcpy(frames_.mine(), frames_.original(), Frames::kMax);
            }

            const uint32_t width = stride_ < 640 ? stride_ : 640;
            const uint32_t count = static_cast<uint32_t>(std::min<uint64_t>(batchSize(), calls - done));

            batchStates_.clear();

            for (uint32_t i = 0; i < count; ++i)
            {
                batchStates_.push_back(random_.state());

                Call& call = call_;

                call.a = {};
                call.corners.clear();
                call.bytes.clear();
                makeState(random_, call.state, static_cast<uint16_t>(width), height_, fonts_.size());
                generate(random_, call, static_cast<uint16_t>(width), height_, fonts_.size());

                std::string problem;

                if (!runCall(call, problem))
                {
                    failures.add(problem + "\n  call: " + describe(call));
                    return false;
                }
            }

            done += count;
            failures.calls += count;

            if (std::memcmp(frames_.original(), frames_.mine(), frameSize_) != 0)
            {
                uint32_t first = 0;
                uint32_t differ = 0;

                for (uint32_t i = frameSize_; i-- > 0;)
                {
                    if (frames_.original()[i] != frames_.mine()[i])
                    {
                        first = i;
                        ++differ;
                    }
                }

                char line[200];

                std::snprintf(line, sizeof line,
                              "batch %u (target %u x %u): %u pixels differ, the first at %u (x %u, y %u): original %u, "
                              "here %u",
                              batch, stride_, height_, differ, first, first % stride_, first / stride_,
                              frames_.original()[first], frames_.mine()[first]);

                std::string message = line;

                // The batch's calls again (the generator alone), to name them.
                for (uint32_t i = 0; i < count && i < 40; ++i)
                {
                    Random again(batchStates_[i]);
                    Call call;

                    makeState(again, call.state, static_cast<uint16_t>(width), height_, fonts_.size());
                    generate(again, call, static_cast<uint16_t>(width), height_, fonts_.size());
                    message += "\n  " + std::to_string(i) + ": " + describe(call);
                }

                failures.add(message);

                return false;
            }

            ++batch;
        }

        return true;
    }

private:
    // The calls between two comparisons of the frames: REBORN_RASTER_BATCH (1 finds the call that differs), else 48.
    static uint32_t batchSize()
    {
        static const uint32_t size = []
        {
            char value[16] = {};
            size_t length = 0;

            if (getenv_s(&length, value, sizeof value, "REBORN_RASTER_BATCH") == 0 && length > 1)
            {
                return static_cast<uint32_t>(std::max(1, std::atoi(value)));
            }

            return 48u;
        }();

        return size;
    }

    void write16(uint32_t address, uint16_t value)
    {
        std::memcpy(image_.bytesAt(address), &value, 2);
    }

    void write32(uint32_t address, uint32_t value)
    {
        std::memcpy(image_.bytesAt(address), &value, 4);
    }

    uint16_t read16(uint32_t address)
    {
        uint16_t value = 0;

        std::memcpy(&value, image_.bytesAt(address), 2);

        return value;
    }

    static uint32_t address(const void* pointer)
    {
        return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
    }

    void applyState(const State& s)
    {
        pattern_ = s.pattern;
        write32(kTargetAddress, address(frames_.original()));
        write16(kStrideAddress, stride_);
        write16(kCentreXAddress, static_cast<uint16_t>(s.centreX));
        write16(kCentreYAddress, static_cast<uint16_t>(s.centreY));
        write16(kClipAddress, static_cast<uint16_t>(s.clip.x1));
        write16(kClipAddress + 2, static_cast<uint16_t>(s.clip.y1));
        write16(kClipAddress + 4, static_cast<uint16_t>(s.clip.x2));
        write16(kClipAddress + 6, static_cast<uint16_t>(s.clip.y2));
        *image_.bytesAt(kColourAddress) = s.colour;
        *image_.bytesAt(kColour2Address) = s.colour2;
        write16(kBitmapModeAddress, s.bitmapMode);

        if (s.setFillMode)
        {
            write16(kFillModeAddress, s.fillMode);
        }

        write32(kPatternAddress, address(pattern_.data()));

        const std::vector<uint8_t>& font = fonts_[static_cast<size_t>(s.font)];

        write32(kFontAddress, address(font.data() + kFontMargin));

        mine_.setTarget({frames_.mine(), frameSize_, stride_});
        mine_.setViewCentre(s.centreX, s.centreY);
        mine_.setClipRect(s.clip);
        mine_.setColour(s.colour);
        mine_.setColour2(s.colour2);
        mine_.setBitmapMode(s.bitmapMode);

        if (s.setFillMode)
        {
            mine_.setFillMode(s.fillMode);
        }

        mine_.setPattern(pattern_.data());
        mine_.setFont(std::span<const uint8_t>(font).subspan(kFontMargin, font.size() - 2 * kFontMargin));
    }

    uint32_t anomalies() const
    {
        uint32_t total = 0;

        for (size_t i = 0; i < static_cast<size_t>(Anomaly::Count); ++i)
        {
            total += mine_.anomalies(static_cast<Anomaly>(i));
        }

        return total;
    }

    // One call on both sides; false with the problem when they differ in anything but the frame.
    bool runCall(Call& call, std::string& problem)
    {
        applyState(call.state);

        const uint32_t faultsBefore = mine_.anomalies(Anomaly::DivisionFault);
        const uint32_t anomaliesBefore = anomalies();

        for (size_t i = 0; i < static_cast<size_t>(Anomaly::Count); ++i)
        {
            anomaliesByKind_[i] = mine_.anomalies(static_cast<Anomaly>(i));
        }

        const std::array<int32_t, 5>& a = call.a;
        const auto u = [](int32_t value) { return static_cast<uint32_t>(value); };
        std::vector<uint8_t>& originalBytes = originalBytes_;

        originalBytes = call.bytes;

        const uint32_t corners = address(call.corners.data());
        OriginalResult result{0, 0};
        uint32_t mineResult = 0;

        switch (call.kind)
        {
        case Kind::Pixel:
        {
            const uint32_t args[] = {u(a[0]), u(a[1]), u(a[2])};

            result = image_.callStack(kPixel, args, 3);
            mine_.pixel(a[0], a[1], static_cast<uint8_t>(a[2]));

            break;
        }

        case Kind::ReadPixel:
        {
            const uint32_t args[] = {u(a[0]), u(a[1])};

            result = image_.callStack(kReadPixel, args, 2);
            mineResult = mine_.readPixel(a[0], a[1]);

            if (result.exception == 0 && result.eax != mineResult)
            {
                problem = "readPixel: original " + std::to_string(result.eax) + ", here " + std::to_string(mineResult);
                return false;
            }

            break;
        }

        case Kind::Line:
        {
            const uint32_t args[] = {u(a[0]), u(a[1]), u(a[2]), u(a[3])};

            result = image_.callStack(kLine, args, 4);
            mine_.line(a[0], a[1], a[2], a[3]);

            break;
        }

        case Kind::LineClipped:
        {
            const uint32_t args[] = {u(a[0]), u(a[1]), u(a[2]), u(a[3])};

            result = image_.callStack(kLineClipped, args, 4);
            mine_.lineClipped(a[0], a[1], a[2], a[3]);

            break;
        }

        case Kind::Polyline:
        {
            const uint32_t args[] = {u(a[0]), corners, u(a[1])};

            result = image_.callStack(kPolyline, args, 3);
            mine_.polyline(a[0], call.corners, a[1]);

            break;
        }

        case Kind::ThickLine:
        {
            const uint32_t args[] = {u(a[0]), u(a[1]), u(a[2]), u(a[3]), u(a[4])};

            result = image_.callStack(kThickLine, args, 5);
            mine_.thickLine(a[0], a[1], a[2], a[3], a[4]);

            break;
        }

        case Kind::Polygon:
        case Kind::SmoothPolygon:
        {
            if (call.kind == Kind::Polygon)
            {
                const uint32_t args[] = {u(a[0]), corners};

                result = image_.callStack(kPolygon, args, 2);
            }
            else
            {
                const uint32_t args[] = {u(a[0]), corners, 0};

                result = image_.callStack(kSmoothPolygon, args, 3);
            }

            mine_.polygon(a[0], call.corners);

            break;
        }

        case Kind::Rectangle:
        {
            const uint32_t args[] = {u(a[0]), u(a[1]), u(a[2]), u(a[3])};

            result = image_.callStack(kRectangle, args, 4);
            mine_.rectangle(a[0], a[1], a[2], a[3]);

            break;
        }

        case Kind::Points:
        {
            const uint32_t args[] = {u(a[0]), corners, address(originalBytes.data())};

            result = image_.callStack(kPoints, args, 3);
            mine_.points(a[0], call.corners, call.bytes);

            break;
        }

        case Kind::Markers:
        {
            const uint32_t args[] = {u(a[0]), corners, u(a[1])};

            result = image_.callStack(kMarkers, args, 3);
            mine_.markers(a[0], call.corners, static_cast<uint8_t>(a[1]));

            break;
        }

        case Kind::Symbol:
        {
            const uint32_t args[] = {address(originalBytes.data()), u(a[0]), u(a[1])};

            result = image_.callStack(kSymbol, args, 3);
            mine_.symbol(call.bytes, a[0], a[1]);

            break;
        }

        case Kind::Text:
        case Kind::TextBox:
        {
            const uint32_t args[] = {u(a[0]), u(a[1]), address(originalBytes.data()), u(a[2])};

            result = image_.callStack(call.kind == Kind::Text ? kText : kTextBox, args, 4);

            if (call.kind == Kind::Text)
            {
                mine_.text(a[0], a[1], call.bytes, a[2]);
            }
            else
            {
                mine_.textBox(a[0], a[1], call.bytes, a[2]);
            }

            break;
        }

        case Kind::Picture:
        {
            const uint32_t args[] = {address(originalBytes.data()), u(a[0]), u(a[1])};

            result = image_.callStack(kPicture, args, 3);
            mine_.picture(call.bytes, a[0], a[1]);

            break;
        }

        case Kind::ClipRect:
        {
            const uint32_t args[] = {u(a[0]), u(a[1]), u(a[2]), u(a[3])};

            result = image_.callStack(kClipRect, args, 4);

            const bool notEmpty = mine_.narrowClipRect(a[0], a[1], a[2], a[3]);
            const ClipRect& clip = mine_.clipRect();

            if (result.eax != (notEmpty ? 1u : 0u) || read16(kClipAddress) != static_cast<uint16_t>(clip.x1) ||
                read16(kClipAddress + 2) != static_cast<uint16_t>(clip.y1) ||
                read16(kClipAddress + 4) != static_cast<uint16_t>(clip.x2) ||
                read16(kClipAddress + 6) != static_cast<uint16_t>(clip.y2))
            {
                problem = "clipRect: the rectangle or the answer differs";
                return false;
            }

            break;
        }
        }

        const bool divisionFault =
            result.exception == EXCEPTION_INT_DIVIDE_BY_ZERO || result.exception == EXCEPTION_INT_OVERFLOW;

        if (result.exception != 0 && !divisionFault)
        {
            char line[100];

            std::snprintf(line, sizeof line, "the original stopped with exception %08X", result.exception);
            problem = line;

            return false;
        }

        if (divisionFault != (mine_.anomalies(Anomaly::DivisionFault) != faultsBefore))
        {
            problem = divisionFault ? "the original's division faulted, here not"
                                    : "a division fault here, not in the original";

            return false;
        }

        if (!divisionFault && anomalies() != anomaliesBefore)
        {
            problem = "an anomaly here where the original drew:";

            for (size_t i = 0; i < static_cast<size_t>(Anomaly::Count); ++i)
            {
                if (mine_.anomalies(static_cast<Anomaly>(i)) != anomaliesByKind_[i])
                {
                    problem += " kind " + std::to_string(i);
                }
            }

            return false;
        }

        if ((call.kind == Kind::Symbol || call.kind == Kind::Points) && originalBytes != call.bytes)
        {
            problem = "the symbol prepared differently";
            return false;
        }

        if ((call.kind == Kind::Polygon || call.kind == Kind::SmoothPolygon || call.kind == Kind::Rectangle) &&
            read16(kFillModeAddress) != mine_.fillModeWord())
        {
            problem = "the fill mode's word differs: original " + std::to_string(read16(kFillModeAddress)) + ", here " +
                      std::to_string(mine_.fillModeWord());

            return false;
        }

        return true;
    }

    Random random_;
    const GameData& game_;
    OriginalImage image_;
    Frames frames_;
    Rasteriser mine_;
    std::vector<std::vector<uint8_t>> fonts_;
    std::array<uint8_t, 8> pattern_{};
    std::vector<uint8_t> originalBytes_;
    Call call_;
    std::vector<uint32_t> batchStates_;
    std::array<uint32_t, static_cast<size_t>(Anomaly::Count)> anomaliesByKind_{};
    uint16_t stride_ = 640;
    uint16_t height_ = 480;
    uint32_t frameSize_ = 0;
};

#ifdef NDEBUG
constexpr uint64_t kScale = 1;
#else
constexpr uint64_t kScale = 20; // the Debug build compares a twentieth
#endif

// The calls of one kind over all workers; the case fails with the first differences.
void compare(const char* name, Generator generate, uint64_t calls)
{
    const GameData& game = gameData();

    if (!game.error.empty())
    {
        MESSAGE("skipped: " << game.error);
        return;
    }

    const std::string fsim = reborn::test::gameFolder() + "/FSIM.LBB";
    const uint32_t threads = std::max(1u, std::min(8u, std::thread::hardware_concurrency()));
    const uint64_t total = calls / kScale;
    Failures failures;
    std::vector<std::string> errors(threads);
    std::vector<std::thread> pool;
    const auto started = std::chrono::steady_clock::now();

    for (uint32_t t = 0; t < threads; ++t)
    {
        pool.emplace_back(
            [&, t]
            {
                Worker worker(0x1234567u + t * 0x9E3779B9u + static_cast<uint32_t>(std::strlen(name)) * 7919u, game);
                if (!worker.create(fsim, errors[t]))
                {
                    return;
                }
                worker.run(generate, total / threads + (t < total % threads ? 1 : 0), failures);
            });
    }

    for (std::thread& thread : pool)
    {
        thread.join();
    }

    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();

    for (const std::string& error : errors)
    {
        REQUIRE_MESSAGE(error.empty(), error);
    }

    MESSAGE(std::string(name) << ": " << failures.calls.load() << " calls compared in " << seconds << " s");

    for (const std::string& message : failures.messages)
    {
        FAIL_CHECK(message);
    }

    CHECK(failures.calls.load() == total);
}

// The generators of each kind.
void pixelCall(Random& random, Call& call, uint16_t width, uint16_t height, size_t)
{
    call.kind = random.chance(85) ? Kind::Pixel : Kind::ReadPixel;

    State& s = call.state;

    if (call.kind == Kind::ReadPixel)
    {
        // Read inside the target only: past it the original reads whatever lies there.
        // One inverted across x gives a glyph a row of 65,535 pixels, read past the font.
        s.clip.x1 = std::max<int16_t>(s.clip.x1, 0);
        s.clip.x2 = std::max<int16_t>(s.clip.x2, s.clip.x1);
        s.clip.y1 = std::max<int16_t>(s.clip.y1, 0);
        s.clip.x2 = std::min<int16_t>(s.clip.x2, static_cast<int16_t>(width - 1));
        s.clip.y2 = std::min<int16_t>(s.clip.y2, static_cast<int16_t>(height - 1));
    }

    call.a[0] = random.chance(95) ? random.range(-30, width + 30) - s.centreX : static_cast<int32_t>(random.next());
    call.a[1] = random.chance(95) ? random.range(-30, height + 30) - s.centreY : static_cast<int32_t>(random.next());
    call.a[2] = static_cast<int32_t>(random.next());
}

void lineCall(Random& random, Call& call, uint16_t width, uint16_t height, size_t)
{
    const State& s = call.state;
    const uint32_t kind = random.next() % 10;

    if (kind < 3)
    {
        // Unclipped, in the target's pixels: kept inside it, as its callers keep it.
        call.kind = Kind::Line;
        call.a[0] = random.range(0, width - 1);
        call.a[1] = random.range(0, height - 1);
        call.a[2] = random.chance(15) ? call.a[0] : random.range(0, width - 1);
        call.a[3] = random.chance(15) ? call.a[1] : random.range(0, height - 1);

        return;
    }

    call.kind = kind < 8 ? Kind::LineClipped : Kind::ThickLine;
    call.a[0] = coordinate(random, width, s.centreX);
    call.a[1] = coordinate(random, height, s.centreY);
    call.a[2] = random.chance(10) ? call.a[0] : coordinate(random, width, s.centreX);
    call.a[3] = random.chance(10) ? call.a[1] : coordinate(random, height, s.centreY);

    if (random.chance(10))
    {
        // Short.
        call.a[2] = call.a[0] + random.range(-5, 5);
        call.a[3] = call.a[1] + random.range(-5, 5);
    }

    call.a[4] = random.range(-1, 5);
}

void polylineCall(Random& random, Call& call, uint16_t width, uint16_t height, size_t)
{
    const uint32_t kind = random.next() % 10;

    if (kind < 6)
    {
        call.kind = Kind::Polyline;

        const int32_t count = random.range(0, 12);

        makeCorners(random, call, std::max(count, 1), width, height);
        call.a[0] = count;
        call.a[1] = random.chance(50) ? 0 : static_cast<int32_t>(random.next() % 3);
    }
    else
    {
        call.kind = Kind::Markers;

        const int32_t count = random.range(0, 12);

        makeCorners(random, call, std::max(count, 1), width, height);
        call.a[0] = random.chance(95) ? count : -1;
        call.a[1] = static_cast<int32_t>(random.next() & 0xFF);
    }
}

void polygonCall(Random& random, Call& call, uint16_t width, uint16_t height, size_t)
{
    const uint32_t kind = random.next() % 100;

    if (kind < 8)
    {
        call.kind = Kind::Rectangle;

        const State& s = call.state;

        call.a[0] = coordinate(random, width, s.centreX);
        call.a[1] = coordinate(random, height, s.centreY);
        call.a[2] = random.chance(50) ? call.a[0] + random.range(-30, 30) : coordinate(random, width, s.centreX);
        call.a[3] = random.chance(50) ? call.a[1] + random.range(-30, 30) : coordinate(random, height, s.centreY);

        return;
    }

    call.kind = kind < 12 ? Kind::SmoothPolygon : Kind::Polygon;

    const uint32_t size = random.next() % 100;
    const int32_t count = size < 3    ? random.range(-2, 1)
                          : size < 10 ? 2
                          : size < 85 ? random.range(3, 8)
                                      : random.range(9, 60);

    makeCorners(random, call, std::max(count, 1), width, height);
    call.a[0] = count;

    if (random.chance(1))
    {
        call.a[0] = count + 0x10000; // only the low 16 bits count
    }
}

void symbolCall(Random& random, Call& call, uint16_t width, uint16_t height, size_t)
{
    State& s = call.state;

    // A clip rectangle inverted across x gives the original a row of 65,535 pixels, read past the symbol.
    s.clip.x2 = std::max<int16_t>(s.clip.x2, s.clip.x1);
    makeSymbol(random, call.bytes);

    if (random.chance(85))
    {
        call.kind = Kind::Symbol;
        call.a[0] = random.range(-60, width + 60) - s.centreX;
        call.a[1] = random.range(-60, height + 60) - s.centreY;

        return;
    }

    call.kind = Kind::Points;

    const int32_t count = random.range(0, 5);

    makeCorners(random, call, std::max(count, 1), width, height);
    call.a[0] = count;
}

void textCall(Random& random, Call& call, uint16_t width, uint16_t height, size_t)
{
    State& s = call.state;

    call.kind = random.chance(80) ? Kind::Text : Kind::TextBox;

    // A clip rectangle left of the target's start: the original takes its left side unsigned when it skips the
    // characters left of it, and reads far past the text.
    // One inverted across x gives a glyph a row of 65,535 pixels, read past the font.
    s.clip.x1 = std::max<int16_t>(s.clip.x1, 0);
    s.clip.x2 = std::max<int16_t>(s.clip.x2, s.clip.x1);

    const int32_t length = random.range(0, 40);

    call.bytes.assign(size_t(length) + kPadding, 0);

    for (int32_t i = 0; i < length; ++i)
    {
        call.bytes[size_t(i)] = static_cast<uint8_t>(random.chance(90) ? random.range(1, 255) : 0);
    }

    call.a[0] = random.range(-200, width + 40) - s.centreX;
    call.a[1] = random.range(-30, height + 30) - s.centreY;
    call.a[2] = random.chance(90) ? length : random.range(-3, length);
}

void pictureCall(Random& random, Call& call, uint16_t width, uint16_t height, size_t)
{
    const State& s = call.state;

    call.kind = Kind::Picture;

    // A clip rectangle inverted across x gives the original a row of 65,535 pixels read past the picture.
    State& clipped = call.state;

    if (clipped.clip.x1 > clipped.clip.x2)
    {
        clipped.clip.x2 = clipped.clip.x1;
    }

    const GameData& game = gameData();

    if (random.chance(10) && !game.pictures.empty())
    {
        call.bytes = game.pictures[random.next() % game.pictures.size()];
        call.a[0] = random.range(-700, width + 100) - s.centreX;
        call.a[1] = random.range(-700, height + 100) - s.centreY;

        return;
    }

    makePicture(random, call.bytes);
    call.a[0] = random.range(-150, width + 50) - s.centreX;
    call.a[1] = random.range(-150, height + 50) - s.centreY;

    if (random.chance(2))
    {
        call.a[0] += 0x10000; // only the low 16 bits count
    }
}

void clipCall(Random& random, Call& call, uint16_t width, uint16_t height, size_t)
{
    const State& s = call.state;

    call.kind = Kind::ClipRect;
    call.a[0] = random.range(-50, width + 50) - s.centreX;
    call.a[1] = random.range(-50, height + 50) - s.centreY;
    call.a[2] = random.range(-50, width + 50) - s.centreX;
    call.a[3] = random.range(-50, height + 50) - s.centreY;
}

void faultCall(Random& random, Call& call, uint16_t, uint16_t, size_t)
{
    // An edge whose rows wrap 16 bits (-1): the division of its slope faults, before anything is drawn.
    call.kind = Kind::Polygon;
    call.state.centreX = 0;
    call.state.centreY = 0;

    const int16_t x = static_cast<int16_t>(random.range(-100, 100));

    call.corners = {Corner{x, -32768}, Corner{static_cast<int16_t>(x + 32767), 32767}};
    call.a[0] = 2;
}

void mixedCall(Random& random, Call& call, uint16_t width, uint16_t height, size_t fonts)
{
    // Every kind in one sequence: the state one routine leaves (the patterns' tables, the fill's routines) seen by
    // the next.
    static constexpr Generator kinds[] = {pixelCall,   lineCall,   polylineCall, polygonCall, polygonCall,
                                          polygonCall, symbolCall, textCall,     pictureCall, clipCall};

    kinds[random.next() % (sizeof kinds / sizeof kinds[0])](random, call, width, height, fonts);
}

} // namespace

TEST_CASE("rasteriser original: pixels and their reads")
{
    compare("pixels", pixelCall, 4'000'000);
}

TEST_CASE("rasteriser original: lines, clipped, unclipped and thick")
{
    compare("lines", lineCall, 3'000'000);
}

TEST_CASE("rasteriser original: polylines and markers")
{
    compare("polylines", polylineCall, 600'000);
}

TEST_CASE("rasteriser original: polygons in every fill mode, rectangles")
{
    compare("polygons", polygonCall, 3'000'000);
}

TEST_CASE("rasteriser original: symbols and points")
{
    compare("symbols", symbolCall, 2'000'000);
}

TEST_CASE("rasteriser original: texts")
{
    compare("texts", textCall, 1'000'000);
}

TEST_CASE("rasteriser original: pictures")
{
    compare("pictures", pictureCall, 600'000);
}

TEST_CASE("rasteriser original: the clip rectangle narrowed")
{
    compare("clip", clipCall, 1'000'000);
}

TEST_CASE("rasteriser original: every routine in one sequence")
{
    compare("mixed", mixedCall, 2'000'000);
}

TEST_CASE("rasteriser original: a polygon whose division faults")
{
    compare("faults", faultCall, 2'000);
}
