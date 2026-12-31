#include "scene/TextFormat.h"

namespace reborn::scene
{

namespace
{
class Output
{
public:
    explicit Output(std::span<char> out) : out_(out) {}
    void put(char c)
    {
        if (length_ < out_.size())
        {
            out_[length_] = c;
        }

        ++length_;
    }

    void repeat(char c, int32_t count)
    {
        for (int32_t i = 0; i < count; ++i)
        {
            put(c);
        }
    }

    size_t length() const
    {
        return length_ < out_.size() ? length_ : out_.size();
    }

private:
    std::span<char> out_;
    size_t length_ = 0;
};

bool isDigit(char c)
{
    return c >= '0' && c <= '9';
}
} // namespace

size_t formatText(std::span<char> out, std::string_view format, std::span<const FormatArg> args)
{
    Output o(out);
    size_t next = 0;

    for (size_t i = 0; i < format.size(); ++i)
    {
        if (format[i] != '%')
        {
            o.put(format[i]);
            continue;
        }

        ++i;

        bool left = false;
        bool zero = false;

        for (; i < format.size() && (format[i] == '-' || format[i] == '0'); ++i)
        {
            left = left || format[i] == '-';
            zero = zero || format[i] == '0';
        }

        int32_t width = 0;

        for (; i < format.size() && isDigit(format[i]); ++i)
        {
            width = width * 10 + (format[i] - '0');
        }

        int32_t precision = -1;

        if (i < format.size() && format[i] == '.')
        {
            precision = 0;

            for (++i; i < format.size() && isDigit(format[i]); ++i)
            {
                precision = precision * 10 + (format[i] - '0');
            }
        }

        if (i < format.size() && (format[i] == 'l' || format[i] == 'h'))
        {
            ++i;
        }

        if (i >= format.size())
        {
            break;
        }

        const char conversion = format[i];

        if (conversion == '%')
        {
            o.put('%');
            continue;
        }

        if (next >= args.size())
        {
            continue;
        }

        const FormatArg& arg = args[next++];

        if (conversion == 's')
        {
            const std::string_view text = arg.isText ? arg.text : std::string_view();
            const int32_t shown = precision >= 0 && static_cast<size_t>(precision) < text.size()
                                      ? precision
                                      : static_cast<int32_t>(text.size());

            if (!left)
            {
                o.repeat(' ', width - shown);
            }

            for (int32_t c = 0; c < shown; ++c)
            {
                o.put(text[static_cast<size_t>(c)]);
            }

            if (left)
            {
                o.repeat(' ', width - shown);
            }

            continue;
        }

        if (conversion != 'd' && conversion != 'i')
        {
            continue;
        }

        // The digits of the magnitude (the most negative value's too), at least `precision` of them.
        const int32_t value = arg.isText ? 0 : arg.number;
        const bool negative = value < 0;
        uint32_t magnitude = negative ? 0u - static_cast<uint32_t>(value) : static_cast<uint32_t>(value);
        char digits[12];
        int32_t count = 0;

        while (magnitude != 0)
        {
            digits[count++] = static_cast<char>('0' + magnitude % 10);
            magnitude /= 10;
        }

        const int32_t least = precision >= 0 ? precision : 1;
        const int32_t zeros = count < least ? least - count : 0;
        const int32_t body = (negative ? 1 : 0) + zeros + count;

        // The flag '0' pads with zeros after the sign, unless left-justified or a precision is given.
        const bool padZeros = zero && !left && precision < 0;

        if (!left && !padZeros)
        {
            o.repeat(' ', width - body);
        }

        if (negative)
        {
            o.put('-');
        }

        if (padZeros)
        {
            o.repeat('0', width - body);
        }

        o.repeat('0', zeros);

        for (int32_t c = count - 1; c >= 0; --c)
        {
            o.put(digits[c]);
        }

        if (left)
        {
            o.repeat(' ', width - body);
        }
    }

    return o.length();
}

} // namespace reborn::scene
