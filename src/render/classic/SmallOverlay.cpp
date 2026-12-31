#include "render/classic/SmallOverlay.h"

#include "core/Bytes.h"
#include "data/Font.h"
#include "data/Picture.h"
#include "data/Symbol.h"

#include <new>
#include <optional>

namespace reborn::render::classic
{

namespace
{
using scene::OverlayFont;
using scene::OverlayItem;
using scene::OverlayKind;

// The game's own small font, 6 x 8, of the western code page (the original never loads it).
constexpr std::string_view kSmallFontName = "font6x8.fnt";
// The code from which font8x8.fnt and font8x16.fnt hold other letters than the small font.
constexpr size_t kOwnGlyphsFrom = 0x80;
constexpr size_t kSymbolHead = 10;
constexpr size_t kSymbolBytes = 64 * 1024;
constexpr int32_t kMaxPictureSide = 1024;
// The most colours a picture names.
constexpr size_t kMaxRecords = 255;

uint16_t word(std::span<const uint8_t> bytes, size_t at)
{
    return static_cast<uint16_t>(bytes[at] | (bytes[at + 1] << 8));
}

void setWord(std::span<uint8_t> bytes, size_t at, uint32_t value)
{
    bytes[at] = static_cast<uint8_t>(value);
    bytes[at + 1] = static_cast<uint8_t>(value >> 8);
}

void setDouble(std::span<uint8_t> bytes, size_t at, uint32_t value)
{
    setWord(bytes, at, value);
    setWord(bytes, at + 2, value >> 16);
}

int16_t place16(int32_t place)
{
    return static_cast<int16_t>(smallPlace(place));
}

// Of the sixteen parts of a small pixel's cover how many a kept colour needs to take it, by its place among the
// palette's kept colours: the figures' and the marks' few, so that no stroke is lost; the dials' ground half; the
// lamps' faces (two colours of one index) more, so that the letters on them stay.
constexpr int32_t kHalfShare = 8;
constexpr std::array<int32_t, data::GamePalette::kKeptColours> kKeptShares{6, kHalfShare, 10, 6, 10, 6, 6};

// What a small pixel covers of the original's row or column: `from` and the next, their weights in quarters.
struct Cover
{
    int32_t from;
    int32_t first;
    int32_t second;
};

constexpr Cover coverOf(int32_t small)
{
    const int32_t third = ((small % 3) + 3) % 3;

    return {(small - third) / 3 * 4 + third, 3 - third, 1 + third};
}

// Pixels of one colour at three quarters: `width` x `height` of them from `left`, `top` on (relative to the point that
// stays in its place), read by `is`, set by `set` at their small places. A small pixel is set when half of what it
// covers is; a pixel that would leave nothing behind sets its small place, so a point or a thin stroke stays.
template <typename Is, typename Set>
void shrinkBits(int32_t left, int32_t top, int32_t width, int32_t height, const Is& is, const Set& set)
{
    const auto at = [&](int32_t x, int32_t y)
    { return x >= left && x < left + width && y >= top && y < top + height && is(x, y); };

    const auto half = [&](int32_t x, int32_t y)
    {
        const Cover across = coverOf(x);
        const Cover down = coverOf(y);
        const int32_t upper =
            (at(across.from, down.from) ? across.first : 0) + (at(across.from + 1, down.from) ? across.second : 0);
        const int32_t lower = (at(across.from, down.from + 1) ? across.first : 0) +
                              (at(across.from + 1, down.from + 1) ? across.second : 0);

        return upper * down.first + lower * down.second >= kHalfShare;
    };

    for (int32_t y = smallPlace(top); y <= smallPlace(top + height - 1); ++y)
    {
        for (int32_t x = smallPlace(left); x <= smallPlace(left + width - 1); ++x)
        {
            if (half(x, y))
            {
                set(x, y);
            }
        }
    }

    for (int32_t y = top; y < top + height; ++y)
    {
        for (int32_t x = left; x < left + width; ++x)
        {
            if (!is(x, y))
            {
                continue;
            }

            bool stays = false;

            for (int32_t dy = -1; dy <= 1; ++dy)
            {
                for (int32_t dx = -1; dx <= 1; ++dx)
                {
                    const Cover across = coverOf(smallPlace(x) + dx);
                    const Cover down = coverOf(smallPlace(y) + dy);

                    stays = stays ||
                            ((x == across.from || x == across.from + 1) && (y == down.from || y == down.from + 1) &&
                             half(smallPlace(x) + dx, smallPlace(y) + dy));
                }
            }

            if (!stays)
            {
                set(smallPlace(x), smallPlace(y));
            }
        }
    }
}

// The records of a picture: which are kept colours, and the nearest of the others to a colour, each colour (5 bits a
// channel) looked for once.
class Records
{
public:
    Records(std::span<const uint8_t> bytes, const data::GamePalette& palette, size_t kept, std::span<int16_t> found)
        : bytes_(bytes), found_(found)
    {
        for (int16_t& f : found_)
        {
            f = -1;
        }

        for (size_t i = 0; i < count(); ++i)
        {
            Colour& colour = colours_[i];

            colour = {channel(i, 0), channel(i, 1), channel(i, 2)};

            for (size_t k = 0; k < kept && k < palette.kept.size(); ++k)
            {
                const data::KeptColour& marked = palette.kept[k];

                if (static_cast<int32_t>(marked.r) == colour.r && static_cast<int32_t>(marked.g) == colour.g &&
                    static_cast<int32_t>(marked.b) == colour.b)
                {
                    const data::Rgb shown =
                        palette.frameColour(static_cast<uint8_t>(marked.index + data::kGameColourBase));

                    colour = {shown.r, shown.g, shown.b, kKeptShares[k], true};

                    break;
                }
            }
        }
    }

    size_t count() const
    {
        return bytes_.size() / data::Picture::kColourSize;
    }

    uint8_t index(size_t record) const
    {
        return bytes_[record * data::Picture::kColourSize];
    }

    // The record of a small pixel of these parts (-1: a gap), their weights 16 together.
    int32_t of(const std::array<int32_t, 4>& covered, const std::array<int32_t, 4>& weights)
    {
        int32_t weight = 0;
        std::array<int32_t, 3> sum{};
        int32_t best = -1;
        int32_t bestWeight = 0;

        for (size_t i = 0; i < covered.size(); ++i)
        {
            if (covered[i] < 0)
            {
                continue;
            }

            const Colour& colour = colours_[static_cast<size_t>(covered[i])];

            weight += weights[i];
            sum[0] += weights[i] * colour.r;
            sum[1] += weights[i] * colour.g;
            sum[2] += weights[i] * colour.b;

            if (colour.kept)
            {
                int32_t whole = 0;

                for (size_t j = 0; j < covered.size(); ++j)
                {
                    whole += covered[j] == covered[i] ? weights[j] : 0;
                }

                // A figure before the ground under it.
                const bool first = best < 0 || colours_[static_cast<size_t>(best)].share > colour.share;

                if (whole >= colour.share &&
                    (first || (colours_[static_cast<size_t>(best)].share == colour.share && whole > bestWeight)))
                {
                    best = covered[i];
                    bestWeight = whole;
                }
            }
        }

        if (weight < kHalfShare)
        {
            return -1;
        }

        return best >= 0 ? best : nearest(sum[0] / weight, sum[1] / weight, sum[2] / weight);
    }

private:
    struct Colour
    {
        int32_t r = 0;
        int32_t g = 0;
        int32_t b = 0;
        int32_t share = 0;
        bool kept = false;
    };

    int32_t channel(size_t record, size_t which) const
    {
        return bytes_[record * data::Picture::kColourSize + 1 + which];
    }

    int32_t nearest(int32_t r, int32_t g, int32_t b)
    {
        int16_t& found = found_[static_cast<size_t>((r >> 3) << 10 | (g >> 3) << 5 | b >> 3)];

        if (found < 0)
        {
            int32_t least = INT32_MAX;

            for (size_t i = 0; i < count(); ++i)
            {
                const Colour& colour = colours_[i];
                const int32_t dr = colour.r - r;
                const int32_t dg = colour.g - g;
                const int32_t db = colour.b - b;
                const int32_t away = 3 * dr * dr + 6 * dg * dg + db * db;

                if (away < least && !colour.kept)
                {
                    least = away;
                    found = static_cast<int16_t>(i);
                }
            }
        }

        return found;
    }

    std::span<const uint8_t> bytes_;
    std::span<int16_t> found_; // kShrinkWork entries
    std::array<Colour, kMaxRecords> colours_{};
};

// A row of the picture as places of its records; -1 a gap.
struct RecordRow
{
    int32_t row = -1;
    std::array<int16_t, kMaxPictureSide> records{};
};

// The rows of an 'I' picture of a form with colours, read one after another.
class PictureRows
{
public:
    // False when the bytes hold no such picture.
    bool open(std::span<const uint8_t> picture)
    {
        if (picture.size() < data::Picture::kHeadSize || picture[0] != data::Picture::kTag)
        {
            return false;
        }

        bytes_ = picture;
        form_ = static_cast<data::PictureForm>(picture[1]);
        width = word(picture, 2);
        height = word(picture, 4);

        const size_t records = word(picture, 10);

        pixels_ = data::Picture::kHeadSize + records * data::Picture::kColourSize;

        const size_t after = form_ == data::PictureForm::Runs
                                 ? (static_cast<size_t>(height) + 1) * 4
                                 : static_cast<size_t>(width) * static_cast<size_t>(height);

        if ((form_ != data::PictureForm::Colours && form_ != data::PictureForm::Runs) || width == 0 || height == 0 ||
            width > kMaxPictureSide || records == 0 || records > kMaxRecords || picture.size() < pixels_ + after)
        {
            return false;
        }

        recordBytes = picture.subspan(data::Picture::kHeadSize, records * data::Picture::kColourSize);

        for (int16_t& named : named_)
        {
            named = -1;
        }

        for (size_t i = 0; i < records; ++i)
        {
            named_[recordBytes[i * data::Picture::kColourSize]] = static_cast<int16_t>(i); // the last that names it
        }

        return true;
    }

    void read(int32_t row, RecordRow& out) const
    {
        if (out.row == row)
        {
            return;
        }

        out.row = row;

        for (int32_t x = 0; x < width; ++x)
        {
            out.records[static_cast<size_t>(x)] = -1;
        }

        if (row >= height)
        {
            return;
        }

        if (form_ == data::PictureForm::Colours)
        {
            take(pixels_ + static_cast<size_t>(row) * static_cast<size_t>(width), 0, width, out);
            return;
        }

        const size_t table = pixels_ + static_cast<size_t>(row) * 4;
        size_t at = word(bytes_, table) | static_cast<size_t>(word(bytes_, table + 2)) << 16;

        if (at + 2 > bytes_.size())
        {
            return;
        }

        int32_t runs = word(bytes_, at);

        at += 2;

        int32_t x = 0;

        for (; runs > 0 && at + 4 <= bytes_.size(); --runs)
        {
            x += word(bytes_, at);

            const int32_t length = word(bytes_, at + 2);

            take(at + 4, x, length, out);
            x += length;
            at += 4 + static_cast<size_t>(length);
        }
    }

    int32_t width = 0;
    int32_t height = 0;
    std::span<const uint8_t> recordBytes;

private:
    void take(size_t at, int32_t x, int32_t count, RecordRow& out) const
    {
        for (int32_t i = 0; i < count && x + i < width && at + static_cast<size_t>(i) < bytes_.size(); ++i)
        {
            out.records[static_cast<size_t>(x + i)] = named_[bytes_[at + static_cast<size_t>(i)]];
        }
    }

    std::span<const uint8_t> bytes_;
    std::array<int16_t, 256> named_{};
    data::PictureForm form_ = data::PictureForm::Plain;
    size_t pixels_ = 0;
};

uint16_t symbolWord(std::span<const uint8_t> symbol, size_t which)
{
    return word(symbol, which * 2);
}
} // namespace

scene::ViewRect smallRect(const scene::ViewRect& rect)
{
    const int32_t left = smallPlace(rect.left);
    const int32_t top = smallPlace(rect.top);
    const int32_t right = smallPlace(int32_t{rect.left} + rect.width);
    const int32_t bottom = smallPlace(int32_t{rect.top} + rect.height);
    scene::ViewRect small;

    small.set(static_cast<int16_t>(left), static_cast<int16_t>(top), static_cast<int16_t>(right - left),
              static_cast<int16_t>(bottom - top));

    return small;
}

ClipRect smallClip(const ClipRect& clip)
{
    return ClipRect{place16(clip.x1), place16(clip.y1), place16(clip.x2), place16(clip.y2)};
}

size_t shrinkPicture(std::span<const uint8_t> picture, const data::GamePalette& palette, size_t kept,
                     std::span<int16_t> work, std::span<uint8_t> out)
{
    PictureRows rows;

    if (work.size() < kShrinkWork || !rows.open(picture))
    {
        return 0;
    }

    const int32_t width = smallPlace(rows.width - 1) + 1;
    const int32_t height = smallPlace(rows.height - 1) + 1;
    const size_t table = data::Picture::kHeadSize + rows.recordBytes.size();
    size_t used = table + (static_cast<size_t>(height) + 1) * 4;

    if (used > out.size())
    {
        return 0;
    }

    Records records(rows.recordBytes, palette, kept, work.first(kShrinkWork));

    setWord(out, 0, data::Picture::kTag | static_cast<uint32_t>(data::PictureForm::Runs) << 8);
    setWord(out, 2, static_cast<uint32_t>(width));
    setWord(out, 4, static_cast<uint32_t>(height));
    setWord(out, 6, static_cast<uint32_t>(smallPlace(static_cast<int16_t>(word(picture, 6)))));
    setWord(out, 8, static_cast<uint32_t>(smallPlace(static_cast<int16_t>(word(picture, 8)))));
    setWord(out, 10, word(picture, 10));
    core::copyBytes(out.data() + data::Picture::kHeadSize, rows.recordBytes.data(), rows.recordBytes.size());

    RecordRow upper;
    RecordRow lower;

    for (int32_t y = 0; y < height; ++y)
    {
        const Cover down = coverOf(y);

        if (lower.row == down.from)
        {
            upper = lower;
        }

        rows.read(down.from, upper);
        rows.read(down.from + 1, lower);
        setDouble(out, table + static_cast<size_t>(y) * 4, static_cast<uint32_t>(used));

        const size_t countAt = used;

        used += 2;

        if (used > out.size())
        {
            return 0;
        }

        uint32_t runs = 0;
        size_t lengthAt = 0;
        int32_t runEnd = 0; // the column after the last run's
        bool inRun = false;

        for (int32_t x = 0; x < width; ++x)
        {
            const Cover across = coverOf(x);
            const auto recordAt = [&](const RecordRow& row, int32_t column)
            { return column < rows.width ? int32_t{row.records[static_cast<size_t>(column)]} : -1; };
            const std::array<int32_t, 4> covered = {recordAt(upper, across.from), recordAt(upper, across.from + 1),
                                                    recordAt(lower, across.from), recordAt(lower, across.from + 1)};
            const std::array<int32_t, 4> weights = {across.first * down.first, across.second * down.first,
                                                    across.first * down.second, across.second * down.second};
            int32_t record = covered[0];

            if (covered[1] != record || covered[2] != record || covered[3] != record)
            {
                record = records.of(covered, weights);
            }

            if (record < 0)
            {
                inRun = false;
                continue;
            }

            if (!inRun)
            {
                inRun = true;
                ++runs;

                if (used + 4 > out.size())
                {
                    return 0;
                }

                setWord(out, used, static_cast<uint32_t>(x - runEnd));
                lengthAt = used + 2;
                setWord(out, lengthAt, 0);
                used += 4;
            }

            if (used == out.size())
            {
                return 0;
            }

            out[used++] = records.index(static_cast<size_t>(record));
            setWord(out, lengthAt, uint32_t{word(out, lengthAt)} + 1);
            runEnd = x + 1;
        }

        setWord(out, countAt, runs);
    }

    setDouble(out, table + static_cast<size_t>(height) * 4, static_cast<uint32_t>(used));

    return used;
}

size_t shrinkSymbol(std::span<const uint8_t> symbol, std::span<uint8_t> out)
{
    if (symbol.size() < kSymbolHead)
    {
        return 0;
    }

    const int32_t width = symbolWord(symbol, 0);
    const bool prepared = (symbolWord(symbol, 1) & data::kSymbolDrawingOrder) != 0;
    const int32_t height = symbolWord(symbol, 1) & ~data::kSymbolDrawingOrder;
    const int32_t hotX = static_cast<int16_t>(symbolWord(symbol, 2));
    const int32_t hotY = static_cast<int16_t>(symbolWord(symbol, 3));
    const size_t rowBytes = symbolWord(symbol, 4);

    if (width == 0 || height == 0 || width > kMaxPictureSide || height > kMaxPictureSide ||
        rowBytes * 8 < static_cast<size_t>(width) ||
        symbol.size() < kSymbolHead + rowBytes * static_cast<size_t>(height))
    {
        return 0;
    }

    const int32_t left = smallPlace(-hotX);
    const int32_t top = smallPlace(-hotY);
    const int32_t smallWidth = smallPlace(width - 1 - hotX) - left + 1;
    const int32_t smallHeight = smallPlace(height - 1 - hotY) - top + 1;
    const size_t smallRow = (static_cast<size_t>(smallWidth) + 7) / 8;
    const size_t size = kSymbolHead + smallRow * static_cast<size_t>(smallHeight);

    if (size > out.size())
    {
        return 0;
    }

    core::setBytes(out.data(), 0, size);
    setWord(out, 0, static_cast<uint32_t>(smallWidth));
    setWord(out, 2, static_cast<uint32_t>(smallHeight) | data::kSymbolDrawingOrder);
    setWord(out, 4, static_cast<uint32_t>(-left));
    setWord(out, 6, static_cast<uint32_t>(-top));
    setWord(out, 8, static_cast<uint32_t>(smallRow));

    shrinkBits(
        -hotX, -hotY, width, height,
        [&](int32_t x, int32_t y)
        {
            const int32_t column = x + hotX;
            const uint8_t byte =
                symbol[kSymbolHead + rowBytes * static_cast<size_t>(y + hotY) + static_cast<size_t>(column / 8)];
            return (byte >> (prepared ? column % 8 : 7 - column % 8) & 1) != 0;
        },
        [&](int32_t x, int32_t y)
        {
            uint8_t& byte =
                out[kSymbolHead + smallRow * static_cast<size_t>(y - top) + static_cast<size_t>((x - left) / 8)];
            byte = static_cast<uint8_t>(byte | 1 << ((x - left) % 8));
        });

    return size;
}

std::span<const data::MirrorSpan> smallSpans(std::span<const data::MirrorSpan> spans, int32_t placeX, int32_t placeY,
                                             std::span<data::MirrorSpan> out)
{
    // Each small row takes the spans of one of the rows it covers: of four the first, the second and the fourth.
    size_t count = 0;
    const int32_t left = smallPlace(placeX);
    const int32_t top = smallPlace(placeY);

    for (const data::MirrorSpan& span : spans)
    {
        const int32_t y = placeY + span.y;
        const int32_t row = smallPlace(y);

        if ((y & 3) == 2 || count == out.size())
        {
            continue;
        }

        data::MirrorSpan& small = out[count++];

        small.y = static_cast<int16_t>(row - top);
        small.x1 = static_cast<int16_t>(smallPlace(placeX + span.x1) - left);
        small.x2 = static_cast<int16_t>(smallPlace(placeX + span.x2) - left);
    }

    return out.first(count);
}

std::span<uint8_t> SmallOverlay::smallCopy(std::span<const uint8_t> picture, const data::GamePalette& palette,
                                           size_t kept, sim::FlightHost& host)
{
    const size_t size = shrinkPicture(picture, palette, kept, work_, scratch_);
    const std::span<uint8_t> copy = size != 0 ? host.memory(size) : std::span<uint8_t>();

    if (copy.size() < size || size == 0)
    {
        return {};
    }

    core::copyBytes(copy.data(), scratch_.data(), size);

    return copy.first(size);
}

bool SmallOverlay::makeFonts(const scene::OverlayData& data, const data::Library& library, sim::FlightHost& host)
{
    // The letters of the small font, 5 x 7 in a cell of 6 x 8; the codes only the other two fonts have, made smaller
    // of their own. The cells keep the rows of the original's: 8 rows of the text's 6 (one above, one below), 12 of
    // the 16.
    struct Cell
    {
        std::span<const uint8_t> from;
        uint16_t height;
        int32_t above;  // the rows of the cell above the text's place
        int32_t letter; // the row of the cell the small font's glyph begins at
        size_t own;     // the codes from here on made of the font's own glyphs
    };

    const std::array<Cell, kFonts> cells = {{{data.font8x8, 8, 1, 0, kOwnGlyphsFrom},
                                             {data.font8x16, 12, 0, 2, kOwnGlyphsFrom},
                                             {data.statusFont, 12, 0, 2, data::Font::kGlyphs}}};
    const std::optional<data::LibraryEntry> entry = library.find(kSmallFontName);

    if (!entry)
    {
        return false;
    }

    const std::span<uint8_t> file = host.memory(entry->size);
    data::Font font;

    if (file.size() < entry->size || library.read(*entry, file) != data::LibraryRead::Ok ||
        font.open(file.first(entry->size)) != data::FontError::None)
    {
        return false;
    }

    const std::span<uint8_t> letters = host.memory(font.convertedSize());

    if (letters.size() < font.convertedSize() || font.convert(letters) != data::FontError::None)
    {
        return false;
    }

    const uint32_t width = font.width();

    for (size_t f = 0; f < kFonts; ++f)
    {
        const Cell& cell = cells[f];
        const size_t size = data::Font::kHeadSize + data::Font::kGlyphs * cell.height;
        const std::span<uint8_t> made = host.memory(size);

        if (made.size() < size || cell.from.size() < data::Font::kHeadSize || width > 8)
        {
            return false;
        }

        core::setBytes(made.data(), 0, size);
        setWord(made, 0, data::Font::kConvertedKind);
        setWord(made, 2, width);
        setWord(made, 4, cell.height);

        for (size_t glyph = 0; glyph < data::Font::kGlyphs; ++glyph)
        {
            const std::span<uint8_t> rows = made.subspan(data::Font::kHeadSize + glyph * cell.height, cell.height);
            const uint8_t letter = static_cast<uint8_t>(glyph);

            const auto set = [&](int32_t x, int32_t y)
            {
                if (y >= 0 && y < cell.height && x < static_cast<int32_t>(width))
                {
                    rows[static_cast<size_t>(y)] = static_cast<uint8_t>(rows[static_cast<size_t>(y)] | 1 << x);
                }
            };

            if (glyph >= cell.own)
            {
                shrinkBits(
                    0, 0, word(cell.from, 2), word(cell.from, 4), [&](int32_t x, int32_t y)
                    { return data::fontPixel(cell.from, letter, static_cast<uint32_t>(x), static_cast<uint32_t>(y)); },
                    [&](int32_t x, int32_t y) { set(x, y + cell.above); });

                continue;
            }

            for (uint32_t y = 0; y < font.height(); ++y)
            {
                for (uint32_t x = 0; x < width; ++x)
                {
                    if (data::fontPixel(letters, letter, x, y))
                    {
                        set(static_cast<int32_t>(x), static_cast<int32_t>(y) + cell.letter);
                    }
                }
            }
        }

        fonts_[f] = made.first(size);
    }

    return true;
}

bool SmallOverlay::makeStamp(const data::GamePalette& palette, const data::MapTables& map, sim::FlightHost& host)
{
    // The stamp as an 'I' picture of its own colours, a record for each index it has (its transparent one none).
    const size_t width = static_cast<size_t>(map.stampWidth);
    const size_t height = static_cast<size_t>(map.stampHeight);
    std::array<bool, 256> has{};
    size_t records = 0;

    for (const uint8_t pixel : map.stampPixels)
    {
        if (!has[pixel] && pixel != data::kStampTransparent)
        {
            has[pixel] = true;
            ++records;
        }
    }

    const size_t pixels = data::Picture::kHeadSize + records * data::Picture::kColourSize;
    const std::span<uint8_t> whole = host.memory(pixels + width * height);

    if (whole.size() < pixels + width * height || map.stampPixels.size() < width * height)
    {
        return false;
    }

    core::setBytes(whole.data(), 0, data::Picture::kHeadSize);
    setWord(whole, 0, data::Picture::kTag | static_cast<uint32_t>(data::PictureForm::Colours) << 8);
    setWord(whole, 2, static_cast<uint32_t>(width));
    setWord(whole, 4, static_cast<uint32_t>(height));
    setWord(whole, 10, static_cast<uint32_t>(records));

    size_t at = data::Picture::kHeadSize;

    for (size_t i = 0; i < has.size(); ++i)
    {
        if (has[i])
        {
            const data::Rgb colour = palette.frameColour(static_cast<uint8_t>(i));

            whole[at] = static_cast<uint8_t>(i);
            whole[at + 1] = colour.r;
            whole[at + 2] = colour.g;
            whole[at + 3] = colour.b;
            at += data::Picture::kColourSize;
        }
    }

    for (size_t y = 0; y < height; ++y)
    {
        core::copyBytes(whole.data() + at + y * width, map.stampPixels.data() + (height - 1 - y) * width, width);
    }

    stamp_ = smallCopy(whole.first(pixels + width * height), palette, 0, host);

    return !stamp_.empty();
}

bool SmallOverlay::make(const scene::OverlayData& data, const scene::CockpitPictures& cockpit,
                        const data::GamePalette& palette, const data::Library& fonts, const data::MapTables& map,
                        sim::FlightHost& host)
{
    size_t largest = static_cast<size_t>(map.stampWidth) * static_cast<size_t>(map.stampHeight) * 4;

    for (size_t i = 0; i < cockpit.count(); ++i)
    {
        largest = cockpit.bytes(i).size() > largest ? cockpit.bytes(i).size() : largest;
    }

    scratch_ = host.memory(largest);
    symbolBytes_ = host.memory(kSymbolBytes);

    const std::span<uint8_t> work = host.memory(kShrinkWork * sizeof(int16_t));

    if (scratch_.size() < largest || symbolBytes_.size() < kSymbolBytes ||
        work.size() < kShrinkWork * sizeof(int16_t) || reinterpret_cast<uintptr_t>(work.data()) % alignof(int16_t) != 0)
    {
        return false;
    }

    int16_t* const first = reinterpret_cast<int16_t*>(work.data());

    for (size_t i = 0; i < kShrinkWork; ++i)
    {
        new (first + i) int16_t(0);
    }

    work_ = std::span<int16_t>(first, kShrinkWork);
    cockpit_ = &cockpit;
    palette_ = &palette;

    for (size_t i = 0; i < cockpit.count(); ++i)
    {
        const std::span<uint8_t> small =
            smallCopy(cockpit.bytes(i), palette, i == data.attitudeTape ? 1 : palette.kept.size(), host);

        if (small.empty() || pictures_.add(palette, small, i == data.attitudeTape) != data::PictureError::None)
        {
            return false;
        }
    }

    return makeFonts(data, fonts, host) && makeStamp(palette, map, host);
}

std::span<uint8_t> SmallOverlay::smallSymbol(std::span<uint8_t> symbol)
{
    // By the bytes' place: the glyphs lie in the overlay's data as long as this lives.
    size_t slot = (reinterpret_cast<uintptr_t>(symbol.data()) * 2654435761u >> 8) & (kSymbols - 1);

    while (symbols_[slot].source != nullptr)
    {
        if (symbols_[slot].source == symbol.data())
        {
            return symbols_[slot].small;
        }

        slot = (slot + 1) & (kSymbols - 1);
    }

    const size_t size = shrinkSymbol(symbol, symbolBytes_.subspan(symbolBytesUsed_));

    if (size == 0 || symbolCount_ + 1 == kSymbols)
    {
        return symbol; // no room, or no whole symbol: drawn as it is
    }

    symbols_[slot] = {symbol.data(), symbolBytes_.subspan(symbolBytesUsed_, size)};
    symbolBytesUsed_ += size;
    ++symbolCount_;

    return symbols_[slot].small;
}

void SmallOverlay::draw(Rasteriser& raster, const OverlayItem& item)
{
    const scene::OverlayState& s = item.state;

    raster.setViewCentre(0, 0);
    raster.setClipRect(smallClip(ClipRect{s.clip.x1, s.clip.y1, s.clip.x2, s.clip.y2}));
    raster.setColour(s.colour);

    const int32_t x1 = smallPlace(item.x1 + s.centreX);
    const int32_t y1 = smallPlace(item.y1 + s.centreY);

    switch (item.kind)
    {
    case OverlayKind::Line:
        raster.lineClipped(x1, y1, smallPlace(item.x2 + s.centreX), smallPlace(item.y2 + s.centreY));
        break;

    case OverlayKind::Polygon:
    {
        raster.setColour2(s.colour2);
        raster.setFillMode(s.fill);
        raster.setPattern(s.pattern.data());

        std::array<Corner, OverlayItem::kMaxCorners> corners{};

        for (size_t i = 0; i < item.cornerCount && i < corners.size(); ++i)
        {
            corners[i] = Corner{place16(item.corners[i].x + s.centreX), place16(item.corners[i].y + s.centreY)};
        }

        raster.polygon(item.cornerCount, std::span<const Corner>(corners.data(), item.cornerCount));

        break;
    }

    case OverlayKind::Symbol:
        raster.setBitmapMode(s.bitmapMode);
        raster.symbol(smallSymbol(item.symbol), x1, y1);
        break;

    case OverlayKind::Text:
    {
        const size_t font = static_cast<size_t>(s.font) - 1;

        if (font >= kFonts)
        {
            break;
        }

        raster.setBitmapMode(s.bitmapMode);
        raster.setFont(fonts_[font]);

        const std::span<const uint8_t> characters(reinterpret_cast<const uint8_t*>(item.text.data()), item.text.size());

        raster.textBox(x1, s.font == OverlayFont::Font8x8 ? y1 - 1 : y1, characters, item.count);

        break;
    }

    case OverlayKind::Picture:
        for (size_t i = 0; i < cockpit_->count(); ++i)
        {
            if (cockpit_->bytes(i).data() == item.picture.data())
            {
                raster.picture(pictures_.bytes(i), x1, y1);
                break;
            }
        }

        break;

    case OverlayKind::Scene:
    case OverlayKind::Mirror:
        break;
    }
}

void SmallOverlay::stamp(Rasteriser& raster, int32_t x, int32_t y) const
{
    raster.setViewCentre(0, 0);
    raster.setClipRect(ClipRect{0, 0, kSmallWidth - 1, kSmallHeight - 1});
    raster.picture(stamp_, smallPlace(x), smallPlace(y));
}
} // namespace reborn::render::classic
