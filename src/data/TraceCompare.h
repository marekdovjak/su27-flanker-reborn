// Two state traces compared step by step, object by object and field by field, a flight's noise left out: the
// heart of tools/trace-diff, portable so the simulation's own tests can compare too (.claude/docs/trace.md
// "Comparing two traces", "The noise list").
#pragma once

#include "data/Trace.h"

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

namespace reborn::data
{

// A line of a noise list: what it leaves out. A line with a field leaves out that field's values (of the objects
// `where` matches, at the steps given); a line with `where` and no field takes the matching objects out of both
// lists; a line with only steps leaves those steps out. A field's line with `within` compares its values still, a
// difference up to that much taken as none.
struct TraceNoiseEntry
{
    std::string_view field;      // empty: no field
    std::string_view whereField; // empty: no where
    uint64_t whereValue = 0;     // as the field's type reads it, sign- or zero-extended, in 64 bits
    uint32_t firstStep = 0;
    uint32_t lastStep = UINT32_MAX;
    uint32_t within = 0; // an integer field's difference tolerated; 0: the values are left out
    uint32_t line = 0;

    bool hasSteps() const
    {
        return firstStep != 0 || lastStep != UINT32_MAX;
    }

    bool atStep(uint32_t step) const
    {
        return step >= firstStep && step <= lastStep;
    }
};

enum class TraceNoiseError : uint8_t
{
    None,
    UnknownWord, // a word that is not field, where, steps or within
    NoValue,     // a word without its value
    BadName,     // a field's name that is no name
    BadWhere,    // where without NAME=VALUE, or a value that is no number
    BadSteps,    // steps that are no A, A-B or A-
    BadWithin,   // within that is no number from 1, or in a line without a field
    Twice,       // a word twice in a line
    TooMany,     // more lines than TraceNoise::kMaxEntries
};

std::string_view traceNoiseErrorText(TraceNoiseError error);

// A flight's noise list, read from its text (`#` starts a comment; trace.md "The noise list"). The text must live as
// long as the list.
class TraceNoise
{
public:
    static constexpr size_t kMaxEntries = 128;

    TraceNoiseError parse(std::string_view text);

    size_t count() const
    {
        return count_;
    }

    const TraceNoiseEntry& entry(size_t index) const
    {
        return entries_[index];
    }

    // The line of the error (from 1).
    uint32_t errorLine() const
    {
        return errorLine_;
    }

private:
    std::array<TraceNoiseEntry, kMaxEntries> entries_{};
    size_t count_ = 0;
    uint32_t errorLine_ = 0;
};

// The first entry naming a field (or a where's field) that neither trace has: a noise list for another flight or a
// typo. Its index, or nothing.
std::optional<size_t> traceNoiseUnknownField(const TraceNoise& noise, const TraceReader& a, const TraceReader& b);

// The properties not compared: who wrote the trace and notes (`writer`, `writer.*`, `note.*`).
bool isTraceWriterProperty(std::string_view key);

enum class TraceDifferenceKind : uint8_t
{
    Property,    // a property of the flight: `name`, `textA`/`textB` where `hasA`/`hasB`
    Control,     // the scripted controls: the entry `index`, `controlA`/`controlB` where `hasA`/`hasB`
    FieldType,   // a field `name` both name, of other types: `valueA.type`/`valueB.type`, `countA`/`countB` the sizes
    StepNumber,  // the record `record` has other step numbers: `countA`/`countB`
    StepField,   // a step field's value
    ObjectField, // an object field's value: the objects `objectA`/`objectB` in their lists
    ObjectCount, // one list has more objects (those left in by the noise): `countA`/`countB`; the first extra is
                 // `objectA` or `objectB`, its id `idA` or `idB`
    Length,      // one trace has more records: `countA`/`countB` the records; `step` the first extra's number
    End,         // the same records, another end: `countA`/`countB` the TraceEnd, `textA`/`textB` the reasons
};

struct TraceDifference
{
    TraceDifferenceKind kind = TraceDifferenceKind::Property;
    uint32_t record = 0; // the record's place in both traces
    uint32_t step = 0;   // its step number (A's)
    uint32_t index = 0;  // of a control
    uint32_t objectA = 0;
    uint32_t objectB = 0;
    uint32_t countA = 0;
    uint32_t countB = 0;
    std::string_view name;
    std::string_view textA;
    std::string_view textB;
    bool hasA = true;
    bool hasB = true;
    TraceValue valueA;
    TraceValue valueB;
    TraceValue idA; // the objects' `id`, when their traces have it
    TraceValue idB;
    TraceControl controlA;
    TraceControl controlB;
};

// Takes the differences in order; false stops the comparison.
class TraceDifferenceSink
{
public:
    virtual bool difference(const TraceDifference& difference) = 0;

protected:
    ~TraceDifferenceSink() = default;
};

struct TraceComparison
{
    uint32_t records = 0;         // compared (those of both traces)
    uint64_t values = 0;          // compared
    uint64_t leftOut = 0;         // values the noise left out
    uint64_t tolerated = 0;       // values compared that differ by no more than the noise's `within`
    uint64_t objectsTakenOut = 0; // objects the noise took out of their lists
    uint32_t stepsLeftOut = 0;    // records the noise left out whole
    uint32_t differences = 0;     // given to the sink
};

// Gives a trace's records to the comparison in their order: a trace held whole, or one read as it comes, whose reader
// is given each block (TraceReader::begin, add, finish).
class TraceSteps
{
public:
    // The next record, good until the next call; false after the last.
    virtual bool next(TraceStep& step) = 0;
    // The rest of the records passed by, so that the reader knows how many there are and the end.
    virtual void toEnd() = 0;

protected:
    ~TraceSteps() = default;
};

// The heads, then each record of both in order: the step number, the step fields, the objects in their order (the
// field `id` first, then the fields in A's order; a field only one trace has is not compared), the count of objects;
// then the length and the end. Every difference goes to the sink until it says stop. The noise must have passed
// traceNoiseUnknownField. With `until`, the records of steps from `until` on are not compared, nor the end when either
// trace goes on to such a step (a trace that ends before `until` while the other has a record before it still
// differs in its length). Without `heads` the heads' properties and scripted controls are not compared (the types of
// the fields still are): a flight against the same flight from other files (a mission flown and its track played).
TraceComparison compareTraces(const TraceReader& a, const TraceReader& b, const TraceNoise& noise,
                              TraceDifferenceSink& sink, uint32_t until = UINT32_MAX, bool heads = true);
// The same with the records from elsewhere than the readers, which need the heads alone so far (every block before the
// first step added).
TraceComparison compareTraces(const TraceReader& a, TraceSteps& stepsA, const TraceReader& b, TraceSteps& stepsB,
                              const TraceNoise& noise, TraceDifferenceSink& sink, uint32_t until = UINT32_MAX,
                              bool heads = true);

} // namespace reborn::data
