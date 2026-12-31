// trace-diff: compares two state traces and names the first step, object and field that differ, with both values;
// leaves out a flight's noise; prints a trace as text (.claude/docs/trace.md "trace-diff"). A desktop program: data's
// reader and comparison, the standard library for the files and the text.
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it

#include "data/Trace.h"
#include "data/TraceCompare.h"

#include "TraceFile.h"

#include <cinttypes>
#include <cstdio>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace reborn::data;
using reborn::tools::TraceFile;

namespace
{

// The exit codes (trace.md "trace-diff").
constexpr int kSame = 0;
constexpr int kDiffer = 1;
constexpr int kWrongCommandLine = 2;
constexpr int kBadFile = 3;

constexpr std::string_view kUsage =
    "Usage: trace-diff [--noise <file>] [--max <n>] [--until <step>] [--no-heads] <A> <B>\n"
    "       trace-diff --dump <trace> [--steps <first>[-[<last>]]]\n"
    "\n"
    "Compares two state traces of a flight (A, usually the reference, and B) and names the first step, object and\n"
    "field that differ, with both values. One of the two may be -: read from the standard input as it is written.\n"
    "\n"
    "  --noise <file>    the flight's noise list: what two runs of the original disagree on is not compared\n"
    "  --max <n>         name up to n differences (default 1)\n"
    "  --until <step>    compare only the steps before this one (a flight that agrees so far)\n"
    "  --no-heads        the heads' properties and scripted controls not compared (a mission flown against\n"
    "                    its track played)\n"
    "  --dump <trace>    print the trace's head and, with --steps, its steps as text\n"
    "  --steps <a>[-<b>] the steps --dump prints; a- to the end\n"
    "  --help            this text\n"
    "\n"
    "Exit codes: 0 the same, 1 they differ, 2 a wrong command line, 3 a file that cannot be read or is no valid trace\n"
    "or noise list.\n";

struct Options
{
    std::string a;
    std::string b;
    std::string noise;
    std::string dump;
    uint32_t max = 1;
    uint32_t until = UINT32_MAX;
    bool heads = true;
    bool steps = false;
    uint32_t firstStep = 0;
    uint32_t lastStep = UINT32_MAX;
    bool help = false;
};

bool parseNumber(std::string_view text, uint32_t& value)
{
    if (text.empty() || text.size() > 10)
    {
        return false;
    }

    uint64_t number = 0;

    for (const char c : text)
    {
        if (c < '0' || c > '9')
        {
            return false;
        }

        number = number * 10 + static_cast<uint64_t>(c - '0');
    }

    if (number > UINT32_MAX)
    {
        return false;
    }

    value = static_cast<uint32_t>(number);

    return true;
}

// The options, or a message for a wrong command line.
std::optional<std::string> parseOptions(int argc, char** argv, Options& options)
{
    std::vector<std::string> files;

    for (int i = 1; i < argc; ++i)
    {
        const std::string_view argument = argv[i];

        const auto value = [&](std::string& into) -> bool
        {
            if (i + 1 >= argc)
            {
                return false;
            }

            into = argv[++i];

            return true;
        };

        if (argument == "--help" || argument == "-h")
        {
            options.help = true;
        }
        else if (argument == "--no-heads")
        {
            options.heads = false;
        }
        else if (argument == "--noise")
        {
            if (!value(options.noise))
            {
                return "--noise needs a file";
            }
        }
        else if (argument == "--dump")
        {
            if (!value(options.dump))
            {
                return "--dump needs a trace";
            }
        }
        else if (argument == "--max")
        {
            std::string text;

            if (!value(text) || !parseNumber(text, options.max) || options.max == 0)
            {
                return "--max needs a number from 1";
            }
        }
        else if (argument == "--until")
        {
            std::string text;

            if (!value(text) || !parseNumber(text, options.until))
            {
                return "--until needs a step number";
            }
        }
        else if (argument == "--steps")
        {
            std::string text;

            if (!value(text))
            {
                return "--steps needs <first>[-[<last>]]";
            }

            const size_t dash = text.find('-');
            const std::string_view whole = text;
            bool ok = parseNumber(whole.substr(0, dash), options.firstStep);

            if (dash == std::string::npos)
            {
                options.lastStep = options.firstStep;
            }
            else if (dash + 1 < whole.size())
            {
                ok = ok && parseNumber(whole.substr(dash + 1), options.lastStep) &&
                     options.lastStep >= options.firstStep;
            }

            if (!ok)
            {
                return "--steps needs <first>[-[<last>]]";
            }

            options.steps = true;
        }
        else if (argument.size() > 1 && argument[0] == '-')
        {
            return "unknown option " + std::string(argument);
        }
        else
        {
            files.emplace_back(argument);
        }
    }

    if (options.help)
    {
        return std::nullopt;
    }

    if (!options.dump.empty())
    {
        if (!files.empty() || !options.noise.empty() || options.until != UINT32_MAX || !options.heads)
        {
            return "--dump takes one trace, without --noise, --until or --no-heads";
        }

        return std::nullopt;
    }

    if (options.steps)
    {
        return "--steps needs --dump";
    }

    if (files.size() != 2)
    {
        return "two traces needed: A and B";
    }

    if (files[0] == "-" && files[1] == "-")
    {
        return "one trace only from the standard input";
    }

    options.a = files[0];
    options.b = files[1];

    return std::nullopt;
}

bool readFile(const std::string& path, std::vector<uint8_t>& bytes)
{
    std::FILE* file = std::fopen(path.c_str(), "rb");

    if (file == nullptr)
    {
        return false;
    }

    bytes.clear();

    // Its size first, so a trace of a gigabyte takes it once (a 32-bit program has no room for it grown by doubling).
    if (std::fseek(file, 0, SEEK_END) == 0)
    {
        const long size = std::ftell(file);

        if (size > 0)
        {
            bytes.reserve(static_cast<size_t>(size));
        }

        std::rewind(file);
    }

    std::vector<uint8_t> part(1 << 20);
    bool ok = true;

    for (;;)
    {
        const size_t read = std::fread(part.data(), 1, part.size(), file);

        bytes.insert(bytes.end(), part.begin(), part.begin() + static_cast<std::ptrdiff_t>(read));

        if (read < part.size())
        {
            ok = std::ferror(file) == 0;
            break;
        }
    }

    std::fclose(file);

    return ok;
}

// A trace read and opened, or a message on stderr.
bool openTrace(const std::string& path, std::vector<uint8_t>& bytes, TraceReader& reader)
{
    if (!readFile(path, bytes))
    {
        std::fprintf(stderr, "%s: cannot be read\n", path.c_str());
        return false;
    }

    const TraceError error = reader.open(bytes);

    if (error == TraceError::UnknownVersion)
    {
        std::fprintf(stderr, "%s: a trace of version %u; this program reads version %u\n", path.c_str(),
                     static_cast<unsigned>(reader.version()), static_cast<unsigned>(kTraceVersion));

        return false;
    }

    if (error != TraceError::None)
    {
        std::fprintf(stderr, "%s: %.*s (at byte %zu)\n", path.c_str(), static_cast<int>(traceErrorText(error).size()),
                     traceErrorText(error).data(), reader.errorOffset());

        return false;
    }

    return true;
}

std::string text(std::string_view view)
{
    return std::string(view);
}

// A value as text: integers in decimal, with their bits in hexadecimal where asked; floating values with their bits.
std::string valueText(const TraceValue& value, bool withBits)
{
    char buffer[96];

    if (value.isInteger())
    {
        if (value.isSigned())
        {
            std::snprintf(buffer, sizeof buffer, "%" PRId64, value.asInt());
        }
        else
        {
            std::snprintf(buffer, sizeof buffer, "%" PRIu64, value.bits());
        }

        std::string result = buffer;

        if (withBits)
        {
            std::snprintf(buffer, sizeof buffer, " (0x%0*" PRIX64 ")", static_cast<int>(value.bytes.size() * 2),
                          value.bits());
            result += buffer;
        }

        return result;
    }

    if (value.type == static_cast<uint8_t>(TraceType::F32))
    {
        std::snprintf(buffer, sizeof buffer, "%.9g", static_cast<double>(value.asFloat()));

        std::string result = buffer;

        if (withBits)
        {
            std::snprintf(buffer, sizeof buffer, " (0x%08" PRIX64 ")", value.bits());
            result += buffer;
        }

        return result;
    }

    if (value.type == static_cast<uint8_t>(TraceType::F64))
    {
        std::snprintf(buffer, sizeof buffer, "%.17g", value.asDouble());

        std::string result = buffer;

        if (withBits)
        {
            std::snprintf(buffer, sizeof buffer, " (0x%016" PRIX64 ")", value.bits());
            result += buffer;
        }

        return result;
    }

    // A type this program does not know: its bytes.
    std::string result = "bytes";

    for (const uint8_t byte : value.bytes)
    {
        std::snprintf(buffer, sizeof buffer, " %02X", byte);
        result += buffer;
    }

    return result;
}

std::string endText(TraceEnd end, std::string_view reason)
{
    switch (end)
    {
    case TraceEnd::Finished:
        return "finished";
    case TraceEnd::CutShort:
        return "cut short: " + text(reason);
    case TraceEnd::Unfinished:
        return "unfinished (no end)";
    }

    return "?";
}

std::string objectText(uint32_t place, const TraceValue& id)
{
    std::string result = "object " + std::to_string(place);

    if (!id.bytes.empty())
    {
        result += " (id " + valueText(id, false) + ")";
    }

    return result;
}

std::string controlText(const TraceControl& control)
{
    return "step " + std::to_string(control.step) + ": " + text(control.control) + " = " +
           std::to_string(control.value);
}

// Keeps the lines: what is printed before them (how many steps each trace has) is known once both are read to the end.
class Printer final : public TraceDifferenceSink
{
public:
    Printer(uint32_t max, const TraceReader& a, const TraceReader& b) : max_(max), a_(a), b_(b) {}

    bool difference(const TraceDifference& d) override
    {
        ++count_;

        std::string line = count_ == 1 ? "First difference: " : "Difference: ";

        switch (d.kind)
        {
        case TraceDifferenceKind::Property:
            line += "the head's property " + text(d.name) + ": A " + (d.hasA ? "'" + text(d.textA) + "'" : "none") +
                    ", B " + (d.hasB ? "'" + text(d.textB) + "'" : "none");
            break;

        case TraceDifferenceKind::Control:
            line += "scripted control " + std::to_string(d.index) + ": A " +
                    (d.hasA ? controlText(d.controlA) : "none") + ", B " + (d.hasB ? controlText(d.controlB) : "none");
            break;

        case TraceDifferenceKind::FieldType:
            line += "field " + text(d.name) + " of another type: A " + text(traceTypeName(d.valueA.type)) + " (" +
                    std::to_string(d.countA) + " bytes), B " + text(traceTypeName(d.valueB.type)) + " (" +
                    std::to_string(d.countB) + " bytes); its values are not compared";
            break;

        case TraceDifferenceKind::StepNumber:
            line += "record " + std::to_string(d.record) + ": A step " + std::to_string(d.countA) + ", B step " +
                    std::to_string(d.countB);
            break;

        case TraceDifferenceKind::StepField:
            line += "step " + std::to_string(d.step) + ", field " + text(d.name) + ": A " + valueText(d.valueA, true) +
                    ", B " + valueText(d.valueB, true);
            break;

        case TraceDifferenceKind::ObjectField:
            line += "step " + std::to_string(d.step) + ", ";

            if (d.objectA == d.objectB && sameTraceValue(d.idA, d.idB))
            {
                line += objectText(d.objectA, d.idA);
            }
            else
            {
                line += "A's " + objectText(d.objectA, d.idA) + ", B's " + objectText(d.objectB, d.idB);
            }

            line += ", field " + text(d.name) + ": A " + valueText(d.valueA, true) + ", B " + valueText(d.valueB, true);

            if (d.name == "id")
            {
                line += " (the lists' order or members differ)";
            }

            break;

        case TraceDifferenceKind::ObjectCount:
            line += "step " + std::to_string(d.step) + ", the object lists: A " + std::to_string(d.countA) +
                    " objects, B " + std::to_string(d.countB) + " objects; only in " +
                    (d.hasA ? "A: " + objectText(d.objectA, d.idA) : "B: " + objectText(d.objectB, d.idB));
            break;

        case TraceDifferenceKind::Length:
            line += "step " + std::to_string(d.step) + " (record " + std::to_string(d.record) + "): only in " +
                    (d.countA > d.countB ? "A" : "B") + "; A has " + std::to_string(d.countA) + " steps (" +
                    endText(a_.end(), d.textA) + "), B " + std::to_string(d.countB) + " steps (" +
                    endText(b_.end(), d.textB) + ")";
            break;

        case TraceDifferenceKind::End:
            line += "the end after " + std::to_string(d.record) + " steps: A " +
                    endText(static_cast<TraceEnd>(d.countA), d.textA) + ", B " +
                    endText(static_cast<TraceEnd>(d.countB), d.textB);
            break;
        }

        lines_ += line + "\n";

        return count_ < max_;
    }

    const std::string& lines() const
    {
        return lines_;
    }

private:
    uint32_t max_;
    const TraceReader& a_;
    const TraceReader& b_;
    uint32_t count_ = 0;
    std::string lines_;
};

std::string summary(const TraceReader& reader)
{
    std::string result =
        text(reader.property(kTraceWriter).value_or("")) + ", " + text(reader.property(kTraceFlight).value_or("")) +
        " " + text(reader.property(kTraceFlightFile).value_or("")) + ", " +
        text(reader.property(kTraceMode).value_or("")) + ", " + std::to_string(reader.stepCount()) + " steps";

    if (reader.stepCount() != 0)
    {
        result += " (" + std::to_string(reader.firstStep()) + ".." +
                  std::to_string(reader.firstStep() + reader.stepCount() - 1) + ")";
    }

    return result + ", " + endText(reader.end(), reader.endReason());
}

void printFields(const char* title, const TraceFieldTable& table)
{
    std::string line = title;

    for (size_t i = 0; i < table.count(); ++i)
    {
        const TraceField& field = table.field(i);

        line += (i == 0 ? " " : ", ") + text(field.name) + " " + text(traceTypeName(field.type));

        if (traceTypeSize(field.type) == 0)
        {
            line += std::to_string(field.size);
        }
    }

    std::printf("%s\n", line.c_str());
}

std::string recordText(const TraceFieldTable& table, std::span<const uint8_t> record)
{
    std::string line;

    for (size_t i = 0; i < table.count(); ++i)
    {
        const TraceField& field = table.field(i);

        line += (i == 0 ? "" : " ") + text(field.name) + "=" + valueText(traceValue(field, record), false);
    }

    return line;
}

int dump(const Options& options)
{
    std::vector<uint8_t> bytes;
    TraceReader reader;

    if (!openTrace(options.dump, bytes, reader))
    {
        return kBadFile;
    }

    std::printf("Trace %s: format version %u\n", options.dump.c_str(), static_cast<unsigned>(reader.version()));

    for (uint16_t i = 0; i < reader.propertyCount(); ++i)
    {
        const TraceProperty property = reader.property(i);

        std::printf("  %s = %s\n", text(property.key).c_str(), text(property.value).c_str());
    }

    std::printf("Scripted controls: %u\n", static_cast<unsigned>(reader.controlCount()));

    for (uint32_t i = 0; i < reader.controlCount(); ++i)
    {
        std::printf("  %s\n", controlText(reader.control(i)).c_str());
    }

    printFields("Step fields:", reader.stepFields());
    printFields("Object fields:", reader.objectFields());
    std::printf("Steps: %s\n", summary(reader).c_str());

    if (!options.steps)
    {
        return kSame;
    }

    TraceCursor cursor = reader.steps();
    TraceStep step;
    uint32_t printed = 0;

    while (cursor.next(step))
    {
        if (step.number < options.firstStep || step.number > options.lastStep)
        {
            continue;
        }

        ++printed;
        std::printf("step %u: %s\n", static_cast<unsigned>(step.number),
                    recordText(reader.stepFields(), step.values).c_str());

        for (uint32_t i = 0; i < step.objectCount; ++i)
        {
            std::printf("  object %u: %s\n", static_cast<unsigned>(i),
                        recordText(reader.objectFields(), step.object(i)).c_str());
        }
    }

    if (printed == 0)
    {
        std::printf("No step in %u..%u\n", static_cast<unsigned>(options.firstStep),
                    static_cast<unsigned>(options.lastStep));
    }

    return kSame;
}

// The fields only one trace has: named, not compared.
void noteOnlyIn(const char* which, const TraceFieldTable& table, const TraceFieldTable& other, const char* kind)
{
    for (size_t i = 0; i < table.count(); ++i)
    {
        if (!other.find(table.field(i).name))
        {
            std::printf("Note: the %s field %s only in %s: not compared\n", kind, text(table.field(i).name).c_str(),
                        which);
        }
    }
}

int compare(const Options& options)
{
    TraceFile fileA;
    TraceFile fileB;

    const auto good = [](const TraceFile& file)
    {
        if (!file.problem().empty())
        {
            std::fprintf(stderr, "%s\n", file.problem().c_str());
        }

        return file.problem().empty();
    };

    fileA.open(options.a);

    if (!good(fileA))
    {
        return kBadFile;
    }

    fileB.open(options.b);

    if (!good(fileB))
    {
        return kBadFile;
    }

    const TraceReader& a = fileA.reader();
    const TraceReader& b = fileB.reader();
    std::vector<uint8_t> noiseBytes;
    TraceNoise noise;

    if (!options.noise.empty())
    {
        if (!readFile(options.noise, noiseBytes))
        {
            std::fprintf(stderr, "%s: cannot be read\n", options.noise.c_str());
            return kBadFile;
        }

        const std::string_view noiseText(reinterpret_cast<const char*>(noiseBytes.data()), noiseBytes.size());
        const TraceNoiseError error = noise.parse(noiseText);

        if (error != TraceNoiseError::None)
        {
            std::fprintf(stderr, "%s:%u: %s\n", options.noise.c_str(), static_cast<unsigned>(noise.errorLine()),
                         text(traceNoiseErrorText(error)).c_str());

            return kBadFile;
        }

        if (const std::optional<size_t> unknown = traceNoiseUnknownField(noise, a, b))
        {
            const TraceNoiseEntry& entry = noise.entry(*unknown);

            const auto known = [&](std::string_view name)
            {
                return a.stepFields().find(name) || a.objectFields().find(name) || b.stepFields().find(name) ||
                       b.objectFields().find(name);
            };

            const std::string_view name = !entry.field.empty() && !known(entry.field) ? entry.field : entry.whereField;

            std::fprintf(stderr, "%s:%u: no field %s in either trace%s\n", options.noise.c_str(),
                         static_cast<unsigned>(entry.line), text(name).c_str(),
                         name == entry.whereField ? "'s objects" : "");

            return kBadFile;
        }
    }

    Printer printer(options.max, a, b);
    const TraceComparison result = compareTraces(a, fileA, b, fileB, noise, printer, options.until, options.heads);

    // The rest of both, checked too: a damaged trace is refused whatever its steps so far say, and who writes the one
    // from the standard input ends as it would into a file.
    fileA.toEnd();
    fileB.toEnd();

    if (!good(fileA) || !good(fileB))
    {
        return kBadFile;
    }

    std::printf("A: %s: %s\n", options.a.c_str(), summary(a).c_str());
    std::printf("B: %s: %s\n", options.b.c_str(), summary(b).c_str());
    noteOnlyIn("A", a.stepFields(), b.stepFields(), "step");
    noteOnlyIn("B", b.stepFields(), a.stepFields(), "step");
    noteOnlyIn("A", a.objectFields(), b.objectFields(), "object");
    noteOnlyIn("B", b.objectFields(), a.objectFields(), "object");
    std::printf("%s", printer.lines().c_str());

    if (result.differences != 0)
    {
        std::printf("They differ (%u difference%s named; --max sets how many).\n",
                    static_cast<unsigned>(result.differences), result.differences == 1 ? "" : "s");

        return kDiffer;
    }

    std::printf("The same: %u steps, %" PRIu64 " values compared", static_cast<unsigned>(result.records),
                result.values);

    if (!options.noise.empty())
    {
        std::printf("; the noise left out %" PRIu64 " values, %u steps and %" PRIu64 " objects", result.leftOut,
                    static_cast<unsigned>(result.stepsLeftOut), result.objectsTakenOut);
    }

    if (result.tolerated != 0)
    {
        std::printf("; %" PRIu64 " differ within what the noise tolerates", result.tolerated);
    }

    if (options.until != UINT32_MAX)
    {
        std::printf("; the steps from %u on not compared", static_cast<unsigned>(options.until));
    }

    if (!options.heads)
    {
        std::printf("; the heads' properties and controls not compared");
    }

    std::printf(".\n");

    return kSame;
}

} // namespace

int main(int argc, char** argv)
{
    Options options;

    if (const std::optional<std::string> wrong = parseOptions(argc, argv, options))
    {
        std::fprintf(stderr, "trace-diff: %s\n\n%.*s", wrong->c_str(), static_cast<int>(kUsage.size()), kUsage.data());
        return kWrongCommandLine;
    }

    if (options.help)
    {
        std::printf("%.*s", static_cast<int>(kUsage.size()), kUsage.data());
        return kSame;
    }

    return options.dump.empty() ? compare(options) : dump(options);
}
