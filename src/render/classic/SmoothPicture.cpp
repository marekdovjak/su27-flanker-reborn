#include "render/classic/SmoothPicture.h"

#include "render/classic/Rasteriser.h"

namespace reborn::render::classic
{
namespace
{
constexpr int32_t kHalfWidth = kSmoothWidth / 2;
constexpr int32_t kHalfHeight = kSmoothHeight / 2;
// The kind of a picture of runs (form 2, pictures.md): the only kind the driver draws itself, as points.
constexpr uint16_t kRunsPicture = 0x0249;
// The frame indices a picture of runs leaves out of its points: the cleared rectangle's and the original's other one.
constexpr uint8_t kPictureCleared = 0xFF;
constexpr uint8_t kPictureLeftOut = 0x0D;
// The text box's grey band: its colour (0.8 of white) and alpha (0.3 of 255, the nearest byte), the rows of the
// original's object space it covers (221 to 239 below the middle), the length a text needs for it, the camera's flag
// that leaves it out (the map's).
constexpr uint8_t kBandGrey = 204;
constexpr uint8_t kBandAlpha = 77;
constexpr int32_t kBandTop = 221;
constexpr int32_t kBandBottom = 239;
constexpr size_t kBandLength = 10;
constexpr uint16_t kCameraMapFlag = 0x8000;

uint16_t read16(std::span<const uint8_t> bytes, size_t at)
{
    return at + 1 < bytes.size() ? static_cast<uint16_t>(bytes[at] | (bytes[at + 1] << 8)) : uint16_t{0};
}

int32_t floorOf(float value)
{
    const int32_t truncated = static_cast<int32_t>(value);

    return static_cast<float>(truncated) > value ? truncated - 1 : truncated;
}

uint8_t reversed(uint8_t value)
{
    uint8_t out = 0;

    for (int32_t i = 0; i < 8; ++i)
    {
        out = static_cast<uint8_t>(out | (((value >> i) & 1u) << (7 - i)));
    }

    return out;
}

// GetColour's entry: the colour set less the colour base, as a byte, then the driver's table from entry 10.
uint32_t currentEntry(uint8_t frameIndex)
{
    return static_cast<uint32_t>(static_cast<uint8_t>(frameIndex - kColourBase)) + kColourBase;
}

// A raster position is valid only inside the projection's volume (glRasterPos: else nothing is drawn by it).
bool rasterValid(float x, float y)
{
    return x >= -static_cast<float>(kHalfWidth) && x <= static_cast<float>(kHalfWidth - 1) &&
           y >= -static_cast<float>(kHalfHeight) && y <= static_cast<float>(kHalfHeight - 1);
}
} // namespace

float smoothWindowX(float x)
{
    // x_ndc = (2x + 1) / 639, x_w = (x_ndc + 1) * 320.
    return static_cast<float>((static_cast<double>(x) + 320.0) * (640.0 / 639.0));
}

float smoothWindowY(float y)
{
    // y_ndc = (-2y - 1) / 479, y_w = (y_ndc + 1) * 240.
    return static_cast<float>((239.0 - static_cast<double>(y)) * (480.0 / 479.0));
}

data::Rgb smoothEntry(const data::FramePalette& palette, uint32_t entry)
{
    if (entry < palette.size())
    {
        return palette[entry];
    }

    // Past the game's palette (its 256 PALETTEENTRYs): a word 0 in the file, then the clear palette's LOGPALETTE
    // head {0x300, 256} read as R, G, B, then its entries, black (ClearSystemPalette at the start).
    if (entry == 257)
    {
        return data::Rgb{0x00, 0x03, 0x00};
    }

    return data::Rgb{};
}

std::array<uint8_t, 64> smoothStippleTexels(uint64_t pattern)
{
    std::array<uint8_t, 64> texels{};

    for (size_t row = 0; row < 8; ++row)
    {
        const uint8_t byte = static_cast<uint8_t>(pattern >> (8 * row));

        for (size_t x = 0; x < 8; ++x)
        {
            texels[row * 8 + x] = ((byte >> (7 - x)) & 1u) != 0 ? uint8_t{255} : uint8_t{0};
        }
    }

    return texels;
}

void SmoothDriver::reset()
{
    stipples_ = SmoothStipples{};
    pointsUsed_ = 0;
    madeCount_ = 0;
}

std::span<const SmoothDriver::PicturePoint> SmoothDriver::picturePoints(std::span<const uint8_t> picture,
                                                                        const data::FramePalette& palette)
{
    for (size_t i = 0; i < madeCount_; ++i)
    {
        if (made_[i].bytes == picture.data() && made_[i].size == picture.size())
        {
            return std::span<const PicturePoint>(points_.data() + made_[i].first, made_[i].count);
        }
    }

    const int32_t width = read16(picture, 2);
    const int32_t height = read16(picture, 4);
    const size_t pixels = static_cast<size_t>(width) * static_cast<size_t>(height);

    if (madeCount_ == made_.size() || width <= 0 || height <= 0 || pixels > scratch_.size() ||
        pixels > points_.size() - pointsUsed_)
    {
        return {};
    }

    // The picture drawn by the software routine into its rectangle cleared to 0xFF (here a frame of its own size,
    // its hot spot the view centre), each pixel neither 0xFF nor 0x0D a point of the palette's colour now.
    for (size_t i = 0; i < pixels; ++i)
    {
        scratch_[i] = kPictureCleared;
    }

    Rasteriser raster;

    raster.setTarget({scratch_.data(), static_cast<uint32_t>(pixels), static_cast<uint16_t>(width)});
    raster.setViewCentre(static_cast<int16_t>(read16(picture, 6)), static_cast<int16_t>(read16(picture, 8)));
    raster.setClipRect(ClipRect{0, 0, static_cast<int16_t>(width - 1), static_cast<int16_t>(height - 1)});
    raster.picture(picture, 0, 0);

    size_t count = 0;

    for (int32_t y = 0; y < height; ++y)
    {
        for (int32_t x = 0; x < width; ++x)
        {
            const uint8_t index =
                scratch_[static_cast<size_t>(y) * static_cast<size_t>(width) + static_cast<size_t>(x)];

            if (index != kPictureCleared && index != kPictureLeftOut)
            {
                PicturePoint& p = points_[pointsUsed_ + count++];

                p.x = static_cast<int16_t>(x);
                p.y = static_cast<int16_t>(y);
                p.colour = palette[index];
            }
        }
    }

    made_[madeCount_++] = Made{picture.data(), picture.size(), pointsUsed_, count};

    const std::span<const PicturePoint> out(points_.data() + pointsUsed_, count);

    pointsUsed_ += count;

    return out;
}

void SmoothPicture::begin(const data::FramePalette& palette, uint16_t cameraFlags, SmoothDriver& driver)
{
    palette_ = palette;
    cameraFlags_ = cameraFlags;
    driver_ = &driver;
    vertexCount_ = 0;
    commandCount_ = 0;
    drawn_ = 0;
    full_ = false;
}

bool SmoothPicture::reserve(SmoothDraw draw, bool blend, bool stipple, uint64_t pattern, size_t vertices)
{
    if (vertices > vertices_.size() - vertexCount_)
    {
        full_ = true;
        return false;
    }

    if (commandCount_ != 0)
    {
        SmoothCommand& last = commands_[commandCount_ - 1];

        if (last.draw == draw && last.blend == blend && last.stipple == stipple &&
            (!stipple || last.pattern == pattern))
        {
            last.count += static_cast<uint32_t>(vertices);
            return true;
        }
    }

    if (commandCount_ == commands_.size())
    {
        full_ = true;
        return false;
    }

    SmoothCommand& command = commands_[commandCount_++];

    command.draw = draw;
    command.blend = blend;
    command.stipple = stipple;
    command.pattern = stipple ? pattern : 0;
    command.first = static_cast<uint32_t>(vertexCount_);
    command.count = static_cast<uint32_t>(vertices);

    return true;
}

void SmoothPicture::put(float x, float y, data::Rgb colour, uint8_t alpha)
{
    SmoothVertex& v = vertices_[vertexCount_++];

    v.x = x;
    v.y = y;
    v.r = colour.r;
    v.g = colour.g;
    v.b = colour.b;
    v.a = alpha;
}

void SmoothPicture::rectangle(int32_t left, int32_t bottom, int32_t width, int32_t height, data::Rgb colour,
                              uint8_t alpha, bool blend)
{
    // Whole pixels: the corners on the pixels' edges, so every pixel inside is drawn once whatever the rule of edges.
    if (width <= 0 || height <= 0 || !reserve(SmoothDraw::Triangles, blend, false, 0, 6))
    {
        return;
    }

    const float x0 = static_cast<float>(left);
    const float y0 = static_cast<float>(bottom);
    const float x1 = static_cast<float>(left + width);
    const float y1 = static_cast<float>(bottom + height);

    put(x0, y0, colour, alpha);
    put(x1, y0, colour, alpha);
    put(x1, y1, colour, alpha);
    put(x0, y0, colour, alpha);
    put(x1, y1, colour, alpha);
    put(x0, y1, colour, alpha);
}

void SmoothPicture::point(float x, float y, int32_t size, data::Rgb colour)
{
    // A point is clipped by its vertex: outside the volume nothing. Its square of whole pixels (OpenGL 1.1: an odd
    // size centred on the pixel's centre, an even one on the pixels' corner nearest).
    if (!rasterValid(x, y))
    {
        return;
    }

    const float wx = smoothWindowX(x);
    const float wy = smoothWindowY(y);
    const int32_t left = (size & 1) != 0 ? floorOf(wx) - (size - 1) / 2 : floorOf(wx + 0.5f) - size / 2;
    const int32_t bottom = (size & 1) != 0 ? floorOf(wy) - (size - 1) / 2 : floorOf(wy + 0.5f) - size / 2;

    rectangle(left, bottom, size, size, colour, 0xFF, false);
}

void SmoothPicture::polygon(const Primitive& p, const SmoothLook& look)
{
    const std::span<const Corner> corners = p.points.subspan(look.first, look.count);
    const float dx = static_cast<float>(look.offsetX);
    const float dy = static_cast<float>(look.offsetY);
    const auto x = [&](const Corner& c) { return smoothWindowX(static_cast<float>(c.x) + dx); };
    const auto y = [&](const Corner& c) { return smoothWindowY(static_cast<float>(c.y) + dy); };

    if (look.shape == SmoothShape::Fan)
    {
        // From the box's centre (opaque) to the corners and the first again (transparent), shaded and blended.
        const data::Rgb colour = smoothEntry(palette_, look.entry);
        const size_t n = corners.size();

        if (n == 0 || !reserve(SmoothDraw::Triangles, true, false, 0, 3 * n))
        {
            return;
        }

        const float cx = smoothWindowX(static_cast<float>(look.centre.x) + dx);
        const float cy = smoothWindowY(static_cast<float>(look.centre.y) + dy);

        for (size_t i = 0; i < n; ++i)
        {
            const Corner& a = corners[i];
            const Corner& b = corners[(i + 1) % n];

            put(cx, cy, colour, 0xFF);
            put(x(a), y(a), colour, 0);
            put(x(b), y(b), colour, 0);
        }

        return;
    }

    if (corners.size() < 3)
    {
        return;
    }

    // GL_POLYGON as a fan from its first corner (a convex polygon: the scene's are, the map's cut so).
    const size_t triangles = corners.size() - 2;
    bool stipple = false;
    uint64_t pattern = 0;

    if (look.shape == SmoothShape::Polygon && look.stipple)
    {
        stipple = true;
        pattern = driver_->stipples().use(p.pattern);
    }

    const bool blend = look.shape == SmoothShape::Polygon && look.blend;

    if (!reserve(SmoothDraw::Triangles, blend, stipple, pattern, 3 * triangles))
    {
        return;
    }

    const auto colourAt = [&](size_t i)
    {
        if (look.shape == SmoothShape::Shaded)
        {
            const size_t at = look.first + i;
            const uint32_t engine = at < p.colours.size() ? p.colours[at] : 0u;

            return smoothEntry(palette_, engine + kColourBase);
        }

        return smoothEntry(palette_, look.entry);
    };

    const uint8_t alpha = blend ? look.alpha : uint8_t{0xFF};

    for (size_t i = 1; i + 1 < corners.size(); ++i)
    {
        put(x(corners[0]), y(corners[0]), colourAt(0), alpha);
        put(x(corners[i]), y(corners[i]), colourAt(i), alpha);
        put(x(corners[i + 1]), y(corners[i + 1]), colourAt(i + 1), alpha);
    }
}

void SmoothPicture::bitmapRows(float windowX, float windowY, int32_t width, int32_t height,
                               std::span<const uint8_t> rows, size_t rowBytes, bool lsbFirst, data::Rgb colour)
{
    // glBitmap with its origin at its top row (0, height - 1): the bitmap's lower left at the raster position (in the
    // window's pixels) less the origin, floored; row r of the rows (from the top) on the window's row that many below.
    const int32_t left = floorOf(windowX);
    const int32_t top = floorOf(windowY - static_cast<float>(height - 1)) + height - 1;

    for (int32_t r = 0; r < height; ++r)
    {
        const int32_t windowRow = top - r;

        if (windowRow < 0 || windowRow >= kSmoothHeight)
        {
            continue;
        }

        const size_t start = static_cast<size_t>(r) * rowBytes;
        int32_t run = -1;

        for (int32_t c = 0; c <= width; ++c)
        {
            bool set = false;

            if (c < width)
            {
                const size_t at = start + static_cast<size_t>(c / 8);
                const uint8_t byte = at < rows.size() ? rows[at] : uint8_t{0};

                set = ((lsbFirst ? byte >> (c % 8) : byte >> (7 - c % 8)) & 1u) != 0;
            }

            if (set && run < 0)
            {
                run = c;
            }
            else if (!set && run >= 0)
            {
                // A run of set bits as one rectangle, cut at the window's sides.
                int32_t from = left + run;
                int32_t to = left + c;

                from = from < 0 ? 0 : from;
                to = to > kSmoothWidth ? kSmoothWidth : to;
                rectangle(from, windowRow, to - from, 1, colour, 0xFF, false);
                run = -1;
            }
        }
    }
}

void SmoothPicture::glyph(const Primitive& p)
{
    // Gl_glyph: the symbol's display list (one glBitmap of its rows, the most significant bit first, made from the
    // symbol's own bits: a symbol prepared by the software routine has them reversed back here) at its hot spot, in
    // the colour set; the raster position outside the volume draws nothing. Counted as drawn either way.
    ++drawn_;

    const std::span<const uint8_t> bytes = p.bytes;

    if (bytes.size() < 10 || p.width <= 0 || p.height <= 0 || p.rowBytes <= 0)
    {
        return;
    }

    const float rx = static_cast<float>(int32_t{p.centreX} + p.x - kHalfWidth - p.hotX);
    const float ry = static_cast<float>(int32_t{p.centreY} + p.y - kHalfHeight - p.hotY);

    if (!rasterValid(rx, ry))
    {
        return;
    }

    const bool prepared = (read16(bytes, 2) & 0x8000) != 0;
    const size_t rowBytes = static_cast<size_t>(p.rowBytes);
    const size_t size = rowBytes * static_cast<size_t>(p.height);
    std::array<uint8_t, 4096> rows{};

    if (size > rows.size())
    {
        return;
    }

    for (size_t i = 0; i < size; ++i)
    {
        const uint8_t byte = 10 + i < bytes.size() ? bytes[10 + i] : uint8_t{0};

        rows[i] = prepared ? reversed(byte) : byte;
    }

    bitmapRows(smoothWindowX(rx), smoothWindowY(ry), p.width, p.height, std::span<const uint8_t>(rows.data(), size),
               rowBytes, false, smoothEntry(palette_, currentEntry(p.colour)));
}

void SmoothPicture::image(const Primitive& p)
{
    // Gl_image: a picture of runs as its points (made at its first drawing), at the place less its hot spot, the
    // point size 1; any other picture goes to the 8-bit frame, which this driver does not show. Not counted.
    if (p.head != kRunsPicture || p.bytes.empty())
    {
        return;
    }

    const std::span<const SmoothDriver::PicturePoint> points = driver_->picturePoints(p.bytes, palette_);
    const int32_t hotX = static_cast<int16_t>(read16(p.bytes, 6));
    const int32_t hotY = static_cast<int16_t>(read16(p.bytes, 8));
    const float dx = static_cast<float>(int32_t{p.centreX} + p.x - kHalfWidth - hotX);
    const float dy = static_cast<float>(int32_t{p.centreY} + p.y - kHalfHeight - hotY);

    for (const SmoothDriver::PicturePoint& at : points)
    {
        point(static_cast<float>(at.x) + dx, static_cast<float>(at.y) + dy, 1, at.colour);
    }
}

void SmoothPicture::text(const scene::OverlayItem& item)
{
    // Gl_textBox: a text longer than 10 characters (its length to its end, not the count given) lays the grey band
    // over the status line's rows first (not in the map's camera); then the font's glyphs (rows of a byte, the least
    // significant bit first) from the raster position, each moving it by the font's width. Not counted as drawn.
    const scene::OverlayState& s = item.state;
    size_t length = 0;

    while (length < item.text.size() && item.text[length] != '\0')
    {
        ++length;
    }

    if (length > kBandLength && (cameraFlags_ & kCameraMapFlag) == 0)
    {
        const float left = smoothWindowX(static_cast<float>(-kHalfWidth));
        const float right = smoothWindowX(static_cast<float>(kHalfWidth - 1));
        const float bottom = smoothWindowY(static_cast<float>(kBandBottom));
        const float top = smoothWindowY(static_cast<float>(kBandTop));
        const data::Rgb grey{kBandGrey, kBandGrey, kBandGrey};

        if (reserve(SmoothDraw::Triangles, true, false, 0, 6))
        {
            put(left, bottom, grey, kBandAlpha);
            put(right, bottom, grey, kBandAlpha);
            put(right, top, grey, kBandAlpha);
            put(left, bottom, grey, kBandAlpha);
            put(right, top, grey, kBandAlpha);
            put(left, top, grey, kBandAlpha);
        }
    }

    const std::span<const uint8_t> font = s.fontBytes;
    const int32_t width = read16(font, 2);
    const int32_t height = read16(font, 4);
    const float rx = static_cast<float>(int32_t{s.centreX} + item.x1 - kHalfWidth);
    const float ry = static_cast<float>(int32_t{s.centreY} + item.y1 - kHalfHeight);

    if (font.size() < 6 || width <= 0 || height <= 0 || !rasterValid(rx, ry))
    {
        return;
    }

    const data::Rgb colour = smoothEntry(palette_, currentEntry(s.colour));
    const std::span<const uint8_t> glyphs = font.subspan(6);

    // The raster position moves in the window's pixels (glBitmap's move): a glyph's width each.
    float wx = smoothWindowX(rx);
    const float wy = smoothWindowY(ry);

    for (size_t i = 0; i < length; ++i)
    {
        const size_t first = static_cast<size_t>(static_cast<uint8_t>(item.text[i])) * static_cast<size_t>(height);
        const std::span<const uint8_t> rows =
            first < glyphs.size() ? glyphs.subspan(first) : std::span<const uint8_t>();

        bitmapRows(wx, wy, width > 8 ? 8 : width, height, rows, 1, true, colour);
        wx += static_cast<float>(width);
    }
}

void SmoothPicture::add(const Primitive& p)
{
    if (driver_ == nullptr)
    {
        return;
    }

    switch (p.kind)
    {
    case PrimitiveKind::Symbol:
        glyph(p);
        return;
    case PrimitiveKind::Picture:
        image(p);
        return;
    default:
        break;
    }

    const SmoothLook look = smoothLook(p);
    const float dx = static_cast<float>(look.offsetX);
    const float dy = static_cast<float>(look.offsetY);

    switch (look.shape)
    {
    case SmoothShape::None:
        return;

    case SmoothShape::Polygon:
    case SmoothShape::Shaded:
    case SmoothShape::Fan:
        ++drawn_;
        polygon(p, look);

        return;

    case SmoothShape::Lines:
    {
        ++drawn_;

        if (!reserve(SmoothDraw::Lines, false, false, 0, 2))
        {
            return;
        }

        // The ends in 16 bits as glVertex2s takes them, moved by the view centre.
        const data::Rgb colour = smoothEntry(palette_, look.entry);
        const int16_t x1 = static_cast<int16_t>(int32_t{p.centreX} + p.x - kHalfWidth);
        const int16_t y1 = static_cast<int16_t>(int32_t{p.centreY} + p.y - kHalfHeight);
        const int16_t x2 = static_cast<int16_t>(int32_t{p.centreX} + p.x2 - kHalfWidth);
        const int16_t y2 = static_cast<int16_t>(int32_t{p.centreY} + p.y2 - kHalfHeight);

        put(smoothWindowX(x1), smoothWindowY(y1), colour);
        put(smoothWindowX(x2), smoothWindowY(y2), colour);

        return;
    }

    case SmoothShape::LineStrip:
    {
        ++drawn_;

        const std::span<const Corner> c = p.points.subspan(look.first, look.count);

        if (c.size() < 2 || !reserve(SmoothDraw::Lines, false, false, 0, 2 * (c.size() - 1)))
        {
            return;
        }

        const data::Rgb colour = smoothEntry(palette_, look.entry);

        for (size_t i = 0; i + 1 < c.size(); ++i)
        {
            put(smoothWindowX(static_cast<float>(c[i].x) + dx), smoothWindowY(static_cast<float>(c[i].y) + dy), colour);
            put(smoothWindowX(static_cast<float>(c[i + 1].x) + dx), smoothWindowY(static_cast<float>(c[i + 1].y) + dy),
                colour);
        }

        return;
    }

    case SmoothShape::Points:
        ++drawn_;
        point(static_cast<float>(p.x) + dx, static_cast<float>(p.y) + dy, look.pointSize,
              smoothEntry(palette_, look.entry));

        return;
    }
}

void SmoothPicture::overlayItem(const scene::OverlayItem& item)
{
    if (driver_ == nullptr)
    {
        return;
    }

    if (item.kind == scene::OverlayKind::Text)
    {
        text(item);
        return;
    }

    std::array<Corner, scene::OverlayItem::kMaxCorners> corners{};
    Primitive p = overlayPrimitive(item, corners);

    p.bytes = item.kind == scene::OverlayKind::Symbol ? std::span<const uint8_t>(item.symbol) : item.picture;
    add(p);
}

} // namespace reborn::render::classic
