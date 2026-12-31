#include "TouchLayer.h"

namespace reborn::player
{

namespace
{
constexpr int32_t kOne = 256;      // a pixel
constexpr int32_t kUnit = 1 << 14; // a direction's length
constexpr int32_t kFar = 1 << 20;  // farther than any place in the layer, still safe to add

int32_t absolute(int32_t v)
{
    return v < 0 ? -v : v;
}

int32_t clampTo(int32_t v, int32_t low, int32_t high)
{
    return v < low ? low : v > high ? high : v;
}

int32_t fixed(float v, float scale)
{
    const float scaled = v * scale;
    const float limit = static_cast<float>(kFar);

    return scaled >= limit    ? kFar
           : scaled <= -limit ? -kFar
                              : static_cast<int32_t>(scaled + (scaled < 0.0f ? -0.5f : 0.5f));
}

// The whole part of a root.
uint32_t root(uint32_t v)
{
    uint32_t result = 0;
    uint32_t bit = 1u << 30;

    while (bit > v)
    {
        bit >>= 2;
    }

    for (; bit != 0; bit >>= 2)
    {
        if (v >= result + bit)
        {
            v -= result + bit;
            result = (result >> 1) + bit;
        }
        else
        {
            result >>= 1;
        }
    }

    return result;
}

// Red, green, blue and alpha (0..1) as one word, the colours multiplied by the alpha.
uint32_t packed(const std::array<float, 4>& colour)
{
    const int32_t alpha = clampTo(fixed(colour[3], 255.0f), 0, 255);
    uint32_t word = static_cast<uint32_t>(alpha);

    for (size_t i = 0; i < 3; ++i)
    {
        const int32_t part = clampTo(fixed(colour[i] * colour[3], 255.0f), 0, alpha);

        word = (word << 8) | static_cast<uint32_t>(part);
    }

    return word;
}

// A word's four parts times `by` / 256.
uint32_t scaled(uint32_t word, uint32_t by)
{
    const uint32_t low = ((word & 0x00FF00FFu) * by >> 8) & 0x00FF00FFu;
    const uint32_t high = ((word >> 8) & 0x00FF00FFu) * by & 0xFF00FF00u;

    return low | high;
}

// `above` (multiplied by its alpha) over `below`.
uint32_t over(uint32_t above, uint32_t below)
{
    const uint32_t alpha = above >> 24;

    return above + scaled(below, 256u - alpha - (alpha >> 7));
}

TouchLayer::Shape shapeOf(const scene::TouchShape& s)
{
    TouchLayer::Shape shape;
    constexpr float kPixel = static_cast<float>(kOne);

    shape.x = fixed(s.x, kPixel);
    shape.y = fixed(s.y, kPixel);
    shape.alongX = fixed(s.alongX, static_cast<float>(kUnit));
    shape.alongY = fixed(s.alongY, static_cast<float>(kUnit));
    shape.halfLong = fixed(s.halfLong, kPixel);
    shape.halfThick = fixed(s.halfThick, kPixel);

    const int32_t less = shape.halfLong < shape.halfThick ? shape.halfLong : shape.halfThick;

    shape.corner = clampTo(fixed(s.corner, kPixel), 0, less);
    shape.border = clampTo(fixed(s.border, kPixel), 0, kFar);
    shape.fill = packed(s.fill);
    shape.line = packed(s.line);

    // The turned box's own box, half a pixel more all round for the edge.
    const auto reach = [&](int32_t a, int32_t b)
    {
        const int64_t sum = int64_t{absolute(a)} * shape.halfLong + int64_t{absolute(b)} * shape.halfThick;

        return static_cast<int32_t>(sum / kUnit) + kOne;
    };

    const int32_t across = reach(shape.alongX, shape.alongY);
    const int32_t down = reach(shape.alongY, shape.alongX);
    const auto pixel = [](int32_t at, int32_t most) { return static_cast<int16_t>(clampTo(at >> 8, 0, most)); };

    shape.left = pixel(shape.x - across, TouchLayer::kWidth);
    shape.right = pixel(shape.x + across + kOne, TouchLayer::kWidth);
    shape.top = pixel(shape.y - down, TouchLayer::kHeight);
    shape.bottom = pixel(shape.y + down + kOne, TouchLayer::kHeight);

    return shape;
}
} // namespace

void TouchLayer::start(std::span<uint32_t> pixels)
{
    pixels_ = pixels.size() >= kPixels ? pixels : std::span<uint32_t>();

    for (uint32_t& pixel : pixels_)
    {
        pixel = 0;
    }

    count_ = 0;
    used_ = {};
    changed_ = {};

    for (uint16_t& row : drawn_)
    {
        row = 0xFFFF;
    }
}

void TouchLayer::mark(const Shape& shape)
{
    if (shape.left >= shape.right || shape.top >= shape.bottom)
    {
        return;
    }

    for (int32_t row = shape.top / kTile; row <= (shape.bottom - 1) / kTile; ++row)
    {
        for (int32_t column = shape.left / kTile; column <= (shape.right - 1) / kTile; ++column)
        {
            changed_[static_cast<size_t>(row * kAcross + column)] = 1;
        }
    }
}

size_t TouchLayer::update(std::span<const scene::TouchShape> shapes)
{
    if (pixels_.empty())
    {
        return 0;
    }

    const size_t count = shapes.size() < kMostShapes ? shapes.size() : kMostShapes;

    for (size_t i = 0; i < count; ++i)
    {
        next_[i] = shapeOf(shapes[i]);
    }

    // What is the same at both ends of the two lists stays; between them the old and the new shapes' tiles changed.
    size_t first = 0;

    while (first < count && first < count_ && shapes_[first] == next_[first])
    {
        ++first;
    }

    size_t last = 0;

    while (last < count - first && last < count_ - first && shapes_[count_ - 1 - last] == next_[count - 1 - last])
    {
        ++last;
    }

    const bool paired = count == count_;

    for (size_t i = first; i < count_ - last; ++i)
    {
        if (!paired || !(shapes_[i] == next_[i]))
        {
            mark(shapes_[i]);
        }
    }

    for (size_t i = first; i < count - last; ++i)
    {
        if (!paired || !(shapes_[i] == next_[i]))
        {
            mark(next_[i]);
        }

        shapes_[i] = next_[i];
    }

    for (size_t i = count - last; i < count; ++i)
    {
        shapes_[i] = next_[i];
    }

    count_ = count;

    size_t drawn = 0;

    for (int32_t row = 0; row < kDown; ++row)
    {
        for (int32_t column = 0; column < kAcross; ++column)
        {
            const size_t tile = static_cast<size_t>(row * kAcross + column);

            if (changed_[tile] == 0)
            {
                continue;
            }

            changed_[tile] = 0;
            used_[tile] = 0;
            drawn_[static_cast<size_t>(row)] |= static_cast<uint16_t>(1u << column);
            ++drawn;

            const int32_t left = column * kTile;
            const int32_t top = row * kTile;

            for (int32_t y = top; y < top + kTile; ++y)
            {
                uint32_t* const pixels = pixels_.data() + y * kWidth + left;

                for (int32_t x = 0; x < kTile; ++x)
                {
                    pixels[x] = 0;
                }
            }

            for (size_t i = 0; i < count_; ++i)
            {
                const Shape& shape = shapes_[i];
                const int32_t from = shape.left > left ? shape.left : left;
                const int32_t to = shape.right < left + kTile ? shape.right : left + kTile;
                const int32_t upper = shape.top > top ? shape.top : top;
                const int32_t lower = shape.bottom < top + kTile ? shape.bottom : top + kTile;

                if (from < to && upper < lower)
                {
                    used_[tile] = 1;
                    draw(shape, from, upper, to, lower);
                }
            }
        }
    }

    return drawn;
}

// The shader's own rule (render/touch/TouchPainter.cpp): a pixel's distance outside the box shrunk by its corners, less
// the corner, is its distance outside the edge; half a pixel to either side of the edge is its share.
void TouchLayer::draw(const Shape& shape, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    const bool straight = shape.alongY == 0;
    const int32_t innerLong = shape.halfLong - shape.corner;
    const int32_t innerThick = shape.halfThick - shape.corner;

    // In a corner: whole to this distance from its middle, nothing from that on; their squares.
    const int32_t wholeTo = shape.corner - shape.border - kOne / 2;
    const int32_t nothingFrom = shape.corner + kOne / 2;
    const uint32_t wholeSquare = wholeTo > 0 ? static_cast<uint32_t>(wholeTo) * static_cast<uint32_t>(wholeTo) : 0u;
    const uint32_t nothingSquare = static_cast<uint32_t>(nothingFrom) * static_cast<uint32_t>(nothingFrom);

    for (int32_t y = top; y < bottom; ++y)
    {
        uint32_t* const pixels = pixels_.data() + y * kWidth;
        const int32_t offY = y * kOne + kOne / 2 - shape.y;

        for (int32_t x = left; x < right; ++x)
        {
            const int32_t offX = x * kOne + kOne / 2 - shape.x;
            int32_t along = offX;
            int32_t aside = offY;

            if (!straight)
            {
                along = (offX * (shape.alongX >> 4) + offY * (shape.alongY >> 4)) >> 10;
                aside = (offY * (shape.alongX >> 4) - offX * (shape.alongY >> 4)) >> 10;
            }

            const int32_t beyondLong = absolute(along) - innerLong;
            const int32_t beyondThick = absolute(aside) - innerThick;
            int32_t outside = 0;

            if (beyondLong > 0 && beyondThick > 0)
            {
                if (beyondLong >= nothingFrom || beyondThick >= nothingFrom)
                {
                    continue;
                }

                const uint32_t square = static_cast<uint32_t>(beyondLong) * static_cast<uint32_t>(beyondLong) +
                                        static_cast<uint32_t>(beyondThick) * static_cast<uint32_t>(beyondThick);

                if (square >= nothingSquare)
                {
                    continue;
                }

                outside = square <= wholeSquare ? -kFar : static_cast<int32_t>(root(square)) - shape.corner;
            }
            else
            {
                outside = (beyondLong > beyondThick ? beyondLong : beyondThick) - shape.corner;
            }

            const int32_t whole = clampTo(kOne / 2 - outside, 0, kOne);

            if (whole == 0)
            {
                continue;
            }

            const int32_t inner = clampTo(kOne / 2 - outside - shape.border, 0, kOne);
            const uint32_t colour = inner == kOne ? shape.fill
                                                  : scaled(shape.fill, static_cast<uint32_t>(inner)) +
                                                        scaled(shape.line, static_cast<uint32_t>(whole - inner));

            pixels[x] = over(colour, pixels[x]);
        }
    }
}

bool layOver(std::span<const uint32_t> layer, std::span<const uint8_t, TouchLayer::kTiles> used,
             std::span<uint32_t> screen, int32_t width, int32_t height, int32_t stride, LayerTurn turn)
{
    constexpr int32_t kWide = TouchLayer::kWidth;
    constexpr int32_t kHigh = TouchLayer::kHeight;
    const bool turned = turn != LayerTurn::None;

    if (layer.size() < TouchLayer::kPixels || width != (turned ? kHigh : kWide) || height != (turned ? kWide : kHigh) ||
        stride < width ||
        screen.size() < static_cast<size_t>(stride) * static_cast<size_t>(height - 1) + static_cast<size_t>(width))
    {
        return false;
    }

    // The picture's pixel (x, y) at the screen's word first + x * across + y * down.
    ptrdiff_t first = 0;
    ptrdiff_t across = 1;
    ptrdiff_t down = stride;

    if (turn == LayerTurn::Clockwise)
    {
        first = width - 1;
        across = stride;
        down = -1;
    }
    else if (turn == LayerTurn::Anticlockwise)
    {
        first = ptrdiff_t{height - 1} * stride;
        across = -ptrdiff_t{stride};
        down = 1;
    }

    for (size_t tile = 0; tile < used.size(); ++tile)
    {
        if (used[tile] == 0)
        {
            continue;
        }

        const int32_t left = static_cast<int32_t>(tile) % TouchLayer::kAcross * TouchLayer::kTile;
        const int32_t top = static_cast<int32_t>(tile) / TouchLayer::kAcross * TouchLayer::kTile;

        for (int32_t y = top; y < top + TouchLayer::kTile; ++y)
        {
            const uint32_t* const from = layer.data() + y * kWide + left;
            uint32_t* const to = screen.data() + first + left * across + y * down;

            for (int32_t x = 0; x < TouchLayer::kTile; ++x)
            {
                if (from[x] != 0)
                {
                    uint32_t& pixel = to[x * across];

                    pixel = over(from[x], pixel) & 0x00FFFFFFu;
                }
            }
        }
    }

    return true;
}

} // namespace reborn::player
