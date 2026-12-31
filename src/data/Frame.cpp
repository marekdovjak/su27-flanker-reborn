#include "data/Frame.h"

#include <bit>

namespace reborn::data
{

namespace
{
constexpr std::string_view kTagHead = "HEAD";
constexpr std::string_view kTagInputs = "INPT";
constexpr std::string_view kTagWorld = "WRLD";
constexpr std::string_view kTagKinds = "KIND";
constexpr std::string_view kTagItem = "ITEM";
constexpr std::string_view kTagEnd = "END ";

constexpr size_t kBmpHeadsSize = sizeof(BmpFileHeadRecord) + sizeof(BmpInfoHeadRecord);
constexpr size_t kFrameHeadSize = sizeof(FrameFileHeadRecord);
constexpr size_t kBlockHeadSize = 8;

template <typename Record>
Record readRecord(std::span<const uint8_t> bytes)
{
    std::array<uint8_t, sizeof(Record)> plain;

    for (size_t i = 0; i < plain.size(); ++i)
    {
        plain[i] = bytes[i];
    }

    return std::bit_cast<Record>(plain);
}

bool isTag(std::span<const uint8_t> tag, std::string_view name)
{
    return tag[0] == static_cast<uint8_t>(name[0]) && tag[1] == static_cast<uint8_t>(name[1]) &&
           tag[2] == static_cast<uint8_t>(name[2]) && tag[3] == static_cast<uint8_t>(name[3]);
}

uint32_t le32(std::span<const uint8_t> bytes)
{
    return static_cast<uint32_t>(bytes[0]) | (static_cast<uint32_t>(bytes[1]) << 8) |
           (static_cast<uint32_t>(bytes[2]) << 16) | (static_cast<uint32_t>(bytes[3]) << 24);
}

// Reads the parts of a block in order; a part past the block's end makes it fail and stay failed.
class Parts
{
public:
    explicit Parts(std::span<const uint8_t> bytes) : bytes_(bytes) {}

    bool ok() const
    {
        return ok_;
    }

    bool atEnd() const
    {
        return ok_ && position_ == bytes_.size();
    }

    size_t position() const
    {
        return position_;
    }

    uint8_t u8()
    {
        return static_cast<uint8_t>(take(1));
    }

    uint16_t u16()
    {
        return static_cast<uint16_t>(take(2));
    }

    uint32_t u32()
    {
        return static_cast<uint32_t>(take(4));
    }

    std::span<const uint8_t> bytes(size_t size)
    {
        if (!ok_ || bytes_.size() - position_ < size)
        {
            ok_ = false;
            return {};
        }

        const std::span<const uint8_t> part = bytes_.subspan(position_, size);

        position_ += size;

        return part;
    }

    std::string_view string()
    {
        const uint16_t length = u16();
        const std::span<const uint8_t> text = bytes(length);

        return std::string_view(reinterpret_cast<const char*>(text.data()), text.size());
    }

private:
    uint64_t take(size_t size)
    {
        if (!ok_ || bytes_.size() - position_ < size)
        {
            ok_ = false;
            return 0;
        }

        uint64_t value = 0;

        for (size_t i = 0; i < size; ++i)
        {
            value |= static_cast<uint64_t>(bytes_[position_ + i]) << (8 * i);
        }

        position_ += size;

        return value;
    }

    std::span<const uint8_t> bytes_;
    size_t position_ = 0;
    bool ok_ = true;
};

// The values the format knows for the properties it requires; any value for any other key.
bool isPropertyValue(std::string_view key, std::string_view value)
{
    if (key == "flight")
    {
        return value == "track" || value == "mission";
    }

    if (key == "mode")
    {
        return value == "FM10" || value == "FM11" || value == "FM12" || value == "FM15";
    }

    if (key == "writer" || key == "flight.file")
    {
        return !value.empty();
    }

    return true;
}

constexpr std::array<std::string_view, 4> kRequired = {"writer", "flight", "flight.file", "mode"};

uint32_t requiredBit(std::string_view key)
{
    for (size_t i = 0; i < kRequired.size(); ++i)
    {
        if (key == kRequired[i])
        {
            return 1u << i;
        }
    }

    return 0;
}

constexpr uint32_t kAllRequired = (1u << kRequired.size()) - 1;

// A field's definition (name, type, size) is valid.
bool isFieldDefinition(std::string_view name, uint8_t type, size_t size)
{
    const size_t known = traceTypeSize(type);

    return isTraceName(name) && size != 0 && size <= 255 && (known == 0 || known == size);
}

// The INPT block's entries checked: names, types, sizes, the required inputs. Its count in `count`.
FrameError checkInputs(std::span<const uint8_t> block, uint16_t& count)
{
    Parts parts(block);

    count = parts.u16();

    if (count > kFrameMaxInputs)
    {
        return FrameError::BadInputs;
    }

    bool step = false;
    bool picture = false;

    for (uint16_t i = 0; i < count; ++i)
    {
        const size_t start = parts.position();
        const std::string_view name = parts.string();
        const uint8_t type = parts.u8();
        const uint8_t size = parts.u8();

        parts.bytes(size);

        if (!parts.ok() || !isFieldDefinition(name, type, size))
        {
            return FrameError::BadInputs;
        }

        // A name twice: compared with the names before it.
        Parts earlier(block.subspan(2, start - 2));

        while (earlier.ok() && !earlier.atEnd())
        {
            const std::string_view before = earlier.string();

            earlier.u8();
            earlier.bytes(earlier.u8());

            if (before == name)
            {
                return FrameError::BadInputs;
            }
        }

        const bool u32 = type == static_cast<uint8_t>(TraceType::U32);

        step = step || (name == kFrameStep && u32);
        picture = picture || (name == kFramePicture && u32);
    }

    if (!parts.atEnd())
    {
        return FrameError::BadInputs;
    }

    return step && picture ? FrameError::None : FrameError::MissingInput;
}

// A table of field definitions: a 16-bit count, then each name, type and size. Their count and the record's size;
// false when damaged or over the limits.
bool readFieldTable(Parts& parts, uint16_t& count, uint16_t& recordSize)
{
    count = parts.u16();

    if (!parts.ok() || count > kFrameMaxKindFields)
    {
        return false;
    }

    size_t size = 0;
    std::array<std::string_view, kFrameMaxKindFields> names{};

    for (uint16_t i = 0; i < count; ++i)
    {
        names[i] = parts.string();

        const uint8_t type = parts.u8();
        const uint8_t fieldSize = parts.u8();

        if (!parts.ok() || !isFieldDefinition(names[i], type, fieldSize))
        {
            return false;
        }

        for (uint16_t j = 0; j < i; ++j)
        {
            if (names[j] == names[i])
            {
                return false;
            }
        }

        size += fieldSize;
    }

    if (size > kFrameMaxRecord)
    {
        return false;
    }

    recordSize = static_cast<uint16_t>(size);

    return true;
}

// The field `index` of a table of definitions.
TraceField fieldOf(std::span<const uint8_t> definitions, size_t index)
{
    Parts parts(definitions);
    TraceField field;
    uint32_t offset = 0;

    for (size_t i = 0; i <= index; ++i)
    {
        field.name = parts.string();
        field.type = parts.u8();
        field.size = parts.u8();
        field.offset = static_cast<uint16_t>(offset);
        offset += field.size;
    }

    return field;
}

std::optional<size_t> findIn(std::span<const uint8_t> definitions, uint16_t count, std::string_view name)
{
    Parts parts(definitions);

    for (size_t i = 0; i < count; ++i)
    {
        const std::string_view field = parts.string();

        parts.u8();
        parts.u8();

        if (field == name)
        {
            return i;
        }
    }

    return std::nullopt;
}

} // namespace

std::string_view bmpErrorText(BmpError error)
{
    switch (error)
    {
    case BmpError::None:
        return "no error";
    case BmpError::NotBmp:
        return "not a BMP";
    case BmpError::Form:
        return "not an uncompressed 8-bit BMP of its own colours";
    case BmpError::CutShort:
        return "the BMP is cut short";
    }

    return "unknown error";
}

Rgb Bmp8::colour(uint8_t index) const
{
    if (index >= colourCount)
    {
        return Rgb{};
    }

    const size_t at = static_cast<size_t>(index) * 4;

    return Rgb{colours[at + 2], colours[at + 1], colours[at]};
}

BmpError readBmp8(std::span<const uint8_t> bytes, Bmp8& bmp)
{
    bmp = Bmp8{};

    if (bytes.size() < kBmpHeadsSize)
    {
        return BmpError::NotBmp;
    }

    const BmpFileHeadRecord file = readRecord<BmpFileHeadRecord>(bytes);

    if (file.magic[0] != 'B' || file.magic[1] != 'M')
    {
        return BmpError::NotBmp;
    }

    const BmpInfoHeadRecord info = readRecord<BmpInfoHeadRecord>(bytes.subspan(sizeof(BmpFileHeadRecord)));
    const int64_t height = info.height < 0 ? -static_cast<int64_t>(info.height) : info.height;
    const uint32_t colours = info.coloursUsed == 0 ? 256 : info.coloursUsed;

    if (info.size < sizeof(BmpInfoHeadRecord) || info.width < 1 || info.width > static_cast<int32_t>(kFrameMaxSide) ||
        height < 1 || height > kFrameMaxSide || info.planes != 1 || info.bitCount != 8 || info.compression != 0 ||
        colours > 256)
    {
        return BmpError::Form;
    }

    const uint64_t coloursStart = sizeof(BmpFileHeadRecord) + static_cast<uint64_t>(info.size);
    const uint64_t coloursEnd = coloursStart + static_cast<uint64_t>(colours) * 4;

    if (coloursEnd > bytes.size())
    {
        return BmpError::CutShort;
    }

    if (file.pixelOffset < coloursEnd)
    {
        return BmpError::Form;
    }

    const uint32_t width = static_cast<uint32_t>(info.width);
    const uint32_t stride = bmpStride(width);
    const uint64_t rowsEnd = file.pixelOffset + static_cast<uint64_t>(stride) * static_cast<uint64_t>(height);

    if (rowsEnd > bytes.size())
    {
        return BmpError::CutShort;
    }

    bmp.pixels.width = width;
    bmp.pixels.height = static_cast<uint32_t>(height);
    bmp.pixels.stride = stride;
    bmp.pixels.bottomUp = info.height > 0;
    bmp.pixels.bytes = bytes.subspan(file.pixelOffset, static_cast<size_t>(rowsEnd - file.pixelOffset));
    bmp.colours = bytes.subspan(static_cast<size_t>(coloursStart), static_cast<size_t>(colours) * 4);
    bmp.colourCount = colours;
    bmp.fileSize = file.fileSize;
    bmp.pixelOffset = file.pixelOffset;
    bmp.heightField = info.height;

    return BmpError::None;
}

BmpError readBmpRgb(std::span<const uint8_t> bytes, BmpRgb& bmp)
{
    bmp = BmpRgb{};

    if (bytes.size() < kBmpHeadsSize)
    {
        return BmpError::NotBmp;
    }

    const BmpFileHeadRecord file = readRecord<BmpFileHeadRecord>(bytes);

    if (file.magic[0] != 'B' || file.magic[1] != 'M')
    {
        return BmpError::NotBmp;
    }

    const BmpInfoHeadRecord info = readRecord<BmpInfoHeadRecord>(bytes.subspan(sizeof(BmpFileHeadRecord)));
    const int64_t height = info.height < 0 ? -static_cast<int64_t>(info.height) : info.height;

    if (info.size < sizeof(BmpInfoHeadRecord) || info.width < 1 || info.width > static_cast<int32_t>(kFrameMaxSide) ||
        height < 1 || height > kFrameMaxSide || info.planes != 1 || (info.bitCount != 24 && info.bitCount != 32) ||
        info.compression != 0 || file.pixelOffset < sizeof(BmpFileHeadRecord) + static_cast<uint64_t>(info.size))
    {
        return BmpError::Form;
    }

    const uint32_t width = static_cast<uint32_t>(info.width);
    const uint32_t pixelBytes = info.bitCount / 8u;
    const uint32_t stride = (width * pixelBytes + 3) & ~uint32_t{3};
    const uint64_t rowsEnd = file.pixelOffset + static_cast<uint64_t>(stride) * static_cast<uint64_t>(height);

    if (rowsEnd > bytes.size())
    {
        return BmpError::CutShort;
    }

    bmp.width = width;
    bmp.height = static_cast<uint32_t>(height);
    bmp.stride = stride;
    bmp.pixelBytes = pixelBytes;
    bmp.bottomUp = info.height > 0;
    bmp.bytes = bytes.subspan(file.pixelOffset, static_cast<size_t>(rowsEnd - file.pixelOffset));

    return BmpError::None;
}

bool writeBmp8(TraceSink& sink, uint32_t width, uint32_t height, std::span<const uint8_t> pixels,
               const FramePalette& palette)
{
    if (width == 0 || height == 0 || width > kFrameMaxSide || height > kFrameMaxSide ||
        pixels.size() != static_cast<size_t>(width) * height)
    {
        return false;
    }

    const uint32_t stride = bmpStride(width);
    std::array<uint8_t, kBmpHeadsSize> heads{};

    const auto put16 = [&](size_t at, uint32_t value)
    {
        heads[at] = static_cast<uint8_t>(value);
        heads[at + 1] = static_cast<uint8_t>(value >> 8);
    };

    const auto put32 = [&](size_t at, uint32_t value)
    {
        put16(at, value & 0xFFFF);
        put16(at + 2, value >> 16);
    };

    heads[0] = 'B';
    heads[1] = 'M';
    put32(2, kFramePixelOffset + stride * height);
    put32(10, kFramePixelOffset);
    put32(14, 40);
    put32(18, width);
    put32(22, height); // bottom up
    put16(26, 1);
    put16(28, 8);
    put32(34, stride * height);
    put32(46, 256);

    if (!sink.write(heads))
    {
        return false;
    }

    std::array<uint8_t, 256 * 4> colours{};

    for (size_t i = 0; i < palette.size(); ++i)
    {
        colours[i * 4] = palette[i].b;
        colours[i * 4 + 1] = palette[i].g;
        colours[i * 4 + 2] = palette[i].r;
    }

    if (!sink.write(colours))
    {
        return false;
    }

    const std::array<uint8_t, 3> padding{};

    for (uint32_t row = height; row-- > 0;)
    {
        if (!sink.write(pixels.subspan(static_cast<size_t>(row) * width, width)) ||
            !sink.write(std::span<const uint8_t>(padding.data(), stride - width)))
        {
            return false;
        }
    }

    return true;
}

TraceField FrameKind::field(size_t index) const
{
    return fieldOf(fieldBytes, index);
}

TraceField FrameKind::pointField(size_t index) const
{
    return fieldOf(pointFieldBytes, index);
}

std::optional<size_t> FrameKind::findField(std::string_view fieldName) const
{
    return findIn(fieldBytes, fieldCount, fieldName);
}

std::optional<size_t> FrameKind::findPointField(std::string_view fieldName) const
{
    return findIn(pointFieldBytes, pointFieldCount, fieldName);
}

std::string_view frameErrorText(FrameError error)
{
    switch (error)
    {
    case FrameError::None:
        return "no error";
    case FrameError::NotBmp:
        return "not a frame (not a BMP)";
    case FrameError::BmpForm:
        return "not a frame's BMP (8 bits, 256 colours, bottom up)";
    case FrameError::BmpCutShort:
        return "the frame's BMP is cut short";
    case FrameError::NotFrame:
        return "a plain BMP, not a frame (no REBORNFR after its rows)";
    case FrameError::UnknownVersion:
        return "a frame of a version this program does not read";
    case FrameError::BlockCutShort:
        return "a block is cut short";
    case FrameError::NoHeadBlock:
        return "the first block is not HEAD";
    case FrameError::BadProperty:
        return "a property of the head is damaged or twice";
    case FrameError::MissingProperty:
        return "a property the format requires is missing";
    case FrameError::BadPropertyValue:
        return "flight or mode has a value the format does not know";
    case FrameError::BadInputs:
        return "the inputs (INPT) are damaged";
    case FrameError::MissingInput:
        return "the input step or picture is missing or not u32";
    case FrameError::MisplacedBlock:
        return "a block out of its place";
    case FrameError::BadWorld:
        return "the world's frame (WRLD) is not the frame's size";
    case FrameError::BadKinds:
        return "the kinds of the primitives (KIND) are damaged";
    case FrameError::BadItem:
        return "a primitive (ITEM) is damaged";
    case FrameError::NoEnd:
        return "cut short: no END";
    case FrameError::BadEnd:
        return "the end (END) is damaged";
    case FrameError::AfterEnd:
        return "bytes after the end";
    }

    return "unknown error";
}

bool FrameItemCursor::next(FrameItem& item)
{
    while (offset_ < end_)
    {
        const std::span<const uint8_t> head = file_.subspan(offset_, kBlockHeadSize);
        const uint32_t size = le32(head.subspan(4));
        const std::span<const uint8_t> block = file_.subspan(offset_ + kBlockHeadSize, size);

        offset_ += kBlockHeadSize + size;

        if (!isTag(head, kTagItem))
        {
            continue; // a block of a tag this code does not know (checked by open)
        }

        Parts parts(block);

        item.index = index_++;
        item.kind = parts.u16();

        const FrameKind& kind = kinds_[item.kind];

        item.record = parts.bytes(kind.recordSize);
        item.pointCount = parts.u16();
        item.pointSize = kind.pointSize;
        item.points = parts.bytes(static_cast<size_t>(item.pointCount) * kind.pointSize);

        return true;
    }

    return false;
}

FrameError FrameReader::fail(FrameError error, size_t offset)
{
    const uint16_t version = version_;

    close();
    version_ = version;
    errorOffset_ = offset;

    return error;
}

void FrameReader::close()
{
    *this = FrameReader();
}

FrameError FrameReader::readHead(std::span<const uint8_t> block, size_t offset)
{
    Parts parts(block);
    const uint16_t count = parts.u16();
    uint32_t required = 0;

    for (uint16_t i = 0; i < count && parts.ok(); ++i)
    {
        const std::string_view key = parts.string();
        const std::string_view value = parts.string();

        if (!parts.ok() || !isTraceName(key))
        {
            return fail(FrameError::BadProperty, offset);
        }

        Parts earlier(block.subspan(2));

        for (uint16_t j = 0; j < i; ++j)
        {
            const std::string_view before = earlier.string();

            earlier.string();

            if (before == key)
            {
                return fail(FrameError::BadProperty, offset);
            }
        }

        if (!isPropertyValue(key, value))
        {
            return fail(FrameError::BadPropertyValue, offset);
        }

        required |= requiredBit(key);
    }

    if (!parts.atEnd())
    {
        return fail(FrameError::BadProperty, offset);
    }

    if (required != kAllRequired)
    {
        return fail(FrameError::MissingProperty, offset);
    }

    properties_ = block.subspan(2);
    propertyCount_ = count;

    return FrameError::None;
}

FrameError FrameReader::readInputs(std::span<const uint8_t> block, size_t offset)
{
    uint16_t count = 0;
    const FrameError error = checkInputs(block, count);

    if (error != FrameError::None)
    {
        return fail(error, offset);
    }

    inputs_ = block.subspan(2);
    inputCount_ = count;

    return FrameError::None;
}

FrameError FrameReader::readKinds(std::span<const uint8_t> block, size_t offset)
{
    Parts parts(block);
    const uint16_t count = parts.u16();

    if (!parts.ok() || count > kFrameMaxKinds)
    {
        return fail(FrameError::BadKinds, offset);
    }

    for (uint16_t i = 0; i < count; ++i)
    {
        FrameKind& kind = kinds_[i];

        kind.name = parts.string();

        if (!parts.ok() || !isTraceName(kind.name))
        {
            return fail(FrameError::BadKinds, offset);
        }

        for (uint16_t j = 0; j < i; ++j)
        {
            if (kinds_[j].name == kind.name)
            {
                return fail(FrameError::BadKinds, offset);
            }
        }

        for (const bool points : {false, true})
        {
            const size_t start = parts.position() + 2;
            uint16_t fields = 0;
            uint16_t size = 0;

            if (!readFieldTable(parts, fields, size))
            {
                return fail(FrameError::BadKinds, offset);
            }

            const std::span<const uint8_t> definitions = block.subspan(start, parts.position() - start);

            if (points)
            {
                kind.pointFieldCount = fields;
                kind.pointSize = size;
                kind.pointFieldBytes = definitions;
            }
            else
            {
                kind.fieldCount = fields;
                kind.recordSize = size;
                kind.fieldBytes = definitions;
            }
        }
    }

    if (!parts.atEnd())
    {
        return fail(FrameError::BadKinds, offset);
    }

    kindCount_ = count;

    return FrameError::None;
}

FrameError FrameReader::open(std::span<const uint8_t> file)
{
    close();

    Bmp8 bmp;
    const BmpError bmpError = readBmp8(file, bmp);

    if (bmpError == BmpError::NotBmp)
    {
        return fail(FrameError::NotBmp, 0);
    }

    if (bmpError == BmpError::Form)
    {
        return fail(FrameError::BmpForm, 0);
    }

    if (bmpError == BmpError::CutShort)
    {
        return fail(FrameError::BmpCutShort, 0);
    }

    const uint64_t rowsEnd = kFramePixelOffset + static_cast<uint64_t>(bmp.pixels.stride) * bmp.pixels.height;

    if (bmp.colourCount != 256 || bmp.heightField < 0 || bmp.pixelOffset != kFramePixelOffset ||
        bmp.fileSize != rowsEnd)
    {
        return fail(FrameError::BmpForm, 0);
    }

    const size_t partStart = bmp.fileSize;

    if (file.size() - partStart < kFrameHeadSize)
    {
        return fail(FrameError::NotFrame, partStart);
    }

    const FrameFileHeadRecord head = readRecord<FrameFileHeadRecord>(file.subspan(partStart));

    if (head.magic != kFrameMagic)
    {
        return fail(FrameError::NotFrame, partStart);
    }

    version_ = head.version;

    if (head.version != kFrameVersion)
    {
        return fail(FrameError::UnknownVersion, partStart + 8);
    }

    frame_ = bmp.pixels;
    colours_ = bmp.colours;

    bool haveInputs = false;
    bool haveEnd = false;
    size_t offset = partStart + kFrameHeadSize;

    while (offset < file.size())
    {
        if (haveEnd)
        {
            return fail(FrameError::AfterEnd, offset);
        }

        if (file.size() - offset < kBlockHeadSize)
        {
            return fail(FrameError::BlockCutShort, offset);
        }

        const std::span<const uint8_t> tag = file.subspan(offset, 4);
        const uint32_t size = le32(file.subspan(offset + 4));

        if (file.size() - offset - kBlockHeadSize < size)
        {
            return fail(FrameError::BlockCutShort, offset);
        }

        const std::span<const uint8_t> block = file.subspan(offset + kBlockHeadSize, size);
        const bool first = offset == partStart + kFrameHeadSize;

        if (first != isTag(tag, kTagHead))
        {
            return fail(first ? FrameError::NoHeadBlock : FrameError::MisplacedBlock, offset);
        }

        // Every block of this version but HEAD needs INPT before it; INPT, WRLD and KIND come once, in that order,
        // before the items.
        const bool known = isTag(tag, kTagInputs) || isTag(tag, kTagWorld) || isTag(tag, kTagKinds) ||
                           isTag(tag, kTagItem) || isTag(tag, kTagEnd);

        if (!first && known && !isTag(tag, kTagInputs) && !haveInputs)
        {
            return fail(FrameError::MisplacedBlock, offset);
        }

        FrameError error = FrameError::None;

        if (first)
        {
            error = readHead(block, offset);
        }
        else if (isTag(tag, kTagInputs))
        {
            if (haveInputs)
            {
                return fail(FrameError::MisplacedBlock, offset);
            }

            haveInputs = true;
            error = readInputs(block, offset);
        }
        else if (isTag(tag, kTagWorld))
        {
            if (hasWorld_ || hasKinds_)
            {
                return fail(FrameError::MisplacedBlock, offset);
            }

            if (size != static_cast<uint64_t>(frame_.width) * frame_.height)
            {
                return fail(FrameError::BadWorld, offset);
            }

            hasWorld_ = true;
            world_.bytes = block;
            world_.width = frame_.width;
            world_.height = frame_.height;
            world_.stride = frame_.width;
            world_.bottomUp = false;
        }
        else if (isTag(tag, kTagKinds))
        {
            if (hasKinds_)
            {
                return fail(FrameError::MisplacedBlock, offset);
            }

            hasKinds_ = true;
            error = readKinds(block, offset);
            firstItemBlock_ = offset;
        }
        else if (isTag(tag, kTagItem))
        {
            if (!hasKinds_)
            {
                return fail(FrameError::MisplacedBlock, offset);
            }

            Parts parts(block);
            const uint16_t kind = parts.u16();

            if (!parts.ok() || kind >= kindCount_)
            {
                return fail(FrameError::BadItem, offset);
            }

            parts.bytes(kinds_[kind].recordSize);

            const uint16_t points = parts.u16();

            parts.bytes(static_cast<size_t>(points) * kinds_[kind].pointSize);

            if (!parts.atEnd() || (kinds_[kind].pointSize == 0 && points != 0))
            {
                return fail(FrameError::BadItem, offset);
            }

            if (itemCount_ == UINT32_MAX)
            {
                return fail(FrameError::BadItem, offset);
            }

            ++itemCount_;
        }
        else if (isTag(tag, kTagEnd))
        {
            if (size != 4 || le32(block) != itemCount_)
            {
                return fail(FrameError::BadEnd, offset);
            }

            endOffset_ = offset;
            haveEnd = true;
        }

        // Any other tag: a block of a later addition, walked past.
        if (error != FrameError::None)
        {
            return error;
        }

        offset += kBlockHeadSize + size;
    }

    if (propertyCount_ == 0)
    {
        return fail(FrameError::NoHeadBlock, partStart + kFrameHeadSize);
    }

    if (!haveEnd)
    {
        return fail(FrameError::NoEnd, offset);
    }

    file_ = file;
    open_ = true;

    return FrameError::None;
}

Rgb FrameReader::colour(uint8_t index) const
{
    const size_t at = static_cast<size_t>(index) * 4;

    return Rgb{colours_[at + 2], colours_[at + 1], colours_[at]};
}

TraceProperty FrameReader::property(uint16_t index) const
{
    Parts parts(properties_);
    TraceProperty property;

    for (uint16_t i = 0; i <= index; ++i)
    {
        property.key = parts.string();
        property.value = parts.string();
    }

    return property;
}

std::optional<std::string_view> FrameReader::property(std::string_view key) const
{
    Parts parts(properties_);

    for (uint16_t i = 0; i < propertyCount_; ++i)
    {
        const std::string_view name = parts.string();
        const std::string_view value = parts.string();

        if (name == key)
        {
            return value;
        }
    }

    return std::nullopt;
}

FrameInput FrameReader::input(uint16_t index) const
{
    Parts parts(inputs_);
    FrameInput input;

    for (uint16_t i = 0; i <= index; ++i)
    {
        input.name = parts.string();
        input.value.type = parts.u8();
        input.value.bytes = parts.bytes(parts.u8());
    }

    return input;
}

std::optional<FrameInput> FrameReader::input(std::string_view name) const
{
    Parts parts(inputs_);

    for (uint16_t i = 0; i < inputCount_; ++i)
    {
        FrameInput input;

        input.name = parts.string();
        input.value.type = parts.u8();
        input.value.bytes = parts.bytes(parts.u8());

        if (input.name == name)
        {
            return input;
        }
    }

    return std::nullopt;
}

FrameItemCursor FrameReader::items() const
{
    FrameItemCursor cursor;

    cursor.file_ = file_;
    cursor.kinds_ = kinds_.data();
    cursor.offset_ = hasKinds_ ? firstItemBlock_ : 0;
    cursor.end_ = open_ && hasKinds_ ? endOffset_ : 0;

    return cursor;
}

std::string_view frameWriteErrorText(FrameWriteError error)
{
    switch (error)
    {
    case FrameWriteError::None:
        return "no error";
    case FrameWriteError::SinkFailed:
        return "the bytes could not be written";
    case FrameWriteError::BadSize:
        return "the frame's size or pixels are wrong";
    case FrameWriteError::BadProperty:
        return "a property is no name, twice or too long";
    case FrameWriteError::MissingProperty:
        return "a property the format requires is missing";
    case FrameWriteError::BadPropertyValue:
        return "flight or mode has a value the format does not know";
    case FrameWriteError::BadInputs:
        return "an input is no name, twice, of the wrong size, or too many";
    case FrameWriteError::MissingInput:
        return "the input step or picture is missing or not u32";
    case FrameWriteError::BadKinds:
        return "a kind or a field is no name, twice or over the limits";
    case FrameWriteError::BadItem:
        return "a primitive's kind, record or points are wrong";
    case FrameWriteError::OutOfOrder:
        return "a call out of its order";
    }

    return "unknown error";
}

bool FrameValues::layOut(std::span<const TraceFieldSpec> fields)
{
    count_ = 0;
    size_ = 0;
    bytes_.fill(0);

    if (fields.size() > kFrameMaxKindFields)
    {
        return false;
    }

    size_t size = 0;

    for (size_t i = 0; i < fields.size(); ++i)
    {
        const TraceFieldSpec& field = fields[i];
        const uint8_t type = static_cast<uint8_t>(field.type);
        const size_t fieldSize = field.size != 0 ? field.size : traceTypeSize(type);

        if (!isFieldDefinition(field.name, type, fieldSize))
        {
            return false;
        }

        for (size_t j = 0; j < i; ++j)
        {
            if (fields[j].name == field.name)
            {
                return false;
            }
        }

        types_[i] = type;
        sizes_[i] = static_cast<uint8_t>(fieldSize);
        offsets_[i] = static_cast<uint16_t>(size);
        size += fieldSize;

        if (size > kFrameMaxRecord)
        {
            return false;
        }
    }

    count_ = static_cast<uint16_t>(fields.size());
    size_ = static_cast<uint16_t>(size);

    return true;
}

bool FrameValues::put(size_t field, uint64_t bits, bool integer, uint8_t type)
{
    if (field >= count_)
    {
        return false;
    }

    const uint8_t fieldType = types_[field];
    const bool fieldInteger =
        fieldType >= static_cast<uint8_t>(TraceType::I8) && fieldType <= static_cast<uint8_t>(TraceType::U64);

    if (integer ? !fieldInteger : fieldType != type)
    {
        return false;
    }

    for (size_t i = 0; i < sizes_[field]; ++i)
    {
        bytes_[offsets_[field] + i] = static_cast<uint8_t>(bits >> (8 * i));
    }

    return true;
}

bool FrameValues::setInt(size_t field, int64_t value)
{
    return put(field, static_cast<uint64_t>(value), true, 0);
}

bool FrameValues::setFloat(size_t field, float value)
{
    return put(field, std::bit_cast<uint32_t>(value), false, static_cast<uint8_t>(TraceType::F32));
}

bool FrameValues::setDouble(size_t field, double value)
{
    return put(field, std::bit_cast<uint64_t>(value), false, static_cast<uint8_t>(TraceType::F64));
}

bool FrameValues::setBytes(size_t field, std::span<const uint8_t> bytes)
{
    if (field >= count_ || bytes.size() != sizes_[field])
    {
        return false;
    }

    for (size_t i = 0; i < bytes.size(); ++i)
    {
        bytes_[offsets_[field] + i] = bytes[i];
    }

    return true;
}

void FrameInputs::clear()
{
    bytes_[0] = 0;
    bytes_[1] = 0;
    size_ = 2;
    count_ = 0;
    ok_ = true;
}

std::span<const uint8_t> FrameInputs::bytes() const
{
    return std::span<const uint8_t>(bytes_.data(), size_);
}

bool FrameInputs::put(std::string_view name, uint8_t type, uint8_t size, uint64_t bits, std::span<const uint8_t> raw)
{
    if (!ok_)
    {
        return false;
    }

    bool twice = false;
    Parts earlier(std::span<const uint8_t>(bytes_.data() + 2, size_ - 2));

    while (earlier.ok() && !earlier.atEnd())
    {
        const std::string_view before = earlier.string();

        earlier.u8();
        earlier.bytes(earlier.u8());
        twice = twice || before == name;
    }

    if (twice || !isFieldDefinition(name, type, size) || count_ >= kFrameMaxInputs ||
        kMaxBytes - size_ < 4 + name.size() + size)
    {
        ok_ = false;
        return false;
    }

    bytes_[size_++] = static_cast<uint8_t>(name.size());
    bytes_[size_++] = 0;

    for (const char c : name)
    {
        bytes_[size_++] = static_cast<uint8_t>(c);
    }

    bytes_[size_++] = type;
    bytes_[size_++] = size;

    for (size_t i = 0; i < size; ++i)
    {
        bytes_[size_++] = raw.empty() ? static_cast<uint8_t>(bits >> (8 * i)) : raw[i];
    }

    ++count_;
    bytes_[0] = static_cast<uint8_t>(count_);
    bytes_[1] = static_cast<uint8_t>(count_ >> 8);

    return true;
}

bool FrameInputs::add(std::string_view name, TraceType type, int64_t value)
{
    const uint8_t code = static_cast<uint8_t>(type);

    if (code < static_cast<uint8_t>(TraceType::I8) || code > static_cast<uint8_t>(TraceType::U64))
    {
        ok_ = false;
        return false;
    }

    return put(name, code, static_cast<uint8_t>(traceTypeSize(code)), static_cast<uint64_t>(value), {});
}

bool FrameInputs::addFloat(std::string_view name, float value)
{
    return put(name, static_cast<uint8_t>(TraceType::F32), 4, std::bit_cast<uint32_t>(value), {});
}

bool FrameInputs::addDouble(std::string_view name, double value)
{
    return put(name, static_cast<uint8_t>(TraceType::F64), 8, std::bit_cast<uint64_t>(value), {});
}

bool FrameInputs::addBytes(std::string_view name, uint8_t type, std::span<const uint8_t> bytes)
{
    if (bytes.empty() || bytes.size() > 255)
    {
        ok_ = false;
        return false;
    }

    return put(name, type, static_cast<uint8_t>(bytes.size()), 0, bytes);
}

FrameWriteError FrameWriter::fail(FrameWriteError error)
{
    if (error_ == FrameWriteError::None)
    {
        error_ = error;
    }

    return error_;
}

bool FrameWriter::put(std::span<const uint8_t> bytes)
{
    return sink_.write(bytes);
}

bool FrameWriter::put8(uint8_t value)
{
    return put(std::span<const uint8_t>(&value, 1));
}

bool FrameWriter::put16(uint16_t value)
{
    const std::array<uint8_t, 2> bytes = {static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8)};

    return put(bytes);
}

bool FrameWriter::put32(uint32_t value)
{
    const std::array<uint8_t, 4> bytes = {static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8),
                                          static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 24)};

    return put(bytes);
}

bool FrameWriter::putString(std::string_view text)
{
    return put16(static_cast<uint16_t>(text.size())) &&
           put(std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), text.size()));
}

bool FrameWriter::putBlockHead(std::string_view tag, uint32_t size)
{
    return put(std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(tag.data()), 4)) && put32(size);
}

FrameWriteError FrameWriter::begin(const FrameHeadSpec& head)
{
    if (error_ != FrameWriteError::None)
    {
        return error_;
    }

    if (state_ != State::Idle)
    {
        return fail(FrameWriteError::OutOfOrder);
    }

    // The head's checks first: nothing is written for a head the reader would refuse.
    if (head.width == 0 || head.height == 0 || head.width > kFrameMaxSide || head.height > kFrameMaxSide ||
        head.pixels.size() != static_cast<size_t>(head.width) * head.height || head.palette == nullptr)
    {
        return fail(FrameWriteError::BadSize);
    }

    if (head.properties.size() > UINT16_MAX)
    {
        return fail(FrameWriteError::BadProperty);
    }

    uint64_t headSize = 2;
    uint32_t required = 0;

    for (size_t i = 0; i < head.properties.size(); ++i)
    {
        const TraceProperty& property = head.properties[i];

        if (!isTraceName(property.key) || property.value.size() > UINT16_MAX)
        {
            return fail(FrameWriteError::BadProperty);
        }

        for (size_t j = 0; j < i; ++j)
        {
            if (head.properties[j].key == property.key)
            {
                return fail(FrameWriteError::BadProperty);
            }
        }

        if (!isPropertyValue(property.key, property.value))
        {
            return fail(FrameWriteError::BadPropertyValue);
        }

        required |= requiredBit(property.key);
        headSize += 4 + property.key.size() + property.value.size();
    }

    if (headSize > UINT32_MAX)
    {
        return fail(FrameWriteError::BadProperty);
    }

    if (required != kAllRequired)
    {
        return fail(FrameWriteError::MissingProperty);
    }

    if (head.inputs == nullptr || !head.inputs->ok())
    {
        return fail(FrameWriteError::BadInputs);
    }

    uint16_t inputCount = 0;
    const std::span<const uint8_t> inputs = head.inputs->bytes();
    const FrameError inputError = checkInputs(inputs, inputCount);

    if (inputError != FrameError::None)
    {
        return fail(inputError == FrameError::MissingInput ? FrameWriteError::MissingInput
                                                           : FrameWriteError::BadInputs);
    }

    if (!writeBmp8(sink_, head.width, head.height, head.pixels, *head.palette))
    {
        return fail(FrameWriteError::SinkFailed);
    }

    FrameFileHeadRecord fileHead{};

    fileHead.magic = kFrameMagic;
    fileHead.version = kFrameVersion;

    const auto fileHeadBytes = std::bit_cast<std::array<uint8_t, sizeof(FrameFileHeadRecord)>>(fileHead);
    bool ok = put(fileHeadBytes) && putBlockHead(kTagHead, static_cast<uint32_t>(headSize)) &&
              put16(static_cast<uint16_t>(head.properties.size()));

    for (const TraceProperty& property : head.properties)
    {
        ok = ok && putString(property.key) && putString(property.value);
    }

    ok = ok && putBlockHead(kTagInputs, static_cast<uint32_t>(inputs.size())) && put(inputs);

    if (!ok)
    {
        return fail(FrameWriteError::SinkFailed);
    }

    width_ = head.width;
    height_ = head.height;
    state_ = State::Begun;

    return FrameWriteError::None;
}

FrameWriteError FrameWriter::writeWorld(std::span<const uint8_t> pixels)
{
    if (error_ != FrameWriteError::None)
    {
        return error_;
    }

    if (state_ != State::Begun)
    {
        return fail(FrameWriteError::OutOfOrder);
    }

    if (pixels.size() != static_cast<size_t>(width_) * height_)
    {
        return fail(FrameWriteError::BadSize);
    }

    if (!putBlockHead(kTagWorld, static_cast<uint32_t>(pixels.size())) || !put(pixels))
    {
        return fail(FrameWriteError::SinkFailed);
    }

    state_ = State::World;

    return FrameWriteError::None;
}

FrameWriteError FrameWriter::writeKinds(std::span<const FrameKindSpec> kinds)
{
    if (error_ != FrameWriteError::None)
    {
        return error_;
    }

    if (state_ != State::Begun && state_ != State::World)
    {
        return fail(FrameWriteError::OutOfOrder);
    }

    if (kinds.size() > kFrameMaxKinds)
    {
        return fail(FrameWriteError::BadKinds);
    }

    uint64_t size = 2;
    FrameValues layout;

    for (size_t i = 0; i < kinds.size(); ++i)
    {
        const FrameKindSpec& kind = kinds[i];

        if (!isTraceName(kind.name))
        {
            return fail(FrameWriteError::BadKinds);
        }

        for (size_t j = 0; j < i; ++j)
        {
            if (kinds[j].name == kind.name)
            {
                return fail(FrameWriteError::BadKinds);
            }
        }

        size += 2 + kind.name.size() + 4;

        for (const bool points : {false, true})
        {
            const std::span<const TraceFieldSpec> fields = points ? kind.pointFields : kind.fields;

            if (!layout.layOut(fields))
            {
                return fail(FrameWriteError::BadKinds);
            }

            (points ? pointSizes_ : recordSizes_)[i] = static_cast<uint16_t>(layout.bytes().size());

            for (const TraceFieldSpec& field : fields)
            {
                size += 4 + field.name.size();
            }
        }
    }

    if (size > UINT32_MAX)
    {
        return fail(FrameWriteError::BadKinds);
    }

    bool ok = putBlockHead(kTagKinds, static_cast<uint32_t>(size)) && put16(static_cast<uint16_t>(kinds.size()));

    for (const FrameKindSpec& kind : kinds)
    {
        ok = ok && putString(kind.name);

        for (const std::span<const TraceFieldSpec> fields : {kind.fields, kind.pointFields})
        {
            ok = ok && put16(static_cast<uint16_t>(fields.size()));

            for (const TraceFieldSpec& field : fields)
            {
                const uint8_t type = static_cast<uint8_t>(field.type);
                const size_t fieldSize = field.size != 0 ? field.size : traceTypeSize(type);

                ok = ok && putString(field.name) && put8(type) && put8(static_cast<uint8_t>(fieldSize));
            }
        }
    }

    if (!ok)
    {
        return fail(FrameWriteError::SinkFailed);
    }

    kindCount_ = static_cast<uint16_t>(kinds.size());
    state_ = State::Items;

    return FrameWriteError::None;
}

FrameWriteError FrameWriter::writeItem(uint16_t kind, std::span<const uint8_t> record, std::span<const uint8_t> points)
{
    if (error_ != FrameWriteError::None)
    {
        return error_;
    }

    if (state_ != State::Items)
    {
        return fail(FrameWriteError::OutOfOrder);
    }

    if (kind >= kindCount_ || record.size() != recordSizes_[kind])
    {
        return fail(FrameWriteError::BadItem);
    }

    const size_t pointSize = pointSizes_[kind];
    const size_t pointCount = pointSize == 0 ? 0 : points.size() / pointSize;

    if ((pointSize == 0 && !points.empty()) || (pointSize != 0 && points.size() % pointSize != 0) ||
        pointCount > UINT16_MAX || itemCount_ == UINT32_MAX)
    {
        return fail(FrameWriteError::BadItem);
    }

    const uint32_t size = static_cast<uint32_t>(4 + record.size() + points.size());

    if (!putBlockHead(kTagItem, size) || !put16(kind) || !put(record) || !put16(static_cast<uint16_t>(pointCount)) ||
        !put(points))
    {
        return fail(FrameWriteError::SinkFailed);
    }

    ++itemCount_;

    return FrameWriteError::None;
}

FrameWriteError FrameWriter::finish()
{
    if (error_ != FrameWriteError::None)
    {
        return error_;
    }

    if (state_ == State::Idle || state_ == State::Finished)
    {
        return fail(FrameWriteError::OutOfOrder);
    }

    if (!putBlockHead(kTagEnd, 4) || !put32(itemCount_))
    {
        return fail(FrameWriteError::SinkFailed);
    }

    state_ = State::Finished;

    return FrameWriteError::None;
}

} // namespace reborn::data
