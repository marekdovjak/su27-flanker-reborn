// The symbols, the text and the pictures (.claude/docs/render-classic.md "Symbols and text", "Pictures").
#include "render/classic/Rasteriser.h"

#include "core/Bytes.h"
#include "data/Font.h"
#include "render/classic/RasteriserMath.h"

#include <bit>

namespace reborn::render::classic
{

namespace
{
// A little-endian word or double word of the bytes at an offset; the bytes outside them read as 0 and flag `past`.
uint16_t read16(std::span<const uint8_t> bytes, int64_t offset, bool& past)
{
    if (offset >= 0 && offset + 2 <= static_cast<int64_t>(bytes.size()))
    {
        const uint8_t* const at = bytes.data() + static_cast<size_t>(offset);

        return static_cast<uint16_t>(at[0] | (at[1] << 8));
    }

    uint16_t value = 0;

    for (int64_t i = 0; i < 2; ++i)
    {
        const int64_t at = offset + i;

        if (at >= 0 && at < static_cast<int64_t>(bytes.size()))
        {
            value = static_cast<uint16_t>(value | (bytes[static_cast<size_t>(at)] << (8 * i)));
        }
        else
        {
            past = true;
        }
    }

    return value;
}

uint32_t read32(std::span<const uint8_t> bytes, int64_t offset, bool& past)
{
    if (offset >= 0 && offset + 4 <= static_cast<int64_t>(bytes.size()))
    {
        const uint8_t* const at = bytes.data() + static_cast<size_t>(offset);

        return at[0] | (uint32_t{at[1]} << 8) | (uint32_t{at[2]} << 16) | (uint32_t{at[3]} << 24);
    }

    uint32_t value = 0;

    for (int64_t i = 0; i < 4; ++i)
    {
        const int64_t at = offset + i;

        if (at >= 0 && at < static_cast<int64_t>(bytes.size()))
        {
            value |= uint32_t{bytes[static_cast<size_t>(at)]} << (8 * i);
        }
        else
        {
            past = true;
        }
    }

    return value;
}
} // namespace

uint32_t Rasteriser::readBits(const Blit& blit, int64_t offset) const
{
    // The bits past a symbol's or a font's bytes lie outside the width (masked) unless the head lies about its
    // bytes per row; the original reads whatever follows.
    bool past = false;

    return read32(blit.bits, offset, past);
}

void Rasteriser::plot(int64_t offset, uint8_t colour, uint16_t op)
{
    if (!inside(offset))
    {
        return;
    }

    uint8_t& pixel = target_.pixels[offset];

    switch (op)
    {
    case 4:
        pixel = static_cast<uint8_t>(pixel ^ colour);
        break;
    case 8:
        pixel = static_cast<uint8_t>(pixel | colour);
        break;
    case 12:
        pixel = static_cast<uint8_t>(pixel & colour);
        break;
    default:
        pixel = colour;
        break;
    }
}

void Rasteriser::plotBits(int64_t& offset, uint32_t bits, uint8_t colour, uint16_t op)
{
    // A double word's 32 pixels, its set bits plotted from bit 0; the offset ends 32 pixels on.
    if (bits == 0)
    {
        offset += 32;
        return;
    }

    uint32_t left = 32;

    for (;;)
    {
        const uint32_t first = static_cast<uint32_t>(std::countr_zero(bits));

        offset += first;
        plot(offset, colour, op);
        ++offset;

        const uint32_t used = first + 1;

        left -= used;

        if (left == 0)
        {
            return;
        }

        bits = core::x86::shr(bits, static_cast<int32_t>(used));

        if (bits == 0)
        {
            offset += left;
            return;
        }
    }
}

void Rasteriser::blitSymbol(Blit& blit, int16_t x, int16_t y)
{
    if (y > clip_.y2)
    {
        return;
    }

    int16_t bottom = sub16(add16(y, static_cast<int16_t>(blit.height)), 1);

    if (bottom < clip_.y1)
    {
        return;
    }

    if (y < clip_.y1)
    {
        // The rows above skipped by a 16-bit product.
        const int16_t skipped = mul16(sub16(clip_.y1, y), static_cast<int16_t>(blit.bytesPerRow));

        blit.source += static_cast<uint16_t>(skipped);
        y = clip_.y1;
    }

    if (bottom > clip_.y2)
    {
        bottom = clip_.y2;
    }

    blit.rowsLeft = add16(sub16(bottom, y), 1);
    blitRows(blit, x, y);
}

void Rasteriser::blitRows(Blit& blit, int16_t x, int16_t y)
{
    if (x > clip_.x2)
    {
        return;
    }

    int16_t right = sub16(add16(x, static_cast<int16_t>(blit.width)), 1);

    if (right < clip_.x1)
    {
        return;
    }

    if (right > clip_.x2)
    {
        right = clip_.x2;
    }

    const uint16_t extent = static_cast<uint16_t>(sub16(right, x));
    uint16_t lastByte = static_cast<uint16_t>(extent >> 3);
    uint32_t firstMask = 0xFFFFFFFFu;

    if (x < clip_.x1)
    {
        // Whole bytes skipped; the bits of the rest left of the clip masked out of the first double word.
        const int16_t skip = sub16(clip_.x1, x);
        uint16_t bytes = static_cast<uint16_t>(static_cast<uint16_t>(skip) & 0xFFF8);

        x = add16(x, static_cast<int16_t>(bytes));
        bytes = static_cast<uint16_t>(bytes >> 3);
        lastByte = static_cast<uint16_t>(lastByte - bytes);
        blit.source += bytes;
        firstMask = core::x86::shl(uint32_t{0xFFFFFFFFu}, static_cast<int32_t>(static_cast<uint8_t>(skip) & 7));
    }

    const uint8_t lastBit = static_cast<uint8_t>(((lastByte & 3) << 3) + (extent & 7));
    const uint32_t lastMask =
        core::x86::shr(uint32_t{0xFFFFFFFFu}, static_cast<int32_t>(static_cast<uint8_t>(31 - lastBit)));
    const uint16_t wordsLess1 = static_cast<uint16_t>((lastByte >> 2) + 1 - 1);
    int64_t offset = int64_t{target_.stride} * static_cast<uint16_t>(y) + x;
    const uint16_t op = static_cast<uint16_t>(bitmapMode_ & 0xC);
    const uint8_t colour = colour_;

    if (wordsLess1 == 0)
    {
        // Within one double word a row.
        const uint32_t mask = firstMask & lastMask;

        for (;;)
        {
            uint32_t rest = target_.stride;
            uint32_t bits = readBits(blit, blit.source) & mask;

            while (bits != 0)
            {
                const uint32_t first = static_cast<uint32_t>(std::countr_zero(bits));

                offset += first;
                plot(offset, colour, op);
                ++offset;
                bits = core::x86::shr(bits, static_cast<int32_t>(first));
                rest -= first + 1;
                bits >>= 1;
            }

            offset += static_cast<int32_t>(rest);
            blit.source += static_cast<int32_t>(blit.bytesPerRow);

            const int32_t rowsLeft = int32_t{blit.rowsLeft} - 1;

            blit.rowsLeft = static_cast<int16_t>(rowsLeft);

            if (rowsLeft <= 0)
            {
                return;
            }
        }
    }

    // Several double words a row: the first masked, the middle whole, the last masked. The bytes per row are lowered
    // by those read (and stay so for the text's next glyphs).
    const uint32_t words = uint32_t{wordsLess1} + 1;

    blit.bytesPerRow -= words * 4;

    const int32_t frameSkip = static_cast<int32_t>(uint32_t{target_.stride} - words * 32);

    for (;;)
    {
        int8_t count = static_cast<int8_t>(static_cast<uint8_t>(wordsLess1));

        plotBits(offset, readBits(blit, blit.source) & firstMask, colour, op);
        blit.source += 4;

        for (;;)
        {
            const int32_t next = int32_t{count} - 1;

            count = static_cast<int8_t>(next);

            if (next > 0)
            {
                plotBits(offset, readBits(blit, blit.source), colour, op);
                blit.source += 4;
            }
            else if (next < 0)
            {
                break;
            }
            else
            {
                plotBits(offset, readBits(blit, blit.source) & lastMask, colour, op);
                blit.source += 4;

                break;
            }
        }

        offset += frameSkip;
        blit.source += static_cast<int32_t>(blit.bytesPerRow);

        const int32_t rowsLeft = int32_t{blit.rowsLeft} - 1;

        blit.rowsLeft = static_cast<int16_t>(rowsLeft);

        if (rowsLeft <= 0)
        {
            return;
        }
    }
}

void Rasteriser::symbol(std::span<uint8_t> symbolBytes, int32_t x, int32_t y)
{
    if (symbolBytes.size() < 10)
    {
        report(Anomaly::ReadPastData);
        return;
    }

    bool past = false;
    const std::span<const uint8_t> bytes = symbolBytes;
    const uint32_t width = read16(bytes, 0, past);
    const uint16_t heightWord = read16(bytes, 2, past);
    const uint16_t bytesPerRow = read16(bytes, 8, past);

    if ((heightWord & 0x8000) == 0)
    {
        // Prepared once: every byte of its rows reversed, bit 15 of the height set.
        const uint32_t count = uint32_t{heightWord} * bytesPerRow;
        uint32_t reversed = 0;

        for (size_t at = 10; reversed < count && at < symbolBytes.size(); ++at, ++reversed)
        {
            symbolBytes[at] = data::reversedBits(symbolBytes[at]);
        }

        if (reversed < count)
        {
            report(Anomaly::ReadPastData);
        }

        const uint16_t prepared = static_cast<uint16_t>(heightWord | 0x8000);

        symbolBytes[2] = static_cast<uint8_t>(prepared);
        symbolBytes[3] = static_cast<uint8_t>(prepared >> 8);
    }

    const int16_t hotX = static_cast<int16_t>(read16(bytes, 4, past));
    const int16_t hotY = static_cast<int16_t>(read16(bytes, 6, past));
    Blit blit;

    blit.bits = bytes.subspan(10);
    blit.width = width;
    blit.height = static_cast<uint16_t>(heightWord & 0x7FFF);
    blit.bytesPerRow = bytesPerRow;
    blitSymbol(blit, add16(sub16(x, hotX), centreX_), add16(sub16(y, hotY), centreY_));
}

void Rasteriser::text(int32_t x, int32_t y, std::span<const uint8_t> characters, int32_t count)
{
    int16_t left = add16(x, centreX_);
    int16_t top = add16(y, centreY_);

    if (font_.empty())
    {
        return;
    }

    if (font_.size() < 6)
    {
        report(Anomaly::ReadPastData);
        return;
    }

    bool past = false;
    Blit blit;

    blit.bits = font_;
    blit.width = read16(font_, 2, past);
    blit.bytesPerRow = (blit.width + 7) >> 3;
    blit.height = read16(font_, 4, past);

    const uint32_t glyphSize = blit.bytesPerRow * blit.height;
    uint32_t base = 6;

    if (top > clip_.y2)
    {
        return;
    }

    int16_t bottom = sub16(add16(top, static_cast<int16_t>(blit.height)), 1);

    if (bottom < clip_.y1)
    {
        return;
    }

    if (top < clip_.y1)
    {
        base += uint32_t{static_cast<uint16_t>(sub16(clip_.y1, top))} * blit.bytesPerRow;
        top = clip_.y1;
    }

    if (bottom > clip_.y2)
    {
        bottom = clip_.y2;
    }

    const int16_t rows = add16(sub16(bottom, top), 1);

    if (left > clip_.x2)
    {
        return;
    }

    const uint32_t extent = blit.width * static_cast<uint32_t>(count);
    const int16_t right = sub16(add16(static_cast<int32_t>(extent), left), 1);

    if (right < clip_.x1)
    {
        return;
    }

    int64_t next = 0;

    if (left < clip_.x1)
    {
        // The whole characters left of the clip rectangle skipped (a 32-bit division by the width).
        const int32_t distance = int32_t{static_cast<uint16_t>(clip_.x1)} - left;
        const auto division =
            core::x86::idiv(static_cast<int64_t>(static_cast<uint32_t>(distance)), static_cast<int32_t>(blit.width));

        if (division.faulted())
        {
            report(Anomaly::DivisionFault);
            return;
        }

        count = core::x86::sub(count, division.quotient);
        next += division.quotient;
        left = static_cast<int16_t>(
            core::x86::add(core::x86::mul(division.quotient, static_cast<int32_t>(blit.width)), int32_t{left}));
    }

    if (right > clip_.x2)
    {
        // The count lowered by the overhang / 8, whatever the width.
        const uint32_t overhang = static_cast<uint16_t>(sub16(right, clip_.x2));

        count = core::x86::sub(count, static_cast<int32_t>(overhang >> 3));
    }

    for (;;)
    {
        if (next < 0 || next >= static_cast<int64_t>(characters.size()))
        {
            report(Anomaly::ReadPastData);
            return;
        }

        const uint8_t character = characters[static_cast<size_t>(next)];

        ++next;
        blit.source = static_cast<int32_t>(uint32_t{character} * glyphSize + base);
        blit.rowsLeft = rows;

        const int16_t following = add16(left, static_cast<int16_t>(blit.width));

        blitRows(blit, left, top);
        left = following;

        const int64_t remaining = int64_t{count} - 1;

        count = static_cast<int32_t>(remaining);

        if (remaining <= 0)
        {
            return;
        }
    }
}

void Rasteriser::textBox(int32_t x, int32_t y, std::span<const uint8_t> characters, int32_t length)
{
    if (length <= 0)
    {
        size_t end = 0;

        while (end < characters.size() && characters[end] != 0)
        {
            ++end;
        }

        if (end == characters.size())
        {
            report(Anomaly::ReadPastData);
        }

        length = static_cast<int32_t>(end);
    }

    text(x, y, characters, length);
}

void Rasteriser::picture(std::span<const uint8_t> picture, int32_t x, int32_t y)
{
    bool past = false;
    const uint16_t kind = read16(picture, 0, past);

    if (past)
    {
        report(Anomaly::ReadPastData);
        return;
    }

    if ((kind & 0xFF) != 0x49)
    {
        return;
    }

    const uint8_t form = static_cast<uint8_t>(kind >> 8);
    const uint16_t width = read16(picture, 2, past);
    const uint16_t height = read16(picture, 4, past);
    int16_t left = add16(static_cast<int16_t>(x), centreX_);
    int16_t top = add16(static_cast<int16_t>(y), centreY_);
    int64_t source = 6;

    if (form != 0)
    {
        left = sub16(left, static_cast<int16_t>(read16(picture, 6, past)));
        top = sub16(top, static_cast<int16_t>(read16(picture, 8, past)));

        const uint16_t colours = read16(picture, 10, past);

        if ((colours & 0xFF00) != 0)
        {
            return;
        }

        source += int64_t{colours} * 4 + 6;

        if (form != 1 && form != 2)
        {
            return;
        }
    }

    const auto copy = [&](int64_t to, int64_t from, uint32_t count)
    {
        if (from >= 0 && to >= 0 && from + count <= static_cast<int64_t>(picture.size()) &&
            to + count <= static_cast<int64_t>(target_.size))
        {
            core::copyBytes(target_.pixels + static_cast<size_t>(to), picture.data() + static_cast<size_t>(from),
                            count);

            return;
        }

        for (uint32_t i = 0; i < count; ++i)
        {
            const int64_t at = from + i;
            uint8_t value = 0;

            if (at >= 0 && at < static_cast<int64_t>(picture.size()))
            {
                value = picture[static_cast<size_t>(at)];
            }
            else
            {
                past = true;
            }

            put(to + i, value);
        }
    };

    if (top > clip_.y2)
    {
        return;
    }

    int16_t bottom = sub16(add16(top, static_cast<int16_t>(height)), 1);

    if (bottom < clip_.y1)
    {
        return;
    }

    if (bottom > clip_.y2)
    {
        bottom = clip_.y2;
    }

    const int16_t end = add16(bottom, 1);
    const uint32_t rowsAbove = top < clip_.y1 ? static_cast<uint16_t>(sub16(clip_.y1, top)) : 0u;

    if (top < clip_.y1)
    {
        top = clip_.y1;
    }

    int16_t rows = sub16(end, top);

    if (left > clip_.x2)
    {
        return;
    }

    int16_t right = sub16(add16(left, static_cast<int16_t>(width)), 1);

    if (right < clip_.x1)
    {
        return;
    }

    if (right > clip_.x2)
    {
        right = clip_.x2;
    }

    uint32_t columnsLeft = 0;

    if (left < clip_.x1)
    {
        columnsLeft = static_cast<uint16_t>(sub16(clip_.x1, left));
        left = add16(left, static_cast<int16_t>(columnsLeft));
    }

    const uint16_t visible = static_cast<uint16_t>(add16(sub16(right, left), 1));

    // Both halves unsigned, as the original takes x and y.
    int64_t offset = int64_t{target_.stride} * static_cast<uint16_t>(top) + static_cast<uint16_t>(left);

    if (form != 2)
    {
        // Whole rows of pixels. The skip of the source's row takes its high word from the frame's (the original's).
        source += static_cast<int32_t>(uint32_t{width} * rowsAbove) + columnsLeft;

        const uint32_t frameSkip = uint32_t{target_.stride} - visible;
        const uint32_t sourceSkip = (frameSkip & 0xFFFF0000u) | static_cast<uint16_t>(width - visible);

        for (;;)
        {
            copy(offset, source, visible);
            offset += visible;
            source += visible;

            const int32_t rowsLeft = int32_t{rows} - 1;

            rows = static_cast<int16_t>(rowsLeft);

            if (rowsLeft <= 0)
            {
                break;
            }

            offset += static_cast<int32_t>(frameSkip);
            source += static_cast<int32_t>(sourceSkip);
        }

        if (past)
        {
            report(Anomaly::ReadPastData);
        }

        return;
    }

    // Rows of runs: each row's offset in a table, its count of runs, each run a gap and its pixels.
    int64_t table = source + static_cast<int32_t>(rowsAbove << 2);
    int64_t rowStart = offset;

    for (;;)
    {
        int64_t at = static_cast<int64_t>(read32(picture, table, past));

        table += 4;

        int16_t runs = static_cast<int16_t>(read16(picture, at, past));

        at += 2;

        int64_t to = rowStart;
        int32_t remaining = static_cast<int32_t>(columnsLeft);
        uint32_t gap = 0;
        uint32_t length = 0;

        // 0: the next run; 1: a gap then pixels; 2: pixels; 3: the row is done.
        int state = 0;
        bool skipping = columnsLeft != 0;

        if (!skipping)
        {
            remaining = visible;
        }

        while (state != 3)
        {
            if (state == 0)
            {
                const int32_t runsLeft = int32_t{runs} - 1;

                runs = static_cast<int16_t>(runsLeft);

                if (runsLeft < 0)
                {
                    state = 3;
                    break;
                }

                gap = read16(picture, at, past);
                length = read16(picture, at + 2, past);
                at += 4;

                if (skipping)
                {
                    if (remaining < static_cast<int32_t>(gap))
                    {
                        gap -= static_cast<uint32_t>(remaining);
                        remaining = visible;
                        skipping = false;
                        state = 1;

                        continue;
                    }

                    remaining -= static_cast<int32_t>(gap);

                    if (remaining < static_cast<int32_t>(length))
                    {
                        at += remaining;
                        length -= static_cast<uint32_t>(remaining);
                        remaining = visible;
                        skipping = false;
                        state = 2;

                        continue;
                    }

                    remaining -= static_cast<int32_t>(length);
                    at += length;

                    continue;
                }

                state = 1;
            }

            if (state == 1)
            {
                if (static_cast<int32_t>(gap) >= remaining)
                {
                    state = 3;
                    break;
                }

                remaining -= static_cast<int32_t>(gap);
                to += gap;
                state = 2;
            }

            if (state == 2)
            {
                if (static_cast<int32_t>(length) >= remaining)
                {
                    copy(to, at, static_cast<uint32_t>(remaining));
                    state = 3;

                    break;
                }

                remaining -= static_cast<int32_t>(length);
                copy(to, at, length);
                to += length;
                at += length;
                state = 0;
            }
        }

        const int32_t rowsLeft = int32_t{rows} - 1;

        rows = static_cast<int16_t>(rowsLeft);

        if (rowsLeft <= 0)
        {
            break;
        }

        rowStart += target_.stride;
    }

    if (past)
    {
        report(Anomaly::ReadPastData);
    }
}

} // namespace reborn::render::classic
