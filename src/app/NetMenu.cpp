#include "app/NetMenu.h"

namespace reborn::app
{

namespace
{
// Windows' static colours of the frame's palette (data::systemColour).
constexpr uint8_t kBackground = 0;
constexpr uint8_t kFrame = 248;
constexpr uint8_t kText = 255;
constexpr uint8_t kDim = 248;

// The keys by their scan codes (set 1).
constexpr uint16_t kEscape = 0x01;
constexpr uint16_t kDigit1 = 0x02; // .. 9 at 0x0A, 0 at 0x0B
constexpr uint16_t kDigit0 = 0x0B;
constexpr uint16_t kBackspace = 0x0E;
constexpr uint16_t kEnter = 0x1C;
constexpr uint16_t kNumpadEnter = 0x11C;
constexpr uint16_t kLetterH = 0x23;
constexpr uint16_t kSemicolon = 0x27;
constexpr uint16_t kComma = 0x33;
constexpr uint16_t kPoint = 0x34;
constexpr uint16_t kNumpadPoint = 0x53;

// The numpad's keys from 0x47 on.
constexpr std::string_view kNumpad = "789-456+1230";
constexpr uint16_t kNumpad7 = 0x47;

constexpr int32_t kTextScale = 2;
constexpr int32_t kAddressX = 350;
constexpr int32_t kAddressY = 126;

struct Canvas
{
    std::span<uint8_t> picture;
    std::span<const uint8_t> font;
    int32_t width = 0;
    int32_t height = 0;

    void set(int32_t x, int32_t y, uint8_t colour)
    {
        if (x >= 0 && y >= 0 && x < NetMenu::kWidth && y < NetMenu::kHeight)
        {
            picture[static_cast<size_t>(y) * NetMenu::kWidth + static_cast<size_t>(x)] = colour;
        }
    }
    void frame(int32_t x, int32_t y, int32_t w, int32_t h, uint8_t colour)
    {
        for (int32_t i = 0; i < w; ++i)
        {
            set(x + i, y, colour);
            set(x + i, y + h - 1, colour);
        }
        for (int32_t i = 0; i < h; ++i)
        {
            set(x, y + i, colour);
            set(x + w - 1, y + i, colour);
        }
    }
    void text(int32_t x, int32_t y, std::string_view line, int32_t scale, uint8_t colour)
    {
        for (const char letter : line)
        {
            for (int32_t row = 0; row < height * scale; ++row)
            {
                for (int32_t column = 0; column < width * scale; ++column)
                {
                    if (data::fontPixel(font, static_cast<uint8_t>(letter), static_cast<uint32_t>(column / scale),
                                        static_cast<uint32_t>(row / scale)))
                    {
                        set(x + column, y + row, colour);
                    }
                }
            }
            x += width * scale;
        }
    }
    int32_t lengthOf(std::string_view line, int32_t scale) const
    {
        return static_cast<int32_t>(line.size()) * width * scale;
    }
};
} // namespace

NetMenu::NetMenu(std::string_view address, std::string_view own, bool quits)
    : address_(address.substr(0, kMostAddress)), own_(own), quits_(quits)
{
}

std::span<const NetMenu::Button> NetMenu::buttons()
{
    static constexpr std::array<Button, 16> kButtons{{
        {30, 100, 280, 64, "Fly alone", 'A'},
        {30, 184, 280, 64, "Host a game", 'H'},
        {30, 352, 280, 64, "Quit", 'Q'},
        {340, 352, 270, 64, "Join", 'J'},
        {340, 168, 62, 40, "1", '1'},
        {409, 168, 62, 40, "2", '2'},
        {478, 168, 62, 40, "3", '3'},
        {547, 168, 63, 40, "<", '<'},
        {340, 214, 62, 40, "4", '4'},
        {409, 214, 62, 40, "5", '5'},
        {478, 214, 62, 40, "6", '6'},
        {547, 214, 63, 86, ".", '.'},
        {340, 260, 62, 40, "7", '7'},
        {409, 260, 62, 40, "8", '8'},
        {478, 260, 62, 40, "9", '9'},
        {340, 306, 270, 40, "0", '0'},
    }};
    return kButtons;
}

bool NetMenu::isAddress(std::string_view text)
{
    int32_t parts = 0;
    size_t at = 0;
    const auto number = [&](int32_t most) -> bool
    {
        int32_t value = 0;
        size_t digits = 0;
        while (at < text.size() && text[at] >= '0' && text[at] <= '9' && digits < 6)
        {
            value = value * 10 + (text[at] - '0');
            ++at;
            ++digits;
        }
        return digits != 0 && value <= most;
    };
    for (; parts < 4; ++parts)
    {
        if (parts != 0 && (at >= text.size() || text[at++] != '.'))
        {
            return false;
        }
        if (!number(255))
        {
            return false;
        }
    }
    if (at == text.size())
    {
        return true;
    }
    return text[at++] == ':' && number(65535) && at == text.size();
}

void NetMenu::act(char does)
{
    switch (does)
    {
    case 'A':
        choice_ = NetChoice::Alone;
        break;
    case 'H':
        choice_ = NetChoice::Host;
        break;
    case 'Q':
        if (quits_)
        {
            choice_ = NetChoice::Quit;
        }
        break;
    case 'J':
        if (isAddress(address_))
        {
            choice_ = NetChoice::Join;
        }
        break;
    case '<':
        if (!address_.empty())
        {
            address_.pop_back();
        }
        break;
    default:
        if (address_.size() < kMostAddress)
        {
            address_ += does;
        }
        break;
    }
}

void NetMenu::key(uint16_t scanCode, bool shift)
{
    if (scanCode == kEscape)
    {
        act('Q');
    }
    else if (scanCode == kEnter || scanCode == kNumpadEnter)
    {
        act(address_.empty() ? 'A' : 'J');
    }
    else if (scanCode == kBackspace)
    {
        act('<');
    }
    else if (scanCode == kLetterH)
    {
        act('H');
    }
    else if (scanCode >= kDigit1 && scanCode <= kDigit0)
    {
        act(scanCode == kDigit0 ? '0' : static_cast<char>('1' + (scanCode - kDigit1)));
    }
    else if (scanCode == kSemicolon && shift)
    {
        act(':');
    }
    else if (scanCode == kPoint || scanCode == kComma || scanCode == kNumpadPoint)
    {
        act('.');
    }
    else if (scanCode >= kNumpad7 && scanCode < kNumpad7 + kNumpad.size())
    {
        const char typed = kNumpad[scanCode - kNumpad7];
        if (typed >= '0' && typed <= '9')
        {
            act(typed);
        }
    }
}

void NetMenu::press(int32_t x, int32_t y)
{
    for (const Button& button : buttons())
    {
        if (x >= button.x && y >= button.y && x < button.x + button.width && y < button.y + button.height)
        {
            act(button.does);
            return;
        }
    }
}

void NetMenu::draw(std::span<uint8_t> picture, std::span<const uint8_t> font, int32_t width, int32_t height) const
{
    if (picture.size() < static_cast<size_t>(kWidth) * kHeight || width <= 0 || height <= 0)
    {
        return;
    }
    for (uint8_t& pixel : picture)
    {
        pixel = kBackground;
    }
    Canvas canvas{picture, font, width, height};
    canvas.text(30, 30, "Su-27 Flanker Reborn", kTextScale, kText);
    canvas.text(340, 100, "Join the host at:", 1, kText);
    canvas.frame(340, 120, 270, 40, kText);
    // The last characters that fit, and the place of the next.
    const size_t fits = static_cast<size_t>(252 / (width * kTextScale)) - 1;
    const std::string_view shown =
        address_.size() > fits ? std::string_view(address_).substr(address_.size() - fits) : address_;
    canvas.text(kAddressX, kAddressY, shown, kTextScale, kText);
    canvas.text(kAddressX + canvas.lengthOf(shown, kTextScale), kAddressY, "_", kTextScale, kText);
    canvas.text(30, 256, "The others join this one at:", 1, kText);
    canvas.text(30, 276, own_, 1, kText);
    const bool address = isAddress(address_);
    for (const Button& button : buttons())
    {
        if (button.does == 'Q' && !quits_)
        {
            continue;
        }
        const uint8_t colour = button.does == 'J' && !address ? kDim : kText;
        canvas.frame(button.x, button.y, button.width, button.height, colour == kText ? kFrame : kDim);
        if (button.does == 'J' && !address)
        {
            continue; // nothing to join yet: the frame alone
        }
        canvas.text(button.x + (button.width - canvas.lengthOf(button.label, kTextScale)) / 2,
                    button.y + (button.height - height * kTextScale) / 2, button.label, kTextScale, colour);
    }
}

} // namespace reborn::app
