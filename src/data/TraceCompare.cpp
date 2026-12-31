#include "data/TraceCompare.h"

namespace reborn::data
{

namespace
{
constexpr int16_t kNone = -1;

bool isSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

// The next word of a line from `position` on, or an empty one at its end.
std::string_view nextWord(std::string_view line, size_t& position)
{
    while (position < line.size() && isSpace(line[position]))
    {
        ++position;
    }

    const size_t start = position;

    while (position < line.size() && !isSpace(line[position]))
    {
        ++position;
    }

    return line.substr(start, position - start);
}

// A number in decimal or with 0x in hexadecimal, at most `limit`.
bool parseUnsigned(std::string_view text, uint64_t limit, uint64_t& value)
{
    uint32_t base = 10;

    if (text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X'))
    {
        base = 16;
        text = text.substr(2);
    }

    if (text.empty())
    {
        return false;
    }

    value = 0;

    for (const char c : text)
    {
        uint32_t digit = 0;

        if (c >= '0' && c <= '9')
        {
            digit = static_cast<uint32_t>(c - '0');
        }
        else if (base == 16 && c >= 'a' && c <= 'f')
        {
            digit = static_cast<uint32_t>(c - 'a' + 10);
        }
        else if (base == 16 && c >= 'A' && c <= 'F')
        {
            digit = static_cast<uint32_t>(c - 'A' + 10);
        }
        else
        {
            return false;
        }

        if (value > (limit - digit) / base)
        {
            return false;
        }

        value = value * base + digit;
    }

    return true;
}

// A value of `where`: a number, negative ones as their two's complement in 64 bits.
bool parseWhereValue(std::string_view text, uint64_t& value)
{
    if (!text.empty() && text[0] == '-')
    {
        uint64_t magnitude = 0;

        if (!parseUnsigned(text.substr(1), uint64_t{1} << 63, magnitude))
        {
            return false;
        }

        value = 0 - magnitude;

        return true;
    }

    return parseUnsigned(text, UINT64_MAX, value);
}

bool parseStep(std::string_view text, uint32_t& step)
{
    uint64_t value = 0;

    if (!parseUnsigned(text, UINT32_MAX, value))
    {
        return false;
    }

    step = static_cast<uint32_t>(value);

    return true;
}

// A, A-B or A-.
bool parseSteps(std::string_view text, uint32_t& first, uint32_t& last)
{
    const size_t dash = text.find('-');

    if (dash == std::string_view::npos)
    {
        if (!parseStep(text, first))
        {
            return false;
        }

        last = first;

        return true;
    }

    if (!parseStep(text.substr(0, dash), first))
    {
        return false;
    }

    const std::string_view rest = text.substr(dash + 1);

    last = UINT32_MAX;

    return rest.empty() || (parseStep(rest, last) && last >= first);
}

// What the comparison needs of both traces' heads and of the noise, worked out once.
struct Plan
{
    std::array<int16_t, kTraceMaxFields> stepMap{};   // A's step field -> B's, kNone: not compared
    std::array<int16_t, kTraceMaxFields> objectMap{}; // A's object field -> B's
    std::array<bool, kTraceMaxFields> stepNoisy{};    // a noise entry names A's step field
    std::array<bool, kTraceMaxFields> objectNoisy{};
    std::array<int16_t, TraceNoise::kMaxEntries> whereA{}; // a where's field in A's object table
    std::array<int16_t, TraceNoise::kMaxEntries> whereB{};
    int16_t idA = kNone; // `id` in A's object table, when compared
    int16_t idB = kNone; // `id` in B's object table, when there
    bool takesOut = false;
    // Both traces' tables are the same, so equal bytes are equal values; how many of A's fields no noise names.
    bool sameStepTable = false;
    bool sameObjectTable = false;
    size_t plainStepFields = 0;
    size_t plainObjectFields = 0;
};

bool sameTable(const TraceFieldTable& a, const TraceFieldTable& b)
{
    if (a.count() != b.count())
    {
        return false;
    }

    for (size_t i = 0; i < a.count(); ++i)
    {
        const TraceField& fieldA = a.field(i);
        const TraceField& fieldB = b.field(i);

        if (fieldA.name != fieldB.name || fieldA.type != fieldB.type || fieldA.size != fieldB.size)
        {
            return false;
        }
    }

    return true;
}

// Compared in pieces without a branch inside, which a compiler turns into wide instructions: nearly all of two traces
// of a flight is the same, and a gigabyte of it value by value takes a quarter of a minute.
bool sameBytes(std::span<const uint8_t> a, std::span<const uint8_t> b)
{
    constexpr size_t kPiece = 64;

    if (a.size() != b.size())
    {
        return false;
    }

    const uint8_t* const bytesA = a.data();
    const uint8_t* const bytesB = b.data();
    size_t at = 0;

    for (; a.size() - at >= kPiece; at += kPiece)
    {
        uint8_t different = 0;

        for (size_t i = 0; i < kPiece; ++i)
        {
            different = static_cast<uint8_t>(different | (bytesA[at + i] ^ bytesB[at + i]));
        }

        if (different != 0)
        {
            return false;
        }
    }

    for (; at < a.size(); ++at)
    {
        if (bytesA[at] != bytesB[at])
        {
            return false;
        }
    }

    return true;
}

bool whereMatches(const TraceNoiseEntry& entry, int16_t whereIndex, const TraceFieldTable& table,
                  std::span<const uint8_t> object)
{
    if (whereIndex == kNone)
    {
        return false;
    }

    const TraceValue value = traceValue(table.field(static_cast<size_t>(whereIndex)), object);
    const uint64_t bits = value.isInteger() ? static_cast<uint64_t>(value.asInt()) : value.bits();

    return bits == entry.whereValue;
}

bool stepLeftOut(const TraceNoise& noise, uint32_t step)
{
    for (size_t i = 0; i < noise.count(); ++i)
    {
        const TraceNoiseEntry& entry = noise.entry(i);

        if (entry.field.empty() && entry.whereField.empty() && entry.atStep(step))
        {
            return true;
        }
    }

    return false;
}

bool objectTakenOut(const TraceNoise& noise, const std::array<int16_t, TraceNoise::kMaxEntries>& where,
                    const TraceFieldTable& table, uint32_t step, std::span<const uint8_t> object)
{
    for (size_t i = 0; i < noise.count(); ++i)
    {
        const TraceNoiseEntry& entry = noise.entry(i);

        if (entry.field.empty() && !entry.whereField.empty() && entry.atStep(step) &&
            whereMatches(entry, where[i], table, object))
        {
            return true;
        }
    }

    return false;
}

// What the noise says of a value: left out, or the difference it tolerates.
struct ValueNoise
{
    bool leftOut = false;
    uint32_t within = 0;
};

// Of a step field's value (objects empty) or an object field's (of either object).
ValueNoise valueNoise(const TraceNoise& noise, const Plan& plan, const TraceReader& a, const TraceReader& b,
                      std::string_view field, uint32_t step, std::span<const uint8_t> objectA,
                      std::span<const uint8_t> objectB, bool isObject)
{
    ValueNoise result;

    for (size_t i = 0; i < noise.count(); ++i)
    {
        const TraceNoiseEntry& entry = noise.entry(i);

        if (entry.field != field || !entry.atStep(step))
        {
            continue;
        }

        if (!entry.whereField.empty() &&
            !(isObject && (whereMatches(entry, plan.whereA[i], a.objectFields(), objectA) ||
                           whereMatches(entry, plan.whereB[i], b.objectFields(), objectB))))
        {
            continue;
        }

        if (entry.within == 0)
        {
            return {true, 0};
        }

        result.within = entry.within > result.within ? entry.within : result.within;
    }

    return result;
}

// Two integers no farther apart than `within` (never two of another type).
bool isWithin(const TraceValue& a, const TraceValue& b, uint32_t within)
{
    if (within == 0 || !a.isInteger() || !b.isInteger())
    {
        return false;
    }

    const bool aLess = a.isSigned() ? a.asInt() < b.asInt() : a.bits() < b.bits();
    const uint64_t valueA = static_cast<uint64_t>(a.asInt());
    const uint64_t valueB = static_cast<uint64_t>(b.asInt());

    return (aLess ? valueB - valueA : valueA - valueB) <= within;
}

int16_t indexOf(const TraceFieldTable& table, std::string_view name)
{
    const std::optional<size_t> index = table.find(name);

    return index ? static_cast<int16_t>(*index) : kNone;
}

bool sameControl(const TraceControl& a, const TraceControl& b)
{
    return a.step == b.step && a.value == b.value && a.control == b.control;
}

// The records of a trace held whole.
class HeldSteps final : public TraceSteps
{
public:
    explicit HeldSteps(const TraceReader& reader) : cursor_(reader.steps()) {}
    bool next(TraceStep& step) override
    {
        return cursor_.next(step);
    }

    void toEnd() override {} // open read them all

private:
    TraceCursor cursor_;
};

} // namespace

std::string_view traceNoiseErrorText(TraceNoiseError error)
{
    switch (error)
    {
    case TraceNoiseError::None:
        return "no error";
    case TraceNoiseError::UnknownWord:
        return "a word that is not field, where, steps or within";
    case TraceNoiseError::NoValue:
        return "a word without its value";
    case TraceNoiseError::BadName:
        return "a field's name that is no name";
    case TraceNoiseError::BadWhere:
        return "where needs NAME=NUMBER";
    case TraceNoiseError::BadSteps:
        return "steps needs A, A-B or A-";
    case TraceNoiseError::BadWithin:
        return "within needs a number from 1 and a field in its line";
    case TraceNoiseError::Twice:
        return "a word twice in a line";
    case TraceNoiseError::TooMany:
        return "more lines than a noise list holds";
    }

    return "unknown error";
}

TraceNoiseError TraceNoise::parse(std::string_view text)
{
    count_ = 0;
    errorLine_ = 0;

    uint32_t lineNumber = 0;

    while (!text.empty())
    {
        ++lineNumber;

        const size_t newline = text.find('\n');
        std::string_view line = text.substr(0, newline);

        text = newline == std::string_view::npos ? std::string_view() : text.substr(newline + 1);

        const size_t comment = line.find('#');

        if (comment != std::string_view::npos)
        {
            line = line.substr(0, comment);
        }

        TraceNoiseEntry entry;

        entry.line = lineNumber;

        bool any = false;
        bool haveSteps = false;
        TraceNoiseError error = TraceNoiseError::None;
        size_t position = 0;

        for (std::string_view word = nextWord(line, position); !word.empty() && error == TraceNoiseError::None;
             word = nextWord(line, position))
        {
            any = true;

            const std::string_view value = nextWord(line, position);

            if (word != "field" && word != "where" && word != "steps" && word != "within")
            {
                error = TraceNoiseError::UnknownWord;
            }
            else if (value.empty())
            {
                error = TraceNoiseError::NoValue;
            }
            else if (word == "field")
            {
                if (!entry.field.empty())
                {
                    error = TraceNoiseError::Twice;
                }
                else if (!isTraceName(value))
                {
                    error = TraceNoiseError::BadName;
                }

                entry.field = value;
            }
            else if (word == "where")
            {
                const size_t equals = value.find('=');

                if (!entry.whereField.empty())
                {
                    error = TraceNoiseError::Twice;
                }
                else if (equals == std::string_view::npos || !isTraceName(value.substr(0, equals)) ||
                         !parseWhereValue(value.substr(equals + 1), entry.whereValue))
                {
                    error = TraceNoiseError::BadWhere;
                }
                else
                {
                    entry.whereField = value.substr(0, equals);
                }
            }
            else if (word == "within")
            {
                uint64_t most = 0;

                if (entry.within != 0)
                {
                    error = TraceNoiseError::Twice;
                }
                else if (!parseUnsigned(value, UINT32_MAX, most) || most == 0)
                {
                    error = TraceNoiseError::BadWithin;
                }

                entry.within = static_cast<uint32_t>(most);
            }
            else
            {
                if (haveSteps)
                {
                    error = TraceNoiseError::Twice;
                }
                else if (!parseSteps(value, entry.firstStep, entry.lastStep))
                {
                    error = TraceNoiseError::BadSteps;
                }

                haveSteps = true;
            }
        }

        if (error == TraceNoiseError::None && entry.within != 0 && entry.field.empty())
        {
            error = TraceNoiseError::BadWithin;
        }

        if (error == TraceNoiseError::None && any && count_ == kMaxEntries)
        {
            error = TraceNoiseError::TooMany;
        }

        if (error != TraceNoiseError::None)
        {
            count_ = 0;
            errorLine_ = lineNumber;

            return error;
        }

        if (any)
        {
            entries_[count_++] = entry;
        }
    }

    return TraceNoiseError::None;
}

std::optional<size_t> traceNoiseUnknownField(const TraceNoise& noise, const TraceReader& a, const TraceReader& b)
{
    for (size_t i = 0; i < noise.count(); ++i)
    {
        const TraceNoiseEntry& entry = noise.entry(i);

        if (!entry.field.empty() && !a.stepFields().find(entry.field) && !a.objectFields().find(entry.field) &&
            !b.stepFields().find(entry.field) && !b.objectFields().find(entry.field))
        {
            return i;
        }

        if (!entry.whereField.empty() && !a.objectFields().find(entry.whereField) &&
            !b.objectFields().find(entry.whereField))
        {
            return i;
        }
    }

    return std::nullopt;
}

bool isTraceWriterProperty(std::string_view key)
{
    return key == kTraceWriter || key.substr(0, 7) == "writer." || key.substr(0, 5) == "note.";
}

TraceComparison compareTraces(const TraceReader& a, const TraceReader& b, const TraceNoise& noise,
                              TraceDifferenceSink& sink, uint32_t until, bool heads)
{
    HeldSteps stepsA(a);
    HeldSteps stepsB(b);

    return compareTraces(a, stepsA, b, stepsB, noise, sink, until, heads);
}

TraceComparison compareTraces(const TraceReader& a, TraceSteps& stepsA, const TraceReader& b, TraceSteps& stepsB,
                              const TraceNoise& noise, TraceDifferenceSink& sink, uint32_t until, bool heads)
{
    TraceComparison result;
    bool going = true;

    const auto emit = [&](const TraceDifference& difference)
    {
        ++result.differences;
        going = sink.difference(difference);

        return going;
    };

    // The heads: the properties (both ways), the controls, the types of the fields both name.
    for (uint16_t i = 0; i < a.propertyCount() && going && heads; ++i)
    {
        const TraceProperty property = a.property(i);

        if (isTraceWriterProperty(property.key))
        {
            continue;
        }

        const std::optional<std::string_view> other = b.property(property.key);

        if (!other || *other != property.value)
        {
            TraceDifference difference;

            difference.kind = TraceDifferenceKind::Property;
            difference.name = property.key;
            difference.textA = property.value;
            difference.hasB = other.has_value();
            difference.textB = other.value_or(std::string_view());
            emit(difference);
        }
    }

    for (uint16_t i = 0; i < b.propertyCount() && going && heads; ++i)
    {
        const TraceProperty property = b.property(i);

        if (!isTraceWriterProperty(property.key) && !a.property(property.key))
        {
            TraceDifference difference;

            difference.kind = TraceDifferenceKind::Property;
            difference.name = property.key;
            difference.hasA = false;
            difference.textB = property.value;
            emit(difference);
        }
    }

    const uint32_t controls = !heads ? 0 : a.controlCount() > b.controlCount() ? a.controlCount() : b.controlCount();

    for (uint32_t i = 0; i < controls && going; ++i)
    {
        TraceDifference difference;

        difference.kind = TraceDifferenceKind::Control;
        difference.index = i;
        difference.hasA = i < a.controlCount();
        difference.hasB = i < b.controlCount();

        if (difference.hasA)
        {
            difference.controlA = a.control(i);
        }

        if (difference.hasB)
        {
            difference.controlB = b.control(i);
        }

        if (!difference.hasA || !difference.hasB || !sameControl(difference.controlA, difference.controlB))
        {
            emit(difference);
        }
    }

    Plan plan;

    for (int pass = 0; pass < 2; ++pass)
    {
        const TraceFieldTable& tableA = pass == 0 ? a.stepFields() : a.objectFields();
        const TraceFieldTable& tableB = pass == 0 ? b.stepFields() : b.objectFields();
        std::array<int16_t, kTraceMaxFields>& map = pass == 0 ? plan.stepMap : plan.objectMap;
        std::array<bool, kTraceMaxFields>& noisy = pass == 0 ? plan.stepNoisy : plan.objectNoisy;

        for (size_t i = 0; i < tableA.count(); ++i)
        {
            const TraceField& field = tableA.field(i);

            map[i] = indexOf(tableB, field.name);

            if (map[i] != kNone)
            {
                const TraceField& other = tableB.field(static_cast<size_t>(map[i]));

                if (other.type != field.type || other.size != field.size)
                {
                    map[i] = kNone;

                    if (going)
                    {
                        TraceDifference difference;

                        difference.kind = TraceDifferenceKind::FieldType;
                        difference.name = field.name;
                        difference.valueA.type = field.type;
                        difference.valueB.type = other.type;
                        difference.countA = field.size;
                        difference.countB = other.size;
                        emit(difference);
                    }
                }
            }

            for (size_t n = 0; n < noise.count(); ++n)
            {
                noisy[i] = noisy[i] || noise.entry(n).field == field.name;
            }

            (pass == 0 ? plan.plainStepFields : plan.plainObjectFields) += noisy[i] ? 0 : 1;
        }
    }

    plan.sameStepTable = sameTable(a.stepFields(), b.stepFields());
    plan.sameObjectTable = sameTable(a.objectFields(), b.objectFields());
    plan.idA = indexOf(a.objectFields(), "id");
    plan.idB = indexOf(b.objectFields(), "id");

    if (plan.idA != kNone && plan.objectMap[static_cast<size_t>(plan.idA)] == kNone)
    {
        plan.idA = kNone; // not compared (only in A, or of another type): not first
    }

    for (size_t n = 0; n < noise.count(); ++n)
    {
        const TraceNoiseEntry& entry = noise.entry(n);

        plan.whereA[n] = entry.whereField.empty() ? kNone : indexOf(a.objectFields(), entry.whereField);
        plan.whereB[n] = entry.whereField.empty() ? kNone : indexOf(b.objectFields(), entry.whereField);
        plan.takesOut = plan.takesOut || (entry.field.empty() && !entry.whereField.empty());
    }

    const auto idOf = [](const TraceReader& reader, int16_t index, std::span<const uint8_t> object)
    {
        return index == kNone ? TraceValue()
                              : traceValue(reader.objectFields().field(static_cast<size_t>(index)), object);
    };

    const int16_t ownIdA = indexOf(a.objectFields(), "id");

    // The records.
    TraceStep stepA;
    TraceStep stepB;

    for (uint32_t record = 0; going; ++record)
    {
        bool hasA = stepsA.next(stepA);
        bool hasB = stepsB.next(stepB);
        const bool pastA = hasA && stepA.number >= until;
        const bool pastB = hasB && stepB.number >= until;

        hasA = hasA && !pastA;
        hasB = hasB && !pastB;

        if (!hasA && !hasB && (pastA || pastB))
        {
            break; // both reached `until` (or one ended where the other reached it): the rest is not compared
        }

        if (!hasA || !hasB)
        {
            const uint32_t extra = hasA ? stepA.number : stepB.number;

            stepsA.toEnd();
            stepsB.toEnd();

            TraceDifference difference;

            difference.record = record;
            difference.textA = a.endReason();
            difference.textB = b.endReason();

            if (hasA != hasB)
            {
                difference.kind = TraceDifferenceKind::Length;
                difference.step = extra;
                difference.countA = a.stepCount();
                difference.countB = b.stepCount();
                emit(difference);
            }
            else if (a.end() != b.end())
            {
                difference.kind = TraceDifferenceKind::End;
                difference.countA = static_cast<uint32_t>(a.end());
                difference.countB = static_cast<uint32_t>(b.end());
                emit(difference);
            }

            break;
        }

        ++result.records;

        const uint32_t step = stepA.number;

        if (stepA.number != stepB.number)
        {
            TraceDifference difference;

            difference.kind = TraceDifferenceKind::StepNumber;
            difference.record = record;
            difference.step = step;
            difference.countA = stepA.number;
            difference.countB = stepB.number;
            emit(difference);

            continue;
        }

        if (stepLeftOut(noise, step))
        {
            ++result.stepsLeftOut;
            continue;
        }

        // The same bytes: only the fields the noise names are looked at, for what it leaves out.
        const bool sameValues = plan.sameStepTable && sameBytes(stepA.values, stepB.values);

        result.values += sameValues ? plan.plainStepFields : 0;

        for (size_t i = 0; i < a.stepFields().count() && going; ++i)
        {
            if (plan.stepMap[i] == kNone || (sameValues && !plan.stepNoisy[i]))
            {
                continue;
            }

            const TraceField& field = a.stepFields().field(i);
            const ValueNoise tolerance =
                plan.stepNoisy[i] ? valueNoise(noise, plan, a, b, field.name, step, {}, {}, false) : ValueNoise();

            if (tolerance.leftOut)
            {
                ++result.leftOut;
                continue;
            }

            const TraceValue valueA = traceValue(field, stepA.values);
            const TraceValue valueB =
                traceValue(b.stepFields().field(static_cast<size_t>(plan.stepMap[i])), stepB.values);

            ++result.values;

            if (!sameTraceValue(valueA, valueB) && isWithin(valueA, valueB, tolerance.within))
            {
                ++result.tolerated;
            }
            else if (!sameTraceValue(valueA, valueB))
            {
                TraceDifference difference;

                difference.kind = TraceDifferenceKind::StepField;
                difference.record = record;
                difference.step = step;
                difference.name = field.name;
                difference.valueA = valueA;
                difference.valueB = valueB;
                emit(difference);
            }
        }

        // The objects in their order, those the noise takes out skipped in each list.
        uint32_t keptA = stepA.objectCount;
        uint32_t keptB = stepB.objectCount;

        if (plan.takesOut)
        {
            for (uint32_t i = 0; i < stepA.objectCount; ++i)
            {
                keptA -= objectTakenOut(noise, plan.whereA, a.objectFields(), step, stepA.object(i)) ? 1 : 0;
            }

            for (uint32_t i = 0; i < stepB.objectCount; ++i)
            {
                keptB -= objectTakenOut(noise, plan.whereB, b.objectFields(), step, stepB.object(i)) ? 1 : 0;
            }

            result.objectsTakenOut += (stepA.objectCount - keptA) + (stepB.objectCount - keptB);
        }

        uint32_t indexA = 0;
        uint32_t indexB = 0;

        while (going)
        {
            while (plan.takesOut && indexA < stepA.objectCount &&
                   objectTakenOut(noise, plan.whereA, a.objectFields(), step, stepA.object(indexA)))
            {
                ++indexA;
            }

            while (plan.takesOut && indexB < stepB.objectCount &&
                   objectTakenOut(noise, plan.whereB, b.objectFields(), step, stepB.object(indexB)))
            {
                ++indexB;
            }

            if (indexA >= stepA.objectCount || indexB >= stepB.objectCount)
            {
                break;
            }

            const std::span<const uint8_t> objectA = stepA.object(indexA);
            const std::span<const uint8_t> objectB = stepB.object(indexB);
            const bool sameObject = plan.sameObjectTable && sameBytes(objectA, objectB);

            result.values += sameObject ? plan.plainObjectFields : 0;

            if (sameObject && plan.plainObjectFields == a.objectFields().count())
            {
                ++indexA;
                ++indexB;

                continue;
            }

            // `id` first, so objects in another order show as their ids; then the fields in A's order.
            for (int32_t n = -1; n < static_cast<int32_t>(a.objectFields().count()) && going; ++n)
            {
                const size_t i = n < 0 ? static_cast<size_t>(plan.idA) : static_cast<size_t>(n);

                if ((n < 0 && plan.idA == kNone) ||
                    (n >= 0 && plan.idA != kNone && i == static_cast<size_t>(plan.idA)) || plan.objectMap[i] == kNone ||
                    (sameObject && !plan.objectNoisy[i]))
                {
                    continue;
                }

                const TraceField& field = a.objectFields().field(i);
                const ValueNoise tolerance =
                    plan.objectNoisy[i] ? valueNoise(noise, plan, a, b, field.name, step, objectA, objectB, true)
                                        : ValueNoise();

                if (tolerance.leftOut)
                {
                    ++result.leftOut;
                    continue;
                }

                const TraceValue valueA = traceValue(field, objectA);
                const TraceValue valueB =
                    traceValue(b.objectFields().field(static_cast<size_t>(plan.objectMap[i])), objectB);

                ++result.values;

                if (!sameTraceValue(valueA, valueB) && isWithin(valueA, valueB, tolerance.within))
                {
                    ++result.tolerated;
                }
                else if (!sameTraceValue(valueA, valueB))
                {
                    TraceDifference difference;

                    difference.kind = TraceDifferenceKind::ObjectField;
                    difference.record = record;
                    difference.step = step;
                    difference.objectA = indexA;
                    difference.objectB = indexB;
                    difference.name = field.name;
                    difference.valueA = valueA;
                    difference.valueB = valueB;
                    difference.idA = idOf(a, ownIdA, objectA);
                    difference.idB = idOf(b, plan.idB, objectB);
                    emit(difference);
                }
            }

            ++indexA;
            ++indexB;
        }

        if (going && (indexA < stepA.objectCount || indexB < stepB.objectCount))
        {
            TraceDifference difference;

            difference.kind = TraceDifferenceKind::ObjectCount;
            difference.record = record;
            difference.step = step;
            difference.countA = keptA;
            difference.countB = keptB;
            difference.objectA = indexA;
            difference.objectB = indexB;
            difference.hasA = indexA < stepA.objectCount;
            difference.hasB = indexB < stepB.objectCount;

            if (difference.hasA)
            {
                difference.idA = idOf(a, ownIdA, stepA.object(indexA));
            }

            if (difference.hasB)
            {
                difference.idB = idOf(b, plan.idB, stepB.object(indexB));
            }

            emit(difference);
        }
    }

    return result;
}

} // namespace reborn::data
