#include "ui/GlyphAtlas.h"

namespace reborn::ui
{

namespace
{
int32_t floorOf(float v)
{
    const int32_t whole = static_cast<int32_t>(v);

    return static_cast<float>(whole) > v ? whole - 1 : whole;
}

float rootOf(float v)
{
    if (v <= 0.0f)
    {
        return 0.0f;
    }

    float r = v > 1.0f ? v : 1.0f;

    // From above, each step at least halves what is too much: enough for the few pixels where it matters.
    for (int i = 0; i < 12; ++i)
    {
        r = 0.5f * (r + v / r);
    }

    return r;
}
} // namespace

GlyphAtlas::GlyphAtlas(std::span<uint8_t> pixels, int32_t side) : pixels_(pixels), side_(side)
{
    clear();
}

void GlyphAtlas::clear()
{
    for (uint8_t& pixel : pixels_)
    {
        pixel = 0;
    }

    for (Entry& entry : entries_) // one by one: a whole empty array would lie on the stack, too small for it on a phone
    {
        entry = Entry{};
    }

    used_ = 0;
    shelfX_ = 0;
    shelfY_ = 0;
    shelfHigh_ = 0;
    changedFirst_ = 0;
    changedLast_ = side_;
}

bool GlyphAtlas::find(char32_t letter, float size, Weight weight, uint32_t phase, Glyph& glyph)
{
    // Sizes a quarter of a pixel apart look the same.
    const uint32_t quarters = static_cast<uint32_t>(size * 4.0f + 0.5f);
    const uint64_t key = uint64_t{1} << 63 | static_cast<uint64_t>(letter) << 24 |
                         static_cast<uint64_t>(quarters) << 8 | static_cast<uint64_t>(weight) << 4 | phase;
    size_t at = static_cast<size_t>((key * 0x9E3779B97F4A7C15ULL) >> 52);

    while (entries_[at].key != 0)
    {
        if (entries_[at].key == key)
        {
            glyph = entries_[at].glyph;
            return true;
        }

        at = (at + 1) % kRoom;
    }

    if (used_ + kRoom / 8 >= kRoom)
    {
        return false;
    }

    std::array<GlyphLine, kMaxGlyphLines> room;
    const std::span<const GlyphLine> lines(room.data(), glyphLines(letter, room));
    const float drawn = static_cast<float>(quarters) / 4.0f;
    const float half = strokeHalf(weight) * drawn;
    const float shift = static_cast<float>(phase) / static_cast<float>(kPhases);

    glyph = Glyph{};

    if (!lines.empty())
    {
        float left = lines[0].x0;
        float right = left;
        float low = lines[0].y0;
        float high = low;

        for (const GlyphLine& line : lines)
        {
            for (const float x : {line.x0, line.x1})
            {
                left = x < left ? x : left;
                right = x > right ? x : right;
            }

            for (const float y : {line.y0, line.y1})
            {
                low = y < low ? y : low;
                high = y > high ? y : high;
            }
        }

        glyph.left = floorOf(left * drawn + shift - half) - 1;
        glyph.top = floorOf(-high * drawn - half) - 1;
        glyph.width = floorOf(right * drawn + shift + half) + 2 - glyph.left;
        glyph.height = floorOf(-low * drawn + half) + 2 - glyph.top;

        // A pixel's room between the letters.
        if (glyph.width + 1 > side_)
        {
            return false;
        }

        if (shelfX_ + glyph.width + 1 > side_)
        {
            shelfY_ += shelfHigh_;
            shelfX_ = 0;
            shelfHigh_ = 0;
        }

        if (shelfY_ + glyph.height + 1 > side_)
        {
            return false;
        }

        glyph.x = shelfX_;
        glyph.y = shelfY_;
        shelfX_ += glyph.width + 1;
        shelfHigh_ = glyph.height + 1 > shelfHigh_ ? glyph.height + 1 : shelfHigh_;
        draw(lines, drawn, half, shift, glyph);

        const bool none = changedFirst_ == changedLast_;

        changedFirst_ = none || glyph.y < changedFirst_ ? glyph.y : changedFirst_;
        changedLast_ = none || glyph.y + glyph.height > changedLast_ ? glyph.y + glyph.height : changedLast_;
    }

    entries_[at] = {key, glyph};
    ++used_;

    return true;
}

void GlyphAtlas::draw(std::span<const GlyphLine> lines, float size, float half, float phase, const Glyph& glyph)
{
    const float far = half + 1.0f;

    for (int32_t row = 0; row < glyph.height; ++row)
    {
        uint8_t* out = pixels_.data() + static_cast<size_t>(glyph.y + row) * static_cast<size_t>(side_) + glyph.x;
        const float y = -(static_cast<float>(glyph.top + row) + 0.5f);

        for (int32_t column = 0; column < glyph.width; ++column)
        {
            const float x = static_cast<float>(glyph.left + column) + 0.5f - phase;
            float nearest = far * far;

            for (const GlyphLine& line : lines)
            {
                const float ax = line.x0 * size;
                const float ay = line.y0 * size;
                const float bx = line.x1 * size - ax;
                const float by = line.y1 * size - ay;
                const float px = x - ax;
                const float py = y - ay;
                const float length = bx * bx + by * by;
                float along = length > 0.0f ? (px * bx + py * by) / length : 0.0f;

                along = along < 0.0f ? 0.0f : along > 1.0f ? 1.0f : along;

                const float dx = px - along * bx;
                const float dy = py - along * by;
                const float distance = dx * dx + dy * dy;

                nearest = distance < nearest ? distance : nearest;
            }

            // The share of the pixel within the stroke, by the distance to its edge.
            const float share = half + 0.5f - rootOf(nearest);

            out[column] = static_cast<uint8_t>((share < 0.0f ? 0.0f : share > 1.0f ? 1.0f : share) * 255.0f + 0.5f);
        }
    }
}

void GlyphAtlas::takeChanged(int32_t& first, int32_t& last)
{
    first = changedFirst_;
    last = changedLast_;
    changedFirst_ = 0;
    changedLast_ = 0;
}

} // namespace reborn::ui
