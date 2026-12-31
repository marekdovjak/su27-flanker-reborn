// frame-diff: compares two recorded frames, or two flights' frames by their manifests: the pixels of the final frame
// and of the 3D world's frame inside a mask and beyond the noise of the reference's pair (their count, the first, a
// picture of them), the palette, the picture's inputs and the 2D primitives item by item (the first that differs,
// with both); prints a frame as text (.claude/docs/frames.md "frame-diff"). A desktop program: data's reader and
// comparison, the standard library for the files and the text.
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it

#include "data/Frame.h"
#include "data/FrameCompare.h"
#include "data/FrameManifest.h"

#include <cinttypes>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace reborn::data;

namespace
{

// The exit codes (frames.md "frame-diff").
constexpr int kSame = 0;
constexpr int kDiffer = 1;
constexpr int kWrongCommandLine = 2;
constexpr int kBadFile = 3;

constexpr std::string_view kUsage =
    "Usage: frame-diff [options] <A> <B>\n"
    "       frame-diff --manifest [options] <A's manifest> <B's manifest>\n"
    "       frame-diff --dump <frame> [--items <first>[-[<last>]]] [--export-world <bmp>]\n"
    "       frame-diff --rgb [--manifest] [--agree <percent>] [--only frame|world | --overlay] [the pixels' options]\n"
    "                  <A> <B>\n"
    "       frame-diff --rgb-both [--manifest] [--agree <percent>] [--within <n>] <A> <B>\n"
    "\n"
    "Compares two recorded frames (A, usually the reference, and B): the pixels of the final frame and of the 3D\n"
    "world's frame, the palette, the picture's inputs and the 2D primitives, each when both hold it.\n"
    "\n"
    "  --pair <A2>          A's second run (with --manifest its manifest): what the two runs disagree on is noise,\n"
    "                       not compared\n"
    "  --rect <l,t,r,b>     compare only the pixels inside (the first and last column and row; several add up)\n"
    "  --view               compare only the pixels inside A's view rectangle (its inputs view.left .. view.bottom)\n"
    "  --exclude <l,t,r,b>  leave out the pixels inside (several)\n"
    "  --mask <bmp>         leave out the pixels whose index is 0 in this 8-bit BMP of the frame's size\n"
    "  --only <parts>       compare only these, comma-separated: frame, world, palette, inputs, items\n"
    "  --allow <n>          up to n differing pixels in a picture still count as the same (default 0)\n"
    "  --max <n>            name up to n differences of the palette, the inputs and the primitives (default 1)\n"
    "  --picture <bmp>      write a picture of the differences: red differs, amber the pair's noise, blue left out\n"
    "                       (of the world's frame when --only names world and not frame)\n"
    "  --dump <frame>       print the frame's head, inputs and kinds; with --items those primitives\n"
    "  --export-world <bmp> with --dump: write the 3D world's frame as a BMP\n"
    "  --rgb                B is a picture of RGB colours (a BMP of 24 or 32 bits, the modern renderer's; with\n"
    "                       --manifest its manifest names them): A's world (else its final picture, or the one\n"
    "                       --only names) through A's colours against B's, the share of the pixels compared whose\n"
    "                       colours agree; --picture: red where they do not\n"
    "  --agree <percent>    with --rgb: the least share (0 to 100, two decimals) for the same (default 100)\n"
    "  --overlay            with --rgb: A's final picture, only the overlay's pixels (outside A's view rectangle, or\n"
    "                       where its final picture differs from its world's)\n"
    "  --overlay-is <n>     with --overlay and --manifest: only the pictures whose overlay has n pixels (640 x 18 =\n"
    "                       11520: the status line alone); the others are counted as left out\n"
    "  --overlay-not <n>    the same, only the pictures whose overlay has another number of pixels\n"
    "  --rgb-both           A and B are both RGB pictures (or with --manifest their manifests): every pixel\n"
    "                       compared, the share whose colours agree (the modern renderer's pictures of two\n"
    "                       contexts or builds)\n"
    "  --within <n>         with --rgb-both: colours agree while each channel is within n (0 to 255; default 0)\n"
    "  --help               this text\n"
    "\n"
    "Exit codes: 0 the same, 1 they differ, 2 a wrong command line, 3 a file that cannot be read or is no valid "
    "frame,\n"
    "manifest or mask.\n";

struct Options
{
    std::string a;
    std::string b;
    std::string pair;
    std::string mask;
    std::string picture;
    std::string dump;
    std::string exportWorld;
    std::vector<FrameRect> rects;
    std::vector<FrameRect> excludes;
    bool view = false;
    bool manifest = false;
    FrameParts parts;
    uint64_t allow = 0;
    uint32_t max = 1;
    bool items = false;
    uint32_t firstItem = 0;
    uint32_t lastItem = UINT32_MAX;
    bool help = false;
    bool rgb = false;
    bool rgbBoth = false; // --rgb-both
    uint8_t within = 0;   // --within
    bool withinGiven = false;
    bool overlay = false;
    std::optional<uint64_t> overlayIs;  // --overlay-is
    std::optional<uint64_t> overlayNot; // --overlay-not
    uint32_t agree = 10000;             // --agree in 1/100 percent
    bool agreeGiven = false;
    bool onlyGiven = false;
    bool allowGiven = false;
    bool maxGiven = false;
};

bool parseNumber(std::string_view text, uint64_t limit, uint64_t& value)
{
    if (text.empty() || text.size() > 19)
    {
        return false;
    }

    value = 0;

    for (const char c : text)
    {
        if (c < '0' || c > '9')
        {
            return false;
        }

        value = value * 10 + static_cast<uint64_t>(c - '0');
    }

    return value <= limit;
}

// A percentage with at most two decimals ("62.5", "100", "0.07") in 1/100 percent; false past 100.
bool parsePercent(std::string_view text, uint32_t& hundredths)
{
    const size_t dot = text.find('.');
    uint64_t whole = 0;

    if (!parseNumber(text.substr(0, dot), 100, whole))
    {
        return false;
    }

    uint64_t fraction = 0;

    if (dot != std::string_view::npos)
    {
        const std::string_view decimals = text.substr(dot + 1);

        if (decimals.empty() || decimals.size() > 2 || !parseNumber(decimals, 99, fraction))
        {
            return false;
        }

        fraction *= decimals.size() == 1 ? 10 : 1;
    }

    hundredths = static_cast<uint32_t>(whole * 100 + fraction);

    return hundredths <= 10000;
}

bool parseRect(std::string_view text, FrameRect& rect)
{
    std::array<int32_t, 4> values{};

    for (size_t i = 0; i < values.size(); ++i)
    {
        const size_t comma = i + 1 < values.size() ? text.find(',') : std::string_view::npos;

        if (i + 1 < values.size() && comma == std::string_view::npos)
        {
            return false;
        }

        uint64_t value = 0;

        if (!parseNumber(text.substr(0, comma), INT32_MAX, value))
        {
            return false;
        }

        values[i] = static_cast<int32_t>(value);
        text = comma == std::string_view::npos ? std::string_view() : text.substr(comma + 1);
    }

    rect = FrameRect{values[0], values[1], values[2], values[3]};

    return rect.right >= rect.left && rect.bottom >= rect.top;
}

bool parseParts(std::string_view text, FrameParts& parts)
{
    parts = FrameParts{false, false, false, false, false};

    while (!text.empty())
    {
        const size_t comma = text.find(',');
        const std::string_view part = text.substr(0, comma);

        if (part == "frame")
        {
            parts.frame = true;
        }
        else if (part == "world")
        {
            parts.world = true;
        }
        else if (part == "palette")
        {
            parts.palette = true;
        }
        else if (part == "inputs")
        {
            parts.inputs = true;
        }
        else if (part == "items")
        {
            parts.items = true;
        }
        else
        {
            return false;
        }

        text = comma == std::string_view::npos ? std::string_view() : text.substr(comma + 1);
    }

    return parts.frame || parts.world || parts.palette || parts.inputs || parts.items;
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

        std::string text;

        if (argument == "--help" || argument == "-h")
        {
            options.help = true;
        }
        else if (argument == "--manifest")
        {
            options.manifest = true;
        }
        else if (argument == "--rgb")
        {
            options.rgb = true;
        }
        else if (argument == "--rgb-both")
        {
            options.rgbBoth = true;
        }
        else if (argument == "--within")
        {
            uint64_t n = 0;

            if (!value(text) || !parseNumber(text, 255, n))
            {
                return "--within needs a number from 0 to 255";
            }

            options.within = static_cast<uint8_t>(n);
            options.withinGiven = true;
        }
        else if (argument == "--overlay")
        {
            options.overlay = true;
        }
        else if (argument == "--overlay-is" || argument == "--overlay-not")
        {
            uint64_t n = 0;

            if (!value(text) || !parseNumber(text, UINT32_MAX, n))
            {
                return std::string(argument) + " needs a number of pixels";
            }

            (argument == "--overlay-is" ? options.overlayIs : options.overlayNot) = n;
        }
        else if (argument == "--agree")
        {
            if (!value(text) || !parsePercent(text, options.agree))
            {
                return "--agree needs a share from 0 to 100 (at most two decimals)";
            }

            options.agreeGiven = true;
        }
        else if (argument == "--view")
        {
            options.view = true;
        }
        else if (argument == "--pair" || argument == "--mask" || argument == "--picture" || argument == "--dump" ||
                 argument == "--export-world")
        {
            std::string& into = argument == "--pair"      ? options.pair
                                : argument == "--mask"    ? options.mask
                                : argument == "--picture" ? options.picture
                                : argument == "--dump"    ? options.dump
                                                          : options.exportWorld;

            if (!value(into))
            {
                return std::string(argument) + " needs a file";
            }
        }
        else if (argument == "--rect" || argument == "--exclude")
        {
            FrameRect rect;

            if (!value(text) || !parseRect(text, rect))
            {
                return std::string(argument) + " needs <left>,<top>,<right>,<bottom>";
            }

            (argument == "--rect" ? options.rects : options.excludes).push_back(rect);
        }
        else if (argument == "--only")
        {
            if (!value(text) || !parseParts(text, options.parts))
            {
                return "--only needs frame, world, palette, inputs or items, comma-separated";
            }

            options.onlyGiven = true;
        }
        else if (argument == "--allow")
        {
            if (!value(text) || !parseNumber(text, UINT64_MAX / 2, options.allow))
            {
                return "--allow needs a number";
            }

            options.allowGiven = true;
        }
        else if (argument == "--max")
        {
            uint64_t max = 0;

            if (!value(text) || !parseNumber(text, UINT32_MAX, max) || max == 0)
            {
                return "--max needs a number from 1";
            }

            options.max = static_cast<uint32_t>(max);
            options.maxGiven = true;
        }
        else if (argument == "--items")
        {
            if (!value(text))
            {
                return "--items needs <first>[-[<last>]]";
            }

            const std::string_view whole = text;
            const size_t dash = whole.find('-');
            uint64_t first = 0;
            uint64_t last = UINT32_MAX;
            bool ok = parseNumber(whole.substr(0, dash), UINT32_MAX, first);

            if (dash == std::string_view::npos)
            {
                last = first;
            }
            else if (dash + 1 < whole.size())
            {
                ok = ok && parseNumber(whole.substr(dash + 1), UINT32_MAX, last) && last >= first;
            }

            if (!ok)
            {
                return "--items needs <first>[-[<last>]]";
            }

            options.items = true;
            options.firstItem = static_cast<uint32_t>(first);
            options.lastItem = static_cast<uint32_t>(last);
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
        if (!files.empty() || options.manifest || !options.pair.empty())
        {
            return "--dump takes one frame, without --manifest or --pair";
        }

        return std::nullopt;
    }

    if (options.items || !options.exportWorld.empty())
    {
        return "--items and --export-world need --dump";
    }

    if (files.size() != 2)
    {
        return "two frames needed: A and B";
    }

    if (options.manifest && !options.picture.empty())
    {
        return "--picture needs two frames, not --manifest";
    }

    if (options.overlayIs || options.overlayNot)
    {
        if (!options.overlay || !options.manifest || (options.overlayIs && options.overlayNot))
        {
            return "--overlay-is and --overlay-not need --overlay and --manifest, one of the two";
        }
    }

    if (options.rgbBoth)
    {
        if (options.rgb || options.overlay || options.onlyGiven || !options.pair.empty() || options.allowGiven ||
            options.maxGiven || options.view || !options.mask.empty() || !options.rects.empty() ||
            !options.excludes.empty() || !options.picture.empty())
        {
            return "--rgb-both compares every pixel: only --manifest, --agree and --within";
        }

        options.a = files[0];
        options.b = files[1];

        return std::nullopt;
    }

    if (options.withinGiven)
    {
        return "--within needs --rgb-both";
    }

    if (options.agreeGiven && !options.rgb)
    {
        return "--agree needs --rgb or --rgb-both";
    }

    if (options.overlay && (!options.rgb || options.onlyGiven))
    {
        return "--overlay needs --rgb and takes no --only";
    }

    if (options.rgb)
    {
        if (!options.pair.empty() || options.allowGiven || options.maxGiven)
        {
            return "--rgb compares colours: no --pair, --allow or --max";
        }

        const FrameParts& parts = options.parts;

        if (options.onlyGiven && (parts.palette || parts.inputs || parts.items || parts.frame == parts.world))
        {
            return "--rgb takes --only frame or --only world";
        }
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

// A frame's file read and opened.
struct Frame
{
    std::string path;
    std::vector<uint8_t> bytes;
    FrameReader reader;
};

// A frame read and opened, or a message on stderr.
bool openFrame(const std::string& path, Frame& frame)
{
    frame.path = path;

    if (!readFile(path, frame.bytes))
    {
        std::fprintf(stderr, "%s: cannot be read\n", path.c_str());
        return false;
    }

    const FrameError error = frame.reader.open(frame.bytes);

    if (error == FrameError::UnknownVersion)
    {
        std::fprintf(stderr, "%s: a frame of version %u; this program reads version %u\n", path.c_str(),
                     static_cast<unsigned>(frame.reader.version()), static_cast<unsigned>(kFrameVersion));

        return false;
    }

    if (error != FrameError::None)
    {
        std::fprintf(stderr, "%s: %.*s (at byte %zu)\n", path.c_str(), static_cast<int>(frameErrorText(error).size()),
                     frameErrorText(error).data(), frame.reader.errorOffset());

        return false;
    }

    return true;
}

class FileSink final : public TraceSink
{
public:
    explicit FileSink(std::FILE* file) : file_(file) {}
    bool write(std::span<const uint8_t> bytes) override
    {
        return bytes.empty() || std::fwrite(bytes.data(), 1, bytes.size(), file_) == bytes.size();
    }

private:
    std::FILE* file_;
};

bool writeBmpFile(const std::string& path, uint32_t width, uint32_t height, std::span<const uint8_t> pixels,
                  const FramePalette& palette)
{
    std::FILE* file = std::fopen(path.c_str(), "wb");

    if (file == nullptr)
    {
        return false;
    }

    FileSink sink(file);
    const bool ok = writeBmp8(sink, width, height, pixels, palette);

    return std::fclose(file) == 0 && ok;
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

    if (value.type == static_cast<uint8_t>(TraceType::F32) || value.type == static_cast<uint8_t>(TraceType::F64))
    {
        const bool single = value.type == static_cast<uint8_t>(TraceType::F32);

        std::snprintf(buffer, sizeof buffer, single ? "%.9g" : "%.17g",
                      single ? static_cast<double>(value.asFloat()) : value.asDouble());

        std::string result = buffer;

        if (withBits)
        {
            std::snprintf(buffer, sizeof buffer, " (0x%0*" PRIX64 ")", single ? 8 : 16, value.bits());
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

std::string typedText(const TraceValue& value)
{
    return text(traceTypeName(value.type)) + " " + valueText(value, true);
}

std::string colourText(const Rgb& colour)
{
    char buffer[32];

    std::snprintf(buffer, sizeof buffer, "%u, %u, %u", static_cast<unsigned>(colour.r), static_cast<unsigned>(colour.g),
                  static_cast<unsigned>(colour.b));

    return buffer;
}

std::string itemText(const FrameDifference& d)
{
    return "item " + std::to_string(d.index) + " (" + text(d.kindA) + ")";
}

class Printer final : public FrameDifferenceSink
{
public:
    explicit Printer(uint32_t max) : max_(max) {}

    bool difference(const FrameDifference& d) override
    {
        ++count_;

        std::string line = count_ == 1 ? "First difference: " : "Difference: ";

        switch (d.kind)
        {
        case FrameDifferenceKind::Property:
            line += "the head's property " + text(d.name) + ": A " + (d.hasA ? "'" + text(d.textA) + "'" : "none") +
                    ", B " + (d.hasB ? "'" + text(d.textB) + "'" : "none");
            break;
        case FrameDifferenceKind::Size:
            line += "the size: A " + std::to_string(d.countA) + " x " + std::to_string(d.pointA) + ", B " +
                    std::to_string(d.countB) + " x " + std::to_string(d.pointB) + "; the pixels are not compared";
            break;
        case FrameDifferenceKind::Colour:
            line +=
                "colour " + std::to_string(d.index) + ": A " + colourText(d.colourA) + ", B " + colourText(d.colourB);
            break;
        case FrameDifferenceKind::InputType:
            line += "input " + text(d.name) + " of another type: A " + text(traceTypeName(d.valueA.type)) + " (" +
                    std::to_string(d.valueA.bytes.size()) + " bytes), B " + text(traceTypeName(d.valueB.type)) + " (" +
                    std::to_string(d.valueB.bytes.size()) + " bytes); not compared";
            break;
        case FrameDifferenceKind::Input:
            line += "input " + text(d.name) + ": A " + valueText(d.valueA, true) + ", B " + valueText(d.valueB, true);
            break;
        case FrameDifferenceKind::ItemCount:
            line += "the primitives: A " + std::to_string(d.countA) + " items, B " + std::to_string(d.countB) +
                    " items; item " + std::to_string(d.index) + " only in " + (d.countA > d.countB ? "A" : "B");
            break;
        case FrameDifferenceKind::ItemKind:
            line += "item " + std::to_string(d.index) + ": A " + text(d.kindA) + ", B " + text(d.kindB);
            break;
        case FrameDifferenceKind::ItemField:
            line +=
                itemText(d) + ", field " + text(d.name) + ": A " + typedText(d.valueA) + ", B " + typedText(d.valueB);
            break;
        case FrameDifferenceKind::ItemPoints:
            line += itemText(d) + ", points: A " + std::to_string(d.countA) + ", B " + std::to_string(d.countB);
            break;
        case FrameDifferenceKind::PointField:
            line += itemText(d) + ", point " + std::to_string(d.point) + ", field " + text(d.name) + ": A " +
                    typedText(d.valueA) + ", B " + typedText(d.valueB);
            break;
        }

        lines_.push_back(line);

        if ((d.kind == FrameDifferenceKind::ItemKind || d.kind == FrameDifferenceKind::ItemField ||
             d.kind == FrameDifferenceKind::ItemPoints || d.kind == FrameDifferenceKind::PointField) &&
            !pendingItem_)
        {
            pendingItem_ = d.index;
        }

        return count_ < max_;
    }

    // The differences named, printed after the pixels' counts.
    void print() const
    {
        for (const std::string& line : lines_)
        {
            std::printf("%s\n", line.c_str());
        }
    }

    // The item of the first difference among the primitives, to be printed whole.
    std::optional<uint32_t> item() const
    {
        return pendingItem_;
    }

private:
    uint32_t max_;
    uint32_t count_ = 0;
    std::vector<std::string> lines_;
    std::optional<uint32_t> pendingItem_;
};

// An item as text: its kind, its fields and its points.
std::string itemLine(const FrameReader& reader, const FrameItem& item)
{
    const FrameKind& kind = reader.kind(item.kind);
    std::string line = text(kind.name);

    for (size_t f = 0; f < kind.fieldCount; ++f)
    {
        const TraceField field = kind.field(f);

        line += " " + text(field.name) + "=" + valueText(traceValue(field, item.record), false);
    }

    if (kind.pointFieldCount != 0)
    {
        line += "; " + std::to_string(item.pointCount) + " points:";

        for (uint16_t p = 0; p < item.pointCount; ++p)
        {
            line += " (";

            for (size_t f = 0; f < kind.pointFieldCount; ++f)
            {
                const TraceField field = kind.pointField(f);

                line +=
                    (f == 0 ? "" : " ") + text(field.name) + "=" + valueText(traceValue(field, item.point(p)), false);
            }

            line += ")";
        }
    }

    return line;
}

std::optional<FrameItem> findItem(const FrameReader& reader, uint32_t index)
{
    FrameItemCursor cursor = reader.items();
    FrameItem item;

    while (cursor.next(item))
    {
        if (item.index == index)
        {
            return item;
        }
    }

    return std::nullopt;
}

std::string summary(const FrameReader& reader)
{
    const auto input = [&](std::string_view name)
    {
        const std::optional<FrameInput> value = reader.input(name);

        return value ? valueText(value->value, false) : std::string("?");
    };

    std::string result =
        text(reader.property("writer").value_or("")) + ", " + text(reader.property("flight").value_or("")) + " " +
        text(reader.property("flight.file").value_or("")) + ", step " + input(kFrameStep) + ", picture " +
        input(kFramePicture) + ", " + std::to_string(reader.width()) + " x " + std::to_string(reader.height());

    if (reader.hasWorld())
    {
        result += ", the world's frame";
    }

    if (reader.hasItems())
    {
        result += ", " + std::to_string(reader.itemCount()) + " primitives";
    }

    return result;
}

// What only one frame holds: named, not compared.
void notes(const FrameReader& a, const FrameReader& b, const FrameParts& parts)
{
    for (const bool inA : {true, false})
    {
        const FrameReader& one = inA ? a : b;
        const FrameReader& other = inA ? b : a;
        const char* which = inA ? "A" : "B";

        if (parts.inputs)
        {
            for (uint16_t i = 0; i < one.inputCount(); ++i)
            {
                if (!other.input(one.input(i).name))
                {
                    std::printf("Note: the input %s only in %s: not compared\n", text(one.input(i).name).c_str(),
                                which);
                }
            }
        }

        if (parts.world && one.hasWorld() && !other.hasWorld())
        {
            std::printf("Note: the world's frame only in %s: not compared\n", which);
        }

        if (parts.items && one.hasItems() && !other.hasItems())
        {
            std::printf("Note: the primitives only in %s: not compared\n", which);
        }

        if (parts.items && one.hasItems() && other.hasItems())
        {
            for (uint16_t k = 0; k < one.kindCount(); ++k)
            {
                const FrameKind& kind = one.kind(k);
                const FrameKind* match = nullptr;

                for (uint16_t j = 0; j < other.kindCount(); ++j)
                {
                    match = other.kind(j).name == kind.name ? &other.kind(j) : match;
                }

                if (match == nullptr)
                {
                    continue;
                }

                for (size_t f = 0; f < kind.fieldCount; ++f)
                {
                    if (!match->findField(kind.field(f).name))
                    {
                        std::printf("Note: the field %s of %s only in %s: not compared\n",
                                    text(kind.field(f).name).c_str(), text(kind.name).c_str(), which);
                    }
                }

                for (size_t f = 0; f < kind.pointFieldCount; ++f)
                {
                    if (!match->findPointField(kind.pointField(f).name))
                    {
                        std::printf("Note: the point field %s of %s only in %s: not compared\n",
                                    text(kind.pointField(f).name).c_str(), text(kind.name).c_str(), which);
                    }
                }
            }
        }
    }
}

// The mask the options make for A's size, empty for every pixel; false with a message when it cannot be made.
bool makeMask(const Options& options, const FrameReader& a, std::vector<uint8_t>& mask)
{
    mask.clear();

    const bool limited = !options.rects.empty() || options.view;

    if (!limited && options.excludes.empty() && options.mask.empty())
    {
        return true;
    }

    const uint32_t width = a.width();
    const uint32_t height = a.height();

    mask.assign(static_cast<size_t>(width) * height, limited ? 0 : 1);

    for (const FrameRect& rect : options.rects)
    {
        frameMaskRect(mask, width, height, rect, 1);
    }

    if (options.view)
    {
        const std::optional<FrameRect> view = frameViewRect(a);

        if (!view && a.hasWorld())
        {
            std::fprintf(stderr, "A has no view rectangle (the inputs view.left, view.top, view.right, view.bottom)\n");
            return false;
        }

        // A frame without the 3D world (the map's kept picture, the clock) has no view: the whole frame.
        frameMaskRect(mask, width, height,
                      view ? *view : FrameRect{0, 0, static_cast<int32_t>(width) - 1, static_cast<int32_t>(height) - 1},
                      1);
    }

    for (const FrameRect& rect : options.excludes)
    {
        frameMaskRect(mask, width, height, rect, 0);
    }

    if (!options.mask.empty())
    {
        std::vector<uint8_t> bytes;

        if (!readFile(options.mask, bytes))
        {
            std::fprintf(stderr, "%s: cannot be read\n", options.mask.c_str());
            return false;
        }

        Bmp8 bmp;
        const BmpError error = readBmp8(bytes, bmp);

        if (error != BmpError::None)
        {
            std::fprintf(stderr, "%s: %s\n", options.mask.c_str(), text(bmpErrorText(error)).c_str());
            return false;
        }

        if (bmp.pixels.width != width || bmp.pixels.height != height)
        {
            std::fprintf(stderr, "%s: a mask of %u x %u for a frame of %u x %u\n", options.mask.c_str(),
                         static_cast<unsigned>(bmp.pixels.width), static_cast<unsigned>(bmp.pixels.height),
                         static_cast<unsigned>(width), static_cast<unsigned>(height));

            return false;
        }

        for (uint32_t y = 0; y < height; ++y)
        {
            for (uint32_t x = 0; x < width; ++x)
            {
                if (bmp.pixels.at(x, y) == 0)
                {
                    mask[static_cast<size_t>(y) * width + x] = 0;
                }
            }
        }
    }

    return true;
}

void printPixels(const char* name, const FramePixelComparison& pixels, uint64_t allow)
{
    std::printf("%s: %" PRIu64 " pixels compared, %" PRIu64 " differ", name, pixels.compared, pixels.differ);

    if (pixels.differ != 0)
    {
        std::printf(" (the first at %u,%u: A %u, B %u)", static_cast<unsigned>(pixels.firstX),
                    static_cast<unsigned>(pixels.firstY), static_cast<unsigned>(pixels.firstA),
                    static_cast<unsigned>(pixels.firstB));
    }

    if (allow != 0)
    {
        std::printf(", %" PRIu64 " allowed", allow);
    }

    std::printf("; %" PRIu64 " left out by the mask, %" PRIu64 " the pair's noise\n", pixels.leftOut, pixels.noise);
}

// The picture of the differences: A's pixels in dim grey, red where they differ, amber the noise, blue left out.
bool writePicture(const std::string& path, const FrameReader& a, const FramePixels& pixels,
                  const std::vector<uint8_t>& states)
{
    constexpr uint8_t kLeftOut = 200;
    constexpr uint8_t kNoise = 201;
    constexpr uint8_t kDiffers = 202;
    FramePalette palette{};

    for (uint32_t i = 0; i < 200; ++i)
    {
        const uint8_t grey = static_cast<uint8_t>(30 + i * 120 / 199);

        palette[i] = Rgb{grey, grey, grey};
    }

    palette[kLeftOut] = Rgb{20, 20, 70};
    palette[kNoise] = Rgb{200, 150, 0};
    palette[kDiffers] = Rgb{255, 0, 0};

    std::vector<uint8_t> picture(states.size());

    for (uint32_t y = 0; y < a.height(); ++y)
    {
        for (uint32_t x = 0; x < a.width(); ++x)
        {
            const size_t at = static_cast<size_t>(y) * a.width() + x;
            const Rgb colour = a.colour(pixels.at(x, y));
            const uint32_t light = (colour.r * 30u + colour.g * 59u + colour.b * 11u) / 100u;

            switch (static_cast<FramePixelState>(states[at]))
            {
            case FramePixelState::Same:
                picture[at] = static_cast<uint8_t>(light * 199 / 255);
                break;
            case FramePixelState::Differs:
                picture[at] = kDiffers;
                break;
            case FramePixelState::LeftOut:
                picture[at] = kLeftOut;
                break;
            case FramePixelState::Noise:
                picture[at] = kNoise;
                break;
            }
        }
    }

    return writeBmpFile(path, a.width(), a.height(), picture, palette);
}

// Compares two frames (and A's pair) as the options say and prints what it found: kSame, kDiffer or kBadFile.
int compareFiles(const Options& options, const std::string& pathA, const std::string& pathB,
                 const std::string& pathPair, bool heads)
{
    Frame a;
    Frame b;
    Frame pair;

    if (!openFrame(pathA, a) || !openFrame(pathB, b) || (!pathPair.empty() && !openFrame(pathPair, pair)))
    {
        return kBadFile;
    }

    if (!pathPair.empty() && (pair.reader.width() != a.reader.width() || pair.reader.height() != a.reader.height()))
    {
        std::fprintf(stderr, "%s: %u x %u, A %u x %u: not A's pair\n", pathPair.c_str(),
                     static_cast<unsigned>(pair.reader.width()), static_cast<unsigned>(pair.reader.height()),
                     static_cast<unsigned>(a.reader.width()), static_cast<unsigned>(a.reader.height()));

        return kBadFile;
    }

    std::vector<uint8_t> mask;

    if (!makeMask(options, a.reader, mask))
    {
        return kBadFile;
    }

    if (heads)
    {
        std::printf("A: %s: %s\n", pathA.c_str(), summary(a.reader).c_str());
        std::printf("B: %s: %s\n", pathB.c_str(), summary(b.reader).c_str());

        if (!pathPair.empty())
        {
            std::printf("A's pair: %s: %s\n", pathPair.c_str(), summary(pair.reader).c_str());
        }
    }

    notes(a.reader, b.reader, options.parts);

    const bool worldPicture = !options.parts.frame && options.parts.world;
    std::vector<uint8_t> states;
    FrameCompareOptions compare;

    compare.pair = pathPair.empty() ? nullptr : &pair.reader;
    compare.mask = mask;
    compare.parts = options.parts;

    if (!options.picture.empty())
    {
        states.assign(static_cast<size_t>(a.reader.width()) * a.reader.height(), 0);
        (worldPicture ? compare.worldStates : compare.frameStates) = states;
    }

    Printer printer(options.max);
    const FrameComparison result = compareFrames(a.reader, b.reader, compare, printer);

    if (result.frameCompared)
    {
        printPixels("Frame", result.frame, options.allow);
    }

    if (result.worldCompared)
    {
        printPixels("World", result.world, options.allow);
    }
    else if (options.onlyGiven && options.parts.world && !a.reader.hasWorld())
    {
        std::printf("World: none in A\n");
    }

    printer.print();

    if (const std::optional<uint32_t> index = printer.item())
    {
        const std::optional<FrameItem> itemA = findItem(a.reader, *index);
        const std::optional<FrameItem> itemB = findItem(b.reader, *index);

        std::printf("  A's item %u: %s\n", static_cast<unsigned>(*index),
                    itemA ? itemLine(a.reader, *itemA).c_str() : "none");
        std::printf("  B's item %u: %s\n", static_cast<unsigned>(*index),
                    itemB ? itemLine(b.reader, *itemB).c_str() : "none");
    }

    if (!options.picture.empty())
    {
        const bool have = worldPicture ? result.worldCompared : result.frameCompared;

        if (!have)
        {
            std::fprintf(stderr, "%s: not written: the %s's pixels were not compared\n", options.picture.c_str(),
                         worldPicture ? "world" : "frame");
        }
        else if (!writePicture(options.picture, a.reader, worldPicture ? a.reader.world() : a.reader.frame(), states))
        {
            std::fprintf(stderr, "%s: cannot be written\n", options.picture.c_str());
            return kBadFile;
        }
        else
        {
            std::printf("Wrote %s\n", options.picture.c_str());
        }
    }

    const bool pixelsDiffer = (result.frameCompared && result.frame.differ > options.allow) ||
                              (result.worldCompared && result.world.differ > options.allow);

    if (result.differences != 0 || pixelsDiffer)
    {
        std::printf("They differ (%u difference%s named; --max sets how many).\n",
                    static_cast<unsigned>(result.differences), result.differences == 1 ? "" : "s");

        return kDiffer;
    }

    std::printf("The same: %u colours, %u inputs, %u primitives with %" PRIu64 " values compared",
                static_cast<unsigned>(result.coloursCompared), static_cast<unsigned>(result.inputsCompared),
                static_cast<unsigned>(result.items), result.itemValues);

    if (!pathPair.empty())
    {
        std::printf("; the pair's noise left out %u colours, %u inputs, %u primitives and %" PRIu64 " values",
                    static_cast<unsigned>(result.coloursNoise), static_cast<unsigned>(result.inputsNoise),
                    static_cast<unsigned>(result.itemsNoise), result.valuesNoise);
    }

    std::printf(".\n");

    return kSame;
}

// A manifest read: its text kept with it, its folder.
struct Manifest
{
    std::string path;
    std::vector<uint8_t> bytes;
    FrameManifest manifest;
    std::filesystem::path folder;

    std::string file(const FrameManifestEntry& entry) const
    {
        if (!entry.file.empty())
        {
            return (folder / std::filesystem::path(text(entry.file))).string();
        }

        std::array<char, 300> name{};
        const size_t size = frameFileName(entry.step, entry.view, name);

        return (folder / std::filesystem::path(std::string(name.data(), size))).string();
    }
};

bool openManifest(const std::string& path, Manifest& manifest)
{
    manifest.path = path;

    if (!readFile(path, manifest.bytes))
    {
        std::fprintf(stderr, "%s: cannot be read\n", path.c_str());
        return false;
    }

    const std::string_view content(reinterpret_cast<const char*>(manifest.bytes.data()), manifest.bytes.size());
    const FrameManifestError error = manifest.manifest.parse(content);

    if (error != FrameManifestError::None)
    {
        std::fprintf(stderr, "%s:%u: %s\n", path.c_str(), static_cast<unsigned>(manifest.manifest.errorLine()),
                     text(frameManifestErrorText(error)).c_str());

        return false;
    }

    manifest.folder = std::filesystem::path(path).parent_path();

    return true;
}

std::string frameName(const FrameManifestEntry& entry)
{
    return "step " + std::to_string(entry.step) + (entry.view.empty() ? "" : " (" + text(entry.view) + ")");
}

int compareManifests(const Options& options)
{
    Manifest a;
    Manifest b;
    Manifest pair;

    if (!openManifest(options.a, a) || !openManifest(options.b, b) ||
        (!options.pair.empty() && !openManifest(options.pair, pair)))
    {
        return kBadFile;
    }

    uint32_t compared = 0;
    uint32_t differ = 0;

    for (size_t i = 0; i < a.manifest.count(); ++i)
    {
        const FrameManifestEntry& entry = a.manifest.entry(i);

        std::printf("Frame %s:\n", frameName(entry).c_str());

        const std::optional<size_t> inB = b.manifest.find(entry.step, entry.view);

        if (!inB)
        {
            std::printf("Only in A: %s\n", a.file(entry).c_str());
            ++differ;

            continue;
        }

        std::string pairFile;

        if (!options.pair.empty())
        {
            const std::optional<size_t> inPair = pair.manifest.find(entry.step, entry.view);

            if (inPair)
            {
                pairFile = pair.file(pair.manifest.entry(*inPair));
            }
            else
            {
                std::printf("Note: not in A's pair: compared without its noise\n");
            }
        }

        const int result = compareFiles(options, a.file(entry), b.file(b.manifest.entry(*inB)), pairFile, false);

        if (result == kBadFile)
        {
            return kBadFile;
        }

        ++compared;
        differ += result == kDiffer ? 1 : 0;
    }

    for (size_t i = 0; i < b.manifest.count(); ++i)
    {
        const FrameManifestEntry& entry = b.manifest.entry(i);

        if (!a.manifest.find(entry.step, entry.view))
        {
            std::printf("Note: frame %s only in B: not compared\n", frameName(entry).c_str());
        }
    }

    std::printf("%u frame%s compared, %u differ%s.\n", static_cast<unsigned>(compared), compared == 1 ? "" : "s",
                static_cast<unsigned>(differ), differ == 1 ? "s" : "");

    return differ == 0 ? kSame : kDiffer;
}

// An RGB picture read, or a message on stderr.
struct RgbPicture
{
    std::vector<uint8_t> bytes;
    BmpRgb bmp;
};

bool openRgb(const std::string& path, RgbPicture& picture)
{
    if (!readFile(path, picture.bytes))
    {
        std::fprintf(stderr, "%s: cannot be read\n", path.c_str());
        return false;
    }

    const BmpError error = readBmpRgb(picture.bytes, picture.bmp);

    if (error != BmpError::None)
    {
        std::fprintf(stderr, "%s: %s\n", path.c_str(),
                     error == BmpError::Form ? "not an uncompressed BMP of 24 or 32 bits"
                                             : text(bmpErrorText(error)).c_str());

        return false;
    }

    return true;
}

// The share of a colours' comparison in 1/100 percent, rounded down (all of none compared).
uint32_t shareOf(const FrameColourComparison& colours)
{
    return colours.compared == 0 ? 10000u : static_cast<uint32_t>(colours.agree * 10000u / colours.compared);
}

std::string percentText(uint32_t hundredths)
{
    char line[32];

    std::snprintf(line, sizeof line, "%u.%02u%%", static_cast<unsigned>(hundredths / 100),
                  static_cast<unsigned>(hundredths % 100));

    return line;
}

// A frame against an RGB picture (--rgb): kSame when the share agreeing is not below --agree, kDiffer, kBadFile.
// compared: how many pixels were.
int compareRgbFiles(const Options& options, const std::string& pathA, const std::string& pathB, bool heads,
                    uint32_t& share, uint64_t& compared)
{
    Frame a;
    RgbPicture b;

    if (!openFrame(pathA, a) || !openRgb(pathB, b))
    {
        return kBadFile;
    }

    std::vector<uint8_t> mask;

    if (!makeMask(options, a.reader, mask))
    {
        return kBadFile;
    }

    const bool world = options.overlay ? false : options.onlyGiven ? options.parts.world : a.reader.hasWorld();

    if ((world || options.overlay) && !a.reader.hasWorld())
    {
        std::fprintf(stderr, "%s: no world's frame\n", pathA.c_str());
        return kBadFile;
    }

    if (options.overlay)
    {
        // The overlay's pixels: outside the view, or where the final picture is not the world's.
        const std::optional<FrameRect> view = frameViewRect(a.reader);

        if (!view)
        {
            std::fprintf(stderr, "%s: no view rectangle (the inputs view.left .. view.bottom)\n", pathA.c_str());
            return kBadFile;
        }

        const uint32_t width = a.reader.width();
        const uint32_t height = a.reader.height();

        if (mask.empty())
        {
            mask.assign(static_cast<size_t>(width) * height, 1);
        }

        const FramePixels& final = a.reader.frame();
        const FramePixels& before = a.reader.world();

        for (uint32_t y = 0; y < height; ++y)
        {
            for (uint32_t x = 0; x < width; ++x)
            {
                const bool inView = static_cast<int32_t>(x) >= view->left && static_cast<int32_t>(x) <= view->right &&
                                    static_cast<int32_t>(y) >= view->top && static_cast<int32_t>(y) <= view->bottom;

                if (inView && final.at(x, y) == before.at(x, y))
                {
                    mask[static_cast<size_t>(y) * width + x] = 0;
                }
            }
        }
    }

    if (heads)
    {
        std::printf("A: %s: %s\n", pathA.c_str(), summary(a.reader).c_str());
        std::printf("B: %s: an RGB picture, %u x %u\n", pathB.c_str(), static_cast<unsigned>(b.bmp.width),
                    static_cast<unsigned>(b.bmp.height));
    }

    FramePalette colours{};

    for (uint32_t i = 0; i < colours.size(); ++i)
    {
        colours[i] = a.reader.colour(static_cast<uint8_t>(i));
    }

    const FramePixels& pixels = world ? a.reader.world() : a.reader.frame();
    std::vector<uint8_t> states;

    if (!options.picture.empty())
    {
        states.assign(static_cast<size_t>(a.reader.width()) * a.reader.height(), 0);
    }

    const FrameColourComparison result = compareFrameColours(pixels, colours, b.bmp, mask, states);

    compared = result.compared;

    if (!result.sameSize)
    {
        std::printf("They differ: A is %u x %u, B %u x %u.\n", static_cast<unsigned>(a.reader.width()),
                    static_cast<unsigned>(a.reader.height()), static_cast<unsigned>(b.bmp.width),
                    static_cast<unsigned>(b.bmp.height));
        share = 0;

        return kDiffer;
    }

    share = shareOf(result);
    std::printf("Colours (%s): %" PRIu64 " pixels compared, %" PRIu64 " agree (%s)",
                options.overlay ? "overlay"
                : world         ? "world"
                                : "frame",
                result.compared, result.agree, percentText(share).c_str());

    if (result.differ() != 0)
    {
        std::printf(", the first that does not at %u,%u: A (%s), B (%s)", static_cast<unsigned>(result.firstX),
                    static_cast<unsigned>(result.firstY), colourText(result.firstA).c_str(),
                    colourText(result.firstB).c_str());
    }

    std::printf("; %" PRIu64 " left out by the mask\n", result.leftOut);

    if (!options.picture.empty())
    {
        if (!writePicture(options.picture, a.reader, pixels, states))
        {
            std::fprintf(stderr, "%s: cannot be written\n", options.picture.c_str());
            return kBadFile;
        }

        std::printf("Wrote %s\n", options.picture.c_str());
    }

    if (share < options.agree)
    {
        std::printf("They differ: %s agree, at least %s wanted.\n", percentText(share).c_str(),
                    percentText(options.agree).c_str());

        return kDiffer;
    }

    std::printf("The same: %s agree, at least %s wanted.\n", percentText(share).c_str(),
                percentText(options.agree).c_str());

    return kSame;
}

// Two RGB pictures (--rgb-both): kSame when the share agreeing is not below --agree, kDiffer, kBadFile.
int compareRgbPictureFiles(const Options& options, const std::string& pathA, const std::string& pathB, bool heads,
                           uint32_t& share)
{
    RgbPicture a;
    RgbPicture b;

    if (!openRgb(pathA, a) || !openRgb(pathB, b))
    {
        return kBadFile;
    }

    if (heads)
    {
        std::printf("A: %s: an RGB picture, %u x %u\n", pathA.c_str(), static_cast<unsigned>(a.bmp.width),
                    static_cast<unsigned>(a.bmp.height));
        std::printf("B: %s: an RGB picture, %u x %u\n", pathB.c_str(), static_cast<unsigned>(b.bmp.width),
                    static_cast<unsigned>(b.bmp.height));
    }

    const RgbPictureComparison result = compareRgbPictures(a.bmp, b.bmp, options.within);

    if (!result.colours.sameSize)
    {
        std::printf("They differ: A is %u x %u, B %u x %u.\n", static_cast<unsigned>(a.bmp.width),
                    static_cast<unsigned>(a.bmp.height), static_cast<unsigned>(b.bmp.width),
                    static_cast<unsigned>(b.bmp.height));
        share = 0;

        return kDiffer;
    }

    share = shareOf(result.colours);
    std::printf("Colours (within %u): %" PRIu64 " pixels compared, %" PRIu64 " agree (%s), the largest difference %u",
                static_cast<unsigned>(options.within), result.colours.compared, result.colours.agree,
                percentText(share).c_str(), static_cast<unsigned>(result.largest));

    if (result.colours.differ() != 0)
    {
        std::printf(", the first beyond at %u,%u: A (%s), B (%s)", static_cast<unsigned>(result.colours.firstX),
                    static_cast<unsigned>(result.colours.firstY), colourText(result.colours.firstA).c_str(),
                    colourText(result.colours.firstB).c_str());
    }

    std::printf("\n");

    if (share < options.agree)
    {
        std::printf("They differ: %s agree, at least %s wanted.\n", percentText(share).c_str(),
                    percentText(options.agree).c_str());

        return kDiffer;
    }

    std::printf("The same: %s agree, at least %s wanted.\n", percentText(share).c_str(),
                percentText(options.agree).c_str());

    return kSame;
}

// Each frame of A's manifest against B's RGB picture of the same step and view (--rgb --manifest; with --rgb-both A's
// pictures too are RGB ones): the lowest share.
int compareRgbManifests(const Options& options)
{
    Manifest a;
    Manifest b;

    if (!openManifest(options.a, a) || !openManifest(options.b, b))
    {
        return kBadFile;
    }

    const bool byOverlay = options.overlayIs || options.overlayNot;
    uint32_t compared = 0;
    uint32_t leftOut = 0;
    uint32_t differ = 0;
    uint32_t lowest = 10000;
    std::string lowestName;
    uint64_t sum = 0;

    for (size_t i = 0; i < a.manifest.count(); ++i)
    {
        const FrameManifestEntry& entry = a.manifest.entry(i);

        std::printf("Frame %s:\n", frameName(entry).c_str());

        const std::optional<size_t> inB = b.manifest.find(entry.step, entry.view);

        if (!inB)
        {
            std::printf("Only in A: %s\n", a.file(entry).c_str());
            ++differ;
            lowest = 0;
            lowestName = frameName(entry);

            continue;
        }

        uint32_t share = 0;
        uint64_t pixels = 0;
        const std::string fileB = b.file(b.manifest.entry(*inB));
        const int result = options.rgbBoth ? compareRgbPictureFiles(options, a.file(entry), fileB, false, share)
                                           : compareRgbFiles(options, a.file(entry), fileB, false, share, pixels);

        if (result == kBadFile)
        {
            return kBadFile;
        }

        if ((options.overlayIs && pixels != *options.overlayIs) ||
            (options.overlayNot && pixels == *options.overlayNot))
        {
            std::printf("Left out: its overlay has %" PRIu64 " pixels\n", pixels);
            ++leftOut;

            continue;
        }

        ++compared;
        sum += share;
        differ += result == kDiffer ? 1 : 0;

        if (share < lowest || lowestName.empty())
        {
            lowest = share < lowest ? share : lowest;
            lowestName = frameName(entry);
        }
    }

    for (size_t i = 0; i < b.manifest.count(); ++i)
    {
        const FrameManifestEntry& entry = b.manifest.entry(i);

        if (!a.manifest.find(entry.step, entry.view))
        {
            std::printf("Note: picture %s only in B: not compared\n", frameName(entry).c_str());
        }
    }

    if (byOverlay)
    {
        std::printf("%u picture%s left out by the overlay's pixels.\n", static_cast<unsigned>(leftOut),
                    leftOut == 1 ? "" : "s");
    }

    if (compared == 0 && differ == 0)
    {
        std::printf("0 pictures compared.\n");
        return kSame;
    }

    std::printf("%u picture%s compared, the lowest share %s (%s), on average %s; %u below %s.\n",
                static_cast<unsigned>(compared), compared == 1 ? "" : "s", percentText(lowest).c_str(),
                lowestName.c_str(), percentText(compared == 0 ? 0 : static_cast<uint32_t>(sum / compared)).c_str(),
                static_cast<unsigned>(differ), percentText(options.agree).c_str());

    return differ == 0 ? kSame : kDiffer;
}

int dump(const Options& options)
{
    Frame frame;

    if (!openFrame(options.dump, frame))
    {
        return kBadFile;
    }

    const FrameReader& reader = frame.reader;

    std::printf("Frame %s: format version %u, %u x %u\n", options.dump.c_str(), static_cast<unsigned>(reader.version()),
                static_cast<unsigned>(reader.width()), static_cast<unsigned>(reader.height()));

    for (uint16_t i = 0; i < reader.propertyCount(); ++i)
    {
        const TraceProperty property = reader.property(i);

        std::printf("  %s = %s\n", text(property.key).c_str(), text(property.value).c_str());
    }

    std::printf("Inputs: %u\n", static_cast<unsigned>(reader.inputCount()));

    for (uint16_t i = 0; i < reader.inputCount(); ++i)
    {
        const FrameInput input = reader.input(i);
        std::string type = text(traceTypeName(input.value.type));

        if (traceTypeSize(input.value.type) == 0)
        {
            type += std::to_string(input.value.bytes.size());
        }

        std::printf("  %s %s = %s\n", text(input.name).c_str(), type.c_str(), valueText(input.value, false).c_str());
    }

    std::printf("The world's frame: %s\n", reader.hasWorld() ? "yes" : "no");

    if (!reader.hasItems())
    {
        std::printf("Primitives: none\n");
    }
    else
    {
        std::printf("Primitives: %u, of %u kinds\n", static_cast<unsigned>(reader.itemCount()),
                    static_cast<unsigned>(reader.kindCount()));

        for (uint16_t k = 0; k < reader.kindCount(); ++k)
        {
            const FrameKind& kind = reader.kind(k);
            std::string line = "  " + text(kind.name) + ":";

            for (size_t f = 0; f < kind.fieldCount; ++f)
            {
                const TraceField field = kind.field(f);

                line += (f == 0 ? " " : ", ") + text(field.name) + " " + text(traceTypeName(field.type));
            }

            if (kind.pointFieldCount != 0)
            {
                line += "; points:";

                for (size_t f = 0; f < kind.pointFieldCount; ++f)
                {
                    const TraceField field = kind.pointField(f);

                    line += (f == 0 ? " " : ", ") + text(field.name) + " " + text(traceTypeName(field.type));
                }
            }

            std::printf("%s\n", line.c_str());
        }
    }

    if (options.items)
    {
        FrameItemCursor cursor = reader.items();
        FrameItem item;
        uint32_t printed = 0;

        while (cursor.next(item))
        {
            if (item.index >= options.firstItem && item.index <= options.lastItem)
            {
                ++printed;
                std::printf("item %u: %s\n", static_cast<unsigned>(item.index), itemLine(reader, item).c_str());
            }
        }

        if (printed == 0)
        {
            std::printf("No item in %u..%u\n", static_cast<unsigned>(options.firstItem),
                        static_cast<unsigned>(options.lastItem));
        }
    }

    if (!options.exportWorld.empty())
    {
        if (!reader.hasWorld())
        {
            std::fprintf(stderr, "%s: no world's frame to export\n", options.dump.c_str());
            return kBadFile;
        }

        FramePalette palette{};

        for (uint32_t i = 0; i < palette.size(); ++i)
        {
            palette[i] = reader.colour(static_cast<uint8_t>(i));
        }

        if (!writeBmpFile(options.exportWorld, reader.width(), reader.height(), reader.world().bytes, palette))
        {
            std::fprintf(stderr, "%s: cannot be written\n", options.exportWorld.c_str());
            return kBadFile;
        }

        std::printf("Wrote %s\n", options.exportWorld.c_str());
    }

    return kSame;
}

} // namespace

int main(int argc, char** argv)
{
    Options options;

    if (const std::optional<std::string> wrong = parseOptions(argc, argv, options))
    {
        std::fprintf(stderr, "frame-diff: %s\n\n%.*s", wrong->c_str(), static_cast<int>(kUsage.size()), kUsage.data());
        return kWrongCommandLine;
    }

    if (options.help)
    {
        std::printf("%.*s", static_cast<int>(kUsage.size()), kUsage.data());
        return kSame;
    }

    if (!options.dump.empty())
    {
        return dump(options);
    }

    if (options.rgb || options.rgbBoth)
    {
        uint32_t share = 0;
        uint64_t pixels = 0;

        return options.manifest  ? compareRgbManifests(options)
               : options.rgbBoth ? compareRgbPictureFiles(options, options.a, options.b, true, share)
                                 : compareRgbFiles(options, options.a, options.b, true, share, pixels);
    }

    return options.manifest ? compareManifests(options)
                            : compareFiles(options, options.a, options.b, options.pair, true);
}
