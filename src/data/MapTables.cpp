#include "data/MapTables.h"

#include "data/PeImage.h"
#include "data/Symbol.h"

namespace reborn::data
{

namespace
{
constexpr uint32_t kBmpPixelsOffset = 10;  // the BMP's head: where its pixels begin (32 bits)
constexpr uint32_t kBmpWidthOffset = 0x12; // its width and height (32 bits each)
constexpr uint32_t kBmpHeightOffset = 0x16;
constexpr uint32_t kBmpBitsOffset = 0x1C; // its bits a pixel (16 bits)
constexpr uint32_t kBmpHeadSize = 0x36;
constexpr int32_t kStampMostSide = 640;

uint32_t dword(std::span<const uint8_t> b, size_t at)
{
    return static_cast<uint32_t>(b[at] | b[at + 1] << 8 | b[at + 2] << 16 | static_cast<uint32_t>(b[at + 3]) << 24);
}

std::optional<uint32_t> dwordAt(const PeImage& image, uint32_t address)
{
    const std::optional<std::span<const uint8_t>> bytes = image.bytesAt(address, 4);

    if (!bytes)
    {
        return std::nullopt;
    }

    return dword(*bytes, 0);
}

bool textAt(const PeImage& image, uint32_t address, OverlayText& text)
{
    for (size_t i = 0; i < OverlayText::kMaxText; ++i)
    {
        const std::optional<std::span<const uint8_t>> byte = image.bytesAt(address + static_cast<uint32_t>(i), 1);

        if (!byte)
        {
            return false;
        }

        if ((*byte)[0] == 0)
        {
            text.length = static_cast<uint8_t>(i);
            return true;
        }

        text.bytes[i] = static_cast<char>((*byte)[0]);
    }

    return false;
}

// The glyph at the address: its head and its rows, checked.
std::span<const uint8_t> glyphAt(const PeImage& image, uint32_t address)
{
    const std::optional<std::span<const uint8_t>> head = image.bytesAt(address, sizeof(SymbolHeadRecord));

    if (!head)
    {
        return {};
    }

    const uint16_t height = static_cast<uint16_t>(((*head)[2] | (*head)[3] << 8) & ~kSymbolDrawingOrder);
    const int16_t bytesPerRow = static_cast<int16_t>((*head)[8] | (*head)[9] << 8);

    if (bytesPerRow < 0)
    {
        return {};
    }

    const uint32_t size =
        static_cast<uint32_t>(sizeof(SymbolHeadRecord)) + static_cast<uint32_t>(bytesPerRow) * uint32_t{height};
    const std::optional<std::span<const uint8_t>> bytes = image.bytesAt(address, size);
    Symbol symbol;

    if (!bytes || symbol.open(*bytes) != SymbolError::None)
    {
        return {};
    }

    return *bytes;
}

// A byte register's value (al, cl, dl, bl, ah, ch, dh, bh) from the 32-bit registers; nothing when not known.
struct Registers
{
    std::array<uint32_t, 8> value{};
    std::array<bool, 8> known{};

    std::optional<uint8_t> byte(uint8_t r) const
    {
        const uint8_t whole = static_cast<uint8_t>(r & 3);

        if (!known[whole])
        {
            return std::nullopt;
        }

        return static_cast<uint8_t>(value[whole] >> (8 * (r >> 2)));
    }

    void setByte(uint8_t r, uint8_t v)
    {
        const uint8_t whole = static_cast<uint8_t>(r & 3);
        const uint32_t shift = 8u * (r >> 2);

        value[whole] = (known[whole] ? value[whole] : 0u) & ~(0xFFu << shift);
        value[whole] |= uint32_t{v} << shift;
        known[whole] = true; // the other bytes are not read
    }
};
} // namespace

bool fixedPaletteFromCode(std::span<const uint8_t> code, std::span<uint8_t> out)
{
    constexpr size_t kMostFrame = 0x1000;
    std::array<int16_t, kMostFrame> written{}; // -1 not written, else the byte

    for (int16_t& w : written)
    {
        w = -1;
    }

    Registers regs;
    int64_t esp = 0;   // relative to the routine's start
    int64_t frame = 1; // the esp after the sub (1: not yet)
    size_t i = 0;
    const auto at = [&](size_t k) -> int32_t { return i + k < code.size() ? code[i + k] : -1; };

    while (i < code.size())
    {
        const int32_t op = at(0);

        if (op == 0x81 && at(1) == 0xEC && i + 6 <= code.size())
        {
            // sub esp, imm32
            esp -= static_cast<int64_t>(dword(code, i + 2));
            frame = frame == 1 ? esp : frame;
            i += 6;
        }
        else if (op >= 0x50 && op <= 0x57)
        {
            esp -= 4; // push r32
            i += 1;
        }
        else if (op == 0x33 && at(1) >= 0xC0 && ((at(1) >> 3) & 7) == (at(1) & 7))
        {
            regs.value[static_cast<size_t>(at(1) & 7)] = 0; // xor r32, r32
            regs.known[static_cast<size_t>(at(1) & 7)] = true;
            i += 2;
        }
        else if (op >= 0xB0 && op <= 0xB7 && at(1) >= 0)
        {
            regs.setByte(static_cast<uint8_t>(op - 0xB0), static_cast<uint8_t>(at(1)));
            i += 2;
        }
        else if (op >= 0xB8 && op <= 0xBF && i + 5 <= code.size())
        {
            regs.value[static_cast<size_t>(op - 0xB8)] = dword(code, i + 1);
            regs.known[static_cast<size_t>(op - 0xB8)] = true;
            i += 5;
        }
        else if ((op == 0x88 || op == 0xC6) && at(2) == 0x24 && ((at(1) & 0xC7) == 0x44 || (at(1) & 0xC7) == 0x84))
        {
            // mov byte [esp + disp], r8 or imm8
            const bool wide = (at(1) & 0x80) != 0;
            int64_t displacement = 0;
            size_t length = 0;

            if (wide)
            {
                if (i + 7 > code.size())
                {
                    break;
                }

                displacement = static_cast<int32_t>(dword(code, i + 3));
                length = 7;
            }
            else
            {
                if (at(3) < 0)
                {
                    break;
                }

                displacement = static_cast<int8_t>(at(3));
                length = 4;
            }

            std::optional<uint8_t> value;

            if (op == 0xC6)
            {
                if ((at(1) & 0x38) != 0 || at(static_cast<size_t>(length)) < 0)
                {
                    break;
                }

                value = static_cast<uint8_t>(at(static_cast<size_t>(length)));
                ++length;
            }
            else
            {
                value = regs.byte(static_cast<uint8_t>((at(1) >> 3) & 7));
            }

            if (!value || frame == 1)
            {
                return false;
            }

            const int64_t place = esp + displacement - frame;

            if (place >= 0 && place < static_cast<int64_t>(kMostFrame))
            {
                if (written[static_cast<size_t>(place)] >= 0)
                {
                    return false;
                }

                written[static_cast<size_t>(place)] = *value;
            }

            i += length;
        }
        else
        {
            break;
        }
    }

    if (out.size() > kMostFrame)
    {
        return false;
    }

    for (size_t k = 0; k < out.size(); ++k)
    {
        if (written[k] < 0)
        {
            return false;
        }

        out[k] = static_cast<uint8_t>(written[k]);
    }

    return true;
}

std::optional<MapTables> readMapTables(std::span<const uint8_t> fsim)
{
    const std::optional<PeImage> image = PeImage::parse(fsim);

    if (!image)
    {
        return std::nullopt;
    }

    MapTables t;

    const std::optional<std::span<const uint8_t>> code =
        image->bytesAt(kFixedPaletteCodeAddress, kFixedPaletteCodeEnd - kFixedPaletteCodeAddress);
    std::array<uint8_t, 3 * GamePalette::kColours> rgb{};

    if (!code || !fixedPaletteFromCode(*code, rgb))
    {
        return std::nullopt;
    }

    for (size_t c = 0; c < t.fixedColours.size(); ++c)
    {
        t.fixedColours[c] = {rgb[3 * c], rgb[3 * c + 1], rgb[3 * c + 2]};
    }

    for (size_t k = 0; k < kMapSymbols; ++k)
    {
        t.symbols[k] = glyphAt(*image, kMapSymbolsAddress + static_cast<uint32_t>(k) * kMapGlyphStride);

        if (t.symbols[k].empty())
        {
            return std::nullopt;
        }
    }

    for (size_t k = 0; k < t.aircraftSymbols.size(); ++k)
    {
        const std::optional<uint32_t> address =
            dwordAt(*image, kMapAircraftSymbolsAddress + static_cast<uint32_t>(4 * k));

        t.aircraftSymbols[k] = address ? glyphAt(*image, *address) : std::span<const uint8_t>();

        if (t.aircraftSymbols[k].empty())
        {
            return std::nullopt;
        }
    }

    for (size_t k = 0; k < kBigDigits; ++k)
    {
        const std::optional<uint32_t> address = dwordAt(*image, kBigDigitsAddress + static_cast<uint32_t>(4 * k));

        t.digits[k] = address ? glyphAt(*image, *address) : std::span<const uint8_t>();

        if (t.digits[k].empty())
        {
            return std::nullopt;
        }
    }

    // The clock's face: an 8-bit BMP whose rows are in the image.
    const std::optional<std::span<const uint8_t>> head = image->bytesAt(kStampPictureAddress, kBmpHeadSize);

    if (!head || (*head)[0] != 'B' || (*head)[1] != 'M' ||
        ((*head)[kBmpBitsOffset] | (*head)[kBmpBitsOffset + 1] << 8) != 8)
    {
        return std::nullopt;
    }

    const int32_t width = static_cast<int32_t>(dword(*head, kBmpWidthOffset));
    const int32_t height = static_cast<int32_t>(dword(*head, kBmpHeightOffset));

    if (width <= 0 || height <= 0 || width > kStampMostSide || height > kStampMostSide || width % 4 != 0)
    {
        return std::nullopt;
    }

    const std::optional<std::span<const uint8_t>> pixels =
        image->bytesAt(kStampPictureAddress + dword(*head, kBmpPixelsOffset), static_cast<uint32_t>(width * height));

    if (!pixels)
    {
        return std::nullopt;
    }

    t.stampPixels = *pixels;
    t.stampWidth = static_cast<int16_t>(width);
    t.stampHeight = static_cast<int16_t>(height);

    const bool ok = textAt(*image, kMapLabelNameAddress, t.labelName) &&
                    textAt(*image, kMapLabelSideAddress, t.labelSide) &&
                    textAt(*image, kMapLabelSide2Address, t.labelSide2) &&
                    textAt(*image, kMapLabelHeadingAddress, t.labelHeading) &&
                    textAt(*image, kMapLabelSpeedAddress, t.labelSpeed) &&
                    textAt(*image, kMapLabelAltitudeAddress, t.labelAltitude) &&
                    textAt(*image, kMapLabelClimbAddress, t.labelClimb);

    if (!ok)
    {
        return std::nullopt;
    }

    return t;
}

} // namespace reborn::data
