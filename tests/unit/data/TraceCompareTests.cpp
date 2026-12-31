// data's comparison of two state traces and the noise list, on traces written by the tests; every platform. The
// format itself: TraceTests.cpp; the program around it: tools/trace-diff's ctest cases.
#include "data/TraceCompare.h"

#include "unit/Test.h"
#include "unit/data/TraceSample.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

using namespace reborn::data;
using reborn::test::SampleFlight;
using reborn::test::writeSampleFlight;

namespace
{

// A sample flight's trace, written and opened.
struct Opened
{
    std::array<uint8_t, 8192> bytes{};
    TraceReader reader;
    bool ok = false;

    explicit Opened(const SampleFlight& flight)
    {
        TraceBufferSink sink(bytes);

        ok =
            writeSampleFlight(sink, flight) == TraceWriteError::None && reader.open(sink.written()) == TraceError::None;
    }
};

// Keeps the first differences; stops after `limit`.
class Differences final : public TraceDifferenceSink
{
public:
    explicit Differences(uint32_t limit = 8) : limit_(limit) {}
    bool difference(const TraceDifference& difference) override
    {
        if (count_ < list_.size())
        {
            list_[count_] = difference;
        }

        ++count_;

        return count_ < limit_;
    }

    uint32_t count() const
    {
        return count_;
    }

    const TraceDifference& operator[](size_t index) const
    {
        return list_[index];
    }

private:
    std::array<TraceDifference, 8> list_{};
    uint32_t count_ = 0;
    uint32_t limit_;
};

// A trace given to its reader a block at a time, as from a pipe: each step's bytes in the same place as the last one's.
class InBlocks final : public TraceSteps
{
public:
    TraceReader reader;
    TraceError error = TraceError::None;

    explicit InBlocks(std::span<const uint8_t> trace) : rest_(trace)
    {
        error = reader.begin(rest_.first(sizeof(TraceFileHeadRecord)));
        rest_ = rest_.subspan(sizeof(TraceFileHeadRecord));
        waiting_ = read(first_);
    }

    bool next(TraceStep& step) override
    {
        if (waiting_)
        {
            waiting_ = false;
            step = first_;

            return true;
        }

        return read(step);
    }

    void toEnd() override
    {
        TraceStep step;

        while (next(step))
        {
        }
    }

private:
    bool read(TraceStep& step)
    {
        while (error == TraceError::None && !rest_.empty())
        {
            TraceBlockHeadRecord head{};

            for (size_t i = 0; i < 4; ++i)
            {
                head.tag[i] = static_cast<char>(rest_[i]);
            }

            head.size = rest_[4] | static_cast<uint32_t>(rest_[5]) << 8;

            std::span<const uint8_t> block = rest_.subspan(sizeof(TraceBlockHeadRecord), head.size);

            rest_ = rest_.subspan(sizeof(TraceBlockHeadRecord) + head.size);

            if (std::string_view(head.tag.data(), 4) == "STEP")
            {
                for (size_t i = 0; i < block.size(); ++i)
                {
                    step_[i] = block[i];
                }

                block = std::span<const uint8_t>(step_).first(block.size());
            }

            error = reader.add(head, block);

            if (error == TraceError::None && reader.step(head, block, step))
            {
                return true;
            }
        }

        if (error == TraceError::None && !reader.isOpen())
        {
            error = reader.finish();
        }

        return false;
    }

    std::span<const uint8_t> rest_;
    std::array<uint8_t, 1024> step_{};
    TraceStep first_;
    bool waiting_ = false;
};

TraceNoise noiseOf(std::string_view text)
{
    TraceNoise noise;
    const TraceNoiseError error = noise.parse(text);

    CHECK(error == TraceNoiseError::None);

    return noise;
}

} // namespace

TEST_CASE("trace compare: two traces of the same flight")
{
    SampleFlight other{};

    other.writer = "the recorder 2.0"; // who wrote it is not compared

    const Opened a{SampleFlight()};
    const Opened b{other};

    REQUIRE(a.ok);
    REQUIRE(b.ok);

    Differences differences;
    const TraceComparison result = compareTraces(a.reader, b.reader, TraceNoise(), differences);

    CHECK(differences.count() == 0);
    CHECK(result.differences == 0);
    CHECK(result.records == 10);
    CHECK(result.values == 10 * (4 + 3 * 16));
    CHECK(result.leftOut == 0);
}

TEST_CASE("trace compare: a trace in blocks as they come, the same as the trace whole")
{
    SampleFlight changed{};

    changed.changeStep = 6;
    changed.changeObject = 1;
    changed.changeBy = 1;

    SampleFlight shorter{};

    shorter.steps = 7;
    shorter.end = TraceEnd::CutShort;
    shorter.reason = "the game ended the flight";

    SampleFlight newer{};

    newer.newer = true;

    for (const SampleFlight& other : {SampleFlight(), changed, shorter, newer})
    {
        std::array<uint8_t, 8192> bytesA{};
        std::array<uint8_t, 8192> bytesB{};
        TraceBufferSink sinkA(bytesA);
        TraceBufferSink sinkB(bytesB);

        REQUIRE(writeSampleFlight(sinkA, SampleFlight()) == TraceWriteError::None);
        REQUIRE(writeSampleFlight(sinkB, other) == TraceWriteError::None);

        TraceReader a;
        TraceReader b;

        REQUIRE(a.open(sinkA.written()) == TraceError::None);
        REQUIRE(b.open(sinkB.written()) == TraceError::None);

        Differences whole;
        const TraceComparison held = compareTraces(a, b, TraceNoise(), whole);

        InBlocks blocksA(sinkA.written());
        InBlocks blocksB(sinkB.written());

        CHECK(blocksA.reader.stepCount() == 1); // the heads and the first step are enough to begin

        Differences coming;
        const TraceComparison streamed =
            compareTraces(blocksA.reader, blocksA, blocksB.reader, blocksB, TraceNoise(), coming);

        CHECK(blocksA.error == TraceError::None);
        CHECK(blocksB.error == TraceError::None);
        CHECK(streamed.records == held.records);
        CHECK(streamed.values == held.values);
        CHECK(streamed.differences == held.differences);
        REQUIRE(coming.count() == whole.count());

        for (uint32_t i = 0; i < whole.count(); ++i)
        {
            CHECK(coming[i].kind == whole[i].kind);
            CHECK(coming[i].step == whole[i].step);
            CHECK(coming[i].countA == whole[i].countA); // of a length: every step, counted to the end
            CHECK(coming[i].countB == whole[i].countB);
            CHECK(coming[i].textB == whole[i].textB);
        }

        blocksB.toEnd();
        CHECK(blocksB.reader.isOpen());
        CHECK(blocksB.reader.stepCount() == b.stepCount());
        CHECK(blocksB.reader.end() == b.end());
        CHECK(blocksB.reader.endReason() == b.endReason());

        TraceCursor none = blocksB.reader.steps(); // its bytes are gone: no cursor over them
        TraceStep step;

        CHECK_FALSE(none.next(step));
    }
}

TEST_CASE("trace compare: a field changed")
{
    SampleFlight changed{};

    changed.changeStep = 6;
    changed.changeObject = 1;
    changed.changeBy = 1;

    const Opened a{SampleFlight()};
    const Opened b{changed};

    REQUIRE(a.ok);
    REQUIRE(b.ok);

    Differences differences(1);
    const TraceComparison result = compareTraces(a.reader, b.reader, TraceNoise(), differences);

    REQUIRE(differences.count() == 1);
    CHECK(result.differences == 1);

    const TraceDifference& first = differences[0];

    CHECK(first.kind == TraceDifferenceKind::ObjectField);
    CHECK(first.record == 6);
    CHECK(first.step == 6);
    CHECK(first.objectA == 1);
    CHECK(first.objectB == 1);
    CHECK(first.name == "position.x");
    CHECK(first.valueA.asInt() == 1060);
    CHECK(first.valueB.asInt() == 1061);
    CHECK(first.idA.asInt() == 11);
    CHECK(first.idB.asInt() == 11);

    // Without a limit: that one value only.
    Differences all;

    compareTraces(a.reader, b.reader, TraceNoise(), all);
    CHECK(all.count() == 1);
}

TEST_CASE("trace compare: objects in another order")
{
    SampleFlight swapped{};

    swapped.swapFrom = 4;

    const Opened a{SampleFlight()};
    const Opened b{swapped};

    REQUIRE(a.ok);
    REQUIRE(b.ok);

    Differences differences(1);

    compareTraces(a.reader, b.reader, TraceNoise(), differences);
    REQUIRE(differences.count() == 1);

    const TraceDifference& first = differences[0];

    CHECK(first.kind == TraceDifferenceKind::ObjectField);
    CHECK(first.step == 4);
    CHECK(first.objectA == 1);
    CHECK(first.name == "id"); // id first, whatever the table's order
    CHECK(first.valueA.asInt() == 11);
    CHECK(first.valueB.asInt() == 12);

    // Objects taken out of both lists by the noise: the rest compared in their order. Without one of the two
    // swapped objects the lists agree (A 10, 12; B 10, 12); without another they still differ (A 11, 12; B 12, 11).
    Differences none;
    TraceComparison result =
        compareTraces(a.reader, b.reader, noiseOf("where id=11 steps 4-\nwhere id=12 steps 4-\n"), none);

    CHECK(none.count() == 0);
    CHECK(result.objectsTakenOut == 6 * 2 * 2);
    result = compareTraces(a.reader, b.reader, noiseOf("where id=11 steps 4-"), none);
    CHECK(none.count() == 0);
    CHECK(result.objectsTakenOut == 6 * 2);

    Differences some(1);

    compareTraces(a.reader, b.reader, noiseOf("where id=10"), some);
    REQUIRE(some.count() == 1);
    CHECK(some[0].kind == TraceDifferenceKind::ObjectField);
    CHECK(some[0].step == 4);
    CHECK(some[0].objectA == 1); // the place in the whole list
    CHECK(some[0].objectB == 1);
    CHECK(some[0].valueA.asInt() == 11);
    CHECK(some[0].valueB.asInt() == 12);
    CHECK(some[0].name == "id");
}

TEST_CASE("trace compare: one trace shorter, one cut short")
{
    SampleFlight shorter{};

    shorter.steps = 7;

    const Opened a{SampleFlight()};
    const Opened b{shorter};

    REQUIRE(a.ok);
    REQUIRE(b.ok);

    Differences differences;
    const TraceComparison result = compareTraces(a.reader, b.reader, TraceNoise(), differences);

    REQUIRE(differences.count() == 1);
    CHECK(differences[0].kind == TraceDifferenceKind::Length);
    CHECK(differences[0].record == 7);
    CHECK(differences[0].step == 7);
    CHECK(differences[0].countA == 10);
    CHECK(differences[0].countB == 7);
    CHECK(result.records == 7);

    // Cut short at the same length: the end differs, with its reason.
    SampleFlight full{};

    full.steps = 7;

    SampleFlight cut = full;

    cut.end = TraceEnd::CutShort;
    cut.reason = "the game ended the flight";

    const Opened c{full};
    const Opened d{cut};

    REQUIRE(c.ok);
    REQUIRE(d.ok);

    Differences end;

    compareTraces(c.reader, d.reader, TraceNoise(), end);
    REQUIRE(end.count() == 1);
    CHECK(end[0].kind == TraceDifferenceKind::End);
    CHECK(end[0].countA == static_cast<uint32_t>(TraceEnd::Finished));
    CHECK(end[0].countB == static_cast<uint32_t>(TraceEnd::CutShort));
    CHECK(end[0].textB == "the game ended the flight");

    // The other way round: the longer is B.
    Differences longer;

    compareTraces(b.reader, a.reader, TraceNoise(), longer);
    REQUIRE(longer.count() == 1);
    CHECK(longer[0].kind == TraceDifferenceKind::Length);
    CHECK(longer[0].countA == 7);
    CHECK(longer[0].countB == 10);
}

TEST_CASE("trace compare: one more object, another head")
{
    SampleFlight extra{};

    extra.extraFrom = 8;

    const Opened a{SampleFlight()};
    const Opened b{extra};

    REQUIRE(a.ok);
    REQUIRE(b.ok);

    Differences differences;

    compareTraces(a.reader, b.reader, TraceNoise(), differences);
    REQUIRE(differences.count() == 2);
    CHECK(differences[0].kind == TraceDifferenceKind::ObjectCount);
    CHECK(differences[0].step == 8);
    CHECK(differences[0].countA == 3);
    CHECK(differences[0].countB == 4);
    CHECK_FALSE(differences[0].hasA);
    CHECK(differences[0].hasB);
    CHECK(differences[0].objectB == 3);
    CHECK(differences[0].idB.asInt() == 99);
    CHECK(differences[1].step == 9);

    Differences none;

    compareTraces(a.reader, b.reader, noiseOf("where id=99"), none);
    CHECK(none.count() == 0);

    SampleFlight mode{};

    mode.mode = "FM11";
    mode.otherControls = true;
    mode.otherDamageType = true;

    const Opened c{mode};

    REQUIRE(c.ok);

    Differences head;

    compareTraces(a.reader, c.reader, TraceNoise(), head);
    REQUIRE(head.count() == 3);
    CHECK(head[0].kind == TraceDifferenceKind::Property);
    CHECK(head[0].name == "mode");
    CHECK(head[0].textA == "FM15");
    CHECK(head[0].textB == "FM11");
    CHECK(head[1].kind == TraceDifferenceKind::Control);
    CHECK(head[1].index == 1);
    CHECK(head[1].controlA.value == -200);
    CHECK(head[1].controlB.value == -201);
    CHECK(head[2].kind == TraceDifferenceKind::FieldType);
    CHECK(head[2].name == "damage");
    CHECK(head[2].valueA.type == static_cast<uint8_t>(TraceType::I8));
    CHECK(head[2].valueB.type == static_cast<uint8_t>(TraceType::I16));

    // Without the heads: the field's type alone.
    Differences fields;

    compareTraces(a.reader, c.reader, TraceNoise(), fields, UINT32_MAX, false);
    REQUIRE(fields.count() == 1);
    CHECK(fields[0].kind == TraceDifferenceKind::FieldType);
    CHECK(fields[0].name == "damage");
}

TEST_CASE("trace compare: a newer trace's extra fields are not compared")
{
    SampleFlight newer{};

    newer.newer = true;

    const Opened a{SampleFlight()};
    const Opened b{newer};

    REQUIRE(a.ok);
    REQUIRE(b.ok);

    Differences differences;
    const TraceComparison result = compareTraces(a.reader, b.reader, TraceNoise(), differences);

    CHECK(differences.count() == 0);
    CHECK(result.values == 10 * (4 + 3 * 16));

    // A change in the newer trace is still found, by name.
    newer.changeStep = 2;
    newer.changeObject = 2;
    newer.changeBy = -5;

    const Opened c{newer};

    REQUIRE(c.ok);

    Differences changed(1);

    compareTraces(a.reader, c.reader, TraceNoise(), changed);
    REQUIRE(changed.count() == 1);
    CHECK(changed[0].name == "position.x");
    CHECK(changed[0].step == 2);
    CHECK(changed[0].objectA == 2);
    CHECK(changed[0].valueB.asInt() == 2015);
}

TEST_CASE("trace compare: noise leaves a difference out")
{
    SampleFlight changed{};

    changed.changeStep = 6;
    changed.changeObject = 1;
    changed.changeBy = 1;

    const Opened a{SampleFlight()};
    const Opened b{changed};

    REQUIRE(a.ok);
    REQUIRE(b.ok);

    struct Case
    {
        std::string_view noise;
        uint32_t differences;
        uint64_t leftOut;
    };

    const std::array<Case, 10> cases = {{
        {"field position.x", 0, 30},
        {"field position.x steps 6", 0, 3},
        {"field position.x steps 0-5\nfield position.x steps 7-", 1, 27},
        {"field position.x where id=11", 0, 10},
        {"field position.x where id=12", 1, 10},
        {"field position.x where kind=0x65", 0, 10},
        {"steps 6", 0, 0},
        {"steps 5-6", 0, 0},
        {"where side=1", 0, 0},
        {"field random.sim  # a step field\n\n# nothing\n", 1, 10},
    }};

    for (const Case& c : cases)
    {
        Differences differences;
        const TraceComparison result = compareTraces(a.reader, b.reader, noiseOf(c.noise), differences);

        CHECK(differences.count() == c.differences);
        CHECK(result.leftOut == c.leftOut);

        // The same trace twice, its bytes compared at once: the values are counted as one by one.
        Differences none;
        const TraceComparison same = compareTraces(a.reader, a.reader, noiseOf(c.noise), none);

        CHECK(none.count() == 0);
        CHECK(same.leftOut == c.leftOut);
        CHECK(same.values == result.values);
    }

    Differences differences;
    const TraceComparison result = compareTraces(a.reader, b.reader, noiseOf("steps 5-6"), differences);

    CHECK(result.stepsLeftOut == 2);
    CHECK(result.records == 10);
}

TEST_CASE("trace compare: a difference within what the noise tolerates")
{
    for (const int32_t by : {1, -1, 2, -3})
    {
        SampleFlight changed{};

        changed.changeStep = 6;
        changed.changeObject = 1;
        changed.changeBy = by;

        const Opened a{SampleFlight()};
        const Opened b{changed};

        REQUIRE(a.ok);
        REQUIRE(b.ok);

        const auto differs = [&](std::string_view noise)
        {
            Differences differences;
            const TraceComparison result = compareTraces(a.reader, b.reader, noiseOf(noise), differences);

            CHECK(result.leftOut == 0); // still compared
            CHECK(result.tolerated == (differences.count() == 0 ? 1u : 0u));

            return differences.count() != 0;
        };

        const bool one = by == 1 || by == -1;

        CHECK(differs("field position.x where id=11 steps 6 within 1") == !one);
        CHECK(differs("field position.x within 2\nfield position.x within 1") == (by == -3));
        CHECK_FALSE(differs("field position.x within 3"));
        CHECK(differs("field position.x where id=12 within 3")); // another object's
        CHECK(differs("field position.x steps 7- within 3"));    // other steps'
        CHECK(differs("field position.z within 3"));             // another field's
    }
}

TEST_CASE("trace compare: the noise list's text")
{
    TraceNoise noise;

    REQUIRE(noise.parse("# the noise of a flight\n"
                        "field position.x\r\n"
                        "  where id=-1   field damage steps 12-  # a comment\n"
                        "\n"
                        "steps 7\n"
                        "where flags=0xFFFFFFFF\n") == TraceNoiseError::None);
    REQUIRE(noise.count() == 4);
    CHECK(noise.entry(0).field == "position.x");
    CHECK(noise.entry(0).line == 2);
    CHECK_FALSE(noise.entry(0).hasSteps());
    CHECK(noise.entry(1).field == "damage");
    CHECK(noise.entry(1).whereField == "id");
    CHECK(noise.entry(1).whereValue == UINT64_MAX);
    CHECK(noise.entry(1).firstStep == 12);
    CHECK(noise.entry(1).lastStep == UINT32_MAX);
    CHECK(noise.entry(1).line == 3);
    CHECK(noise.entry(2).field.empty());
    CHECK(noise.entry(2).firstStep == 7);
    CHECK(noise.entry(2).lastStep == 7);
    CHECK(noise.entry(3).whereValue == 0xFFFFFFFF);
    CHECK(noise.parse("") == TraceNoiseError::None);
    CHECK(noise.count() == 0);

    struct Bad
    {
        std::string_view text;
        TraceNoiseError error;
        uint32_t line;
    };

    const std::array<Bad, 20> bad = {{
        {"fields x", TraceNoiseError::UnknownWord, 1},
        {"field x\nobject 5", TraceNoiseError::UnknownWord, 2},
        {"field", TraceNoiseError::NoValue, 1},
        {"field x where", TraceNoiseError::NoValue, 1},
        {"field a=b", TraceNoiseError::BadName, 1},
        {"where id", TraceNoiseError::BadWhere, 1},
        {"where id=", TraceNoiseError::BadWhere, 1},
        {"where id=1x", TraceNoiseError::BadWhere, 1},
        {"where id=18446744073709551616", TraceNoiseError::BadWhere, 1},
        {"steps x", TraceNoiseError::BadSteps, 1},
        {"steps 5-4", TraceNoiseError::BadSteps, 1},
        {"steps 4294967296", TraceNoiseError::BadSteps, 1},
        {"field x within", TraceNoiseError::NoValue, 1},
        {"field x within 0", TraceNoiseError::BadWithin, 1},
        {"field x within -1", TraceNoiseError::BadWithin, 1},
        {"where id=1 within 1", TraceNoiseError::BadWithin, 1},
        {"field x within 1 within 2", TraceNoiseError::Twice, 1},
        {"field x field y", TraceNoiseError::Twice, 1},
        {"\n\nsteps 1 steps 2", TraceNoiseError::Twice, 3},
        {"where id=1 where id=2", TraceNoiseError::Twice, 1},
    }};

    for (const Bad& b : bad)
    {
        CHECK(noise.parse(b.text) == b.error);
        CHECK(noise.errorLine() == b.line);
        CHECK(noise.count() == 0);
        CHECK_FALSE(traceNoiseErrorText(b.error).empty());
    }

    static std::array<char, (TraceNoise::kMaxEntries + 1) * 8> many{};
    size_t length = 0;

    for (size_t i = 0; i <= TraceNoise::kMaxEntries; ++i)
    {
        for (const char c : std::string_view("steps 1\n"))
        {
            many[length++] = c;
        }
    }

    CHECK(noise.parse(std::string_view(many.data(), length - 8)) == TraceNoiseError::None);
    CHECK(noise.count() == TraceNoise::kMaxEntries);
    CHECK(noise.parse(std::string_view(many.data(), length)) == TraceNoiseError::TooMany);
    CHECK(noise.errorLine() == TraceNoise::kMaxEntries + 1);
}

TEST_CASE("trace compare: a noise list naming a field neither trace has")
{
    SampleFlight newer{};

    newer.newer = true;

    const Opened a{SampleFlight()};
    const Opened b{newer};

    REQUIRE(a.ok);
    REQUIRE(b.ok);
    CHECK_FALSE(
        traceNoiseUnknownField(noiseOf("field position.x\nfield ammo\nwhere ammo=3\nfield wind"), a.reader, b.reader));
    CHECK(traceNoiseUnknownField(noiseOf("field position.x\nfield positon.y"), a.reader, b.reader) ==
          std::optional<size_t>(1));
    CHECK(traceNoiseUnknownField(noiseOf("where idd=1"), a.reader, b.reader) == std::optional<size_t>(0));
    CHECK(traceNoiseUnknownField(noiseOf("where split=1"), a.reader, b.reader) == std::optional<size_t>(0));

    CHECK(isTraceWriterProperty("writer"));
    CHECK(isTraceWriterProperty("writer.version"));
    CHECK(isTraceWriterProperty("note.anything"));
    CHECK_FALSE(isTraceWriterProperty("writers"));
    CHECK_FALSE(isTraceWriterProperty("mode"));
}
