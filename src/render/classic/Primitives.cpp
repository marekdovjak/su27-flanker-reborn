#include "render/classic/Primitives.h"

#include "core/X86.h"

#include <array>
#include <iterator>
#include <string_view>

namespace reborn::render::classic
{

namespace
{
using data::TraceFieldSpec;
using data::TraceType;

uint16_t read16(std::span<const uint8_t> bytes, size_t at)
{
    return at + 1 < bytes.size() ? static_cast<uint16_t>(bytes[at] | (bytes[at + 1] << 8)) : 0;
}

uint8_t reversed(uint8_t value)
{
    uint8_t out = 0;

    for (int bit = 0; bit < 8; ++bit)
    {
        if ((value & (1u << bit)) != 0)
        {
            out = static_cast<uint8_t>(out | (0x80u >> bit));
        }
    }

    return out;
}

// The drawing state every kind starts with.
#define REBORN_STATE_FIELDS                                                                                            \
    TraceFieldSpec{"target", TraceType::U8, 1}, TraceFieldSpec{"centre.x", TraceType::I16, 2},                         \
        TraceFieldSpec{"centre.y", TraceType::I16, 2}, TraceFieldSpec{"clip.left", TraceType::I16, 2},                 \
        TraceFieldSpec{"clip.top", TraceType::I16, 2}, TraceFieldSpec{"clip.right", TraceType::I16, 2},                \
        TraceFieldSpec{"clip.bottom", TraceType::I16, 2}
constexpr size_t kStateFields = 7;

constexpr TraceFieldSpec kPolygonFields[] = {REBORN_STATE_FIELDS,
                                             {"colour", TraceType::U8, 1},
                                             {"colour2", TraceType::U8, 1},
                                             {"fill", TraceType::U8, 1},
                                             {"pattern", TraceType::U64, 8}};
constexpr TraceFieldSpec kPolygonPoint[] = {{"x", TraceType::I16, 2}, {"y", TraceType::I16, 2}};
constexpr TraceFieldSpec kLineFields[] = {REBORN_STATE_FIELDS,       {"colour", TraceType::U8, 1},
                                          {"x1", TraceType::I32, 4}, {"y1", TraceType::I32, 4},
                                          {"x2", TraceType::I32, 4}, {"y2", TraceType::I32, 4}};
constexpr TraceFieldSpec kPixelFields[] = {
    REBORN_STATE_FIELDS, {"colour", TraceType::U8, 1}, {"x", TraceType::I32, 4}, {"y", TraceType::I32, 4}};
constexpr TraceFieldSpec kSymbolFields[] = {REBORN_STATE_FIELDS,
                                            {"colour", TraceType::U8, 1},
                                            {"bitmap_mode", TraceType::U8, 1},
                                            {"x", TraceType::I32, 4},
                                            {"y", TraceType::I32, 4},
                                            {"width", TraceType::I16, 2},
                                            {"height", TraceType::I16, 2},
                                            {"hot.x", TraceType::I16, 2},
                                            {"hot.y", TraceType::I16, 2},
                                            {"row_bytes", TraceType::I16, 2},
                                            {"bits.hash", TraceType::U32, 4}};
constexpr TraceFieldSpec kTextFields[] = {
    REBORN_STATE_FIELDS,        {"colour", TraceType::U8, 1},       {"bitmap_mode", TraceType::U8, 1},
    {"x", TraceType::I32, 4},   {"y", TraceType::I32, 4},           {"count", TraceType::I32, 4},
    {"font", TraceType::U8, 1}, {"font.height", TraceType::I16, 2}, {"font.hash", TraceType::U32, 4}};
constexpr TraceFieldSpec kTextPoint[] = {{"c", TraceType::U8, 1}};
constexpr TraceFieldSpec kPictureFields[] = {REBORN_STATE_FIELDS,          {"x", TraceType::I32, 4},
                                             {"y", TraceType::I32, 4},     {"head", TraceType::U16, 2},
                                             {"width", TraceType::I16, 2}, {"height", TraceType::I16, 2},
                                             {"size", TraceType::U32, 4},  {"hash", TraceType::U32, 4}};
constexpr TraceFieldSpec kRestoreFields[] = {REBORN_STATE_FIELDS, {"hash", TraceType::U32, 4}};
constexpr TraceFieldSpec kClearFields[] = {REBORN_STATE_FIELDS, {"screen", TraceType::U8, 1}};
constexpr TraceFieldSpec kStampFields[] = {
    REBORN_STATE_FIELDS, {"a", TraceType::I32, 4}, {"b", TraceType::I32, 4}, {"c", TraceType::I32, 4}};
constexpr TraceFieldSpec kSmoothPoint[] = {{"x", TraceType::I16, 2}, {"y", TraceType::I16, 2}, {"c", TraceType::U8, 1}};
constexpr TraceFieldSpec kPolylineFields[] = {
    REBORN_STATE_FIELDS, {"colour", TraceType::U8, 1}, {"closed", TraceType::I32, 4}};
#undef REBORN_STATE_FIELDS

constexpr data::FrameKindSpec kKinds[] = {
    {"polygon", kPolygonFields, kPolygonPoint},
    {"line", kLineFields, {}},
    {"line.unclipped", kLineFields, {}},
    {"pixel", kPixelFields, {}},
    {"symbol", kSymbolFields, {}},
    {"text", kTextFields, kTextPoint},
    {"picture", kPictureFields, {}},
    {"frame.restore", kRestoreFields, {}},
    {"frame.clear", kClearFields, {}},
    {"stamp", kStampFields, {}},
    {"polygon.smooth", kPolygonFields, kSmoothPoint},
    {"polygon.smoke", kPolygonFields, kPolygonPoint},
    {"polyline", kPolylineFields, kPolygonPoint},
    {"marker", kPixelFields, {}},
    {"point", kSymbolFields, {}},
};
static_assert(static_cast<size_t>(PrimitiveKind::Count) == std::size(kKinds));
static_assert(kClassicPrimitiveKinds == 10 && kKinds[kClassicPrimitiveKinds - 1].name == "stamp");

// The window's half sizes the OpenGL driver's tests and moves use (its window: 640 x 480).
constexpr int32_t kHalfWidth = kFrameWidth / 2;
constexpr int32_t kHalfHeight = kFrameHeight / 2;

// A symbol's head and (unless nothing keeps it) the hash of its rows as drawn into a primitive.
void symbolFields(Primitive& p, std::span<const uint8_t> bytes, bool hashed)
{
    p.bytes = bytes;
    p.width = static_cast<int16_t>(read16(bytes, 0));

    const uint16_t height = read16(bytes, 2);

    p.height = static_cast<int16_t>(height & 0x7FFF);
    p.hotX = static_cast<int16_t>(read16(bytes, 4));
    p.hotY = static_cast<int16_t>(read16(bytes, 6));
    p.rowBytes = static_cast<int16_t>(read16(bytes, 8));

    if (!hashed)
    {
        return;
    }

    size_t rows = 0;

    if (p.height > 0 && p.rowBytes > 0)
    {
        rows = static_cast<size_t>(p.height) * static_cast<size_t>(p.rowBytes);
    }

    const std::span<const uint8_t> own = bytes.size() > 10 ? bytes.subspan(10) : std::span<const uint8_t>();

    // The rows as drawn: held so once prepared (bit 15), else each byte's bits reversed by the drawing.
    p.hash = primitiveHash(own.first(rows < own.size() ? rows : own.size()), (height & 0x8000) == 0);
}
} // namespace

uint32_t primitiveHash(std::span<const uint8_t> bytes, bool reverseBits)
{
    uint32_t hash = 2166136261u;

    for (const uint8_t byte : bytes)
    {
        hash ^= reverseBits ? reversed(byte) : byte;
        hash *= 16777619u;
    }

    return hash;
}

Primitive Painter::state(PrimitiveKind kind) const
{
    Primitive p;

    p.kind = kind;
    p.target = target_;
    p.centreX = raster_.viewCentreX();
    p.centreY = raster_.viewCentreY();
    p.clip = raster_.clipRect();
    p.colour = raster_.colour();
    p.depth = depth_;

    return p;
}

void Painter::addPolygon(PrimitiveKind kind, int32_t count, std::span<const Corner> corners,
                         std::span<const uint8_t> colours, size_t known)
{
    if (sink_ == nullptr)
    {
        return;
    }

    Primitive p = state(kind);

    p.colour2 = raster_.colour2();
    p.fill = static_cast<uint8_t>(raster_.fillModeWord());

    if (pattern_ != nullptr)
    {
        for (size_t i = 0; i < 8; ++i)
        {
            p.pattern |= uint64_t{pattern_[i]} << (8 * i);
        }
    }

    const size_t n = count < 0 ? 0 : static_cast<size_t>(count);

    p.points = corners.first(n < corners.size() ? n : corners.size());

    if (kind == PrimitiveKind::SmoothPolygon)
    {
        p.colours = colours.first(p.points.size() < colours.size() ? p.points.size() : colours.size());
        p.knownColours = known < p.colours.size() ? known : p.colours.size();
    }

    sink_->add(p);
}

void Painter::polygon(int32_t count, std::span<const Corner> corners)
{
    // The smooth driver draws a polygon after the smoke's flag as the smoke's fan, and clears the flag; its software
    // fallback draws it as any polygon and leaves the flag set.
    const bool smoke = driver_ == PaintDriver::Smooth && smokeMarked_;

    addPolygon(smoke ? PrimitiveKind::SmokePolygon : PrimitiveKind::Polygon, count, corners, {}, 0);

    if (smoke)
    {
        smokeMarked_ = false;
    }

    if (drawn())
    {
        raster_.polygon(count, corners);
    }
}

void Painter::smoothPolygon(int32_t count, std::span<const Corner> corners, std::span<const uint8_t> colours,
                            size_t known)
{
    // The software routines (the fallback, and the software driver's own slot) fill it as a polygon in the colour set.
    addPolygon(driver_ == PaintDriver::Smooth ? PrimitiveKind::SmoothPolygon : PrimitiveKind::Polygon, count, corners,
               colours, known);

    if (drawn())
    {
        raster_.polygon(count, corners);
    }
}

void Painter::lineClipped(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    if (sink_ != nullptr)
    {
        Primitive p = state(PrimitiveKind::Line);

        p.x = x1;
        p.y = y1;
        p.x2 = x2;
        p.y2 = y2;
        sink_->add(p);
    }

    if (drawn())
    {
        raster_.lineClipped(x1, y1, x2, y2);
    }
}

void Painter::polyline(int32_t count, std::span<const Corner> points, int32_t closed)
{
    if (driver_ == PaintDriver::Smooth)
    {
        // One call of the smooth driver (its line strip leaves the closing line out).
        if (sink_ != nullptr)
        {
            Primitive p = state(PrimitiveKind::Polyline);
            const size_t n = count < 0 ? 0 : static_cast<size_t>(count);

            p.points = points.first(n < points.size() ? n : points.size());
            p.closed = closed;
            sink_->add(p);
        }

        return;
    }

    const int32_t lines = core::x86::sub(count, int32_t{1});
    size_t at = 0;

    for (int32_t i = 0; i < lines; ++i, ++at)
    {
        if (at + 1 >= points.size())
        {
            return;
        }

        lineClipped(points[at].x, points[at].y, points[at + 1].x, points[at + 1].y);
    }

    if (closed != 0 && at < points.size())
    {
        lineClipped(points[at].x, points[at].y, points[0].x, points[0].y);
    }
}

void Painter::pixel(int32_t x, int32_t y, uint8_t colour)
{
    if (sink_ != nullptr)
    {
        Primitive p = state(PrimitiveKind::Pixel);

        p.colour = colour;
        p.x = x;
        p.y = y;
        sink_->add(p);
    }

    if (drawn())
    {
        raster_.pixel(x, y, colour);
    }
}

void Painter::symbol(std::span<uint8_t> bytes, int32_t x, int32_t y)
{
    if (sink_ != nullptr)
    {
        Primitive p = state(PrimitiveKind::Symbol);

        p.bitmapMode = 0;
        p.x = x;
        p.y = y;
        symbolFields(p, bytes, sink_->keeps);
        sink_->add(p);
    }

    if (drawn())
    {
        raster_.symbol(bytes, x, y);
    }
}

void Painter::points(int32_t count, std::span<const Corner> points, std::span<uint8_t> bytes)
{
    for (int32_t i = 0; i < count && static_cast<size_t>(i) < points.size(); ++i)
    {
        const Corner& at = points[static_cast<size_t>(i)];

        if (driver_ != PaintDriver::Smooth)
        {
            symbol(bytes, at.x, at.y);
        }
        else if (sink_ != nullptr)
        {
            Primitive p = state(PrimitiveKind::Point);

            p.x = at.x;
            p.y = at.y;
            symbolFields(p, bytes, sink_->keeps);
            sink_->add(p);
        }
    }
}

void Painter::markers(int32_t count, std::span<const Corner> points, uint8_t colour)
{
    for (int32_t i = 0; i < count && static_cast<size_t>(i) < points.size(); ++i)
    {
        const Corner& at = points[static_cast<size_t>(i)];

        if (driver_ != PaintDriver::Smooth)
        {
            pixel(at.x, at.y, colour);
        }
        else if (sink_ != nullptr)
        {
            Primitive p = state(PrimitiveKind::Marker);

            p.colour = colour;
            p.x = at.x;
            p.y = at.y;
            sink_->add(p);
        }
    }
}

void Painter::picture(std::span<const uint8_t> bytes, int32_t x, int32_t y)
{
    if (sink_ != nullptr)
    {
        Primitive p = state(PrimitiveKind::Picture);

        p.x = x;
        p.y = y;
        p.head = read16(bytes, 0);
        p.width = static_cast<int16_t>(read16(bytes, 2));
        p.height = static_cast<int16_t>(read16(bytes, 4));
        p.size = static_cast<uint32_t>(bytes.size());
        p.hash = sink_->keeps ? primitiveHash(bytes) : 0u;
        p.bytes = bytes;
        sink_->add(p);
    }

    if (drawn())
    {
        raster_.picture(bytes, x, y);
    }
}

namespace
{
// Gl_polygon's and its kin's test: true when every point lies beyond one side of the window (x left of -320 or right
// of 320, y above -240 or below 240, relative to the view centre as given).
bool beyondOneSide(std::span<const Corner> points)
{
    if (points.empty())
    {
        return true;
    }

    bool left = true;
    bool right = true;
    bool above = true;
    bool below = true;

    for (const Corner& p : points)
    {
        left = left && p.x < -kHalfWidth;
        right = right && p.x > kHalfWidth;
        above = above && p.y < -kHalfHeight;
        below = below && p.y > kHalfHeight;
    }

    return left || right || above || below;
}

// GetColour: the colour set less the colour base (a byte), and the palette's entry the driver's RGB table reads.
uint16_t engineEntry(uint8_t frameIndex)
{
    return static_cast<uint16_t>(static_cast<uint8_t>(frameIndex - kColourBase) + kColourBase);
}

uint8_t patternAlpha(uint64_t pattern)
{
    uint32_t bits = 0;

    for (uint32_t i = 0; i < 16; ++i)
    {
        bits += static_cast<uint32_t>((pattern >> i) & 1u);
    }

    return static_cast<uint8_t>(bits * 17u); // 16 bits set: 272, its low byte 16 (the original's slip)
}
} // namespace

SmoothLook smoothLook(const Primitive& p)
{
    SmoothLook look;

    look.offsetX = int32_t{p.centreX} - kHalfWidth;
    look.offsetY = int32_t{p.centreY} - kHalfHeight;

    // The polygons (but the smoke's fan), the shaded ones, the polylines, the points and the markers are moved only
    // when the view centre's x is not the window's middle: a view centred across but not down (an outside view above
    // the status line) has them drawn unmoved down, its lines and smoke moved (the original's slip).
    const bool movedByX = p.kind == PrimitiveKind::SmokePolygon || p.kind == PrimitiveKind::Line ||
                          p.kind == PrimitiveKind::LineUnclipped || p.centreX != kHalfWidth;

    if (!movedByX)
    {
        look.offsetY = 0;
    }

    switch (p.kind)
    {
    case PrimitiveKind::Polygon:
    case PrimitiveKind::SmokePolygon:
    {
        if (beyondOneSide(p.points))
        {
            return look;
        }

        // A first corner on the line of its neighbours (both of one column, else both of one row) is left out.
        const std::span<const Corner> c = p.points;

        if (c.size() >= 2)
        {
            const Corner& last = c[c.size() - 1];
            const bool column = c[1].x == c[0].x;

            if ((column && last.x == c[1].x) || (!column && c[1].y == c[0].y && last.y == c[1].y))
            {
                look.first = 1;
            }
        }

        look.count = c.size() - look.first;
        look.entry = engineEntry(p.colour);

        if (p.kind == PrimitiveKind::SmokePolygon)
        {
            look.shape = SmoothShape::Fan;
            look.blend = true;

            const std::span<const Corner> drawn = c.subspan(look.first);
            int32_t left = drawn[0].x;
            int32_t right = drawn[0].x;
            int32_t top = drawn[0].y;
            int32_t bottom = drawn[0].y;

            for (const Corner& corner : drawn)
            {
                left = corner.x < left ? corner.x : left;
                right = corner.x > right ? corner.x : right;
                top = corner.y < top ? corner.y : top;
                bottom = corner.y > bottom ? corner.y : bottom;
            }

            look.centre = Corner{static_cast<int16_t>((left + right) / 2), static_cast<int16_t>((top + bottom) / 2)};

            return look;
        }

        look.shape = SmoothShape::Polygon;

        if (p.fill == 6)
        {
            look.stipple = true;
        }
        else if (p.fill != 0)
        {
            look.blend = true;
            look.alpha = patternAlpha(p.pattern);
        }

        return look;
    }

    case PrimitiveKind::SmoothPolygon:
        if (beyondOneSide(p.points))
        {
            return look;
        }

        look.shape = SmoothShape::Shaded;
        look.count = p.points.size();

        return look;

    case PrimitiveKind::Line:
    case PrimitiveKind::LineUnclipped:
        look.shape = SmoothShape::Lines;
        look.entry = engineEntry(p.colour);
        look.count = 2;

        return look;

    case PrimitiveKind::Polyline:
        if (beyondOneSide(p.points))
        {
            return look;
        }

        look.shape = SmoothShape::LineStrip;
        look.entry = engineEntry(p.colour);
        look.count = p.points.size();

        return look;

    case PrimitiveKind::Point:
        look.shape = SmoothShape::Points;
        look.entry = engineEntry(p.colour);
        look.pointSize = 2;
        look.count = 1;

        return look;

    case PrimitiveKind::Marker:
        look.shape = SmoothShape::Points;
        look.entry = static_cast<uint16_t>(p.colour + kColourBase); // its argument taken as an engine colour
        look.pointSize = 1;
        look.count = 1;

        return look;

    case PrimitiveKind::Pixel:
        // The span: its argument as an engine colour, its place as given (no view centre).
        look.shape = SmoothShape::Points;
        look.entry = static_cast<uint16_t>(p.colour + kColourBase);
        look.pointSize = 1;
        look.count = 1;
        look.offsetX = 0;
        look.offsetY = 0;

        return look;

    default:
        return look;
    }
}

uint64_t SmoothStipples::use(uint64_t pattern)
{
    for (size_t i = 0; i < count_; ++i)
    {
        if (cache_[i] == pattern)
        {
            if (i != current_)
            {
                inEffect_ = pattern;
                current_ = i;
            }

            return inEffect_;
        }
    }

    cache_[count_] = pattern;
    inEffect_ = pattern;

    if (count_ < kCached)
    {
        ++count_;
    }

    return inEffect_;
}

std::array<uint8_t, 128> SmoothStipples::mask(uint64_t pattern)
{
    std::array<uint8_t, 128> out{};
    size_t at = 0;

    for (size_t repeat = 0; repeat < 4; ++repeat)
    {
        for (size_t row = 0; row < 8; ++row)
        {
            for (size_t column = 0; column < 4; ++column)
            {
                out[at++] = static_cast<uint8_t>(pattern >> (8 * row));
            }
        }
    }

    return out;
}

Primitive overlayPrimitive(const scene::OverlayItem& item, std::array<Corner, scene::OverlayItem::kMaxCorners>& corners)
{
    const scene::OverlayState& s = item.state;
    Primitive p;

    p.centreX = s.centreX;
    p.centreY = s.centreY;
    p.clip = {s.clip.x1, s.clip.y1, s.clip.x2, s.clip.y2};
    p.colour = s.colour;
    p.x = item.x1;
    p.y = item.y1;

    switch (item.kind)
    {
    case scene::OverlayKind::Line:
        p.kind = PrimitiveKind::Line;
        p.x2 = item.x2;
        p.y2 = item.y2;
        break;

    case scene::OverlayKind::Polygon:
    {
        p.kind = PrimitiveKind::Polygon;
        p.colour2 = s.colour2;
        p.fill = s.fill;

        for (size_t i = 0; i < 8; ++i)
        {
            p.pattern |= uint64_t{s.pattern[i]} << (8 * i);
        }

        const size_t n = item.cornerCount < corners.size() ? item.cornerCount : corners.size();

        for (size_t i = 0; i < n; ++i)
        {
            corners[i] = Corner{item.corners[i].x, item.corners[i].y};
        }

        p.points = std::span<const Corner>(corners.data(), n);

        break;
    }

    case scene::OverlayKind::Symbol:
    {
        p.kind = PrimitiveKind::Symbol;
        p.bitmapMode = s.bitmapMode;
        symbolFields(p, item.symbol, true);

        break;
    }

    case scene::OverlayKind::Text:
    {
        p.kind = PrimitiveKind::Text;
        p.bitmapMode = s.bitmapMode;
        p.count = item.count;
        p.font = static_cast<uint8_t>(s.font);
        p.fontHeight = static_cast<int16_t>(read16(s.fontBytes, 4));
        p.hash = primitiveHash(s.fontBytes);

        const size_t n = item.count < 0 ? 0 : static_cast<size_t>(item.count);

        p.text = std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(item.text.data()),
                                          n < item.text.size() ? n : item.text.size());

        break;
    }

    case scene::OverlayKind::Picture:
        p.kind = PrimitiveKind::Picture;
        p.head = read16(item.picture, 0);
        p.width = static_cast<int16_t>(read16(item.picture, 2));
        p.height = static_cast<int16_t>(read16(item.picture, 4));
        p.size = static_cast<uint32_t>(item.picture.size());
        p.hash = primitiveHash(item.picture);
        break;

    case scene::OverlayKind::Scene:
        break; // the radar screen's camera picture: its own primitives are recorded, not this marker

    case scene::OverlayKind::Mirror:
        break; // a mirror's picture: its own primitives are recorded, not this marker
    }

    return p;
}

std::span<const data::FrameKindSpec> framePrimitiveKinds(bool smooth)
{
    return std::span<const data::FrameKindSpec>(kKinds).first(smooth ? std::size(kKinds) : kClassicPrimitiveKinds);
}

bool framePrimitiveRecord(const Primitive& primitive, data::FrameValues& record, std::span<uint8_t> points,
                          size_t& pointBytes)
{
    pointBytes = 0;

    if (primitive.kind >= PrimitiveKind::Count)
    {
        return false; // no kind: no row of kKinds
    }

    const data::FrameKindSpec& kind = kKinds[static_cast<size_t>(primitive.kind)];

    if (!record.layOut(kind.fields))
    {
        return false;
    }

    const auto set = [&record](size_t field, int64_t value) { record.setInt(field, value); };

    set(0, primitive.target);
    set(1, primitive.centreX);
    set(2, primitive.centreY);
    set(3, primitive.clip.x1);
    set(4, primitive.clip.y1);
    set(5, primitive.clip.x2);
    set(6, primitive.clip.y2);

    size_t f = kStateFields;

    // The corners (x, y), and with `colours` each one's colour after them.
    const auto corners = [&](bool colours)
    {
        for (size_t i = 0; i < primitive.points.size(); ++i)
        {
            const Corner& corner = primitive.points[i];

            if (pointBytes + (colours ? 5 : 4) > points.size())
            {
                return false;
            }

            points[pointBytes++] = static_cast<uint8_t>(corner.x);
            points[pointBytes++] = static_cast<uint8_t>(static_cast<uint16_t>(corner.x) >> 8);
            points[pointBytes++] = static_cast<uint8_t>(corner.y);
            points[pointBytes++] = static_cast<uint8_t>(static_cast<uint16_t>(corner.y) >> 8);

            if (colours)
            {
                points[pointBytes++] = i < primitive.colours.size() ? primitive.colours[i] : uint8_t{0};
            }
        }

        return true;
    };

    switch (primitive.kind)
    {
    case PrimitiveKind::Polygon:
    case PrimitiveKind::SmoothPolygon:
    case PrimitiveKind::SmokePolygon:
    {
        set(f++, primitive.colour);
        set(f++, primitive.colour2);
        set(f++, primitive.fill);

        std::array<uint8_t, 8> pattern{};

        for (size_t i = 0; i < 8; ++i)
        {
            pattern[i] = static_cast<uint8_t>(primitive.pattern >> (8 * i));
        }

        record.setBytes(f++, pattern);

        if (!corners(primitive.kind == PrimitiveKind::SmoothPolygon))
        {
            return false;
        }

        break;
    }

    case PrimitiveKind::Polyline:
        set(f++, primitive.colour);
        set(f++, primitive.closed);

        if (!corners(false))
        {
            return false;
        }

        break;

    case PrimitiveKind::Line:
    case PrimitiveKind::LineUnclipped:
        set(f++, primitive.colour);
        set(f++, primitive.x);
        set(f++, primitive.y);
        set(f++, primitive.x2);
        set(f++, primitive.y2);
        break;

    case PrimitiveKind::Pixel:
    case PrimitiveKind::Marker:
        set(f++, primitive.colour);
        set(f++, primitive.x);
        set(f++, primitive.y);
        break;

    case PrimitiveKind::Symbol:
    case PrimitiveKind::Point:
        set(f++, primitive.colour);
        set(f++, primitive.bitmapMode);
        set(f++, primitive.x);
        set(f++, primitive.y);
        set(f++, primitive.width);
        set(f++, primitive.height);
        set(f++, primitive.hotX);
        set(f++, primitive.hotY);
        set(f++, primitive.rowBytes);
        set(f++, primitive.hash);
        break;

    case PrimitiveKind::Picture:
        set(f++, primitive.x);
        set(f++, primitive.y);
        set(f++, primitive.head);
        set(f++, primitive.width);
        set(f++, primitive.height);
        set(f++, primitive.size);
        set(f++, primitive.hash);
        break;

    case PrimitiveKind::Text:
        set(f++, primitive.colour);
        set(f++, primitive.bitmapMode);
        set(f++, primitive.x);
        set(f++, primitive.y);
        set(f++, primitive.count);
        set(f++, primitive.font);
        set(f++, primitive.fontHeight);
        set(f++, primitive.hash);

        if (primitive.text.size() > points.size())
        {
            return false;
        }

        for (const uint8_t c : primitive.text)
        {
            points[pointBytes++] = c;
        }

        break;

    case PrimitiveKind::Restore:
        set(f++, primitive.hash);
        break;

    case PrimitiveKind::Clear:
        set(f++, primitive.colour);
        break;

    case PrimitiveKind::Stamp:
        set(f++, primitive.x);
        set(f++, primitive.y);
        set(f++, primitive.size);
        break;

    case PrimitiveKind::Count:
        return false;
    }

    return true;
}

} // namespace reborn::render::classic
