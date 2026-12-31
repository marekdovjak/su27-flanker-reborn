// The state trace: this project's own binary format of a flight's state, a record per 1/16 s step, written by the
// simulation and by the recorder of the references, compared by tools/trace-diff (.claude/docs/trace.md). The writer
// streams into a caller's sink; the reader takes a trace given whole as bytes, or a block at a time. Reads and writes
// no file itself.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::data
{

#pragma pack(push, 1)
// The file's first 12 bytes.
struct REBORN_PACKED TraceFileHeadRecord
{
    std::array<char, 8> magic; // "REBORNTR"
    uint16_t version;          // the format's version (kTraceVersion)
    uint16_t reserved;         // written 0, not read
};

// The head of every block: its tag and the size of the bytes that follow it.
struct REBORN_PACKED TraceBlockHeadRecord
{
    std::array<char, 4> tag;
    uint32_t size;
};

// The fixed start of the END block; the reason (a string) follows.
struct REBORN_PACKED TraceEndRecord
{
    uint8_t status; // TraceEnd
    uint32_t steps; // the STEP blocks before it
};
#pragma pack(pop)

static_assert(sizeof(TraceFileHeadRecord) == 12);
static_assert(offsetof(TraceFileHeadRecord, magic) == 0);
static_assert(offsetof(TraceFileHeadRecord, version) == 8);
static_assert(offsetof(TraceFileHeadRecord, reserved) == 10);
static_assert(sizeof(TraceBlockHeadRecord) == 8);
static_assert(offsetof(TraceBlockHeadRecord, tag) == 0);
static_assert(offsetof(TraceBlockHeadRecord, size) == 4);
static_assert(sizeof(TraceEndRecord) == 5);
static_assert(offsetof(TraceEndRecord, status) == 0);
static_assert(offsetof(TraceEndRecord, steps) == 1);

// The version this code writes and the only one it reads. Additions an older reader can walk past (a property, a
// field, a block of a new tag, a type of a new code) keep the version.
inline constexpr uint16_t kTraceVersion = 1;
inline constexpr std::array<char, 8> kTraceMagic = {'R', 'E', 'B', 'O', 'R', 'N', 'T', 'R'};
// The longest name of a property, a control or a field.
inline constexpr size_t kTraceMaxName = 63;
// The most fields of a table (the step fields, the object fields) this code reads and writes.
inline constexpr size_t kTraceMaxFields = 256;

// The types of a field's value, little-endian; the floating ones are IEEE 754 and compared by their bits.
enum class TraceType : uint8_t
{
    I8 = 1,
    U8 = 2,
    I16 = 3,
    U16 = 4,
    I32 = 5,
    U32 = 6,
    I64 = 7,
    U64 = 8,
    F32 = 9,
    F64 = 10,
};

// The size of a type's value; 0 for a code this code does not know (its fields carry their size).
size_t traceTypeSize(uint8_t type);
// "i32", ...; "?" for a code this code does not know.
std::string_view traceTypeName(uint8_t type);

// A name of a property, a control or a field: 1 to 63 of A-Z a-z 0-9 . _ -
bool isTraceName(std::string_view name);

enum class TraceEnd : uint8_t
{
    Unfinished = 0, // no END block: the writer stopped without ending the trace
    Finished = 1,   // the flight's end: the track's end, the script's last step
    CutShort = 2,   // the program ended the flight early (the game ended it, a fault, a hang), its reason given
};

// The property keys the format requires (trace.md "The head").
inline constexpr std::string_view kTraceWriter = "writer";
inline constexpr std::string_view kTraceFlight = "flight";
inline constexpr std::string_view kTraceFlightFile = "flight.file";
inline constexpr std::string_view kTraceMode = "mode";
inline constexpr std::string_view kTraceSplit = "split";

struct TraceProperty
{
    std::string_view key;
    std::string_view value;
};

// A scripted control: from the start of `step` on, the input `control` has `value`.
struct TraceControl
{
    uint32_t step = 0;
    std::string_view control;
    int32_t value = 0;
};

// A field of a table as the trace's head names it, with its place in the table's record.
struct TraceField
{
    std::string_view name;
    uint8_t type = 0;
    uint8_t size = 0;
    uint16_t offset = 0;
};

// A field's value in a record.
struct TraceValue
{
    uint8_t type = 0;
    std::span<const uint8_t> bytes;

    bool isInteger() const;
    bool isSigned() const;
    bool isFloat() const;
    // The first 8 bytes, little-endian.
    uint64_t bits() const;
    // An integer sign- or zero-extended as its type says; the bits for any other type.
    int64_t asInt() const;
    float asFloat() const;
    double asDouble() const;
};

// The same type, size and bytes.
bool sameTraceValue(const TraceValue& a, const TraceValue& b);
TraceValue traceValue(const TraceField& field, std::span<const uint8_t> record);

enum class TraceError : uint8_t
{
    None,
    NoHead,           // shorter than the file's head
    NotTrace,         // no "REBORNTR"
    UnknownVersion,   // a version this code does not read
    BlockCutShort,    // the file ends inside a block's head or its bytes
    NoHeadBlock,      // the first block is not HEAD
    BadProperty,      // the properties cut short, a key that is no name, a key twice
    MissingProperty,  // a property the format requires is not there
    BadPropertyValue, // flight, mode or split with a value the format does not know
    BadControls,      // the controls cut short, a control that is no name, steps going back
    BadFields,        // the fields cut short, a name that is no name or twice, size 0, a known type of another size
    TooManyFields,    // more fields in a table than kTraceMaxFields
    MisplacedBlock,   // CTRL or FLDS twice or after a step; a step or END before FLDS
    MissingFields,    // no FLDS
    StepSize,         // a step's bytes are not its fields' and objects'
    StepNumber,       // a step's number is not one more than the step's before
    BadEnd,           // END cut short, its status unknown, its count of steps not the trace's
    AfterEnd,         // bytes after END
};

std::string_view traceErrorText(TraceError error);

// A record of the trace: a step's number, its step fields' values and its objects' values one after another.
struct TraceStep
{
    uint32_t number = 0;
    std::span<const uint8_t> values;
    uint32_t objectCount = 0;
    uint16_t objectSize = 0;
    std::span<const uint8_t> objects;

    // The object's record (index < objectCount).
    std::span<const uint8_t> object(uint32_t index) const
    {
        return objects.subspan(static_cast<size_t>(index) * objectSize, objectSize);
    }
};

// Walks the records of an opened trace in their order.
class TraceCursor
{
public:
    // The next record; false after the last.
    bool next(TraceStep& step);

private:
    friend class TraceReader;
    std::span<const uint8_t> trace_;
    size_t offset_ = 0;
    size_t end_ = 0;
    uint16_t stepSize_ = 0;
    uint16_t objectSize_ = 0;
};

// One table of fields (the step fields or the object fields).
class TraceFieldTable
{
public:
    uint16_t count() const
    {
        return count_;
    }

    const TraceField& field(size_t index) const
    {
        return fields_[index];
    }

    // The size of the table's record.
    uint16_t recordSize() const
    {
        return recordSize_;
    }

    std::optional<size_t> find(std::string_view name) const;

private:
    friend class TraceReader;
    std::array<TraceField, kTraceMaxFields> fields_{};
    uint16_t count_ = 0;
    uint16_t recordSize_ = 0;
};

class TraceReader
{
public:
    // The trace in the bytes, its head read and every block checked; on an error it stays closed and errorOffset()
    // names the byte where the block or part found wrong starts. The bytes must live while the reader is open.
    TraceError open(std::span<const uint8_t> trace);
    // The same a block at a time, for a trace too large to hold or one still being written: begin with the file's head,
    // then each block in its order, then finish; the first error closes the reader. The bytes of every block but a step
    // must live while the reader is used; a step's (step(), after its add) only while the step is. No steps() then.
    TraceError begin(std::span<const uint8_t> fileHead);
    TraceError add(const TraceBlockHeadRecord& head, std::span<const uint8_t> block);
    // The trace's end; `bytesLeft`: the bytes after the last whole block (a block cut short).
    TraceError finish(size_t bytesLeft = 0);
    // The record in a block just added; false for a block that is no step.
    bool step(const TraceBlockHeadRecord& head, std::span<const uint8_t> block, TraceStep& step) const;
    void close();

    bool isOpen() const
    {
        return open_;
    }

    // The version in the file's head (also after UnknownVersion).
    uint16_t version() const
    {
        return version_;
    }

    size_t errorOffset() const
    {
        return errorOffset_;
    }

    uint16_t propertyCount() const
    {
        return propertyCount_;
    }

    TraceProperty property(uint16_t index) const;
    std::optional<std::string_view> property(std::string_view key) const;

    uint32_t controlCount() const
    {
        return controlCount_;
    }

    TraceControl control(uint32_t index) const;

    const TraceFieldTable& stepFields() const
    {
        return stepFields_;
    }

    const TraceFieldTable& objectFields() const
    {
        return objectFields_;
    }

    // The records (STEP blocks; those so far while blocks are added) and the first one's step number (0 without
    // records).
    uint32_t stepCount() const
    {
        return stepCount_;
    }

    uint32_t firstStep() const
    {
        return firstStep_;
    }

    TraceEnd end() const
    {
        return end_;
    }

    std::string_view endReason() const
    {
        return endReason_;
    }

    TraceCursor steps() const;

private:
    TraceError fail(TraceError error, size_t offset);
    TraceError readHead(std::span<const uint8_t> block, size_t offset);
    TraceError readControls(std::span<const uint8_t> block, size_t offset);
    TraceError readFields(std::span<const uint8_t> block, size_t offset);

    std::span<const uint8_t> trace_;
    std::span<const uint8_t> properties_; // the HEAD block's entries
    std::span<const uint8_t> controls_;   // the CTRL block's entries
    TraceFieldTable stepFields_;
    TraceFieldTable objectFields_;
    size_t offset_ = 0; // where the next block starts
    size_t firstBlock_ = 0;
    size_t endOffset_ = 0; // where the steps' blocks end (END's start or the file's end)
    size_t errorOffset_ = 0;
    uint32_t controlCount_ = 0;
    uint32_t stepCount_ = 0;
    uint32_t firstStep_ = 0;
    uint16_t propertyCount_ = 0;
    uint16_t version_ = 0;
    TraceEnd end_ = TraceEnd::Unfinished;
    std::string_view endReason_;
    bool haveControls_ = false;
    bool haveFields_ = false;
    bool haveEnd_ = false;
    bool open_ = false;
};

// Where the writer's bytes go: a file of the platform's, the recorder's own stream, a buffer.
class TraceSink
{
public:
    // All the bytes written, or false.
    virtual bool write(std::span<const uint8_t> bytes) = 0;

protected:
    ~TraceSink() = default;
};

// A sink into a caller's buffer; a write that does not fit fails and writes nothing.
class TraceBufferSink final : public TraceSink
{
public:
    explicit TraceBufferSink(std::span<uint8_t> buffer) : buffer_(buffer) {}
    bool write(std::span<const uint8_t> bytes) override;

    std::span<const uint8_t> written() const
    {
        return std::span<const uint8_t>(buffer_.data(), size_);
    }

private:
    std::span<uint8_t> buffer_;
    size_t size_ = 0;
};

// A field the writer is given: its type and, for a type this code does not know, its size (0: the type's own).
struct TraceFieldSpec
{
    std::string_view name;
    TraceType type = TraceType::I32;
    uint8_t size = 0;
};

// What the head of a trace holds, given to the writer.
struct TraceHeadSpec
{
    std::span<const TraceProperty> properties;
    std::span<const TraceControl> controls;
    std::span<const TraceFieldSpec> stepFields;
    std::span<const TraceFieldSpec> objectFields;
};

// The values of one record (the step's or an object's), set by field index; they stay until set again.
class TraceRecordValues
{
public:
    // The largest record this code writes.
    static constexpr size_t kMaxSize = 1024;

    // An integer field: the value's low bytes (wrapped to the type).
    bool setInt(size_t field, int64_t value);
    bool setFloat(size_t field, float value);
    bool setDouble(size_t field, double value);
    // Any field: exactly its size's bytes.
    bool setBytes(size_t field, std::span<const uint8_t> bytes);

    std::span<const uint8_t> bytes() const
    {
        return std::span<const uint8_t>(bytes_.data(), size_);
    }

private:
    friend class TraceWriter;
    bool put(size_t field, uint64_t bits, bool integer, uint8_t type);

    std::array<uint8_t, kTraceMaxFields> types_{};
    std::array<uint8_t, kTraceMaxFields> sizes_{};
    std::array<uint16_t, kTraceMaxFields> offsets_{};
    std::array<uint8_t, kMaxSize> bytes_{};
    uint16_t count_ = 0;
    uint16_t size_ = 0;
};

enum class TraceWriteError : uint8_t
{
    None,
    SinkFailed,       // the sink took not all the bytes
    BadProperty,      // a key that is no name, a key twice, a value longer than 65535 bytes
    MissingProperty,  // a property the format requires
    BadPropertyValue, // flight, mode or split with a value the format does not know
    BadControls,      // a control that is no name, steps going back
    BadFields,        // a name that is no name or twice, a type of the wrong size
    TooManyFields,    // more fields than kTraceMaxFields, or a record larger than TraceRecordValues::kMaxSize
    OutOfOrder,       // a call in the wrong place: a step before begin, an object outside a step, ...
    StepNumber,       // a step's number not one more than the step's before
    ObjectCount,      // more or fewer objects than the step said
    TooLarge,         // a step's block over 4 GB, a reason over 65535 bytes
};

std::string_view traceWriteErrorText(TraceWriteError error);

// Writes a trace into a sink as it goes: begin, then per step beginStep, writeObject for each object and endStep, then
// finish. The step's values are set before beginStep, each object's before its writeObject. The first error stays:
// every later call returns it.
class TraceWriter
{
public:
    explicit TraceWriter(TraceSink& sink) : sink_(sink) {}

    // The file's head, the HEAD, CTRL and FLDS blocks.
    TraceWriteError begin(const TraceHeadSpec& head);

    TraceRecordValues& stepValues()
    {
        return stepValues_;
    }

    TraceRecordValues& objectValues()
    {
        return objectValues_;
    }

    // The step's block head, its number, the step's values and the count of its objects.
    TraceWriteError beginStep(uint32_t number, uint32_t objectCount);
    // The object's values as the step's next object.
    TraceWriteError writeObject();
    TraceWriteError endStep();
    // The END block with its reason (why a run was cut short; may be empty).
    TraceWriteError finish(TraceEnd end, std::string_view reason = {});

    TraceWriteError error() const
    {
        return error_;
    }

    uint32_t stepCount() const
    {
        return stepCount_;
    }

private:
    enum class State : uint8_t
    {
        Idle,
        Steps,
        InStep,
        Finished,
    };

    TraceWriteError fail(TraceWriteError error);
    bool put(std::span<const uint8_t> bytes);
    bool putBlockHead(std::string_view tag, uint32_t size);
    bool put8(uint8_t value);
    bool put16(uint16_t value);
    bool put32(uint32_t value);
    bool putString(std::string_view text);
    TraceWriteError layout(std::span<const TraceFieldSpec> fields, TraceRecordValues& values);

    TraceSink& sink_;
    TraceRecordValues stepValues_;
    TraceRecordValues objectValues_;
    TraceWriteError error_ = TraceWriteError::None;
    State state_ = State::Idle;
    uint32_t stepCount_ = 0;
    uint32_t nextStep_ = 0;
    uint32_t objectsLeft_ = 0;
};

} // namespace reborn::data
