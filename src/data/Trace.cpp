#include "data/Trace.h"

#include <bit>
#include <initializer_list>

namespace reborn::data
{

namespace
{
constexpr std::string_view kTagHead = "HEAD";
constexpr std::string_view kTagControls = "CTRL";
constexpr std::string_view kTagFields = "FLDS";
constexpr std::string_view kTagStep = "STEP";
constexpr std::string_view kTagEnd = "END ";

constexpr size_t kFileHeadSize = sizeof(TraceFileHeadRecord);
constexpr size_t kBlockHeadSize = sizeof(TraceBlockHeadRecord);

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

bool isTag(const std::array<char, 4>& tag, std::string_view name)
{
    return tag[0] == name[0] && tag[1] == name[1] && tag[2] == name[2] && tag[3] == name[3];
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

    std::string_view string()
    {
        const uint16_t length = u16();

        if (!ok_ || bytes_.size() - position_ < length)
        {
            ok_ = false;
            return {};
        }

        const std::string_view text(reinterpret_cast<const char*>(bytes_.data() + position_), length);

        position_ += length;

        return text;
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

// A STEP block's record.
TraceStep stepOf(std::span<const uint8_t> block, uint16_t stepSize, uint16_t objectSize)
{
    TraceStep step;
    Parts parts(block);

    step.number = parts.u32();
    step.values = block.subspan(4, stepSize);

    Parts count(block.subspan(4 + static_cast<size_t>(stepSize)));

    step.objectCount = count.u32();
    step.objectSize = objectSize;
    step.objects = block.subspan(8 + static_cast<size_t>(stepSize));

    return step;
}

// none, clock or forced N: N the step's 1/128 s part, 0..7 (trace.md "HEAD: the properties").
bool isSplit(std::string_view value)
{
    if (value == "none" || value == "clock")
    {
        return true;
    }

    constexpr std::string_view kForced = "forced ";

    return value.size() == kForced.size() + 1 && value.substr(0, kForced.size()) == kForced &&
           value[kForced.size()] >= '0' && value[kForced.size()] <= '7';
}

// The values the format knows for the properties it requires; any value for any other key.
bool isPropertyValue(std::string_view key, std::string_view value)
{
    if (key == kTraceFlight)
    {
        return value == "track" || value == "mission";
    }

    if (key == kTraceMode)
    {
        return value == "FM10" || value == "FM11" || value == "FM12" || value == "FM15";
    }

    if (key == kTraceSplit)
    {
        return isSplit(value);
    }

    if (key == kTraceWriter || key == kTraceFlightFile)
    {
        return !value.empty();
    }

    return true;
}

constexpr std::array<std::string_view, 5> kRequired = {kTraceWriter, kTraceFlight, kTraceFlightFile, kTraceMode,
                                                       kTraceSplit};

// The bit of a required key (0 for any other).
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

} // namespace

size_t traceTypeSize(uint8_t type)
{
    switch (static_cast<TraceType>(type))
    {
    case TraceType::I8:
    case TraceType::U8:
        return 1;
    case TraceType::I16:
    case TraceType::U16:
        return 2;
    case TraceType::I32:
    case TraceType::U32:
    case TraceType::F32:
        return 4;
    case TraceType::I64:
    case TraceType::U64:
    case TraceType::F64:
        return 8;
    }

    return 0;
}

std::string_view traceTypeName(uint8_t type)
{
    switch (static_cast<TraceType>(type))
    {
    case TraceType::I8:
        return "i8";
    case TraceType::U8:
        return "u8";
    case TraceType::I16:
        return "i16";
    case TraceType::U16:
        return "u16";
    case TraceType::I32:
        return "i32";
    case TraceType::U32:
        return "u32";
    case TraceType::I64:
        return "i64";
    case TraceType::U64:
        return "u64";
    case TraceType::F32:
        return "f32";
    case TraceType::F64:
        return "f64";
    }

    return "?";
}

bool isTraceName(std::string_view name)
{
    if (name.empty() || name.size() > kTraceMaxName)
    {
        return false;
    }

    for (const char c : name)
    {
        const bool letter = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
        const bool digit = c >= '0' && c <= '9';

        if (!letter && !digit && c != '.' && c != '_' && c != '-')
        {
            return false;
        }
    }

    return true;
}

bool TraceValue::isInteger() const
{
    return type >= static_cast<uint8_t>(TraceType::I8) && type <= static_cast<uint8_t>(TraceType::U64);
}

bool TraceValue::isSigned() const
{
    return isInteger() && (type % 2) == 1;
}

bool TraceValue::isFloat() const
{
    return type == static_cast<uint8_t>(TraceType::F32) || type == static_cast<uint8_t>(TraceType::F64);
}

uint64_t TraceValue::bits() const
{
    uint64_t value = 0;

    for (size_t i = 0; i < bytes.size() && i < 8; ++i)
    {
        value |= static_cast<uint64_t>(bytes[i]) << (8 * i);
    }

    return value;
}

int64_t TraceValue::asInt() const
{
    const uint64_t value = bits();

    if (isSigned() && bytes.size() < 8)
    {
        const uint32_t width = static_cast<uint32_t>(bytes.size()) * 8;
        const uint64_t sign = uint64_t{1} << (width - 1);

        // Sign-extended without a shift of a negative number: (x ^ sign) - sign.
        return static_cast<int64_t>((value ^ sign) - sign);
    }

    return static_cast<int64_t>(value);
}

float TraceValue::asFloat() const
{
    return std::bit_cast<float>(static_cast<uint32_t>(bits()));
}

double TraceValue::asDouble() const
{
    return std::bit_cast<double>(bits());
}

bool sameTraceValue(const TraceValue& a, const TraceValue& b)
{
    if (a.type != b.type || a.bytes.size() != b.bytes.size())
    {
        return false;
    }

    for (size_t i = 0; i < a.bytes.size(); ++i)
    {
        if (a.bytes[i] != b.bytes[i])
        {
            return false;
        }
    }

    return true;
}

TraceValue traceValue(const TraceField& field, std::span<const uint8_t> record)
{
    TraceValue value;

    value.type = field.type;
    value.bytes = record.subspan(field.offset, field.size);

    return value;
}

std::string_view traceErrorText(TraceError error)
{
    switch (error)
    {
    case TraceError::None:
        return "no error";
    case TraceError::NoHead:
        return "shorter than a trace's head";
    case TraceError::NotTrace:
        return "not a trace (no REBORNTR)";
    case TraceError::UnknownVersion:
        return "a trace of a version this program does not read";
    case TraceError::BlockCutShort:
        return "a block is cut short";
    case TraceError::NoHeadBlock:
        return "the first block is not HEAD";
    case TraceError::BadProperty:
        return "a property of the head is damaged or twice";
    case TraceError::MissingProperty:
        return "a property the format requires is missing";
    case TraceError::BadPropertyValue:
        return "flight, mode or split has a value the format does not know";
    case TraceError::BadControls:
        return "the scripted controls are damaged";
    case TraceError::BadFields:
        return "the fields are damaged";
    case TraceError::TooManyFields:
        return "more fields than this program reads";
    case TraceError::MisplacedBlock:
        return "a block out of its place";
    case TraceError::MissingFields:
        return "no fields (FLDS)";
    case TraceError::StepSize:
        return "a step's size is not its fields' and objects'";
    case TraceError::StepNumber:
        return "a step's number does not follow the step's before";
    case TraceError::BadEnd:
        return "the end (END) is damaged";
    case TraceError::AfterEnd:
        return "bytes after the end";
    }

    return "unknown error";
}

std::optional<size_t> TraceFieldTable::find(std::string_view name) const
{
    for (size_t i = 0; i < count_; ++i)
    {
        if (fields_[i].name == name)
        {
            return i;
        }
    }

    return std::nullopt;
}

bool TraceCursor::next(TraceStep& step)
{
    while (offset_ < end_)
    {
        const TraceBlockHeadRecord head = readRecord<TraceBlockHeadRecord>(trace_.subspan(offset_));
        const std::span<const uint8_t> block = trace_.subspan(offset_ + kBlockHeadSize, head.size);

        offset_ += kBlockHeadSize + head.size;

        if (!isTag(head.tag, kTagStep))
        {
            continue; // a block of a tag this code does not know (checked by open)
        }

        step = stepOf(block, stepSize_, objectSize_);

        return true;
    }

    return false;
}

TraceError TraceReader::fail(TraceError error, size_t offset)
{
    const uint16_t version = version_;

    close();
    version_ = version;
    errorOffset_ = offset;

    return error;
}

void TraceReader::close()
{
    *this = TraceReader();
}

TraceError TraceReader::readHead(std::span<const uint8_t> block, size_t offset)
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
            return fail(TraceError::BadProperty, offset);
        }

        // A key twice: compared with the keys before it.
        Parts earlier(block.subspan(2));

        for (uint16_t j = 0; j < i; ++j)
        {
            const std::string_view before = earlier.string();

            earlier.string();

            if (before == key)
            {
                return fail(TraceError::BadProperty, offset);
            }
        }

        if (!isPropertyValue(key, value))
        {
            return fail(TraceError::BadPropertyValue, offset);
        }

        required |= requiredBit(key);
    }

    if (!parts.atEnd())
    {
        return fail(TraceError::BadProperty, offset);
    }

    if (required != kAllRequired)
    {
        return fail(TraceError::MissingProperty, offset);
    }

    properties_ = block.subspan(2);
    propertyCount_ = count;

    return TraceError::None;
}

TraceError TraceReader::readControls(std::span<const uint8_t> block, size_t offset)
{
    Parts parts(block);
    const uint32_t count = parts.u32();
    uint32_t lastStep = 0;

    for (uint32_t i = 0; i < count && parts.ok(); ++i)
    {
        const uint32_t step = parts.u32();

        parts.u32();

        const std::string_view control = parts.string();

        if (!parts.ok() || !isTraceName(control) || step < lastStep)
        {
            return fail(TraceError::BadControls, offset);
        }

        lastStep = step;
    }

    if (!parts.atEnd())
    {
        return fail(TraceError::BadControls, offset);
    }

    controls_ = block.subspan(4);
    controlCount_ = count;

    return TraceError::None;
}

TraceError TraceReader::readFields(std::span<const uint8_t> block, size_t offset)
{
    Parts parts(block);

    for (TraceFieldTable* table : {&stepFields_, &objectFields_})
    {
        const uint16_t count = parts.u16();

        if (count > kTraceMaxFields)
        {
            return fail(TraceError::TooManyFields, offset);
        }

        uint32_t size = 0;

        for (uint16_t i = 0; i < count; ++i)
        {
            TraceField field;

            field.name = parts.string();
            field.type = parts.u8();
            field.size = parts.u8();

            const size_t known = traceTypeSize(field.type);

            if (!parts.ok() || !isTraceName(field.name) || field.size == 0 || (known != 0 && known != field.size))
            {
                return fail(TraceError::BadFields, offset);
            }

            for (uint16_t j = 0; j < i; ++j)
            {
                if (table->fields_[j].name == field.name)
                {
                    return fail(TraceError::BadFields, offset);
                }
            }

            field.offset = static_cast<uint16_t>(size);
            size += field.size;
            table->fields_[i] = field;
        }

        table->count_ = count;
        table->recordSize_ = static_cast<uint16_t>(size); // at most kTraceMaxFields fields of 255 bytes
    }

    if (!parts.atEnd())
    {
        return fail(TraceError::BadFields, offset);
    }

    return TraceError::None;
}

TraceError TraceReader::open(std::span<const uint8_t> trace)
{
    TraceError error = begin(trace.first(trace.size() < kFileHeadSize ? trace.size() : kFileHeadSize));

    while (error == TraceError::None && trace.size() - offset_ >= kBlockHeadSize)
    {
        const TraceBlockHeadRecord head = readRecord<TraceBlockHeadRecord>(trace.subspan(offset_));

        if (trace.size() - offset_ - kBlockHeadSize < head.size)
        {
            break;
        }

        error = add(head, trace.subspan(offset_ + kBlockHeadSize, head.size));
    }

    if (error == TraceError::None)
    {
        error = finish(trace.size() - offset_);
    }

    if (error == TraceError::None)
    {
        trace_ = trace;
    }

    return error;
}

TraceError TraceReader::begin(std::span<const uint8_t> fileHead)
{
    close();

    if (fileHead.size() < kFileHeadSize)
    {
        return fail(TraceError::NoHead, 0);
    }

    const TraceFileHeadRecord head = readRecord<TraceFileHeadRecord>(fileHead);

    if (head.magic != kTraceMagic)
    {
        return fail(TraceError::NotTrace, 0);
    }

    version_ = head.version;

    if (head.version != kTraceVersion)
    {
        return fail(TraceError::UnknownVersion, 8);
    }

    offset_ = kFileHeadSize;

    return TraceError::None;
}

TraceError TraceReader::add(const TraceBlockHeadRecord& head, std::span<const uint8_t> block)
{
    const size_t offset = offset_;

    if (haveEnd_)
    {
        return fail(TraceError::AfterEnd, offset);
    }

    const bool first = offset == kFileHeadSize;

    if (first != isTag(head.tag, kTagHead))
    {
        return fail(first ? TraceError::NoHeadBlock : TraceError::MisplacedBlock, offset);
    }

    TraceError error = TraceError::None;

    if (first)
    {
        error = readHead(block, offset);
    }
    else if (isTag(head.tag, kTagControls))
    {
        if (haveControls_ || stepCount_ != 0)
        {
            return fail(TraceError::MisplacedBlock, offset);
        }

        haveControls_ = true;
        error = readControls(block, offset);
    }
    else if (isTag(head.tag, kTagFields))
    {
        if (haveFields_ || stepCount_ != 0)
        {
            return fail(TraceError::MisplacedBlock, offset);
        }

        haveFields_ = true;
        error = readFields(block, offset);
        firstBlock_ = offset;
    }
    else if (isTag(head.tag, kTagStep))
    {
        if (!haveFields_)
        {
            return fail(TraceError::MisplacedBlock, offset);
        }

        Parts parts(block);
        const uint32_t number = parts.u32();
        const uint64_t fixed = 8 + static_cast<uint64_t>(stepFields_.recordSize());

        if (block.size() < fixed)
        {
            return fail(TraceError::StepSize, offset);
        }

        Parts countPart(block.subspan(4 + static_cast<size_t>(stepFields_.recordSize())));
        const uint32_t objects = countPart.u32();

        if (block.size() != fixed + static_cast<uint64_t>(objects) * objectFields_.recordSize())
        {
            return fail(TraceError::StepSize, offset);
        }

        if (stepCount_ == 0)
        {
            firstStep_ = number;
        }
        else if (number != firstStep_ + stepCount_ || number == 0)
        {
            return fail(TraceError::StepNumber, offset);
        }

        if (stepCount_ == UINT32_MAX)
        {
            return fail(TraceError::StepNumber, offset);
        }

        ++stepCount_;
    }
    else if (isTag(head.tag, kTagEnd))
    {
        if (!haveFields_)
        {
            return fail(TraceError::MisplacedBlock, offset);
        }

        if (block.size() < sizeof(TraceEndRecord))
        {
            return fail(TraceError::BadEnd, offset);
        }

        const TraceEndRecord end = readRecord<TraceEndRecord>(block);
        Parts reason(block.subspan(sizeof(TraceEndRecord)));

        endReason_ = reason.string();

        if (!reason.atEnd() || end.steps != stepCount_ ||
            (end.status != static_cast<uint8_t>(TraceEnd::Finished) &&
             end.status != static_cast<uint8_t>(TraceEnd::CutShort)))
        {
            return fail(TraceError::BadEnd, offset);
        }

        end_ = static_cast<TraceEnd>(end.status);
        endOffset_ = offset;
        haveEnd_ = true;
    }

    // Any other tag: a block of a later addition, walked past.
    if (error == TraceError::None)
    {
        offset_ = offset + kBlockHeadSize + block.size();
    }

    return error;
}

TraceError TraceReader::finish(size_t bytesLeft)
{
    if (bytesLeft != 0)
    {
        return fail(haveEnd_ ? TraceError::AfterEnd : TraceError::BlockCutShort, offset_);
    }

    if (propertyCount_ == 0)
    {
        return fail(TraceError::NoHeadBlock, kFileHeadSize);
    }

    if (!haveFields_)
    {
        return fail(TraceError::MissingFields, offset_);
    }

    if (!haveEnd_)
    {
        endOffset_ = offset_;
    }

    open_ = true;

    return TraceError::None;
}

bool TraceReader::step(const TraceBlockHeadRecord& head, std::span<const uint8_t> block, TraceStep& step) const
{
    if (!isTag(head.tag, kTagStep))
    {
        return false;
    }

    step = stepOf(block, stepFields_.recordSize(), objectFields_.recordSize());

    return true;
}

TraceProperty TraceReader::property(uint16_t index) const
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

std::optional<std::string_view> TraceReader::property(std::string_view key) const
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

TraceControl TraceReader::control(uint32_t index) const
{
    Parts parts(controls_);
    TraceControl control;

    for (uint32_t i = 0; i <= index; ++i)
    {
        control.step = parts.u32();
        control.value = static_cast<int32_t>(parts.u32());
        control.control = parts.string();
    }

    return control;
}

TraceCursor TraceReader::steps() const
{
    TraceCursor cursor;

    cursor.trace_ = trace_;
    cursor.offset_ = firstBlock_;
    cursor.end_ = trace_.empty() ? 0 : endOffset_; // a trace given in blocks is not here any more
    cursor.stepSize_ = stepFields_.recordSize();
    cursor.objectSize_ = objectFields_.recordSize();

    return cursor;
}

bool TraceBufferSink::write(std::span<const uint8_t> bytes)
{
    if (buffer_.size() - size_ < bytes.size())
    {
        return false;
    }

    for (size_t i = 0; i < bytes.size(); ++i)
    {
        buffer_[size_ + i] = bytes[i];
    }

    size_ += bytes.size();

    return true;
}

bool TraceRecordValues::put(size_t field, uint64_t bits, bool integer, uint8_t type)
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

bool TraceRecordValues::setInt(size_t field, int64_t value)
{
    return put(field, static_cast<uint64_t>(value), true, 0);
}

bool TraceRecordValues::setFloat(size_t field, float value)
{
    return put(field, std::bit_cast<uint32_t>(value), false, static_cast<uint8_t>(TraceType::F32));
}

bool TraceRecordValues::setDouble(size_t field, double value)
{
    return put(field, std::bit_cast<uint64_t>(value), false, static_cast<uint8_t>(TraceType::F64));
}

bool TraceRecordValues::setBytes(size_t field, std::span<const uint8_t> bytes)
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

std::string_view traceWriteErrorText(TraceWriteError error)
{
    switch (error)
    {
    case TraceWriteError::None:
        return "no error";
    case TraceWriteError::SinkFailed:
        return "the bytes could not be written";
    case TraceWriteError::BadProperty:
        return "a property is no name, twice or too long";
    case TraceWriteError::MissingProperty:
        return "a property the format requires is missing";
    case TraceWriteError::BadPropertyValue:
        return "flight, mode or split has a value the format does not know";
    case TraceWriteError::BadControls:
        return "a scripted control is no name or its steps go back";
    case TraceWriteError::BadFields:
        return "a field is no name, twice or of the wrong size";
    case TraceWriteError::TooManyFields:
        return "too many fields or too large a record";
    case TraceWriteError::OutOfOrder:
        return "a call out of its order";
    case TraceWriteError::StepNumber:
        return "a step's number does not follow the step's before";
    case TraceWriteError::ObjectCount:
        return "more or fewer objects than the step said";
    case TraceWriteError::TooLarge:
        return "a step or a reason too large";
    }

    return "unknown error";
}

TraceWriteError TraceWriter::fail(TraceWriteError error)
{
    if (error_ == TraceWriteError::None)
    {
        error_ = error;
    }

    return error_;
}

bool TraceWriter::put(std::span<const uint8_t> bytes)
{
    return sink_.write(bytes);
}

bool TraceWriter::put8(uint8_t value)
{
    const std::array<uint8_t, 1> bytes = {value};

    return put(bytes);
}

bool TraceWriter::put16(uint16_t value)
{
    const std::array<uint8_t, 2> bytes = {static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8)};

    return put(bytes);
}

bool TraceWriter::put32(uint32_t value)
{
    const std::array<uint8_t, 4> bytes = {static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8),
                                          static_cast<uint8_t>(value >> 16), static_cast<uint8_t>(value >> 24)};

    return put(bytes);
}

bool TraceWriter::putString(std::string_view text)
{
    return put16(static_cast<uint16_t>(text.size())) &&
           put(std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), text.size()));
}

bool TraceWriter::putBlockHead(std::string_view tag, uint32_t size)
{
    TraceBlockHeadRecord head{};

    for (size_t i = 0; i < 4; ++i)
    {
        head.tag[i] = tag[i];
    }

    head.size = size;

    return put(std::bit_cast<std::array<uint8_t, sizeof(TraceBlockHeadRecord)>>(head));
}

TraceWriteError TraceWriter::layout(std::span<const TraceFieldSpec> fields, TraceRecordValues& values)
{
    if (fields.size() > kTraceMaxFields)
    {
        return TraceWriteError::TooManyFields;
    }

    size_t size = 0;

    for (size_t i = 0; i < fields.size(); ++i)
    {
        const TraceFieldSpec& field = fields[i];
        const uint8_t type = static_cast<uint8_t>(field.type);
        const size_t known = traceTypeSize(type);
        const size_t fieldSize = field.size != 0 ? field.size : known;

        if (!isTraceName(field.name) || fieldSize == 0 || (known != 0 && known != fieldSize))
        {
            return TraceWriteError::BadFields;
        }

        for (size_t j = 0; j < i; ++j)
        {
            if (fields[j].name == field.name)
            {
                return TraceWriteError::BadFields;
            }
        }

        values.types_[i] = type;
        values.sizes_[i] = static_cast<uint8_t>(fieldSize);
        values.offsets_[i] = static_cast<uint16_t>(size);
        size += fieldSize;

        if (size > TraceRecordValues::kMaxSize)
        {
            return TraceWriteError::TooManyFields;
        }
    }

    values.count_ = static_cast<uint16_t>(fields.size());
    values.size_ = static_cast<uint16_t>(size);

    for (uint8_t& byte : values.bytes_)
    {
        byte = 0;
    }

    return TraceWriteError::None;
}

TraceWriteError TraceWriter::begin(const TraceHeadSpec& head)
{
    if (error_ != TraceWriteError::None)
    {
        return error_;
    }

    if (state_ != State::Idle)
    {
        return fail(TraceWriteError::OutOfOrder);
    }

    // The head's checks first: nothing is written for a head the reader would refuse.
    if (head.properties.size() > UINT16_MAX)
    {
        return fail(TraceWriteError::BadProperty);
    }

    uint64_t headSize = 2;
    uint32_t required = 0;

    for (size_t i = 0; i < head.properties.size(); ++i)
    {
        const TraceProperty& property = head.properties[i];

        if (!isTraceName(property.key) || property.value.size() > UINT16_MAX)
        {
            return fail(TraceWriteError::BadProperty);
        }

        for (size_t j = 0; j < i; ++j)
        {
            if (head.properties[j].key == property.key)
            {
                return fail(TraceWriteError::BadProperty);
            }
        }

        if (!isPropertyValue(property.key, property.value))
        {
            return fail(TraceWriteError::BadPropertyValue);
        }

        required |= requiredBit(property.key);
        headSize += 4 + property.key.size() + property.value.size();
    }

    if (headSize > UINT32_MAX)
    {
        return fail(TraceWriteError::BadProperty);
    }

    if (required != kAllRequired)
    {
        return fail(TraceWriteError::MissingProperty);
    }

    uint64_t controlsSize = 4;

    for (size_t i = 0; i < head.controls.size(); ++i)
    {
        const TraceControl& control = head.controls[i];

        if (!isTraceName(control.control) || (i > 0 && control.step < head.controls[i - 1].step))
        {
            return fail(TraceWriteError::BadControls);
        }

        controlsSize += 10 + control.control.size();
    }

    if (head.controls.size() > UINT32_MAX || controlsSize > UINT32_MAX)
    {
        return fail(TraceWriteError::BadControls);
    }

    TraceWriteError error = layout(head.stepFields, stepValues_);

    if (error == TraceWriteError::None)
    {
        error = layout(head.objectFields, objectValues_);
    }

    if (error != TraceWriteError::None)
    {
        return fail(error);
    }

    uint64_t fieldsSize = 4;

    for (const std::span<const TraceFieldSpec> table : {head.stepFields, head.objectFields})
    {
        for (const TraceFieldSpec& field : table)
        {
            fieldsSize += 4 + field.name.size();
        }
    }

    TraceFileHeadRecord fileHead{};

    fileHead.magic = kTraceMagic;
    fileHead.version = kTraceVersion;
    fileHead.reserved = 0;

    bool ok = put(std::bit_cast<std::array<uint8_t, sizeof(TraceFileHeadRecord)>>(fileHead));

    ok = ok && putBlockHead(kTagHead, static_cast<uint32_t>(headSize)) &&
         put16(static_cast<uint16_t>(head.properties.size()));

    for (const TraceProperty& property : head.properties)
    {
        ok = ok && putString(property.key) && putString(property.value);
    }

    ok = ok && putBlockHead(kTagControls, static_cast<uint32_t>(controlsSize)) &&
         put32(static_cast<uint32_t>(head.controls.size()));

    for (const TraceControl& control : head.controls)
    {
        ok = ok && put32(control.step) && put32(static_cast<uint32_t>(control.value)) && putString(control.control);
    }

    ok = ok && putBlockHead(kTagFields, static_cast<uint32_t>(fieldsSize));

    for (const TraceRecordValues* values : {&stepValues_, &objectValues_})
    {
        const std::span<const TraceFieldSpec> table = values == &stepValues_ ? head.stepFields : head.objectFields;

        ok = ok && put16(static_cast<uint16_t>(table.size()));

        for (size_t i = 0; i < table.size(); ++i)
        {
            ok = ok && putString(table[i].name) && put8(values->types_[i]) && put8(values->sizes_[i]);
        }
    }

    if (!ok)
    {
        return fail(TraceWriteError::SinkFailed);
    }

    state_ = State::Steps;

    return TraceWriteError::None;
}

TraceWriteError TraceWriter::beginStep(uint32_t number, uint32_t objectCount)
{
    if (error_ != TraceWriteError::None)
    {
        return error_;
    }

    if (state_ != State::Steps)
    {
        return fail(TraceWriteError::OutOfOrder);
    }

    if (stepCount_ != 0 && (number != nextStep_ || number == 0))
    {
        return fail(TraceWriteError::StepNumber);
    }

    if (stepCount_ == UINT32_MAX)
    {
        return fail(TraceWriteError::StepNumber);
    }

    const uint64_t size =
        8 + static_cast<uint64_t>(stepValues_.size_) + static_cast<uint64_t>(objectCount) * objectValues_.size_;

    if (size > UINT32_MAX)
    {
        return fail(TraceWriteError::TooLarge);
    }

    if (!putBlockHead(kTagStep, static_cast<uint32_t>(size)) || !put32(number) || !put(stepValues_.bytes()) ||
        !put32(objectCount))
    {
        return fail(TraceWriteError::SinkFailed);
    }

    nextStep_ = number + 1;
    objectsLeft_ = objectCount;
    state_ = State::InStep;

    return TraceWriteError::None;
}

TraceWriteError TraceWriter::writeObject()
{
    if (error_ != TraceWriteError::None)
    {
        return error_;
    }

    if (state_ != State::InStep)
    {
        return fail(TraceWriteError::OutOfOrder);
    }

    if (objectsLeft_ == 0)
    {
        return fail(TraceWriteError::ObjectCount);
    }

    if (!put(objectValues_.bytes()))
    {
        return fail(TraceWriteError::SinkFailed);
    }

    --objectsLeft_;

    return TraceWriteError::None;
}

TraceWriteError TraceWriter::endStep()
{
    if (error_ != TraceWriteError::None)
    {
        return error_;
    }

    if (state_ != State::InStep)
    {
        return fail(TraceWriteError::OutOfOrder);
    }

    if (objectsLeft_ != 0)
    {
        return fail(TraceWriteError::ObjectCount);
    }

    ++stepCount_;
    state_ = State::Steps;

    return TraceWriteError::None;
}

TraceWriteError TraceWriter::finish(TraceEnd end, std::string_view reason)
{
    if (error_ != TraceWriteError::None)
    {
        return error_;
    }

    if (state_ != State::Steps || end == TraceEnd::Unfinished)
    {
        return fail(TraceWriteError::OutOfOrder);
    }

    if (reason.size() > UINT16_MAX)
    {
        return fail(TraceWriteError::TooLarge);
    }

    TraceEndRecord record{};

    record.status = static_cast<uint8_t>(end);
    record.steps = stepCount_;

    if (!putBlockHead(kTagEnd, static_cast<uint32_t>(sizeof(TraceEndRecord) + 2 + reason.size())) ||
        !put(std::bit_cast<std::array<uint8_t, sizeof(TraceEndRecord)>>(record)) || !putString(reason))
    {
        return fail(TraceWriteError::SinkFailed);
    }

    state_ = State::Finished;

    return TraceWriteError::None;
}

} // namespace reborn::data
