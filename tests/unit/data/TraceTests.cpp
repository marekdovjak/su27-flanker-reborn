// data's state trace: written and read back, the writer's refusals, damaged and newer traces; every platform. The
// comparison and the noise list: TraceCompareTests.cpp.
#include "data/Trace.h"

#include "unit/Test.h"
#include "unit/data/TraceSample.h"

#include <array>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>

using namespace reborn::data;
using reborn::test::SampleFlight;
using reborn::test::writeSampleFlight;

namespace
{

// A trace written into a buffer of its own.
struct Written
{
    std::array<uint8_t, 8192> bytes{};
    TraceBufferSink sink{bytes};
    TraceWriteError error = TraceWriteError::None;

    explicit Written(const SampleFlight& flight)
    {
        error = writeSampleFlight(sink, flight);
    }

    std::span<const uint8_t> span() const
    {
        return sink.written();
    }
};

// A trace put together byte by byte, so a test can damage any part of it.
struct Raw
{
    std::array<uint8_t, 2048> bytes{};
    size_t size = 0;

    std::span<const uint8_t> span() const
    {
        return std::span<const uint8_t>(bytes.data(), size);
    }

    void u8(uint32_t value)
    {
        bytes[size++] = static_cast<uint8_t>(value);
    }

    void u16(uint32_t value)
    {
        u8(value & 0xFF);
        u8(value >> 8);
    }

    void u32(uint32_t value)
    {
        u16(value & 0xFFFF);
        u16(value >> 16);
    }

    void text(std::string_view value)
    {
        for (const char c : value)
        {
            u8(static_cast<uint8_t>(c));
        }
    }

    void string(std::string_view value)
    {
        u16(static_cast<uint32_t>(value.size()));
        text(value);
    }

    void put32At(size_t offset, uint32_t value)
    {
        for (size_t i = 0; i < 4; ++i)
        {
            bytes[offset + i] = static_cast<uint8_t>(value >> (8 * i));
        }
    }

    // A block's head; its size is set by endBlock(the returned offset).
    size_t beginBlock(std::string_view tag)
    {
        text(tag);

        const size_t at = size;

        u32(0);

        return at;
    }

    void endBlock(size_t at)
    {
        put32At(at, static_cast<uint32_t>(size - at - 4));
    }

    void fileHead(uint32_t version = 1)
    {
        text("REBORNTR");
        u16(version);
        u16(0);
    }

    void head(std::initializer_list<TraceProperty> properties)
    {
        const size_t at = beginBlock("HEAD");

        u16(static_cast<uint32_t>(properties.size()));

        for (const TraceProperty& property : properties)
        {
            string(property.key);
            string(property.value);
        }

        endBlock(at);
    }

    void standardHead()
    {
        head(
            {{"writer", "raw"}, {"flight", "track"}, {"flight.file", "DEMO.TRK"}, {"mode", "FM10"}, {"split", "none"}});
    }

    void controls(std::initializer_list<TraceControl> entries)
    {
        const size_t at = beginBlock("CTRL");

        u32(static_cast<uint32_t>(entries.size()));

        for (const TraceControl& control : entries)
        {
            u32(control.step);
            u32(static_cast<uint32_t>(control.value));
            string(control.control);
        }

        endBlock(at);
    }

    // One step field (u16 "split") and two object fields (u32 "id", i8 "side"), or the sizes given.
    void fields(uint32_t idSize = 4, std::string_view second = "side")
    {
        const size_t at = beginBlock("FLDS");

        u16(1);
        string("split");
        u8(static_cast<uint8_t>(TraceType::U16));
        u8(2);
        u16(2);
        string("id");
        u8(static_cast<uint8_t>(TraceType::U32));
        u8(idSize);
        string(second);
        u8(static_cast<uint8_t>(TraceType::I8));
        u8(1);
        endBlock(at);
    }

    // A step of the fields above: its number, `split` 0, the objects' ids 1, 2, ... and their sides.
    void step(uint32_t number, uint32_t objects, uint32_t extra = 0)
    {
        const size_t at = beginBlock("STEP");

        u32(number);
        u16(0);
        u32(objects);

        for (uint32_t i = 0; i < objects; ++i)
        {
            u32(i + 1);
            u8(i);
        }

        for (uint32_t i = 0; i < extra; ++i)
        {
            u8(0);
        }

        endBlock(at);
    }

    void end(uint32_t status, uint32_t steps, std::string_view reason = {})
    {
        const size_t at = beginBlock("END ");

        u8(status);
        u32(steps);
        string(reason);
        endBlock(at);
    }

    // The whole small trace: the head, the controls, the fields, steps 5 and 6 with 2 objects, finished.
    void whole()
    {
        fileHead();
        standardHead();
        controls({{0, "key.a", 1}, {3, "key.a", 0}});
        fields();
        step(5, 2);
        step(6, 2);
        end(1, 2);
    }
};

TraceError openRaw(const Raw& raw)
{
    TraceReader reader;

    return reader.open(raw.span());
}

} // namespace

TEST_CASE("trace: a flight written and read back")
{
    SampleFlight flight{};
    const Written written(flight);

    REQUIRE(written.error == TraceWriteError::None);

    TraceReader reader;

    REQUIRE(reader.open(written.span()) == TraceError::None);
    CHECK(reader.isOpen());
    CHECK(reader.version() == kTraceVersion);
    CHECK(reader.propertyCount() == 6);
    CHECK(reader.property(0).key == "writer");
    CHECK(reader.property(0).value == "reborn tests");
    CHECK(reader.property("mode") == std::optional<std::string_view>("FM15"));
    CHECK(reader.property("split") == std::optional<std::string_view>("forced 0"));
    CHECK(reader.property("seed") == std::optional<std::string_view>("12345"));
    CHECK_FALSE(reader.property("note.newer"));

    REQUIRE(reader.controlCount() == 3);
    CHECK(reader.control(1).step == 16);
    CHECK(reader.control(1).control == "stick.x");
    CHECK(reader.control(1).value == -200);
    CHECK(reader.control(2).control == "key.space");

    const TraceFieldTable& stepFields = reader.stepFields();

    REQUIRE(stepFields.count() == 4);
    CHECK(stepFields.field(0).name == "split");
    CHECK(stepFields.field(3).name == "ticks");
    CHECK(stepFields.field(3).offset == 13);
    CHECK(stepFields.recordSize() == 21);

    const TraceFieldTable& objectFields = reader.objectFields();

    REQUIRE(objectFields.count() == 16);
    CHECK(objectFields.recordSize() == 54);
    CHECK(objectFields.find("position.x") == std::optional<size_t>(4));
    CHECK(objectFields.field(4).offset == 11);
    CHECK(objectFields.field(4).type == static_cast<uint8_t>(TraceType::I32));
    CHECK_FALSE(objectFields.find("ammo"));

    CHECK(reader.stepCount() == 10);
    CHECK(reader.firstStep() == 0);
    CHECK(reader.end() == TraceEnd::Finished);
    CHECK(reader.endReason().empty());

    TraceCursor cursor = reader.steps();
    TraceStep step;
    uint32_t count = 0;

    while (cursor.next(step))
    {
        CHECK(step.number == count);
        CHECK(step.objectCount == 3);

        const int64_t s = step.number;

        CHECK(traceValue(stepFields.field(1), step.values).asInt() == 12345 * (s + 1));
        CHECK(traceValue(stepFields.field(2), step.values).asInt() == s * 625 - 1);
        CHECK(traceValue(stepFields.field(3), step.values).bits() == 0xF000000000000000ull + step.number);

        for (uint32_t o = 0; o < step.objectCount; ++o)
        {
            const std::span<const uint8_t> object = step.object(o);
            const auto value = [&](std::string_view name)
            { return traceValue(objectFields.field(*objectFields.find(name)), object); };

            CHECK(value("id").asInt() == 10 + o);
            CHECK(value("flags").asInt() == static_cast<int64_t>(0x80000000u | o));
            CHECK(value("position.x").asInt() == 1000 * o + 10 * s);
            CHECK(value("position.y").asInt() == -500 * static_cast<int64_t>(o) - s);
            CHECK(value("pose.yaw").asInt() == static_cast<int16_t>(s * 4000 + o));
            CHECK(value("pose.pitch").asInt() == -s);
            CHECK(value("damage").asInt() == -static_cast<int64_t>(o));
            CHECK(value("damage").isSigned());
            CHECK_FALSE(value("flags").isSigned());
            CHECK(value("fuel").isFloat());
            CHECK(value("fuel").asFloat() == 1000.5f - static_cast<float>(s) * 0.25f);
            CHECK(value("mass").asDouble() == 18000.125 + o);
        }

        ++count;
    }

    CHECK(count == 10);
    CHECK_FALSE(cursor.next(step));
}

TEST_CASE("trace: the types and their values")
{
    CHECK(traceTypeSize(static_cast<uint8_t>(TraceType::I8)) == 1);
    CHECK(traceTypeSize(static_cast<uint8_t>(TraceType::U16)) == 2);
    CHECK(traceTypeSize(static_cast<uint8_t>(TraceType::F32)) == 4);
    CHECK(traceTypeSize(static_cast<uint8_t>(TraceType::U64)) == 8);
    CHECK(traceTypeSize(0) == 0);
    CHECK(traceTypeSize(11) == 0);
    CHECK(traceTypeName(static_cast<uint8_t>(TraceType::F64)) == "f64");
    CHECK(traceTypeName(42) == "?");

    const std::array<uint8_t, 8> bytes = {0xFE, 0xFF, 0xFF, 0x7F, 0x00, 0x00, 0x00, 0x80};
    TraceValue value;

    value.bytes = std::span<const uint8_t>(bytes).first(2);
    value.type = static_cast<uint8_t>(TraceType::I16);
    CHECK(value.asInt() == -2);
    value.type = static_cast<uint8_t>(TraceType::U16);
    CHECK(value.asInt() == 0xFFFE);
    value.bytes = std::span<const uint8_t>(bytes).first(4);
    value.type = static_cast<uint8_t>(TraceType::I32);
    CHECK(value.asInt() == 0x7FFFFFFE);
    value.bytes = bytes;
    value.type = static_cast<uint8_t>(TraceType::I64);
    CHECK(value.asInt() == static_cast<int64_t>(0x800000007FFFFFFEull));
    CHECK(value.bits() == 0x800000007FFFFFFEull);

    TraceValue other = value;

    CHECK(sameTraceValue(value, other));
    other.type = static_cast<uint8_t>(TraceType::U64);
    CHECK_FALSE(sameTraceValue(value, other));

    CHECK(isTraceName("position.x"));
    CHECK(isTraceName("random.sim_2-b"));
    CHECK_FALSE(isTraceName(""));
    CHECK_FALSE(isTraceName("a b"));
    CHECK_FALSE(isTraceName("a=b"));
    CHECK_FALSE(isTraceName("a234567890123456789012345678901234567890123456789012345678901234"));
    CHECK(isTraceName("a23456789012345678901234567890123456789012345678901234567890123"));
}

TEST_CASE("trace: the writer refuses what the reader would")
{
    std::array<uint8_t, 4096> buffer{};
    const std::array<TraceFieldSpec, 1> stepFields = {{{"split", TraceType::U8, 0}}};
    const std::array<TraceFieldSpec, 2> objectFields = {{{"id", TraceType::U32, 0}, {"fuel", TraceType::F32, 0}}};
    const std::array<TraceProperty, 5> good = {
        {{"writer", "w"}, {"flight", "track"}, {"flight.file", "A.TRK"}, {"mode", "FM11"}, {"split", "none"}}};

    const auto begin = [&](std::span<const TraceProperty> properties, std::span<const TraceControl> controls,
                           std::span<const TraceFieldSpec> steps, std::span<const TraceFieldSpec> objects)
    {
        TraceBufferSink sink(buffer);
        TraceWriter writer(sink);
        TraceHeadSpec head;

        head.properties = properties;
        head.controls = controls;
        head.stepFields = steps;
        head.objectFields = objects;

        const TraceWriteError error = writer.begin(head);

        CHECK((error == TraceWriteError::None) == (sink.written().size() != 0));

        return error;
    };

    CHECK(begin(good, {}, stepFields, objectFields) == TraceWriteError::None);
    CHECK(begin(std::span(good).first(4), {}, stepFields, objectFields) == TraceWriteError::MissingProperty);

    std::array<TraceProperty, 5> bad = good;

    bad[3].value = "FM13";
    CHECK(begin(bad, {}, stepFields, objectFields) == TraceWriteError::BadPropertyValue);
    bad = good;
    bad[1].value = "replay";
    CHECK(begin(bad, {}, stepFields, objectFields) == TraceWriteError::BadPropertyValue);

    for (const std::string_view split : {"forced 8", "forced 9", "forced", "forced 00", "sometimes"})
    {
        bad = good;
        bad[4].value = split;
        CHECK(begin(bad, {}, stepFields, objectFields) == TraceWriteError::BadPropertyValue);
    }

    for (const std::string_view split : {"forced 0", "forced 7", "clock", "none"})
    {
        bad = good;
        bad[4].value = split;
        CHECK(begin(bad, {}, stepFields, objectFields) == TraceWriteError::None);
    }

    bad = good;
    bad[0].value = "";
    CHECK(begin(bad, {}, stepFields, objectFields) == TraceWriteError::BadPropertyValue);
    bad = good;
    bad[2].key = "writer";
    CHECK(begin(bad, {}, stepFields, objectFields) == TraceWriteError::BadProperty);
    bad = good;
    bad[2].key = "flight file";
    CHECK(begin(bad, {}, stepFields, objectFields) == TraceWriteError::BadProperty);

    const std::array<TraceControl, 2> backwards = {{{5, "key.a", 1}, {4, "key.a", 0}}};

    CHECK(begin(good, backwards, stepFields, objectFields) == TraceWriteError::BadControls);

    const std::array<TraceControl, 1> unnamed = {{{5, "key a", 1}}};

    CHECK(begin(good, unnamed, stepFields, objectFields) == TraceWriteError::BadControls);

    const std::array<TraceFieldSpec, 2> twice = {{{"id", TraceType::U32, 0}, {"id", TraceType::U8, 0}}};

    CHECK(begin(good, {}, stepFields, twice) == TraceWriteError::BadFields);

    const std::array<TraceFieldSpec, 1> wrongSize = {{{"id", TraceType::U32, 2}}};

    CHECK(begin(good, {}, stepFields, wrongSize) == TraceWriteError::BadFields);

    const std::array<TraceFieldSpec, 1> unknownWithoutSize = {{{"id", static_cast<TraceType>(77), 0}}};

    CHECK(begin(good, {}, unknownWithoutSize, objectFields) == TraceWriteError::BadFields);

    const std::array<TraceFieldSpec, 1> unknownWithSize = {{{"id", static_cast<TraceType>(77), 5}}};

    CHECK(begin(good, {}, unknownWithSize, objectFields) == TraceWriteError::None);

    static std::array<TraceFieldSpec, kTraceMaxFields + 1> many{};
    static std::array<std::array<char, 4>, kTraceMaxFields + 1> names{};

    for (size_t i = 0; i < many.size(); ++i)
    {
        names[i] = {'f', static_cast<char>('a' + i / 26), static_cast<char>('a' + i % 26), 0};
        many[i] = {std::string_view(names[i].data(), 3), TraceType::U8, 0};
    }

    CHECK(begin(good, {}, stepFields, many) == TraceWriteError::TooManyFields);
    CHECK(begin(good, {}, stepFields, std::span(many).first(kTraceMaxFields)) == TraceWriteError::None);

    for (TraceFieldSpec& field : many)
    {
        field.type = TraceType::U64;
    }

    // Fields of 8 bytes making a record of TraceRecordValues::kMaxSize, the largest; one byte more is too large.
    constexpr size_t kWide = TraceRecordValues::kMaxSize / 8;
    static_assert(kWide <= kTraceMaxFields);

    CHECK(begin(good, {}, stepFields, std::span(many).first(kWide)) == TraceWriteError::None);
    many[0] = {"wide", static_cast<TraceType>(90), 9};
    CHECK(begin(good, {}, stepFields, std::span(many).first(kWide)) == TraceWriteError::TooManyFields);
}

TEST_CASE("trace: the writer's order of calls and its values")
{
    std::array<uint8_t, 4096> buffer{};
    const std::array<TraceFieldSpec, 1> stepFields = {{{"split", TraceType::U8, 0}}};
    const std::array<TraceFieldSpec, 3> objectFields = {
        {{"id", TraceType::U32, 0}, {"fuel", TraceType::F32, 0}, {"blob", static_cast<TraceType>(99), 2}}};
    const std::array<TraceProperty, 5> properties = {
        {{"writer", "w"}, {"flight", "mission"}, {"flight.file", "A.MIS"}, {"mode", "FM15"}, {"split", "forced 0"}}};
    TraceHeadSpec head;

    head.properties = properties;
    head.stepFields = stepFields;
    head.objectFields = objectFields;

    {
        TraceBufferSink sink(buffer);
        TraceWriter writer(sink);

        CHECK(writer.beginStep(0, 0) == TraceWriteError::OutOfOrder);
        CHECK(writer.begin(head) == TraceWriteError::OutOfOrder); // the first error stays
    }

    {
        TraceBufferSink sink(buffer);
        TraceWriter writer(sink);

        REQUIRE(writer.begin(head) == TraceWriteError::None);

        TraceRecordValues& values = writer.objectValues();

        CHECK(values.setInt(0, 7));
        CHECK_FALSE(values.setInt(1, 7));      // a float field
        CHECK_FALSE(values.setFloat(0, 1.0f)); // an integer field
        CHECK_FALSE(values.setDouble(1, 1.0)); // f32, not f64
        CHECK(values.setFloat(1, 2.5f));
        CHECK_FALSE(values.setInt(2, 1)); // a type this code does not know: bytes only

        const std::array<uint8_t, 2> two = {0xAB, 0xCD};
        const std::array<uint8_t, 3> three = {1, 2, 3};

        CHECK(values.setBytes(2, two));
        CHECK_FALSE(values.setBytes(2, three));
        CHECK_FALSE(values.setInt(3, 1)); // no such field
        CHECK(values.bytes().size() == 10);
        CHECK(values.bytes()[8] == 0xAB);

        CHECK(writer.writeObject() == TraceWriteError::OutOfOrder);
    }

    {
        TraceBufferSink sink(buffer);
        TraceWriter writer(sink);

        REQUIRE(writer.begin(head) == TraceWriteError::None);
        CHECK(writer.beginStep(7, 1) == TraceWriteError::None);
        CHECK(writer.endStep() == TraceWriteError::ObjectCount);
    }

    {
        TraceBufferSink sink(buffer);
        TraceWriter writer(sink);

        REQUIRE(writer.begin(head) == TraceWriteError::None);
        CHECK(writer.beginStep(7, 1) == TraceWriteError::None);
        CHECK(writer.writeObject() == TraceWriteError::None);
        CHECK(writer.writeObject() == TraceWriteError::ObjectCount);
    }

    {
        TraceBufferSink sink(buffer);
        TraceWriter writer(sink);

        REQUIRE(writer.begin(head) == TraceWriteError::None);
        CHECK(writer.beginStep(7, 0) == TraceWriteError::None);
        CHECK(writer.finish(TraceEnd::Finished) == TraceWriteError::OutOfOrder);
    }

    {
        TraceBufferSink sink(buffer);
        TraceWriter writer(sink);

        REQUIRE(writer.begin(head) == TraceWriteError::None);
        CHECK(writer.beginStep(7, 0) == TraceWriteError::None);
        CHECK(writer.endStep() == TraceWriteError::None);
        CHECK(writer.beginStep(9, 0) == TraceWriteError::StepNumber);
        CHECK(writer.error() == TraceWriteError::StepNumber);
    }

    {
        // A sink that is full: the error is the sink's, and stays.
        std::array<uint8_t, 100> small{};
        TraceBufferSink sink(small);
        TraceWriter writer(sink);

        CHECK(writer.begin(head) == TraceWriteError::SinkFailed);
        CHECK(writer.beginStep(0, 0) == TraceWriteError::SinkFailed);
    }

    {
        TraceBufferSink sink(buffer);
        TraceWriter writer(sink);

        REQUIRE(writer.begin(head) == TraceWriteError::None);
        CHECK(writer.beginStep(0, 0x7FFFFFFF) == TraceWriteError::TooLarge);
    }

    {
        // A whole short trace: values kept from object to object until set again.
        TraceBufferSink sink(buffer);
        TraceWriter writer(sink);

        REQUIRE(writer.begin(head) == TraceWriteError::None);
        writer.stepValues().setInt(0, 3);
        REQUIRE(writer.beginStep(41, 2) == TraceWriteError::None);
        writer.objectValues().setInt(0, 1);
        writer.objectValues().setFloat(1, -0.0f);

        const std::array<uint8_t, 2> blobBytes = {0xAB, 0xCD};

        writer.objectValues().setBytes(2, blobBytes);
        REQUIRE(writer.writeObject() == TraceWriteError::None);
        writer.objectValues().setInt(0, 2);
        REQUIRE(writer.writeObject() == TraceWriteError::None);
        REQUIRE(writer.endStep() == TraceWriteError::None);
        writer.stepValues().setInt(0, 0x1FF); // wraps to the type
        REQUIRE(writer.beginStep(42, 0) == TraceWriteError::None);
        REQUIRE(writer.endStep() == TraceWriteError::None);
        REQUIRE(writer.finish(TraceEnd::CutShort, "the track ends early") == TraceWriteError::None);
        CHECK(writer.stepCount() == 2);
        CHECK(writer.finish(TraceEnd::Finished) == TraceWriteError::OutOfOrder);

        TraceReader reader;

        REQUIRE(reader.open(sink.written()) == TraceError::None);
        CHECK(reader.controlCount() == 0);
        CHECK(reader.stepCount() == 2);
        CHECK(reader.firstStep() == 41);
        CHECK(reader.end() == TraceEnd::CutShort);
        CHECK(reader.endReason() == "the track ends early");

        TraceCursor cursor = reader.steps();
        TraceStep step;

        REQUIRE(cursor.next(step));
        CHECK(step.number == 41);
        CHECK(traceValue(reader.stepFields().field(0), step.values).asInt() == 3);
        REQUIRE(step.objectCount == 2);

        const TraceValue fuel = traceValue(reader.objectFields().field(1), step.object(1));

        CHECK(fuel.bits() == 0x80000000u);

        const TraceValue blob = traceValue(reader.objectFields().field(2), step.object(1));

        CHECK(blob.type == 99);
        CHECK(blob.bytes.size() == 2);
        CHECK(blob.bytes[1] == 0xCD);
        CHECK(traceValue(reader.objectFields().field(0), step.object(1)).asInt() == 2);
        REQUIRE(cursor.next(step));
        CHECK(traceValue(reader.stepFields().field(0), step.values).asInt() == 0xFF);
        CHECK(step.objectCount == 0);
        CHECK_FALSE(cursor.next(step));
    }
}

TEST_CASE("trace: a run cut short and an unfinished one")
{
    SampleFlight flight{};

    flight.steps = 4;
    flight.end = TraceEnd::CutShort;
    flight.reason = "the game ended the flight";

    const Written cut(flight);

    REQUIRE(cut.error == TraceWriteError::None);

    TraceReader reader;

    REQUIRE(reader.open(cut.span()) == TraceError::None);
    CHECK(reader.end() == TraceEnd::CutShort);
    CHECK(reader.endReason() == "the game ended the flight");
    CHECK(reader.stepCount() == 4);

    flight.end = TraceEnd::Unfinished;

    const Written unfinished(flight);

    REQUIRE(reader.open(unfinished.span()) == TraceError::None);
    CHECK(reader.end() == TraceEnd::Unfinished);
    CHECK(reader.stepCount() == 4);

    flight.steps = 0;
    flight.end = TraceEnd::Finished;

    const Written empty(flight);

    REQUIRE(reader.open(empty.span()) == TraceError::None);
    CHECK(reader.stepCount() == 0);

    TraceCursor cursor = reader.steps();
    TraceStep step;

    CHECK_FALSE(cursor.next(step));
}

TEST_CASE("trace: a version this code does not read")
{
    Written written{SampleFlight()};

    REQUIRE(written.error == TraceWriteError::None);
    written.bytes[8] = 2;

    TraceReader reader;

    CHECK(reader.open(written.span()) == TraceError::UnknownVersion);
    CHECK(reader.version() == 2);
    CHECK_FALSE(reader.isOpen());
    written.bytes[8] = 0;
    CHECK(reader.open(written.span()) == TraceError::UnknownVersion);
    written.bytes[8] = 1;
    CHECK(reader.open(written.span()) == TraceError::None);
}

TEST_CASE("trace: damaged traces refused with their reason")
{
    Raw raw;

    raw.whole();

    {
        TraceReader reader;

        REQUIRE(reader.open(raw.span()) == TraceError::None);
        CHECK(reader.firstStep() == 5);
        CHECK(reader.stepCount() == 2);
        CHECK(reader.controlCount() == 2);
        CHECK(reader.control(1).value == 0);
        CHECK(reader.objectFields().recordSize() == 5);
    }

    CHECK(openRaw(Raw()) == TraceError::NoHead);

    {
        Raw r;

        r.text("REBORNTR");
        r.u8(1);
        CHECK(openRaw(r) == TraceError::NoHead);
    }

    {
        Raw r = raw;

        r.bytes[0] = 'X';
        CHECK(openRaw(r) == TraceError::NotTrace);
    }

    {
        Raw r;

        r.fileHead();
        CHECK(openRaw(r) == TraceError::NoHeadBlock);
        r.fields();
        CHECK(openRaw(r) == TraceError::NoHeadBlock);
    }

    {
        Raw r;

        r.fileHead();
        r.text("HEA");
        CHECK(openRaw(r) == TraceError::BlockCutShort);
    }

    {
        Raw r = raw;

        r.put32At(16, 5000); // HEAD's size past the end
        CHECK(openRaw(r) == TraceError::BlockCutShort);
    }

    const auto withHead = [](std::initializer_list<TraceProperty> properties)
    {
        Raw r;

        r.fileHead();
        r.head(properties);
        r.fields();
        r.end(1, 0);

        return openRaw(r);
    };

    CHECK(withHead({{"writer", "w"}, {"flight", "track"}, {"flight.file", "A"}, {"mode", "FM10"}, {"split", "none"}}) ==
          TraceError::None);
    CHECK(withHead({{"writer", "w"}, {"flight", "track"}, {"flight.file", "A"}, {"mode", "FM10"}}) ==
          TraceError::MissingProperty);
    CHECK(withHead({}) == TraceError::MissingProperty);
    CHECK(withHead({{"writer", "w"},
                    {"flight", "track"},
                    {"flight.file", "A"},
                    {"mode", "FM10"},
                    {"split", "none"},
                    {"mode", "FM10"}}) == TraceError::BadProperty);
    CHECK(withHead({{"writer", "w"},
                    {"flight", "track"},
                    {"flight.file", "A"},
                    {"mode", "FM10"},
                    {"split", "none"},
                    {"bad key", "x"}}) == TraceError::BadProperty);
    CHECK(withHead({{"writer", "w"}, {"flight", "track"}, {"flight.file", "A"}, {"mode", "FM16"}, {"split", "none"}}) ==
          TraceError::BadPropertyValue);

    {
        Raw r;

        r.fileHead();

        const size_t at = r.beginBlock("HEAD");

        r.u16(2); // two properties, one there
        r.string("writer");
        r.string("w");
        r.endBlock(at);
        r.fields();
        CHECK(openRaw(r) == TraceError::BadProperty);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.u8(0); // bytes after the properties, inside HEAD
        r.put32At(16, static_cast<uint32_t>(r.size - 20));
        r.fields();
        CHECK(openRaw(r) == TraceError::BadProperty);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.controls({{4, "key.a", 1}, {3, "key.a", 0}});
        r.fields();
        CHECK(openRaw(r) == TraceError::BadControls);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.controls({{4, "key a", 1}});
        r.fields();
        CHECK(openRaw(r) == TraceError::BadControls);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.controls({});
        r.controls({});
        r.fields();
        CHECK(openRaw(r) == TraceError::MisplacedBlock);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.fields();
        r.step(0, 1);
        r.controls({});
        CHECK(openRaw(r) == TraceError::MisplacedBlock);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.step(0, 1);
        CHECK(openRaw(r) == TraceError::MisplacedBlock);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.end(1, 0);
        CHECK(openRaw(r) == TraceError::MisplacedBlock);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.fields();
        r.fields();
        CHECK(openRaw(r) == TraceError::MisplacedBlock);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.head({{"writer", "x"}});
        r.fields();
        CHECK(openRaw(r) == TraceError::MisplacedBlock);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        CHECK(openRaw(r) == TraceError::MissingFields);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.fields(2); // a u32 of 2 bytes
        CHECK(openRaw(r) == TraceError::BadFields);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.fields(0);
        CHECK(openRaw(r) == TraceError::BadFields);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.fields(4, "id"); // a name twice
        CHECK(openRaw(r) == TraceError::BadFields);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.fields(4, "si de");
        CHECK(openRaw(r) == TraceError::BadFields);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();

        const size_t at = r.beginBlock("FLDS");

        r.u16(kTraceMaxFields + 1);
        r.endBlock(at);
        CHECK(openRaw(r) == TraceError::TooManyFields);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();

        const size_t at = r.beginBlock("FLDS");

        r.u16(0);
        r.endBlock(at); // the object fields' count missing
        CHECK(openRaw(r) == TraceError::BadFields);
    }

    const auto withSteps = [](uint32_t first, uint32_t second, uint32_t extra)
    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.fields();
        r.step(first, 2);
        r.step(second, 2, extra);

        return openRaw(r);
    };

    CHECK(withSteps(0, 1, 0) == TraceError::None);
    CHECK(withSteps(0, 2, 0) == TraceError::StepNumber);
    CHECK(withSteps(1, 1, 0) == TraceError::StepNumber);
    CHECK(withSteps(1, 0, 0) == TraceError::StepNumber);
    CHECK(withSteps(UINT32_MAX, 0, 0) == TraceError::StepNumber);
    CHECK(withSteps(0, 1, 1) == TraceError::StepSize);

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.fields();

        const size_t at = r.beginBlock("STEP");

        r.u32(0);
        r.u16(0); // no count of objects
        r.endBlock(at);
        CHECK(openRaw(r) == TraceError::StepSize);
    }

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.fields();

        const size_t at = r.beginBlock("STEP");

        r.u32(0);
        r.u16(0);
        r.u32(0x40000000); // objects far past the block
        r.endBlock(at);
        CHECK(openRaw(r) == TraceError::StepSize);
    }

    const auto withEnd = [](uint32_t status, uint32_t steps, bool extraByte)
    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.fields();
        r.step(0, 1);
        r.end(status, steps, "why");

        if (extraByte)
        {
            r.u8(0);
        }

        return openRaw(r);
    };

    CHECK(withEnd(1, 1, false) == TraceError::None);
    CHECK(withEnd(2, 1, false) == TraceError::None);
    CHECK(withEnd(0, 1, false) == TraceError::BadEnd);
    CHECK(withEnd(3, 1, false) == TraceError::BadEnd);
    CHECK(withEnd(1, 2, false) == TraceError::BadEnd);
    CHECK(withEnd(1, 1, true) == TraceError::AfterEnd);

    {
        Raw r;

        r.fileHead();
        r.standardHead();
        r.fields();

        const size_t at = r.beginBlock("END ");

        r.u8(1);
        r.u32(0);
        r.u16(10); // a reason longer than the block
        r.endBlock(at);
        CHECK(openRaw(r) == TraceError::BadEnd);
    }

    {
        Raw r = raw;

        r.end(1, 2); // END twice
        CHECK(openRaw(r) == TraceError::AfterEnd);
    }

    {
        // The error's place: the block where it lies.
        Raw r;

        r.fileHead();
        r.standardHead();
        r.fields();
        r.step(0, 1);

        const size_t second = r.size;

        r.step(2, 1);

        TraceReader reader;

        CHECK(reader.open(r.span()) == TraceError::StepNumber);
        CHECK(reader.errorOffset() == second);
        CHECK_FALSE(reader.isOpen());
        CHECK(reader.stepCount() == 0);
    }
}

TEST_CASE("trace: every cut of a trace and every byte changed")
{
    SampleFlight flight{};

    flight.steps = 3;
    flight.objects = 2;
    flight.end = TraceEnd::CutShort;
    flight.reason = "cut";

    Written written(flight);

    REQUIRE(written.error == TraceWriteError::None);

    const std::span<const uint8_t> whole = written.span();

    // Cut at every length: refused, or (at a block's end) an unfinished trace with the steps before the cut.
    uint32_t opened = 0;

    for (size_t length = 0; length < whole.size(); ++length)
    {
        TraceReader reader;

        if (reader.open(whole.first(length)) == TraceError::None)
        {
            ++opened;
            CHECK(reader.end() == TraceEnd::Unfinished);

            TraceCursor cursor = reader.steps();
            TraceStep step;
            uint32_t steps = 0;

            while (cursor.next(step))
            {
                ++steps;
            }

            CHECK(steps == reader.stepCount());
        }
    }

    CHECK(opened == 4); // after FLDS and after each of the 3 steps

    // Every byte changed: refused or read whole, never past the bytes (the cursor and the values stay inside).
    for (size_t i = 0; i < whole.size(); ++i)
    {
        for (const uint8_t change : {uint8_t{0x01}, uint8_t{0x80}, uint8_t{0xFF}})
        {
            written.bytes[i] = static_cast<uint8_t>(written.bytes[i] ^ change);

            TraceReader reader;

            if (reader.open(whole) == TraceError::None)
            {
                TraceCursor cursor = reader.steps();
                TraceStep step;
                uint32_t steps = 0;

                while (cursor.next(step))
                {
                    CHECK(step.values.size() == reader.stepFields().recordSize());
                    CHECK(step.objects.size() ==
                          static_cast<size_t>(step.objectCount) * reader.objectFields().recordSize());
                    ++steps;
                }

                CHECK(steps == reader.stepCount());
            }

            written.bytes[i] = static_cast<uint8_t>(written.bytes[i] ^ change);
        }
    }
}

TEST_CASE("trace: a newer trace read by its fields' names")
{
    SampleFlight older{};
    SampleFlight newer{};

    newer.newer = true;

    const Written a(older);
    const Written b(newer);

    REQUIRE(a.error == TraceWriteError::None);
    REQUIRE(b.error == TraceWriteError::None);

    TraceReader readerA;
    TraceReader readerB;

    REQUIRE(readerA.open(a.span()) == TraceError::None);
    REQUIRE(readerB.open(b.span()) == TraceError::None); // the unknown block and type walked past
    CHECK(readerB.property("note.newer") == std::optional<std::string_view>("a later writer"));
    CHECK(readerB.objectFields().count() == 18);
    CHECK(readerB.objectFields().find("ammo") == std::optional<size_t>(3));

    const TraceField& blob = readerB.objectFields().field(17);

    CHECK(blob.type == 200);
    CHECK(blob.size == 3);
    CHECK(traceTypeName(blob.type) == "?");

    // Every field of the older trace has the same value in the newer one, found by name.
    TraceCursor cursorA = readerA.steps();
    TraceCursor cursorB = readerB.steps();
    TraceStep stepA;
    TraceStep stepB;
    uint32_t steps = 0;

    while (cursorA.next(stepA))
    {
        REQUIRE(cursorB.next(stepB));

        for (const TraceFieldTable* table : {&readerA.stepFields(), &readerA.objectFields()})
        {
            const bool objects = table == &readerA.objectFields();
            const TraceFieldTable& other = objects ? readerB.objectFields() : readerB.stepFields();

            for (size_t f = 0; f < table->count(); ++f)
            {
                const std::optional<size_t> index = other.find(table->field(f).name);

                REQUIRE(index);

                if (!objects)
                {
                    CHECK(sameTraceValue(traceValue(table->field(f), stepA.values),
                                         traceValue(other.field(*index), stepB.values)));

                    continue;
                }

                for (uint32_t o = 0; o < stepA.objectCount; ++o)
                {
                    CHECK(sameTraceValue(traceValue(table->field(f), stepA.object(o)),
                                         traceValue(other.field(*index), stepB.object(o))));
                }
            }
        }

        const TraceValue extra = traceValue(blob, stepB.object(0));

        CHECK(extra.bytes[2] == stepB.number);
        ++steps;
    }

    CHECK(steps == 10);
    CHECK_FALSE(cursorB.next(stepB));
}
