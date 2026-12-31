// Writes the traces and noise lists tools/trace-diff's ctest cases compare (tests/CMakeLists.txt): the sample flight of
// tests/unit/data/TraceSample.h and its variations, a trace of another version, a damaged one.
//   reborn_trace_samples <folder>
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it

#include "data/Trace.h"
#include "unit/data/TraceSample.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

using namespace reborn::data;
using reborn::test::SampleFlight;

namespace
{

class MemorySink final : public TraceSink
{
public:
    bool write(std::span<const uint8_t> bytes) override
    {
        bytes_.insert(bytes_.end(), bytes.begin(), bytes.end());
        return true;
    }

    std::vector<uint8_t> bytes_;
};

bool save(const std::filesystem::path& path, const std::vector<uint8_t>& bytes)
{
    std::FILE* file = std::fopen(path.string().c_str(), "wb");

    if (file == nullptr)
    {
        return false;
    }

    const bool ok = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();

    return std::fclose(file) == 0 && ok;
}

bool saveText(const std::filesystem::path& path, std::string_view text)
{
    return save(path, std::vector<uint8_t>(text.begin(), text.end()));
}

std::vector<uint8_t> traceOf(const SampleFlight& flight)
{
    MemorySink sink;

    if (reborn::test::writeSampleFlight(sink, flight) != TraceWriteError::None)
    {
        std::fprintf(stderr, "the sample flight was not written\n");
        std::exit(1);
    }

    return sink.bytes_;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::fprintf(stderr, "Usage: reborn_trace_samples <folder>\n");
        return 2;
    }

    const std::filesystem::path folder = argv[1];
    std::error_code error;

    std::filesystem::create_directories(folder, error);

    SampleFlight same;

    same.writer = "the recorder";

    SampleFlight field;

    field.changeStep = 6;
    field.changeObject = 1;
    field.changeBy = 1;

    SampleFlight order;

    order.swapFrom = 4;

    SampleFlight shorter;

    shorter.steps = 7;

    SampleFlight cut = shorter;

    cut.end = TraceEnd::CutShort;
    cut.reason = "the game ended the flight";

    SampleFlight extra;

    extra.extraFrom = 8;

    SampleFlight head;

    head.mode = "FM11";
    head.otherControls = true;
    head.otherDamageType = true;

    SampleFlight newer;

    newer.newer = true;

    std::vector<uint8_t> version = traceOf(SampleFlight());

    version[8] = 2;

    std::vector<uint8_t> damaged = traceOf(SampleFlight());

    damaged.resize(damaged.size() - 5);

    bool ok = save(folder / "a.trace", traceOf(SampleFlight())) && save(folder / "same.trace", traceOf(same)) &&
              save(folder / "field.trace", traceOf(field)) && save(folder / "order.trace", traceOf(order)) &&
              save(folder / "short.trace", traceOf(shorter)) && save(folder / "cut.trace", traceOf(cut)) &&
              save(folder / "extra.trace", traceOf(extra)) && save(folder / "head.trace", traceOf(head)) &&
              save(folder / "newer.trace", traceOf(newer)) && save(folder / "version.trace", version) &&
              save(folder / "damaged.trace", damaged);

    ok = ok && saveText(folder / "noise-field.txt", "# position.x differs between two runs\nfield position.x\n") &&
         saveText(folder / "noise-order.txt", "where id=11 steps 4-   # an object that comes and goes\n") &&
         saveText(folder / "noise-bad.txt", "fields position.x\n") &&
         saveText(folder / "noise-unknown.txt", "field position.x\nfield positon.y\n");

    if (!ok)
    {
        std::fprintf(stderr, "%s: the samples could not be written\n", folder.string().c_str());
        return 1;
    }

    std::printf("Wrote the samples into %s\n", folder.string().c_str());

    return 0;
}
