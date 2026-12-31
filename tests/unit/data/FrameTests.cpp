// data's recorded frames: written and read back, the BMP any viewer shows, the writer's refusals, damaged and newer
// frames, the manifest; every platform. The comparison: FrameCompareTests.cpp.
#include "data/Frame.h"
#include "data/FrameManifest.h"

#include "unit/Test.h"
#include "unit/data/FrameSample.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

using namespace reborn::data;
using reborn::test::SampleFrame;
using reborn::test::writeSampleFrame;

namespace
{

// A frame written into a buffer of its own.
struct Written
{
    std::array<uint8_t, 4096> bytes{};
    TraceBufferSink sink{bytes};
    FrameWriteError error = FrameWriteError::None;

    explicit Written(const SampleFrame& frame)
    {
        error = writeSampleFrame(sink, frame);
    }

    std::span<const uint8_t> span() const
    {
        return sink.written();
    }

    size_t size() const
    {
        return sink.written().size();
    }

    // Where the block of `tag` starts (its head), searched from the frame part's first block; 0 when none.
    size_t block(std::string_view tag) const
    {
        const std::span<const uint8_t> file = span();
        size_t offset = (static_cast<size_t>(file[2]) | (static_cast<size_t>(file[3]) << 8) |
                         (static_cast<size_t>(file[4]) << 16)) +
                        sizeof(FrameFileHeadRecord);

        while (offset + 8 <= file.size())
        {
            if (file[offset] == tag[0] && file[offset + 1] == tag[1] && file[offset + 2] == tag[2] &&
                file[offset + 3] == tag[3])
            {
                return offset;
            }

            offset += 8 + blockSize(offset);
        }

        return 0;
    }

    uint32_t blockSize(size_t offset) const
    {
        return static_cast<uint32_t>(bytes[offset + 4]) | (static_cast<uint32_t>(bytes[offset + 5]) << 8) |
               (static_cast<uint32_t>(bytes[offset + 6]) << 16) | (static_cast<uint32_t>(bytes[offset + 7]) << 24);
    }

    void put32(size_t offset, uint32_t value)
    {
        for (size_t i = 0; i < 4; ++i)
        {
            bytes[offset + i] = static_cast<uint8_t>(value >> (8 * i));
        }
    }

    void tag(size_t offset, std::string_view name)
    {
        for (size_t i = 0; i < 4; ++i)
        {
            bytes[offset + i] = static_cast<uint8_t>(name[i]);
        }
    }
};

FrameError openBytes(std::span<const uint8_t> bytes)
{
    FrameReader reader;

    return reader.open(bytes);
}

// A sink that takes `room` bytes and then fails.
class ShortSink final : public TraceSink
{
public:
    explicit ShortSink(size_t room) : room_(room) {}
    bool write(std::span<const uint8_t> bytes) override
    {
        if (bytes.size() > room_)
        {
            return false;
        }

        room_ -= bytes.size();

        return true;
    }

private:
    size_t room_;
};

// Walks everything of an opened frame: the pixels, the colours, the inputs, the kinds and the items.
uint64_t walkFrame(const FrameReader& reader)
{
    uint64_t sum = 0;

    for (uint32_t y = 0; y < reader.height(); ++y)
    {
        for (uint32_t x = 0; x < reader.width(); ++x)
        {
            sum += reader.frame().at(x, y) + (reader.hasWorld() ? reader.world().at(x, y) : 0);
        }
    }

    for (uint32_t i = 0; i < 256; ++i)
    {
        sum += reader.colour(static_cast<uint8_t>(i)).g;
    }

    for (uint16_t i = 0; i < reader.inputCount(); ++i)
    {
        sum += reader.input(i).value.bits();
    }

    for (uint16_t i = 0; i < reader.propertyCount(); ++i)
    {
        sum += reader.property(i).value.size();
    }

    FrameItemCursor cursor = reader.items();
    FrameItem item;

    while (cursor.next(item))
    {
        const FrameKind& kind = reader.kind(item.kind);

        for (size_t f = 0; f < kind.fieldCount; ++f)
        {
            sum += traceValue(kind.field(f), item.record).bits();
        }

        for (uint16_t p = 0; p < item.pointCount; ++p)
        {
            for (size_t f = 0; f < kind.pointFieldCount; ++f)
            {
                sum += traceValue(kind.pointField(f), item.point(p)).bits();
            }
        }
    }

    return sum;
}

} // namespace

TEST_CASE("frame: written and read back")
{
    const SampleFrame sample{};
    const Written written(sample);

    REQUIRE(written.error == FrameWriteError::None);

    FrameReader reader;

    REQUIRE(reader.open(written.span()) == FrameError::None);
    CHECK(reader.isOpen());
    CHECK(reader.version() == kFrameVersion);
    CHECK(reader.width() == 16);
    CHECK(reader.height() == 12);

    bool pixels = true;

    for (uint32_t y = 0; y < reader.height(); ++y)
    {
        for (uint32_t x = 0; x < reader.width(); ++x)
        {
            pixels = pixels && reader.frame().at(x, y) == reborn::test::sampleFramePixel(sample, x, y) &&
                     reader.world().at(x, y) == reborn::test::sampleWorldPixel(sample, x, y);
        }
    }

    CHECK(pixels);
    CHECK(reader.colour(0) == reborn::test::sampleColour(0));
    CHECK(reader.colour(77) == reborn::test::sampleColour(77));
    CHECK(reader.colour(255) == reborn::test::sampleColour(255));

    CHECK(reader.propertyCount() == 5);
    CHECK(reader.property("flight.file") == std::optional<std::string_view>("AIR1.TRK"));
    CHECK(reader.property(1).key == "flight");
    CHECK_FALSE(reader.property("seed"));

    CHECK(reader.inputCount() == 14);

    const std::optional<FrameInput> step = reader.input("step");

    REQUIRE(step.has_value());
    CHECK(step->value.type == static_cast<uint8_t>(TraceType::U32));
    CHECK(step->value.asInt() == 80);
    CHECK(reader.input("camera.position.x")->value.asInt() == -123456);
    CHECK(reader.input("view.bottom")->value.asInt() == 8);
    CHECK(reader.input("note.scale")->value.asDouble() == 1.25);
    CHECK(reader.input(2).name == "picture");
    CHECK_FALSE(reader.input("view.name"));

    REQUIRE(reader.hasItems());
    REQUIRE(reader.kindCount() == 3);

    const FrameKind& polygon = reader.kind(0);

    CHECK(polygon.name == "polygon");
    CHECK(polygon.fieldCount == 7);
    CHECK(polygon.recordSize == 14);
    CHECK(polygon.pointFieldCount == 2);
    CHECK(polygon.pointSize == 4);
    CHECK(polygon.field(2).name == "pattern");
    CHECK(polygon.field(2).offset == 2);
    CHECK(polygon.findField("clip.bottom") == std::optional<size_t>(6));
    CHECK(polygon.findPointField("y") == std::optional<size_t>(1));
    CHECK_FALSE(polygon.findField("shade"));
    CHECK(reader.kind(2).pointFieldCount == 0);

    CHECK(reader.itemCount() == 6);

    FrameItemCursor cursor = reader.items();
    FrameItem item;
    uint32_t items = 0;

    while (cursor.next(item))
    {
        CHECK(item.index == items);
        CHECK(item.kind == reborn::test::sampleItemKind(items));
        CHECK(item.pointCount == reborn::test::sampleItemPoints(items));

        const FrameKind& kind = reader.kind(item.kind);

        CHECK(traceValue(kind.field(0), item.record).asInt() == 20 + items);

        if (item.pointCount > 1)
        {
            CHECK(traceValue(kind.pointField(0), item.point(1)).asInt() == items * 3 + 1);
            CHECK(traceValue(kind.pointField(1), item.point(1)).asInt() == 5 - static_cast<int64_t>(items));
        }

        ++items;
    }

    CHECK(items == 6);
}

TEST_CASE("frame: its first part is an 8-bit BMP any viewer shows")
{
    const SampleFrame sample{};
    const Written written(sample);

    REQUIRE(written.error == FrameWriteError::None);

    Bmp8 bmp;

    REQUIRE(readBmp8(written.span(), bmp) == BmpError::None);
    CHECK(bmp.pixels.width == 16);
    CHECK(bmp.pixels.height == 12);
    CHECK(bmp.pixels.bottomUp);
    CHECK(bmp.colourCount == 256);
    CHECK(bmp.pixelOffset == kFramePixelOffset);
    CHECK(bmp.fileSize == kFramePixelOffset + 16 * 12);
    CHECK(bmp.pixels.at(3, 2) == reborn::test::sampleFramePixel(sample, 3, 2));
    CHECK(bmp.colour(9) == reborn::test::sampleColour(9));

    // The BMP alone (the file cut where its part ends) is a plain BMP, not a frame.
    CHECK(openBytes(written.span().first(bmp.fileSize)) == FrameError::NotFrame);

    // A width that is no multiple of 4: the rows padded.
    SampleFrame odd{};

    odd.width = 13;
    odd.height = 5;
    odd.overlayRows = 1;

    const Written oddWritten(odd);

    REQUIRE(oddWritten.error == FrameWriteError::None);

    FrameReader reader;

    REQUIRE(reader.open(oddWritten.span()) == FrameError::None);
    CHECK(reader.frame().stride == 16);
    CHECK(reader.frame().at(12, 0) == reborn::test::sampleFramePixel(odd, 12, 0));
    CHECK(reader.frame().at(12, 4) == reborn::test::sampleFramePixel(odd, 12, 4));
    CHECK(reader.world().at(12, 4) == reborn::test::sampleWorldPixel(odd, 12, 4));
}

TEST_CASE("frame: a BMP read as a mask")
{
    // A top-down BMP with 2 colours and a gap before its rows, as an editor may write it.
    std::array<uint8_t, 14 + 40 + 8 + 4 + 8> bytes{};

    bytes[0] = 'B';
    bytes[1] = 'M';
    bytes[10] = 14 + 40 + 8 + 4; // the rows' start
    bytes[14] = 40;
    bytes[18] = 3;    // width
    bytes[22] = 0xFE; // height -2: top down
    bytes[23] = 0xFF;
    bytes[24] = 0xFF;
    bytes[25] = 0xFF;
    bytes[26] = 1;
    bytes[28] = 8;
    bytes[46] = 2; // colours
    bytes[62 + 4] = 1;
    bytes[62 + 4 + 4 + 2] = 1;

    Bmp8 bmp;

    REQUIRE(readBmp8(bytes, bmp) == BmpError::None);
    CHECK_FALSE(bmp.pixels.bottomUp);
    CHECK(bmp.pixels.at(0, 0) == 1);
    CHECK(bmp.pixels.at(1, 0) == 0);
    CHECK(bmp.pixels.at(2, 1) == 1);
    CHECK(bmp.colour(5) == Rgb{});

    std::array<uint8_t, bytes.size()> wrong = bytes;

    wrong[28] = 24;
    CHECK(readBmp8(wrong, bmp) == BmpError::Form);
    wrong = bytes;
    wrong[10] = 20; // the rows inside the colours
    CHECK(readBmp8(wrong, bmp) == BmpError::Form);
    CHECK(readBmp8(std::span<const uint8_t>(bytes).first(bytes.size() - 1), bmp) == BmpError::CutShort);
    CHECK(readBmp8(std::span<const uint8_t>(bytes).first(40), bmp) == BmpError::NotBmp);
    wrong = bytes;
    wrong[0] = 'X';
    CHECK(readBmp8(wrong, bmp) == BmpError::NotBmp);

    // A frame's reader refuses it: not the BMP the format writes.
    CHECK(openBytes(bytes) == FrameError::BmpForm);
}

TEST_CASE("frame: without the world and the primitives, and a frame of 640 x 480's size check")
{
    SampleFrame sample{};

    sample.world = false;
    sample.items = false;

    const Written written(sample);

    REQUIRE(written.error == FrameWriteError::None);

    FrameReader reader;

    REQUIRE(reader.open(written.span()) == FrameError::None);
    CHECK_FALSE(reader.hasWorld());
    CHECK_FALSE(reader.hasItems());
    CHECK(reader.itemCount() == 0);

    FrameItemCursor cursor = reader.items();
    FrameItem item;

    CHECK_FALSE(cursor.next(item));

    // The primitives' kinds without items: the list is there, empty.
    SampleFrame empty{};

    empty.itemCount = 0;

    const Written emptyWritten(empty);

    REQUIRE(emptyWritten.error == FrameWriteError::None);
    REQUIRE(reader.open(emptyWritten.span()) == FrameError::None);
    CHECK(reader.hasItems());
    CHECK(reader.itemCount() == 0);
}

TEST_CASE("frame: the writer's refusals")
{
    const FramePalette palette{};
    const std::array<uint8_t, 4> pixels{};
    FrameInputs inputs;

    inputs.add("step", TraceType::U32, 1);
    inputs.add("picture", TraceType::U32, 2);

    const std::array<TraceProperty, 4> properties = {
        {{"writer", "w"}, {"flight", "track"}, {"flight.file", "A.TRK"}, {"mode", "FM10"}}};
    FrameHeadSpec head;

    head.width = 2;
    head.height = 2;
    head.pixels = pixels;
    head.palette = &palette;
    head.properties = properties;
    head.inputs = &inputs;

    std::array<uint8_t, 4096> buffer{};

    const auto begin = [&](const FrameHeadSpec& spec)
    {
        TraceBufferSink sink(buffer);
        FrameWriter writer(sink);
        const FrameWriteError error = writer.begin(spec);

        // Nothing is written for a head the reader would refuse.
        CHECK((error == FrameWriteError::None) == !sink.written().empty());

        return error;
    };

    CHECK(begin(head) == FrameWriteError::None);

    FrameHeadSpec wrong = head;

    wrong.width = 0;
    CHECK(begin(wrong) == FrameWriteError::BadSize);
    wrong = head;
    wrong.width = kFrameMaxSide + 1;
    CHECK(begin(wrong) == FrameWriteError::BadSize);
    wrong = head;
    wrong.pixels = std::span<const uint8_t>(pixels).first(3);
    CHECK(begin(wrong) == FrameWriteError::BadSize);
    wrong = head;
    wrong.palette = nullptr;
    CHECK(begin(wrong) == FrameWriteError::BadSize);

    wrong = head;
    wrong.properties = std::span<const TraceProperty>(properties).first(3);
    CHECK(begin(wrong) == FrameWriteError::MissingProperty);

    std::array<TraceProperty, 5> more = {
        {{"writer", "w"}, {"flight", "track"}, {"flight.file", "A.TRK"}, {"mode", "FM10"}, {"mode", "FM10"}}};

    wrong.properties = more;
    CHECK(begin(wrong) == FrameWriteError::BadProperty);
    more[4] = {"bad key", "x"};
    CHECK(begin(wrong) == FrameWriteError::BadProperty);
    more[4] = {"flight", "demo"};
    more[1] = {"seed", "1"};
    CHECK(begin(wrong) == FrameWriteError::BadPropertyValue);
    more = {{{"writer", "w"}, {"flight", "track"}, {"flight.file", "A.TRK"}, {"mode", "FM13"}, {"seed", "1"}}};
    CHECK(begin(wrong) == FrameWriteError::BadPropertyValue);

    FrameInputs noPicture;

    noPicture.add("step", TraceType::U32, 1);
    wrong = head;
    wrong.inputs = &noPicture;
    CHECK(begin(wrong) == FrameWriteError::MissingInput);

    FrameInputs stepI32;

    stepI32.add("step", TraceType::I32, 1);
    stepI32.add("picture", TraceType::U32, 2);
    wrong.inputs = &stepI32;
    CHECK(begin(wrong) == FrameWriteError::MissingInput);

    FrameInputs twice;

    twice.add("step", TraceType::U32, 1);
    CHECK_FALSE(twice.add("step", TraceType::U32, 1));
    CHECK_FALSE(twice.ok());
    CHECK_FALSE(twice.add("picture", TraceType::U32, 2)); // the first failure stays
    wrong.inputs = &twice;
    CHECK(begin(wrong) == FrameWriteError::BadInputs);
    wrong.inputs = nullptr;
    CHECK(begin(wrong) == FrameWriteError::BadInputs);
    twice.clear();
    CHECK(twice.ok());
    CHECK(twice.count() == 0);

    FrameInputs bad;

    CHECK_FALSE(bad.add("no name", TraceType::U32, 1));
    bad.clear();
    CHECK_FALSE(bad.add("float", TraceType::F32, 1)); // an integer of a floating type
    bad.clear();
    CHECK_FALSE(bad.addBytes("empty", 200, {}));
    bad.clear();

    const std::array<uint8_t, 3> three{};

    CHECK_FALSE(bad.addBytes("i32", static_cast<uint8_t>(TraceType::I32), three)); // a known type of another size

    FrameInputs many;

    for (uint32_t i = 0; i < kFrameMaxInputs; ++i)
    {
        const std::array<char, 4> name = {'i', static_cast<char>('a' + i / 26 % 26), static_cast<char>('a' + i % 26),
                                          static_cast<char>('a' + i / 676)};

        CHECK(many.add(std::string_view(name.data(), name.size()), TraceType::U8, 1));
    }

    CHECK_FALSE(many.add("one.more", TraceType::U8, 1));

    // The order of the calls and the kinds, the items.
    constexpr std::array<TraceFieldSpec, 1> kColour = {{{"colour", TraceType::U8, 0}}};
    constexpr std::array<TraceFieldSpec, 2> kPoint = {{{"x", TraceType::I16, 0}, {"y", TraceType::I16, 0}}};
    const std::array<FrameKindSpec, 2> kinds = {{{"line", kColour, kPoint}, {"dot", kColour, {}}}};
    const std::array<uint8_t, 1> record{};
    const std::array<uint8_t, 8> twoPoints{};

    {
        TraceBufferSink sink(buffer);
        FrameWriter writer(sink);

        CHECK(writer.writeKinds(kinds) == FrameWriteError::OutOfOrder);
        CHECK(writer.begin(head) == FrameWriteError::OutOfOrder); // the first error stays
    }

    {
        TraceBufferSink sink(buffer);
        FrameWriter writer(sink);

        CHECK(writer.finish() == FrameWriteError::OutOfOrder);
    }

    {
        TraceBufferSink sink(buffer);
        FrameWriter writer(sink);

        REQUIRE(writer.begin(head) == FrameWriteError::None);
        CHECK(writer.writeItem(0, record, twoPoints) == FrameWriteError::OutOfOrder);
    }

    {
        TraceBufferSink sink(buffer);
        FrameWriter writer(sink);

        REQUIRE(writer.begin(head) == FrameWriteError::None);
        CHECK(writer.writeWorld(std::span<const uint8_t>(pixels).first(3)) == FrameWriteError::BadSize);
    }

    {
        TraceBufferSink sink(buffer);
        FrameWriter writer(sink);

        REQUIRE(writer.begin(head) == FrameWriteError::None);
        REQUIRE(writer.writeKinds(kinds) == FrameWriteError::None);
        CHECK(writer.writeWorld(pixels) == FrameWriteError::OutOfOrder);
    }

    const auto item = [&](uint16_t kind, std::span<const uint8_t> itemRecord, std::span<const uint8_t> points)
    {
        TraceBufferSink sink(buffer);
        FrameWriter writer(sink);

        // CHECK, not REQUIRE: the minimal framework's REQUIRE returns, which a lambda returning a value cannot.
        CHECK(writer.begin(head) == FrameWriteError::None);
        CHECK(writer.writeKinds(kinds) == FrameWriteError::None);

        const FrameWriteError error = writer.writeItem(kind, itemRecord, points);

        if (error == FrameWriteError::None)
        {
            CHECK(writer.finish() == FrameWriteError::None);
            CHECK(writer.finish() == FrameWriteError::OutOfOrder);
            CHECK(writer.itemCount() == 1);
            CHECK(openBytes(sink.written()) == FrameError::None);
        }

        return error;
    };

    CHECK(item(0, record, twoPoints) == FrameWriteError::None);
    CHECK(item(1, record, {}) == FrameWriteError::None);
    CHECK(item(2, record, {}) == FrameWriteError::BadItem);
    CHECK(item(0, {}, twoPoints) == FrameWriteError::BadItem);
    CHECK(item(0, record, std::span<const uint8_t>(twoPoints).first(6)) == FrameWriteError::BadItem);
    CHECK(item(1, record, std::span<const uint8_t>(twoPoints).first(4)) == FrameWriteError::BadItem);

    const auto writeKinds = [&](std::span<const FrameKindSpec> list)
    {
        TraceBufferSink sink(buffer);
        FrameWriter writer(sink);

        CHECK(writer.begin(head) == FrameWriteError::None);

        return writer.writeKinds(list);
    };

    const std::array<FrameKindSpec, 2> sameName = {{{"line", kColour, kPoint}, {"line", kColour, {}}}};

    CHECK(writeKinds(sameName) == FrameWriteError::BadKinds);

    const std::array<FrameKindSpec, 1> noName = {{{"a line", kColour, kPoint}}};

    CHECK(writeKinds(noName) == FrameWriteError::BadKinds);

    constexpr std::array<TraceFieldSpec, 2> fieldTwice = {{{"x", TraceType::I16, 0}, {"x", TraceType::I16, 0}}};
    const std::array<FrameKindSpec, 1> twiceField = {{{"line", kColour, fieldTwice}}};

    CHECK(writeKinds(twiceField) == FrameWriteError::BadKinds);

    constexpr std::array<TraceFieldSpec, 1> wrongSize = {{{"x", TraceType::I16, 4}}};
    const std::array<FrameKindSpec, 1> wrongSizeKind = {{{"line", wrongSize, {}}}};

    CHECK(writeKinds(wrongSizeKind) == FrameWriteError::BadKinds);

    std::array<FrameKindSpec, kFrameMaxKinds + 1> tooMany{};

    CHECK(writeKinds(tooMany) == FrameWriteError::BadKinds);

    // The sink failing: at every byte of the head, the writer's error.
    size_t whole = 0;

    {
        TraceBufferSink sink(buffer);
        FrameWriter writer(sink);

        REQUIRE(writer.begin(head) == FrameWriteError::None);
        whole = sink.written().size();
    }

    for (size_t room = 0; room < whole; room += 7)
    {
        ShortSink sink(room);
        FrameWriter writer(sink);

        CHECK(writer.begin(head) == FrameWriteError::SinkFailed);
    }
}

TEST_CASE("frame: FrameValues lays out a record")
{
    constexpr std::array<TraceFieldSpec, 5> kFields = {{
        {"a", TraceType::U8, 0},
        {"b", TraceType::I16, 0},
        {"c", TraceType::F32, 0},
        {"d", TraceType::F64, 0},
        {"e", static_cast<TraceType>(200), 3},
    }};
    FrameValues values;

    REQUIRE(values.layOut(kFields));
    CHECK(values.bytes().size() == 18);
    CHECK(values.setInt(0, 0x1FF));
    CHECK(values.setInt(1, -2));
    CHECK(values.setFloat(2, 1.5f));
    CHECK(values.setDouble(3, -0.25));

    const std::array<uint8_t, 3> blob = {1, 2, 3};

    CHECK(values.setBytes(4, blob));
    CHECK_FALSE(values.setInt(2, 1));      // a floating field
    CHECK_FALSE(values.setFloat(1, 1.0f)); // an integer field
    CHECK_FALSE(values.setInt(5, 1));      // no such field
    CHECK_FALSE(values.setBytes(4, std::span<const uint8_t>(blob).first(2)));
    CHECK(values.bytes()[0] == 0xFF);
    CHECK(values.bytes()[1] == 0xFE);
    CHECK(values.bytes()[2] == 0xFF);
    CHECK(values.bytes()[17] == 3);

    std::array<TraceFieldSpec, kFrameMaxKindFields + 1> tooMany{};

    CHECK_FALSE(values.layOut(tooMany));
    CHECK(values.bytes().empty());

    constexpr std::array<TraceFieldSpec, 2> tooLarge = {
        {{"a", static_cast<TraceType>(200), 255}, {"b", static_cast<TraceType>(200), 2}}};

    CHECK_FALSE(values.layOut(tooLarge));
}

TEST_CASE("frame: a wrong version, damaged frames")
{
    const SampleFrame sample{};
    Written written(sample);

    REQUIRE(written.error == FrameWriteError::None);

    const size_t part = kFramePixelOffset + 16 * 12;

    {
        Written other(sample);

        other.bytes[part + 8] = 2;

        FrameReader reader;

        CHECK(reader.open(other.span()) == FrameError::UnknownVersion);
        CHECK(reader.version() == 2);
        CHECK(reader.errorOffset() == part + 8);
        CHECK_FALSE(reader.isOpen());
    }

    const auto damaged = [&](auto change)
    {
        Written other(sample);

        change(other);

        FrameReader reader;

        return reader.open(other.span());
    };

    CHECK(damaged([&](Written& w) { w.bytes[part] = 'X'; }) == FrameError::NotFrame);
    CHECK(damaged([&](Written& w) { w.bytes[28] = 4; }) == FrameError::BmpForm);    // 4 bits a pixel
    CHECK(damaged([&](Written& w) { w.bytes[46] = 16; }) == FrameError::BmpForm);   // 16 colours
    CHECK(damaged([&](Written& w) { w.bytes[25] = 0xFF; }) == FrameError::BmpForm); // top down
    CHECK(damaged([&](Written& w) { w.bytes[2] += 1; }) == FrameError::BmpForm);    // the BMP's size
    CHECK(damaged([&](Written& w) { w.tag(w.block("HEAD"), "HEAX"); }) == FrameError::NoHeadBlock);
    CHECK(damaged([&](Written& w) { w.tag(w.block("INPT"), "HEAD"); }) == FrameError::MisplacedBlock);
    CHECK(damaged([&](Written& w) { w.tag(w.block("INPT"), "XXXX"); }) == FrameError::MisplacedBlock);
    CHECK(damaged([&](Written& w) { w.tag(w.block("WRLD"), "INPT"); }) == FrameError::MisplacedBlock);
    CHECK(damaged([&](Written& w) { w.tag(w.block("KIND"), "XXXX"); }) == FrameError::MisplacedBlock);
    CHECK(damaged([&](Written& w) { w.tag(w.block("ITEM"), "WRLD"); }) == FrameError::MisplacedBlock);
    CHECK(damaged([&](Written& w) { w.tag(w.block("WRLD"), "KIND"); }) == FrameError::BadKinds);
    CHECK(damaged([&](Written& w) { w.bytes[w.block("HEAD") + 8] = 9; }) == FrameError::BadProperty);
    CHECK(damaged([&](Written& w) { w.bytes[w.block("HEAD") + 8] = 4; }) == FrameError::BadProperty);
    CHECK(damaged([&](Written& w) { w.bytes[w.block("HEAD") + 8] = 3; }) == FrameError::BadProperty);
    CHECK(damaged([&](Written& w) { w.bytes[w.block("INPT") + 8] = 13; }) == FrameError::BadInputs);
    CHECK(damaged([&](Written& w) { w.bytes[w.block("INPT") + 8] = 15; }) == FrameError::BadInputs);
    CHECK(damaged([&](Written& w) { w.bytes[w.block("INPT") + 8 + 2 + 2] = 'x'; }) == FrameError::MissingInput);
    CHECK(damaged([&](Written& w) { w.bytes[w.block("ITEM") + 8] = 3; }) == FrameError::BadItem);
    CHECK(damaged([&](Written& w) { w.bytes[w.block("ITEM") + 8 + 2 + 14] = 4; }) == FrameError::BadItem);
    CHECK(damaged([&](Written& w) { w.bytes[w.block("KIND") + 8] = kFrameMaxKinds + 1; }) == FrameError::BadKinds);
    CHECK(damaged([&](Written& w) { w.put32(w.block("END ") + 8, 5); }) == FrameError::BadEnd);
    CHECK(damaged([&](Written& w) { w.put32(w.block("WRLD") + 4, 16 * 12 - 1); }) == FrameError::BadWorld);
    CHECK(damaged([&](Written& w) { w.put32(w.block("WRLD") + 4, 4000); }) == FrameError::BlockCutShort);

    // The world's size not the frame's: its block one byte shorter, the rest moved up.
    {
        Written other(sample);
        const size_t world = other.block("WRLD");

        other.put32(world + 4, 16 * 12 - 1);

        for (size_t i = world + 8 + 16 * 12 - 1; i + 1 < other.bytes.size(); ++i)
        {
            other.bytes[i] = other.bytes[i + 1];
        }

        CHECK(openBytes(other.span().first(other.size() - 1)) == FrameError::BadWorld);
    }

    // Bytes after the end; a second END.
    {
        Written other(sample);

        other.bytes[other.size()] = 0;
        CHECK(openBytes(std::span<const uint8_t>(other.bytes).first(other.size() + 1)) == FrameError::AfterEnd);
    }

    // Cut at every length: refused, never read past its bytes.
    const std::span<const uint8_t> whole = written.span();
    uint32_t opened = 0;

    for (size_t length = 0; length < whole.size(); ++length)
    {
        opened += openBytes(whole.first(length)) == FrameError::None ? 1 : 0;
    }

    CHECK(opened == 0);
    CHECK(openBytes(whole.first(part + 12)) == FrameError::NoHeadBlock);
    CHECK(openBytes(whole.first(written.block("END "))) == FrameError::NoEnd);

    // Every byte changed: refused or read whole, never past the bytes.
    for (size_t i = 0; i < whole.size(); ++i)
    {
        for (const uint8_t change : {uint8_t{0x01}, uint8_t{0x80}, uint8_t{0xFF}})
        {
            written.bytes[i] = static_cast<uint8_t>(written.bytes[i] ^ change);

            FrameReader reader;

            if (reader.open(whole) == FrameError::None)
            {
                walkFrame(reader);
            }

            written.bytes[i] = static_cast<uint8_t>(written.bytes[i] ^ change);
        }
    }
}

TEST_CASE("frame: a newer frame with an unknown block, an unknown type and more fields")
{
    SampleFrame sample{};

    sample.newer = true;

    const Written written(sample);

    REQUIRE(written.error == FrameWriteError::None);

    FrameReader reader;

    REQUIRE(reader.open(written.span()) == FrameError::None);
    CHECK(reader.propertyCount() == 6);

    const std::optional<FrameInput> blob = reader.input("extra.blob");

    REQUIRE(blob.has_value());
    CHECK(blob->value.type == 200);
    CHECK(blob->value.bytes.size() == 3);
    CHECK(blob->value.bytes[2] == 9);
    CHECK(reader.kind(0).findField("shade") == std::optional<size_t>(7));
    CHECK(reader.kind(0).findPointField("z") == std::optional<size_t>(2));
    CHECK(reader.itemCount() == 6);
    CHECK(walkFrame(reader) != 0);
}

TEST_CASE("frame: the manifest")
{
    FrameManifest manifest;

    REQUIRE(manifest.parse("# AIR1's frames\n"
                           "step 80 file AIR1-00080.bmp\n"
                           "\n"
                           "step 80 view outside   # F2\r\n"
                           "  file b.bmp step 160 view outside\n"
                           "step 4294967295") == FrameManifestError::None);
    REQUIRE(manifest.count() == 4);
    CHECK(manifest.entry(0).step == 80);
    CHECK(manifest.entry(0).file == "AIR1-00080.bmp");
    CHECK(manifest.entry(0).view.empty());
    CHECK(manifest.entry(1).view == "outside");
    CHECK(manifest.entry(1).file.empty());
    CHECK(manifest.entry(1).line == 4);
    CHECK(manifest.entry(2).step == 160);
    CHECK(manifest.entry(2).file == "b.bmp");
    CHECK(manifest.entry(3).step == UINT32_MAX);
    CHECK(manifest.find(80, "outside") == std::optional<size_t>(1));
    CHECK_FALSE(manifest.find(160, ""));
    CHECK(manifest.parse("") == FrameManifestError::None);
    CHECK(manifest.count() == 0);

    // What the original had before a picture and its frame does not record.
    REQUIRE(manifest.parse("craters 224,65535,0 # by the flight's order\n"
                           "step 80 random 5281 refreshed 1225120 pictures 161 time 706497\n"
                           "step 160\n") == FrameManifestError::None);
    CHECK(manifest.entry(0).random == std::optional<uint32_t>(5281));
    CHECK(manifest.entry(0).refreshed == std::optional<uint32_t>(1225120));
    CHECK(manifest.entry(0).pictures == std::optional<uint32_t>(161));
    CHECK(manifest.entry(0).time == std::optional<uint32_t>(706497));
    CHECK_FALSE(manifest.entry(1).random);
    CHECK_FALSE(manifest.entry(1).refreshed);
    CHECK_FALSE(manifest.entry(1).pictures);
    CHECK_FALSE(manifest.entry(1).time);
    REQUIRE(manifest.craterHeadings().size() == 3);
    CHECK(manifest.craterHeadings()[0] == 224);
    CHECK(manifest.craterHeadings()[1] == -1);

    const auto error = [&](std::string_view text)
    {
        const FrameManifestError result = manifest.parse(text);

        CHECK(manifest.count() == 0);

        return result;
    };

    CHECK(error("step 1\nsteps 2\n") == FrameManifestError::UnknownWord);
    CHECK(manifest.errorLine() == 2);
    CHECK(error("step") == FrameManifestError::NoValue);
    CHECK(error("step x") == FrameManifestError::BadStep);
    CHECK(error("step 4294967296") == FrameManifestError::BadStep);
    CHECK(error("step 1 step 2") == FrameManifestError::Twice);
    CHECK(error("step 1 view a view b") == FrameManifestError::Twice);
    CHECK(error("step 1 file a file b") == FrameManifestError::Twice);
    CHECK(error("step 1 random 1 random 2") == FrameManifestError::Twice);
    CHECK(error("step 1 random x") == FrameManifestError::BadStep);
    CHECK(error("step 1 refreshed -1") == FrameManifestError::BadStep);
    CHECK(error("step 1 pictures 1 pictures 2") == FrameManifestError::Twice);
    CHECK(error("step 1 time x") == FrameManifestError::BadStep);
    CHECK(error("craters 65536\nstep 1") == FrameManifestError::BadHeadings);
    CHECK(error("craters 1,x\nstep 1") == FrameManifestError::BadHeadings);
    CHECK(error("step 1 view a/b") == FrameManifestError::BadName);
    CHECK(error("step 1 file ../a.bmp") == FrameManifestError::BadName);
    CHECK(error("step 1 file c:a.bmp") == FrameManifestError::BadName);
    CHECK(error("file a.bmp") == FrameManifestError::NoStep);
    CHECK(error("step 1\nstep 1 file b.bmp") == FrameManifestError::Duplicate);

    std::array<char, 32> name{};
    std::string_view written(name.data(), frameFileName(80, "", name));

    CHECK(written == "00080.bmp");
    written = std::string_view(name.data(), frameFileName(1234567, "outside", name));
    CHECK(written == "1234567-outside.bmp");
    CHECK(frameFileName(80, "outside", std::span<char>(name).first(16)) == 0);
}

TEST_CASE("frame: a BMP of RGB colours, 24 bits bottom up and 32 bits top down")
{
    // 3 x 2 pixels of 24 bits: rows of 9 bytes padded to 12, the bottom row first.
    std::array<uint8_t, 14 + 40 + 24> bytes{};

    bytes[0] = 'B';
    bytes[1] = 'M';
    bytes[10] = 14 + 40;
    bytes[14] = 40;
    bytes[18] = 3; // width
    bytes[22] = 2; // height: bottom up
    bytes[26] = 1;
    bytes[28] = 24;

    // The bottom row's first pixel: blue 1, green 2, red 3; the top row's last: 7, 8, 9.
    bytes[54] = 1;
    bytes[55] = 2;
    bytes[56] = 3;
    bytes[54 + 12 + 6] = 7;
    bytes[54 + 12 + 7] = 8;
    bytes[54 + 12 + 8] = 9;

    BmpRgb bmp;

    REQUIRE(readBmpRgb(bytes, bmp) == BmpError::None);
    CHECK(bmp.width == 3);
    CHECK(bmp.height == 2);
    CHECK(bmp.stride == 12);
    CHECK(bmp.at(0, 1) == Rgb{3, 2, 1});
    CHECK(bmp.at(2, 0) == Rgb{9, 8, 7});
    CHECK(bmp.at(1, 0) == Rgb{});
    CHECK(readBmpRgb(std::span<const uint8_t>(bytes).first(bytes.size() - 1), bmp) == BmpError::CutShort);

    std::array<uint8_t, bytes.size()> wrong = bytes;

    wrong[28] = 8;
    CHECK(readBmpRgb(wrong, bmp) == BmpError::Form);
    wrong = bytes;
    wrong[30] = 3; // compressed (bit fields)
    CHECK(readBmpRgb(wrong, bmp) == BmpError::Form);
    wrong = bytes;
    wrong[1] = 'X';
    CHECK(readBmpRgb(wrong, bmp) == BmpError::NotBmp);

    // 32 bits, top down: 2 x 1.
    std::array<uint8_t, 14 + 40 + 8> wide{};

    wide[0] = 'B';
    wide[1] = 'M';
    wide[10] = 14 + 40;
    wide[14] = 40;
    wide[18] = 2;
    wide[22] = 0xFF; // height -1
    wide[23] = 0xFF;
    wide[24] = 0xFF;
    wide[25] = 0xFF;
    wide[26] = 1;
    wide[28] = 32;
    wide[54 + 4] = 10;
    wide[54 + 5] = 20;
    wide[54 + 6] = 30;
    REQUIRE(readBmpRgb(wide, bmp) == BmpError::None);
    CHECK_FALSE(bmp.bottomUp);
    CHECK(bmp.pixelBytes == 4);
    CHECK(bmp.at(1, 0) == Rgb{30, 20, 10});
}
