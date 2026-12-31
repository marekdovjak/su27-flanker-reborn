// The check of a debriefing (.claude/docs/debriefing.md "Tests") against the original's file of the same flight: byte
// for byte, or with a step only the events before it (a flight that is not the original's whole yet).
//   reborn_debriefing_check <the original's debrf.tmp> <this program's> [<step>]
// The original leaves the events' length for the file's end: a recording stopped in its end dialog has none ("FM10"
// in its place); its events then go to the file's end. Exit codes: 0 the same, 1 they differ, 2 a file that cannot be
// read or is no debriefing.
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/Debriefing.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace reborn::data;

namespace
{
constexpr size_t kTitleLengthAt = 4 + 2 + sizeof(MissionHeadRecord);

struct File
{
    std::vector<uint8_t> bytes;
    DebriefingReader reader;
    bool closed = true;
};

uint32_t get(const std::vector<uint8_t>& bytes, size_t at, size_t size)
{
    uint32_t value = 0;

    for (size_t i = size; i > 0; --i)
    {
        value = value << 8 | bytes[at + i - 1];
    }

    return value;
}

bool read(const char* path, File& file)
{
    std::FILE* in = std::fopen(path, "rb");

    if (in == nullptr)
    {
        std::printf("%s: cannot be read\n", path);
        return false;
    }

    uint8_t buffer[65536];
    size_t got = 0;

    while ((got = std::fread(buffer, 1, sizeof buffer, in)) > 0)
    {
        file.bytes.insert(file.bytes.end(), buffer, buffer + got);
    }

    std::fclose(in);

    if (file.bytes.size() >= kTitleLengthAt + 2)
    {
        const size_t lengthAt = kTitleLengthAt + 2 + get(file.bytes, kTitleLengthAt, 2) + 2;

        if (lengthAt + 4 <= file.bytes.size() && std::equal(file.bytes.begin(), file.bytes.begin() + 4,
                                                            file.bytes.begin() + static_cast<ptrdiff_t>(lengthAt)))
        {
            file.closed = false;

            const size_t length = file.bytes.size() - lengthAt;

            for (size_t i = 0; i < 4; ++i)
            {
                file.bytes[lengthAt + i] = static_cast<uint8_t>(length >> (8 * i));
            }
        }
    }

    if (!file.reader.open(file.bytes))
    {
        std::printf("%s: no debriefing\n", path);
        return false;
    }

    return true;
}

void print(const char* whose, const DebriefingReader& reader, size_t index)
{
    if (index >= reader.eventCount())
    {
        std::printf("  %s: no event %zu\n", whose, index);
        return;
    }

    const DebriefingEvent e = reader.event(index);

    std::printf("  %s: event %zu, step %lld, what %X, side %u, class %X, kind %X, id %u, value %u\n", whose, index,
                static_cast<long long>(e.clock) - static_cast<long long>(reader.head().clock), unsigned{e.what},
                unsigned{e.side}, unsigned{e.objectClass}, unsigned{e.kind}, unsigned{e.id}, unsigned{e.value});
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 3 && argc != 4)
    {
        std::printf("reborn_debriefing_check <the original's debrf.tmp> <this program's> [<step>]\n");
        return 2;
    }

    File original;
    File own;

    if (!read(argv[1], original) || !read(argv[2], own))
    {
        return 2;
    }

    // The head and the title, to the events' type.
    const size_t before = kTitleLengthAt + 2 + original.reader.title().size() + 2;

    if (own.bytes.size() < before ||
        !std::equal(original.bytes.begin(), original.bytes.begin() + static_cast<ptrdiff_t>(before), own.bytes.begin()))
    {
        std::printf("The head or the title differs\n");
        return 1;
    }

    size_t count = std::max(original.reader.eventCount(), own.reader.eventCount());

    if (argc == 4)
    {
        // The events are in the steps' order (the player's own coming has the clock 0).
        const uint32_t until = original.reader.head().clock + static_cast<uint32_t>(std::strtoul(argv[3], nullptr, 10));

        const auto beforeStep = [until](const DebriefingReader& reader)
        {
            size_t n = 0;

            while (n < reader.eventCount() && reader.event(n).clock < until)
            {
                ++n;
            }

            return n;
        };

        count = std::max(beforeStep(original.reader), beforeStep(own.reader));
    }

    for (size_t i = 0; i < count; ++i)
    {
        const size_t at = before + 4 + i * sizeof(DebriefingEvent);

        if (i >= original.reader.eventCount() || i >= own.reader.eventCount() ||
            !std::equal(original.bytes.begin() + static_cast<ptrdiff_t>(at),
                        original.bytes.begin() + static_cast<ptrdiff_t>(at + sizeof(DebriefingEvent)),
                        own.bytes.begin() + static_cast<ptrdiff_t>(at)))
        {
            std::printf("The debriefings differ:\n");
            print("the original", original.reader, i);
            print("this program", own.reader, i);

            return 1;
        }
    }

    if (argc == 3 && (original.reader.size() != own.bytes.size() ||
                      !std::equal(own.bytes.begin(), own.bytes.end(), original.bytes.begin())))
    {
        std::printf("The files differ after their events\n");
        return 1;
    }

    std::printf("The same: %zu events%s%s\n", count, argc == 4 ? " before the step" : ", byte for byte",
                original.closed ? "" : " (the original's stopped in its end dialog: no length of the events)");

    return 0;
}
