#include "render/classic/Primitives.h"

#include "core/X86.h"

#include <array>
#include <iterator>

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
};
static_assert(static_cast<size_t>(PrimitiveKind::Count) == std::size(kKinds));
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
    p.centreX = raster_.viewCentreX();
    p.centreY = raster_.viewCentreY();
    p.clip = raster_.clipRect();
    p.colour = raster_.colour();
    p.depth = depth_;
    return p;
}

void Painter::polygon(int32_t count, std::span<const Corner> corners)
{
    if (sink_ != nullptr)
    {
        Primitive p = state(PrimitiveKind::Polygon);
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
        sink_->add(p);
    }
    raster_.polygon(count, corners);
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
    raster_.lineClipped(x1, y1, x2, y2);
}

void Painter::polyline(int32_t count, std::span<const Corner> points, int32_t closed)
{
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
    raster_.pixel(x, y, colour);
}

void Painter::symbol(std::span<uint8_t> bytes, int32_t x, int32_t y)
{
    if (sink_ != nullptr)
    {
        Primitive p = state(PrimitiveKind::Symbol);
        p.bitmapMode = 0;
        p.x = x;
        p.y = y;
        p.width = static_cast<int16_t>(read16(bytes, 0));
        const uint16_t height = read16(bytes, 2);
        p.height = static_cast<int16_t>(height & 0x7FFF);
        p.hotX = static_cast<int16_t>(read16(bytes, 4));
        p.hotY = static_cast<int16_t>(read16(bytes, 6));
        p.rowBytes = static_cast<int16_t>(read16(bytes, 8));
        size_t rows = 0;
        if (p.height > 0 && p.rowBytes > 0)
        {
            rows = static_cast<size_t>(p.height) * static_cast<size_t>(p.rowBytes);
        }
        const std::span<const uint8_t> own = bytes.size() > 10 ? bytes.subspan(10) : std::span<const uint8_t>();
        // The rows as drawn: held so once prepared (bit 15), else each byte's bits reversed by the drawing.
        p.hash = primitiveHash(own.first(rows < own.size() ? rows : own.size()), (height & 0x8000) == 0);
        sink_->add(p);
    }
    raster_.symbol(bytes, x, y);
}

void Painter::points(int32_t count, std::span<const Corner> points, std::span<uint8_t> bytes)
{
    for (int32_t i = 0; i < count && static_cast<size_t>(i) < points.size(); ++i)
    {
        symbol(bytes, points[static_cast<size_t>(i)].x, points[static_cast<size_t>(i)].y);
    }
}

void Painter::markers(int32_t count, std::span<const Corner> points, uint8_t colour)
{
    for (int32_t i = 0; i < count && static_cast<size_t>(i) < points.size(); ++i)
    {
        pixel(points[static_cast<size_t>(i)].x, points[static_cast<size_t>(i)].y, colour);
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
        p.hash = primitiveHash(bytes);
        sink_->add(p);
    }
    raster_.picture(bytes, x, y);
}

Primitive overlayPrimitive(const scene::OverlayItem& item, std::array<Corner, 4>& corners)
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
        const std::span<const uint8_t> bytes = item.symbol;
        p.width = static_cast<int16_t>(read16(bytes, 0));
        const uint16_t height = read16(bytes, 2);
        p.height = static_cast<int16_t>(height & 0x7FFF);
        p.hotX = static_cast<int16_t>(read16(bytes, 4));
        p.hotY = static_cast<int16_t>(read16(bytes, 6));
        p.rowBytes = static_cast<int16_t>(read16(bytes, 8));
        size_t rows = 0;
        if (p.height > 0 && p.rowBytes > 0)
        {
            rows = static_cast<size_t>(p.height) * static_cast<size_t>(p.rowBytes);
        }
        const std::span<const uint8_t> own = bytes.size() > 10 ? bytes.subspan(10) : std::span<const uint8_t>();
        p.hash = primitiveHash(own.first(rows < own.size() ? rows : own.size()), (height & 0x8000) == 0);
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
    }
    return p;
}

std::span<const data::FrameKindSpec> framePrimitiveKinds()
{
    return kKinds;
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
    set(0, 1);
    set(1, primitive.centreX);
    set(2, primitive.centreY);
    set(3, primitive.clip.x1);
    set(4, primitive.clip.y1);
    set(5, primitive.clip.x2);
    set(6, primitive.clip.y2);
    size_t f = kStateFields;
    switch (primitive.kind)
    {
    case PrimitiveKind::Polygon:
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
        for (const Corner& corner : primitive.points)
        {
            if (pointBytes + 4 > points.size())
            {
                return false;
            }
            points[pointBytes++] = static_cast<uint8_t>(corner.x);
            points[pointBytes++] = static_cast<uint8_t>(static_cast<uint16_t>(corner.x) >> 8);
            points[pointBytes++] = static_cast<uint8_t>(corner.y);
            points[pointBytes++] = static_cast<uint8_t>(static_cast<uint16_t>(corner.y) >> 8);
        }
        break;
    }
    case PrimitiveKind::Line:
    case PrimitiveKind::LineUnclipped:
        set(f++, primitive.colour);
        set(f++, primitive.x);
        set(f++, primitive.y);
        set(f++, primitive.x2);
        set(f++, primitive.y2);
        break;
    case PrimitiveKind::Pixel:
        set(f++, primitive.colour);
        set(f++, primitive.x);
        set(f++, primitive.y);
        break;
    case PrimitiveKind::Symbol:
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
