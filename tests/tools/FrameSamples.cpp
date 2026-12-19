// Writes the frames, masks and manifests tools/frame-diff's ctest cases compare (tests/CMakeLists.txt): the sample
// frame of tests/unit/data/FrameSample.h at 64 x 48 and its variations, the reference's second run, a frame of another
// version, a damaged one, a plain BMP.
//   reborn_frame_samples <folder>
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it

#include "data/Frame.h"
#include "unit/data/FrameSample.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

using namespace reborn::data;
using reborn::test::SampleFrame;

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

// The sample at the size of the ctest cases: 64 x 48, its bottom 8 rows the overlay.
SampleFrame sample()
{
    SampleFrame frame{};
    frame.width = 64;
    frame.height = 48;
    frame.overlayRows = 8;
    return frame;
}

std::vector<uint8_t> frameOf(const SampleFrame& frame)
{
    MemorySink sink;
    const FrameWriteError error = reborn::test::writeSampleFrame(sink, frame);
    if (error != FrameWriteError::None)
    {
        std::fprintf(stderr, "the sample frame was not written: %s\n", std::string(frameWriteErrorText(error)).c_str());
        std::exit(1);
    }
    return sink.bytes_;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::fprintf(stderr, "Usage: reborn_frame_samples <folder>\n");
        return 2;
    }
    const std::filesystem::path folder = argv[1];
    std::error_code error;
    std::filesystem::create_directories(folder, error);

    SampleFrame same = sample();
    same.writer = "the recorder";
    // The reference's second run: it disagrees with the first in a pixel, an input, a corner and a colour.
    SampleFrame pair = sample();
    pair.changeX = 10;
    pair.changeY = 5;
    pair.changeInput = 7;
    pair.cornerItem = 1;
    pair.cornerPoint = 0;
    pair.changeColour = 40;
    // Another value in each of those places: within the pair's noise.
    SampleFrame noisy = pair;
    noisy.changeBy = 2;
    noisy.changeInput = 9;
    noisy.cornerBy = 4;
    noisy.changeColour = -1;
    SampleFrame pixel = sample();
    pixel.changeX = 20;
    pixel.changeY = 7;
    SampleFrame world = sample();
    world.changeX = 3;
    world.changeY = 3;
    world.changeWorld = true;
    SampleFrame overlay = sample();
    overlay.otherOverlay = true;
    SampleFrame corner = sample();
    corner.cornerItem = 4;
    corner.cornerPoint = 1;
    corner.cornerBy = -2;
    SampleFrame missing = sample();
    missing.dropItem = 2;
    SampleFrame colour = sample();
    colour.changeColour = 77;
    SampleFrame input = sample();
    input.changeInput = -1;
    SampleFrame size = sample();
    size.width = 32;
    SampleFrame newer = sample();
    newer.newer = true;

    const std::vector<uint8_t> a = frameOf(sample());
    std::vector<uint8_t> version = a;
    const size_t part = kFramePixelOffset + 64 * 48;
    version[part + 8] = 2;
    std::vector<uint8_t> damaged = a;
    damaged.resize(damaged.size() - 5);
    const std::vector<uint8_t> plain(a.begin(), a.begin() + static_cast<std::ptrdiff_t>(part));

    // A mask: 0 (left out) around the pixel at 20,7 (columns 16..23, rows 4..9), 1 elsewhere.
    std::vector<uint8_t> maskPixels(64 * 48, 1);
    for (uint32_t y = 4; y <= 9; ++y)
    {
        for (uint32_t x = 16; x <= 23; ++x)
        {
            maskPixels[y * 64 + x] = 0;
        }
    }
    FramePalette maskPalette{};
    maskPalette[1] = Rgb{255, 255, 255};
    MemorySink mask;
    writeBmp8(mask, 64, 48, maskPixels, maskPalette);

    bool ok = save(folder / "a.bmp", a) && save(folder / "a-outside.bmp", a) &&
              save(folder / "same.bmp", frameOf(same)) && save(folder / "pair.bmp", frameOf(pair)) &&
              save(folder / "noisy.bmp", frameOf(noisy)) && save(folder / "pixel.bmp", frameOf(pixel)) &&
              save(folder / "world.bmp", frameOf(world)) && save(folder / "overlay.bmp", frameOf(overlay)) &&
              save(folder / "corner.bmp", frameOf(corner)) && save(folder / "missing.bmp", frameOf(missing)) &&
              save(folder / "colour.bmp", frameOf(colour)) && save(folder / "input.bmp", frameOf(input)) &&
              save(folder / "size.bmp", frameOf(size)) && save(folder / "newer.bmp", frameOf(newer)) &&
              save(folder / "version.bmp", version) && save(folder / "damaged.bmp", damaged) &&
              save(folder / "plain.bmp", plain) && save(folder / "mask.bmp", mask.bytes_);
    ok = ok &&
         saveText(folder / "a.txt",
                  "# the sample flight's frames\nstep 80 file a.bmp\nstep 80 view outside file a-outside.bmp\n") &&
         saveText(folder / "b-same.txt", "step 80 view outside file same.bmp\nstep 80 file same.bmp\n") &&
         saveText(folder / "b-differ.txt",
                  "step 80 file pixel.bmp\nstep 80 view outside file same.bmp\nstep 160 file same.bmp\n") &&
         saveText(folder / "b-missing.txt", "step 80 file same.bmp\n") &&
         saveText(folder / "b-noisy.txt", "step 80 file noisy.bmp\nstep 80 view outside file same.bmp\n") &&
         saveText(folder / "pair.txt", "step 80 file pair.bmp\n") && saveText(folder / "bad.txt", "frame 80\n");
    if (!ok)
    {
        std::fprintf(stderr, "%s: the samples could not be written\n", folder.string().c_str());
        return 1;
    }
    std::printf("Wrote the samples into %s\n", folder.string().c_str());
    return 0;
}
