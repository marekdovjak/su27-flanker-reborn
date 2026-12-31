// reborn_frame_times_check: a --frame-times file read back through data's reader and checked (.claude/docs/app.md
// "The frame times"): every refresh's line reads, the refreshes counted from 0 without a gap, the F12 switches as
// many as expected and each one the mode's change, a mode's line between them the same mode; with --clock <hz> the
// loop's clock a refresh of that rate per line, the swap the clock's, no refresh missed; with --smooth <way> every
// modern refresh drawn by that way, the drawn state behind the picture's moment measured, never below 0 nor a second
// or more. Prints a summary (with the smooth motion's: how far behind on average and at most, prediction's largest
// correction); with --whole-ground the first modern picture had its whole ground: its building took longer than in all
// the later ones together.
//   reborn_frame_times_check <file> [--switches <n>] [--clock <hz>] [--start modern|classic]
//                            [--smooth off|interpolate|predict] [--whole-ground]
// Exit 0 when it holds, 1 when not, 2 a wrong command line.
#include "data/FrameTimes.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

using namespace reborn::data;

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        std::fputs("Usage: reborn_frame_times_check <file> [--switches <n>] [--clock <hz>]\n"
                   "                                [--start modern|classic|classic-smooth] [--cycle]\n"
                   "                                [--smooth off|interpolate|predict] [--whole-ground]\n",
                   stderr);

        return 2;
    }

    long long switchesExpected = -1;
    long long clockHz = 0;
    int startMode = -1;
    int smoothWay = -1;
    bool cycle = false;
    bool wholeGround = false;

    for (int i = 2; i < argc; i += 2)
    {
        const std::string_view option = argv[i];

        if (option == "--cycle")
        {
            // Each switch the next mode of F12's cycle: modern, classic flat, classic smooth (app.md).
            cycle = true;
            --i;

            continue;
        }

        if (option == "--whole-ground")
        {
            wholeGround = true;
            --i;

            continue;
        }

        if (i + 1 >= argc)
        {
            std::fprintf(stderr, "%s needs a value\n", argv[i]);
            return 2;
        }

        if (option == "--switches")
        {
            switchesExpected = std::atoll(argv[i + 1]);
        }
        else if (option == "--clock")
        {
            clockHz = std::atoll(argv[i + 1]);
        }
        else if (option == "--start")
        {
            const std::string_view start = argv[i + 1];

            startMode = start == "classic" ? 1 : start == "classic-smooth" ? 2 : 0;
        }
        else if (option == "--smooth")
        {
            const std::string_view way = argv[i + 1];

            smoothWay = way == "interpolate" ? 1 : way == "predict" ? 2 : 0;
        }
        else
        {
            std::fprintf(stderr, "unknown option %s\n", argv[i]);
            return 2;
        }
    }

    std::ifstream in(argv[1], std::ios::binary);

    if (!in)
    {
        std::fprintf(stderr, "%s cannot be read\n", argv[1]);
        return 1;
    }

    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());

    FrameTimesReader reader;
    FrameTimesHead head;
    const FrameTimesError opened = reader.open(text, head);

    if (opened != FrameTimesError::None)
    {
        std::fprintf(stderr, "%s, line %u: %s\n", argv[1], reader.line(),
                     std::string(frameTimesErrorText(opened)).c_str());

        return 1;
    }

    int failures = 0;

    const auto fail = [&](uint64_t refresh, const char* what)
    {
        if (failures < 20)
        {
            std::fprintf(stderr, "refresh %llu: %s\n", static_cast<unsigned long long>(refresh), what);
        }

        ++failures;
    };

    if (clockHz != 0 && head.displayClockHz != static_cast<uint32_t>(clockHz))
    {
        fail(0, "the head's display clock is not the one given");
    }

    FrameTimeRecord record;
    uint64_t count = 0;
    uint64_t frames = 0;
    uint64_t switches = 0;
    uint64_t modern = 0;
    uint64_t classic = 0;
    uint64_t classicSmooth = 0;
    uint64_t missed = 0;
    uint64_t gpuMeasured = 0;
    int64_t cpuMax = 0;
    int64_t gpuMax = 0;
    int64_t frameMax = 0;
    int64_t behindSum = 0;
    int64_t behindMax = 0;
    uint64_t behindCount = 0;
    int64_t jumpMmMax = 0;
    int64_t jumpMilliDegreesMax = 0;
    uint64_t jumps = 0;
    int64_t firstBuildUs = -1; // the first modern picture's
    int64_t laterBuildUs = 0;
    FrameTimesMode mode = FrameTimesMode::Modern;

    while (reader.next(record))
    {
        if (record.refresh != count)
        {
            fail(record.refresh, "not the next refresh");
        }

        if (count == 0 && startMode >= 0 && static_cast<int>(record.mode) != startMode && !record.switched)
        {
            fail(record.refresh, "the first refresh is not in the mode the flight started in");
        }

        if (count != 0 && record.mode != mode && !record.switched)
        {
            fail(record.refresh, "the mode changed without a switch");
        }

        if (record.switched)
        {
            ++switches;

            const FrameTimesMode next = mode == FrameTimesMode::Modern    ? FrameTimesMode::Classic
                                        : mode == FrameTimesMode::Classic ? FrameTimesMode::ClassicSmooth
                                                                          : FrameTimesMode::Modern;

            if (cycle && count != 0 && record.mode != next)
            {
                fail(record.refresh, "a switch not to the next mode of F12's cycle");
            }
        }

        mode = record.mode;
        (record.mode == FrameTimesMode::Modern    ? modern
         : record.mode == FrameTimesMode::Classic ? classic
                                                  : classicSmooth) += 1;

        if (record.frameUs >= 0)
        {
            ++frames;
            frameMax = record.frameUs > frameMax ? record.frameUs : frameMax;
        }

        if (record.gpuUs >= 0)
        {
            ++gpuMeasured;
            gpuMax = record.gpuUs > gpuMax ? record.gpuUs : gpuMax;
        }

        cpuMax = record.cpuUs > cpuMax ? record.cpuUs : cpuMax;

        if (record.mode == FrameTimesMode::Modern)
        {
            laterBuildUs += firstBuildUs < 0 ? 0 : record.buildUs;
            firstBuildUs = firstBuildUs < 0 ? record.buildUs : firstBuildUs;
        }

        missed += record.missed;

        if (record.sinceUs < 0 || record.cpuUs < 0)
        {
            fail(record.refresh, "a time below 0");
        }

        if (smoothWay >= 0 && record.mode == FrameTimesMode::Modern)
        {
            if (static_cast<int>(record.smooth) != smoothWay)
            {
                fail(record.refresh, "a modern refresh drawn by another smooth way");
            }

            if (record.behindUs < 0 || record.behindUs >= 1000000)
            {
                fail(record.refresh, "the drawn state not measured, or behind the moment by less than 0 or a second");
            }

            behindSum += record.behindUs;
            behindMax = record.behindUs > behindMax ? record.behindUs : behindMax;
            ++behindCount;

            if (record.jumpMm != 0 || record.jumpMilliDegrees != 0)
            {
                ++jumps;
            }

            jumpMmMax = record.jumpMm > jumpMmMax ? record.jumpMm : jumpMmMax;
            jumpMilliDegreesMax =
                record.jumpMilliDegrees > jumpMilliDegreesMax ? record.jumpMilliDegrees : jumpMilliDegreesMax;
        }

        if (clockHz != 0)
        {
            const int64_t expected = static_cast<int64_t>(record.refresh * 1000000ull / static_cast<uint64_t>(clockHz));

            if (record.timeUs != expected)
            {
                fail(record.refresh, "the loop's clock is not a refresh of the display clock's rate per line");
            }

            if (record.swap != FrameTimesSwap::Clock || record.missed != 0)
            {
                fail(record.refresh, "with the display clock the swap is the clock's and nothing is missed");
            }
        }

        ++count;
    }

    if (reader.error() != FrameTimesError::None)
    {
        std::fprintf(stderr, "%s, line %u: %s\n", argv[1], reader.line(),
                     std::string(frameTimesErrorText(reader.error())).c_str());

        return 1;
    }

    if (count == 0 || frames == 0)
    {
        fail(0, "no refresh, or no simulation frame");
    }

    if (switchesExpected >= 0 && switches != static_cast<uint64_t>(switchesExpected))
    {
        std::fprintf(stderr, "%llu F12 switches, %lld expected\n", static_cast<unsigned long long>(switches),
                     switchesExpected);
        ++failures;
    }

    std::printf(
        "%s: %llu refreshes (%llu modern, %llu classic, %llu classic smooth), %llu frames, %llu F12 switches, "
        "%llu missed; the slowest: renderer CPU %lld us, GPU %lld us (%llu measured), simulation frame %lld us\n",
        argv[1], static_cast<unsigned long long>(count), static_cast<unsigned long long>(modern),
        static_cast<unsigned long long>(classic), static_cast<unsigned long long>(classicSmooth),
        static_cast<unsigned long long>(frames), static_cast<unsigned long long>(switches),
        static_cast<unsigned long long>(missed), static_cast<long long>(cpuMax), static_cast<long long>(gpuMax),
        static_cast<unsigned long long>(gpuMeasured), static_cast<long long>(frameMax));

    if (wholeGround)
    {
        if (firstBuildUs <= laterBuildUs)
        {
            fail(0, "the first modern picture did not wait for the whole ground");
        }

        std::printf("the ground's building: %lld us before the first modern picture, %lld us in the later ones\n",
                    static_cast<long long>(firstBuildUs), static_cast<long long>(laterBuildUs));
    }

    if (smoothWay >= 0)
    {
        if (behindCount == 0)
        {
            fail(0, "no modern refresh to measure the smooth motion by");
        }

        std::printf("the smooth motion: behind the moment %lld us on average, %lld at most; prediction's corrections "
                    "of the camera's subject %llu, the largest %lld mm and %lld 1/1000 degree\n",
                    static_cast<long long>(behindCount == 0 ? 0 : behindSum / static_cast<int64_t>(behindCount)),
                    static_cast<long long>(behindMax), static_cast<unsigned long long>(jumps),
                    static_cast<long long>(jumpMmMax), static_cast<long long>(jumpMilliDegreesMax));
    }

    return failures == 0 ? 0 : 1;
}
