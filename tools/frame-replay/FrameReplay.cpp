// frame-replay: draws a recorded frame's 2D primitives again with this program's rasteriser (render/classic) and
// compares the result with the original's pictures in the same frame: the items up to world.items with the 3D world's
// picture inside the view's rectangle, then all of them with the final picture (.claude/docs/frames.md
// "frame-replay"). The symbols, fonts and pictures the items name by their hash are found in the player's game folder.
// A desktop program: data's frame and file code, the rasteriser, the standard library for the files and the text.
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it

#include "data/FileLookup.h"
#include "data/Font.h"
#include "data/Frame.h"
#include "data/FrameManifest.h"
#include "data/Library.h"
#include "data/Palette.h"
#include "data/Picture.h"
#include "render/classic/Rasteriser.h"

#include <array>
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace reborn;
using namespace reborn::data;
using render::classic::ClipRect;
using render::classic::Corner;
using render::classic::Rasteriser;

namespace
{

// The exit codes, as frame-diff's (frames.md "frame-replay").
constexpr int kSame = 0;
constexpr int kDiffer = 1;
constexpr int kWrongCommandLine = 2;
constexpr int kBadFile = 3;

constexpr std::string_view kUsage =
    "Usage: frame-replay [options] <frame>...\n"
    "       frame-replay --manifest [options] <manifest>...\n"
    "\n"
    "Draws each recorded frame's 2D primitives again with this program's rasteriser and compares the pixels: the\n"
    "items before world.items with the frame's 3D world inside the view's rectangle, then all items with the final\n"
    "picture. The target starts as the 3D world's picture outside the view (what the previous picture left there)\n"
    "and unknown inside it: a pixel the replay leaves as it found it there is counted as not drawn.\n"
    "\n"
    "  --game <folder>   the game folder: the symbols, fonts and pictures the items name by their hash\n"
    "  --world           only the 3D world's items and picture\n"
    "  --manifest        the arguments are manifests: every frame each names\n"
    "  --picture <bmp>   (one frame) the final picture in grey, red where the replay differs, blue not drawn\n"
    "  --pixel <x>,<y>   name every item that changes the pixel\n"
    "  --resources       name each symbol, font and picture found for a hash, and where\n"
    "  --help            this text\n"
    "\n"
    "Exit codes: 0 every frame the same, 1 a frame differs, 2 a wrong command line, 3 a file or the game folder that\n"
    "cannot be read.\n";

struct Options
{
    std::string game;
    std::string picture;
    std::vector<std::string> files;
    std::optional<std::pair<int32_t, int32_t>> pixel;
    bool world = false;
    bool manifest = false;
    bool resources = false;
};

std::string text(std::string_view view)
{
    return std::string(view);
}

bool readFile(const std::string& path, std::vector<uint8_t>& bytes)
{
    std::FILE* file = std::fopen(path.c_str(), "rb");

    if (file == nullptr)
    {
        return false;
    }

    bytes.clear();

    std::vector<uint8_t> part(1 << 20);
    bool ok = true;

    for (;;)
    {
        const size_t read = std::fread(part.data(), 1, part.size(), file);

        bytes.insert(bytes.end(), part.begin(), part.begin() + static_cast<std::ptrdiff_t>(read));

        if (read < part.size())
        {
            ok = std::ferror(file) == 0;
            break;
        }
    }

    std::fclose(file);

    return ok;
}

class FileSink final : public TraceSink
{
public:
    explicit FileSink(std::FILE* file) : file_(file) {}
    bool write(std::span<const uint8_t> bytes) override
    {
        return bytes.empty() || std::fwrite(bytes.data(), 1, bytes.size(), file_) == bytes.size();
    }

private:
    std::FILE* file_;
};

// The 32-bit FNV-1a hash the recorder names a symbol's rows, a font and a picture by (frames.md "KIND and ITEM").
uint32_t fnv1a(std::span<const uint8_t> bytes)
{
    uint32_t hash = 2166136261u;

    for (const uint8_t byte : bytes)
    {
        hash ^= byte;
        hash *= 16777619u;
    }

    return hash;
}

uint16_t read16(std::span<const uint8_t> bytes, size_t at)
{
    return static_cast<uint16_t>(bytes[at] | (bytes[at + 1] << 8));
}

bool lowerEndsWith(std::string_view name, std::string_view suffix)
{
    if (name.size() < suffix.size())
    {
        return false;
    }

    for (size_t i = 0; i < suffix.size(); ++i)
    {
        char c = name[name.size() - suffix.size() + i];

        if (c >= 'A' && c <= 'Z')
        {
            c = static_cast<char>(c - 'A' + 'a');
        }

        if (c != suffix[i])
        {
            return false;
        }
    }

    return true;
}

// A file of the game: a library's entry or a file of the game folder.
struct Blob
{
    std::string name;
    std::string from;
    std::vector<uint8_t> bytes;
};

// The symbols, fonts and pictures of the game, found by the hash a frame's item names them by.
class Resources
{
public:
    bool load(const std::string& folder, std::string& error);

    bool loaded() const
    {
        return !blobs_.empty();
    }

    // A symbol whose head has these values (the height with or without its bit 15) and whose rows hash so, in file
    // order or in drawing order: its head and rows as the game holds them.
    const std::vector<uint8_t>* symbol(int16_t width, int16_t height, int16_t hotX, int16_t hotY, int16_t rowBytes,
                                       uint32_t hash);

    // A font whose bytes hash so: converted to the drawing form.
    const std::vector<uint8_t>* font(uint32_t hash)
    {
        const auto found = fonts_.find(hash);

        if (found == fonts_.end())
        {
            return nullptr;
        }

        found->second.used = true;

        return &found->second.bytes;
    }

    // A picture of this size whose bytes hash so, as the game draws it (its colours mapped).
    const std::vector<uint8_t>* picture(uint32_t hash, uint32_t size)
    {
        const auto found = pictures_.find({hash, size});

        if (found == pictures_.end())
        {
            return nullptr;
        }

        found->second.used = true;

        return &found->second.bytes;
    }

    void print() const;

private:
    struct Found
    {
        std::vector<uint8_t> bytes;
        std::string what;
        bool used = false;
    };

    void addFont(const Blob& blob);
    void addPicture(const Blob& blob, const GamePalette& palette);

    std::vector<Blob> blobs_;
    std::map<uint32_t, Found> symbols_;
    std::map<uint32_t, bool> symbolsMissing_;
    std::map<uint32_t, Found> fonts_;
    std::map<std::pair<uint32_t, uint32_t>, Found> pictures_;
};

bool Resources::load(const std::string& folder, std::string& error)
{
    const std::filesystem::path root(folder);
    Blob fsim{"FSIM.LBB", "the game folder", {}};

    if (!readFile((root / "FSIM.LBB").string(), fsim.bytes))
    {
        error = (root / "FSIM.LBB").string() + ": cannot be read";
        return false;
    }

    const std::optional<GamePalette> palette = readGamePalette(fsim.bytes);

    if (!palette)
    {
        error = (root / "FSIM.LBB").string() + ": the game's palette is not where SCE 1.5 has it";
        return false;
    }

    blobs_.push_back(std::move(fsim));

    for (const std::string_view name : {kMapLibraryName, kDemoMapLibraryName, kFsLibraryName, kShapeLibraryName})
    {
        std::vector<uint8_t> bytes;
        const std::string path = (root / std::filesystem::path(text(name))).string();

        if (!readFile(path, bytes))
        {
            error = path + ": cannot be read";
            return false;
        }

        Library library;
        const LibraryError opened = library.open(bytes);

        if (opened != LibraryError::None)
        {
            error = path + ": " + text(libraryErrorText(opened));
            return false;
        }

        for (uint16_t i = 0; i < library.count(); ++i)
        {
            const LibraryEntry entry = library.entry(i);
            Blob blob{text(entry.nameView()), text(name), std::vector<uint8_t>(entry.size)};

            if (library.read(entry, blob.bytes) == LibraryRead::Ok)
            {
                blobs_.push_back(std::move(blob));
            }
        }
    }

    for (int i = 0; i < 8; ++i)
    {
        Blob blob{"SW0" + std::to_string(i) + ".IMG", "the game folder", {}};

        if (readFile((root / blob.name).string(), blob.bytes))
        {
            blobs_.push_back(std::move(blob));
        }
    }

    for (const Blob& blob : blobs_)
    {
        if (lowerEndsWith(blob.name, ".fnt"))
        {
            addFont(blob);
        }
        else if (lowerEndsWith(blob.name, ".img"))
        {
            addPicture(blob, *palette);
        }
    }

    return true;
}

void Resources::addFont(const Blob& blob)
{
    Font font;

    if (font.open(blob.bytes) != FontError::None)
    {
        return;
    }

    std::vector<uint8_t> drawing(font.convertedSize());

    if (font.convert(drawing) != FontError::None)
    {
        return;
    }

    const std::string where = blob.name + " of " + blob.from;

    fonts_.try_emplace(fnv1a(drawing), Found{drawing, where + ", converted"});
    fonts_.try_emplace(fnv1a(blob.bytes), Found{drawing, where + ", the file"});
    fonts_.try_emplace(fnv1a(std::span<const uint8_t>(drawing).subspan(Font::kHeadSize)),
                       Found{drawing, where + ", converted, its glyphs"});
}

void Resources::addPicture(const Blob& blob, const GamePalette& palette)
{
    const std::string where = blob.name + " of " + blob.from;
    std::vector<uint8_t> bytes = blob.bytes;
    Picture picture;

    if (picture.open(bytes) != PictureError::None)
    {
        return;
    }

    const auto add = [&](const std::string& what)
    {
        const std::span<const uint8_t> own = std::span<const uint8_t>(bytes).first(picture.size());

        pictures_.try_emplace({fnv1a(own), picture.size()}, Found{bytes, where + ", " + what});
    };

    add("as the file holds it");
    picture.remap(palette, {});
    add("mapped");

    std::vector<uint8_t> first = bytes;

    picture.remap(palette, kCockpitDayLight);
    add("mapped, then in the cockpit's light by day");
    bytes = first;
    picture.open(bytes);
    picture.remap(palette, kAdiTapeDayLight);
    add("mapped, then in the ADI tape's light by day");
}

const std::vector<uint8_t>* Resources::symbol(int16_t width, int16_t height, int16_t hotX, int16_t hotY,
                                              int16_t rowBytes, uint32_t hash)
{
    const auto known = symbols_.find(hash);

    if (known != symbols_.end())
    {
        return &known->second.bytes;
    }

    if (symbolsMissing_.count(hash) != 0 || width < 0 || height < 0 || rowBytes < 0)
    {
        return nullptr;
    }

    const size_t rows = static_cast<size_t>(height) * static_cast<size_t>(rowBytes);
    std::vector<uint8_t> reversed(rows);

    for (const Blob& blob : blobs_)
    {
        const std::span<const uint8_t> bytes = blob.bytes;

        for (size_t at = 0; at + 10 + rows <= bytes.size(); ++at)
        {
            if (static_cast<int16_t>(read16(bytes, at)) != width ||
                (read16(bytes, at + 2) & 0x7FFF) != static_cast<uint16_t>(height) ||
                static_cast<int16_t>(read16(bytes, at + 4)) != hotX ||
                static_cast<int16_t>(read16(bytes, at + 6)) != hotY ||
                static_cast<int16_t>(read16(bytes, at + 8)) != rowBytes)
            {
                continue;
            }

            const std::span<const uint8_t> own = bytes.subspan(at + 10, rows);

            for (size_t i = 0; i < rows; ++i)
            {
                reversed[i] = reversedBits(own[i]);
            }

            const bool asHeld = fnv1a(own) == hash;

            if (asHeld || fnv1a(reversed) == hash)
            {
                char where[160];

                std::snprintf(where, sizeof where, "%s of %s at byte %zu, %s", blob.name.c_str(), blob.from.c_str(), at,
                              asHeld ? "its rows as held" : "its rows reversed");

                Found found{std::vector<uint8_t>(bytes.begin() + static_cast<std::ptrdiff_t>(at),
                                                 bytes.begin() + static_cast<std::ptrdiff_t>(at + 10 + rows)),
                            where};

                return &symbols_.emplace(hash, std::move(found)).first->second.bytes;
            }
        }
    }

    symbolsMissing_[hash] = true;

    return nullptr;
}

void Resources::print() const
{
    for (const auto& [hash, found] : symbols_)
    {
        std::printf("  symbol %" PRIu32 ": %s\n", hash, found.what.c_str());
    }

    for (const auto& [hash, missing] : symbolsMissing_)
    {
        std::printf("  symbol %" PRIu32 ": not found\n", hash);
        (void)missing;
    }

    for (const auto& [hash, found] : fonts_)
    {
        if (found.used)
        {
            std::printf("  font %" PRIu32 ": %s\n", hash, found.what.c_str());
        }
    }

    for (const auto& [key, found] : pictures_)
    {
        if (found.used)
        {
            std::printf("  picture %" PRIu32 " of %" PRIu32 " bytes: %s\n", key.first, key.second, found.what.c_str());
        }
    }
}

// What a frame's item holds, by its kind's field names.
class Fields
{
public:
    explicit Fields(const FrameReader& reader)
    {
        for (uint16_t k = 0; k < reader.kindCount(); ++k)
        {
            const FrameKind& kind = reader.kind(k);
            std::map<std::string, TraceField, std::less<>> fields;

            for (size_t i = 0; i < kind.fieldCount; ++i)
            {
                const TraceField field = kind.field(i);

                fields.emplace(text(field.name), field);
            }

            std::map<std::string, TraceField, std::less<>> pointFields;

            for (size_t i = 0; i < kind.pointFieldCount; ++i)
            {
                const TraceField field = kind.pointField(i);

                pointFields.emplace(text(field.name), field);
            }

            names_.push_back(text(kind.name));
            fields_.push_back(std::move(fields));
            pointFields_.push_back(std::move(pointFields));
        }
    }

    const std::string& kindName(const FrameItem& item) const
    {
        return names_[item.kind];
    }

    // A field's value; nothing when the kind has no such field.
    std::optional<int64_t> get(const FrameItem& item, std::string_view name) const
    {
        const auto& fields = fields_[item.kind];
        const auto found = fields.find(name);

        if (found == fields.end())
        {
            return std::nullopt;
        }

        return traceValue(found->second, item.record).asInt();
    }

    uint64_t bits(const FrameItem& item, std::string_view name) const
    {
        const auto& fields = fields_[item.kind];
        const auto found = fields.find(name);

        return found == fields.end() ? 0 : traceValue(found->second, item.record).bits();
    }

    std::optional<int64_t> point(const FrameItem& item, uint16_t place, std::string_view name) const
    {
        const auto& fields = pointFields_[item.kind];
        const auto found = fields.find(name);

        if (found == fields.end())
        {
            return std::nullopt;
        }

        return traceValue(found->second, item.point(place)).asInt();
    }

private:
    std::vector<std::string> names_;
    std::vector<std::map<std::string, TraceField, std::less<>>> fields_;
    std::vector<std::map<std::string, TraceField, std::less<>>> pointFields_;
};

// What the replay could not draw.
struct Skipped
{
    uint32_t count = 0;
    std::string first;

    void add(const FrameItem& item, const std::string& why)
    {
        if (count++ == 0)
        {
            first = "item " + std::to_string(item.index) + ": " + why;
        }
    }
};

// Draws a frame's items into a target of the frame's size with one rasteriser, as the original's driver drew them.
class Replay
{
public:
    Replay(const FrameReader& reader, const Fields& fields, Resources& resources, std::vector<uint8_t>& target)
        : reader_(reader), fields_(fields), resources_(resources), target_(target)
    {
        raster_.setTarget(
            {target_.data(), static_cast<uint32_t>(target_.size()), static_cast<uint16_t>(reader.width())});
    }

    // Items [first, last): each drawn; a pixel to watch named with every item that changes it.
    void run(uint32_t first, uint32_t last, Skipped& skipped, const std::optional<std::pair<int32_t, int32_t>>& watch);

    const Rasteriser& rasteriser() const
    {
        return raster_;
    }

private:
    void draw(const FrameItem& item, Skipped& skipped);

    const FrameReader& reader_;
    const Fields& fields_;
    Resources& resources_;
    std::vector<uint8_t>& target_;
    Rasteriser raster_;
    std::array<uint8_t, 8> pattern_{};
    std::vector<Corner> corners_;
    std::vector<uint8_t> characters_;
    std::vector<uint8_t> symbol_;
};

void Replay::run(uint32_t first, uint32_t last, Skipped& skipped,
                 const std::optional<std::pair<int32_t, int32_t>>& watch)
{
    FrameItemCursor cursor = reader_.items();
    FrameItem item;
    size_t watched = 0;

    if (watch)
    {
        watched = static_cast<size_t>(watch->second) * reader_.width() + static_cast<size_t>(watch->first);
    }

    while (cursor.next(item))
    {
        if (item.index < first)
        {
            continue;
        }

        if (item.index >= last)
        {
            break;
        }

        const uint8_t before = watch ? target_[watched] : 0;

        draw(item, skipped);

        if (watch && target_[watched] != before)
        {
            std::printf("  pixel %d,%d: item %u (%s) %u -> %u\n", watch->first, watch->second,
                        static_cast<unsigned>(item.index), fields_.kindName(item).c_str(), before, target_[watched]);
        }
    }
}

void Replay::draw(const FrameItem& item, Skipped& skipped)
{
    const std::string& kind = fields_.kindName(item);
    const auto get = [&](std::string_view name) { return fields_.get(item, name).value_or(0); };

    if (get("target") != 1)
    {
        skipped.add(item, kind + " into another buffer");
        return;
    }

    raster_.setViewCentre(static_cast<int16_t>(get("centre.x")), static_cast<int16_t>(get("centre.y")));
    raster_.setClipRect(ClipRect{static_cast<int16_t>(get("clip.left")), static_cast<int16_t>(get("clip.top")),
                                 static_cast<int16_t>(get("clip.right")), static_cast<int16_t>(get("clip.bottom"))});

    const auto x = static_cast<int32_t>(get("x"));
    const auto y = static_cast<int32_t>(get("y"));

    if (kind == "polygon")
    {
        raster_.setColour(static_cast<uint8_t>(get("colour")));
        raster_.setColour2(static_cast<uint8_t>(get("colour2")));
        raster_.setFillMode(static_cast<uint8_t>(get("fill")));

        const uint64_t pattern = fields_.bits(item, "pattern");

        for (size_t i = 0; i < 8; ++i)
        {
            pattern_[i] = static_cast<uint8_t>(pattern >> (8 * i));
        }

        raster_.setPattern(pattern_.data());
        corners_.resize(item.pointCount);

        for (uint16_t i = 0; i < item.pointCount; ++i)
        {
            corners_[i] = Corner{static_cast<int16_t>(fields_.point(item, i, "x").value_or(0)),
                                 static_cast<int16_t>(fields_.point(item, i, "y").value_or(0))};
        }

        raster_.polygon(item.pointCount, corners_);
    }
    else if (kind == "line" || kind == "line.unclipped")
    {
        raster_.setColour(static_cast<uint8_t>(get("colour")));

        const auto x1 = static_cast<int32_t>(get("x1"));
        const auto y1 = static_cast<int32_t>(get("y1"));
        const auto x2 = static_cast<int32_t>(get("x2"));
        const auto y2 = static_cast<int32_t>(get("y2"));

        if (kind == "line")
        {
            raster_.lineClipped(x1, y1, x2, y2);
        }
        else
        {
            raster_.line(x1, y1, x2, y2);
        }
    }
    else if (kind == "pixel")
    {
        raster_.pixel(x, y, static_cast<uint8_t>(get("colour")));
    }
    else if (kind == "symbol")
    {
        const uint32_t hash = static_cast<uint32_t>(get("bits.hash"));
        const std::vector<uint8_t>* bytes = resources_.symbol(
            static_cast<int16_t>(get("width")), static_cast<int16_t>(get("height")), static_cast<int16_t>(get("hot.x")),
            static_cast<int16_t>(get("hot.y")), static_cast<int16_t>(get("row_bytes")), hash);

        if (bytes == nullptr)
        {
            skipped.add(item, "a symbol of hash " + std::to_string(hash) + " not found");
            return;
        }

        raster_.setColour(static_cast<uint8_t>(get("colour")));
        raster_.setBitmapMode(static_cast<uint16_t>(get("bitmap_mode")));
        symbol_ = *bytes; // prepared in place by its drawing: a copy each time, as the game's own copy may be either
        raster_.symbol(symbol_, x, y);
    }
    else if (kind == "text")
    {
        const uint32_t hash = static_cast<uint32_t>(get("font.hash"));
        const std::vector<uint8_t>* font = resources_.font(hash);

        if (font == nullptr)
        {
            skipped.add(item, "a font of hash " + std::to_string(hash) + " not found");
            return;
        }

        raster_.setColour(static_cast<uint8_t>(get("colour")));
        raster_.setBitmapMode(static_cast<uint16_t>(get("bitmap_mode")));
        raster_.setFont(*font);
        characters_.resize(item.pointCount);

        for (uint16_t i = 0; i < item.pointCount; ++i)
        {
            characters_[i] = static_cast<uint8_t>(fields_.point(item, i, "c").value_or(0));
        }

        raster_.text(x, y, characters_, static_cast<int32_t>(get("count")));
    }
    else if (kind == "picture")
    {
        const uint32_t hash = static_cast<uint32_t>(get("hash"));
        const uint32_t size = static_cast<uint32_t>(get("size"));
        const std::vector<uint8_t>* picture = resources_.picture(hash, size);

        if (picture == nullptr)
        {
            skipped.add(item, "a picture of hash " + std::to_string(hash) + " and " + std::to_string(size) +
                                  " bytes not found");

            return;
        }

        raster_.picture(*picture, x, y);
    }
    else
    {
        skipped.add(item, kind + ", which this replay does not draw");
    }
}

// The pixels of a rectangle compared: those the two replays (started from different values) agree on against the
// reference; those they do not are not drawn by the replay (they keep what the target held).
struct Comparison
{
    uint64_t compared = 0;
    uint64_t differ = 0;
    uint64_t notDrawn = 0;
    std::string first;
    std::string firstNotDrawn;
};

Comparison comparePixels(const FramePixels& reference, const std::vector<uint8_t>& a, const std::vector<uint8_t>& b,
                         uint32_t left, uint32_t top, uint32_t right, uint32_t bottom, std::vector<uint8_t>* states)
{
    Comparison result;
    const uint32_t width = reference.width;

    for (uint32_t y = top; y <= bottom; ++y)
    {
        for (uint32_t x = left; x <= right; ++x)
        {
            const size_t at = static_cast<size_t>(y) * width + x;

            ++result.compared;

            if (a[at] != b[at])
            {
                if (result.notDrawn++ == 0)
                {
                    result.firstNotDrawn = std::to_string(x) + "," + std::to_string(y);
                }

                if (states != nullptr)
                {
                    (*states)[at] = 2;
                }

                continue;
            }

            const uint8_t expected = reference.at(x, y);

            if (a[at] != expected)
            {
                if (result.differ++ == 0)
                {
                    result.first = std::to_string(x) + "," + std::to_string(y) + ": the original " +
                                   std::to_string(expected) + ", the replay " + std::to_string(a[at]);
                }

                if (states != nullptr)
                {
                    (*states)[at] = 1;
                }
            }
        }
    }

    return result;
}

void printComparison(const char* name, const char* where, const Comparison& c)
{
    std::printf("  %s (%s): %" PRIu64 " pixels compared, %" PRIu64 " differ", name, where, c.compared, c.differ);

    if (c.differ != 0)
    {
        std::printf(" (the first at %s)", c.first.c_str());
    }

    std::printf(", %" PRIu64 " not drawn", c.notDrawn);

    if (c.notDrawn != 0)
    {
        std::printf(" (the first at %s)", c.firstNotDrawn.c_str());
    }

    std::printf("\n");
}

bool writeStatesPicture(const std::string& path, const FrameReader& reader, const std::vector<uint8_t>& states)
{
    FramePalette palette{};

    for (uint32_t i = 0; i < 200; ++i)
    {
        const uint8_t grey = static_cast<uint8_t>(30 + i * 120 / 199);

        palette[i] = Rgb{grey, grey, grey};
    }

    palette[201] = Rgb{255, 0, 0};
    palette[202] = Rgb{40, 60, 255};

    std::vector<uint8_t> picture(states.size());

    for (uint32_t y = 0; y < reader.height(); ++y)
    {
        for (uint32_t x = 0; x < reader.width(); ++x)
        {
            const size_t at = static_cast<size_t>(y) * reader.width() + x;
            const Rgb colour = reader.colour(reader.frame().at(x, y));
            const uint32_t light = (colour.r * 30u + colour.g * 59u + colour.b * 11u) / 100u;

            picture[at] =
                states[at] == 0 ? static_cast<uint8_t>(light * 199 / 255) : static_cast<uint8_t>(200 + states[at]);
        }
    }

    std::FILE* file = std::fopen(path.c_str(), "wb");

    if (file == nullptr)
    {
        return false;
    }

    FileSink sink(file);
    const bool ok = writeBmp8(sink, reader.width(), reader.height(), picture, palette);

    return std::fclose(file) == 0 && ok;
}

std::optional<int64_t> input(const FrameReader& reader, std::string_view name)
{
    const std::optional<FrameInput> found = reader.input(name);

    if (!found)
    {
        return std::nullopt;
    }

    return found->value.asInt();
}

// One frame replayed and compared: kSame, kDiffer or kBadFile.
int replayFrame(const Options& options, Resources& resources, const std::string& path)
{
    std::vector<uint8_t> bytes;

    if (!readFile(path, bytes))
    {
        std::fprintf(stderr, "%s: cannot be read\n", path.c_str());
        return kBadFile;
    }

    FrameReader reader;
    const FrameError error = reader.open(bytes);

    if (error != FrameError::None)
    {
        std::fprintf(stderr, "%s: %s (at byte %zu)\n", path.c_str(), text(frameErrorText(error)).c_str(),
                     reader.errorOffset());

        return kBadFile;
    }

    const std::optional<int64_t> worldItems = input(reader, "world.items");
    const std::optional<int64_t> left = input(reader, "view.left");
    const std::optional<int64_t> top = input(reader, "view.top");
    const std::optional<int64_t> right = input(reader, "view.right");
    const std::optional<int64_t> bottom = input(reader, "view.bottom");

    if (!reader.hasWorld() || !reader.hasItems() || !worldItems || !left || !top || !right || !bottom || *left < 0 ||
        *top < 0 || *left > *right || *top > *bottom || *right >= reader.width() || *bottom >= reader.height() ||
        *worldItems > reader.itemCount())
    {
        std::fprintf(stderr, "%s: no 3D world's picture, primitives, world.items or view's rectangle to replay\n",
                     path.c_str());

        return kBadFile;
    }

    const uint32_t width = reader.width();
    const uint32_t height = reader.height();
    const auto view = [&](uint32_t x, uint32_t y) { return x >= *left && x <= *right && y >= *top && y <= *bottom; };

    // Two targets: the world's picture outside the view, inside it 0 in one and 255 in the other.
    std::array<std::vector<uint8_t>, 2> targets;

    for (size_t t = 0; t < 2; ++t)
    {
        targets[t].resize(static_cast<size_t>(width) * height);

        for (uint32_t y = 0; y < height; ++y)
        {
            for (uint32_t x = 0; x < width; ++x)
            {
                targets[t][static_cast<size_t>(y) * width + x] =
                    view(x, y) ? static_cast<uint8_t>(t == 0 ? 0 : 255) : reader.world().at(x, y);
            }
        }
    }

    const Fields fields(reader);
    Replay first(reader, fields, resources, targets[0]);
    Replay second(reader, fields, resources, targets[1]);
    Skipped skipped;
    Skipped ignored;
    const auto world = static_cast<uint32_t>(*worldItems);

    if (options.pixel)
    {
        std::printf("Frame %s, the items that change the pixel:\n", path.c_str());
    }

    first.run(0, world, skipped, options.pixel);
    second.run(0, world, ignored, std::nullopt);

    std::printf("Frame %s: step %" PRId64 ", view %" PRId64 ", %u items, %u of the world\n", path.c_str(),
                input(reader, "step").value_or(-1), input(reader, "view").value_or(0),
                static_cast<unsigned>(reader.itemCount()), static_cast<unsigned>(world));

    char rect[64];

    std::snprintf(rect, sizeof rect, "the view %d,%d,%d,%d", static_cast<int>(*left), static_cast<int>(*top),
                  static_cast<int>(*right), static_cast<int>(*bottom));

    const Comparison worldResult =
        comparePixels(reader.world(), targets[0], targets[1], static_cast<uint32_t>(*left), static_cast<uint32_t>(*top),
                      static_cast<uint32_t>(*right), static_cast<uint32_t>(*bottom), nullptr);

    printComparison("World", rect, worldResult);

    bool same = worldResult.differ == 0 && worldResult.notDrawn == 0;

    if (!options.world)
    {
        first.run(world, reader.itemCount(), skipped, options.pixel);
        second.run(world, reader.itemCount(), ignored, std::nullopt);

        std::vector<uint8_t> states;

        if (!options.picture.empty())
        {
            states.assign(static_cast<size_t>(width) * height, 0);
        }

        const Comparison finalResult = comparePixels(reader.frame(), targets[0], targets[1], 0, 0, width - 1,
                                                     height - 1, options.picture.empty() ? nullptr : &states);

        printComparison("Final", "the whole frame", finalResult);
        same = same && finalResult.differ == 0 && finalResult.notDrawn == 0;

        if (!options.picture.empty())
        {
            if (!writeStatesPicture(options.picture, reader, states))
            {
                std::fprintf(stderr, "%s: cannot be written\n", options.picture.c_str());
                return kBadFile;
            }

            std::printf("Wrote %s\n", options.picture.c_str());
        }
    }

    if (skipped.count != 0)
    {
        std::printf("  Not drawn: %u items (the first %s)\n", static_cast<unsigned>(skipped.count),
                    skipped.first.c_str());
        same = false;
    }

    for (size_t kind = 0; kind < static_cast<size_t>(render::classic::Anomaly::Count); ++kind)
    {
        const uint32_t count = first.rasteriser().anomalies(static_cast<render::classic::Anomaly>(kind));

        if (count != 0)
        {
            std::printf("  The rasteriser's anomaly %zu: %u times\n", kind, static_cast<unsigned>(count));
        }
    }

    std::printf("  %s\n", same ? "The same" : "They differ");

    return same ? kSame : kDiffer;
}

std::optional<std::string> parseOptions(int argc, char** argv, Options& options)
{
    for (int i = 1; i < argc; ++i)
    {
        const std::string_view arg = argv[i];

        const auto value = [&](std::string& into) -> bool
        {
            if (i + 1 >= argc)
            {
                return false;
            }

            into = argv[++i];

            return true;
        };

        if (arg == "--help")
        {
            std::fputs(text(kUsage).c_str(), stdout);
            std::exit(kSame);
        }
        else if (arg == "--game")
        {
            if (!value(options.game))
            {
                return "--game needs a folder";
            }
        }
        else if (arg == "--picture")
        {
            if (!value(options.picture))
            {
                return "--picture needs a file";
            }
        }
        else if (arg == "--pixel")
        {
            std::string pixel;
            int x = 0;
            int y = 0;

            if (!value(pixel) || std::sscanf(pixel.c_str(), "%d,%d", &x, &y) != 2 || x < 0 || y < 0 ||
                x >= static_cast<int>(kFrameMaxSide) || y >= static_cast<int>(kFrameMaxSide))
            {
                return "--pixel needs <x>,<y>";
            }

            options.pixel = std::make_pair(static_cast<int32_t>(x), static_cast<int32_t>(y));
        }
        else if (arg == "--world")
        {
            options.world = true;
        }
        else if (arg == "--manifest")
        {
            options.manifest = true;
        }
        else if (arg == "--resources")
        {
            options.resources = true;
        }
        else if (arg.starts_with("--"))
        {
            return "unknown option " + text(arg);
        }
        else
        {
            options.files.emplace_back(arg);
        }
    }

    if (options.files.empty())
    {
        return "a frame or a manifest needed";
    }

    if (!options.picture.empty() && (options.manifest || options.files.size() != 1))
    {
        return "--picture needs one frame";
    }

    return std::nullopt;
}

} // namespace

int main(int argc, char** argv)
{
    Options options;

    if (const std::optional<std::string> wrong = parseOptions(argc, argv, options))
    {
        std::fprintf(stderr, "frame-replay: %s\n%s", wrong->c_str(), text(kUsage).c_str());
        return kWrongCommandLine;
    }

    Resources resources;

    if (!options.game.empty())
    {
        std::string error;

        if (!resources.load(options.game, error))
        {
            std::fprintf(stderr, "%s\n", error.c_str());
            return kBadFile;
        }
    }

    std::vector<std::string> frames;

    if (options.manifest)
    {
        for (const std::string& path : options.files)
        {
            std::vector<uint8_t> bytes;

            if (!readFile(path, bytes))
            {
                std::fprintf(stderr, "%s: cannot be read\n", path.c_str());
                return kBadFile;
            }

            FrameManifest manifest;
            const FrameManifestError error =
                manifest.parse(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));

            if (error != FrameManifestError::None)
            {
                std::fprintf(stderr, "%s:%u: %s\n", path.c_str(), static_cast<unsigned>(manifest.errorLine()),
                             text(frameManifestErrorText(error)).c_str());

                return kBadFile;
            }

            const std::filesystem::path folder = std::filesystem::path(path).parent_path();

            for (size_t i = 0; i < manifest.count(); ++i)
            {
                const FrameManifestEntry& entry = manifest.entry(i);
                std::string name = text(entry.file);

                if (name.empty())
                {
                    std::array<char, 300> buffer{};

                    name.assign(buffer.data(), frameFileName(entry.step, entry.view, buffer));
                }

                frames.push_back((folder / std::filesystem::path(name)).string());
            }
        }
    }
    else
    {
        frames = options.files;
    }

    uint32_t differ = 0;

    for (const std::string& frame : frames)
    {
        const int result = replayFrame(options, resources, frame);

        if (result == kBadFile)
        {
            return kBadFile;
        }

        differ += result == kDiffer ? 1 : 0;
    }

    if (options.resources)
    {
        std::printf("Resources found:\n");
        resources.print();
    }

    std::printf("%zu frames replayed, %u %s\n", frames.size(), static_cast<unsigned>(differ),
                differ == 1 ? "differs" : "differ");

    return differ == 0 ? kSame : kDiffer;
}
