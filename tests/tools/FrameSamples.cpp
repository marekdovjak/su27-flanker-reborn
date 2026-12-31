// Writes the frames, masks and manifests tools/frame-diff's ctest cases compare (tests/CMakeLists.txt): the sample
// frame of tests/unit/data/FrameSample.h at 64 x 48 and its variations, the reference's second run, a frame of another
// version, a damaged one, a plain BMP; and the frames of tools/frame-replay's cases (ReplaySample), whose 3D world's
// picture and final picture are what their primitives draw.
//   reborn_frame_samples <folder>
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it

#include "data/Frame.h"
#include "unit/data/FrameSample.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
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

// A frame for tools/frame-replay, 64 x 48, its view the top 40 rows, its primitives with the recorder's kinds: the
// world (a polygon over the whole view, a pixel at 5,5) and the overlay (a polygon over the bottom 8 rows). The 3D
// world's picture is the view drawn, below it what "the previous picture" left (7); the final picture the same with
// the overlay. The variations change one thing each.
struct ReplaySample
{
    int16_t worldClipBottom = 39; // 38: the view's last row not drawn
    uint8_t pixelInPictures = 60; // the pixel's colour in the pictures (the item draws 60)
    uint8_t overlayInFinal = 70;  // the overlay's colour in the final picture (the item draws 70)
    bool extraItem = false;       // a frame.clear after the rest: a kind the replay does not draw
};

std::vector<uint8_t> replayFrameOf(const ReplaySample& variation)
{
    constexpr uint32_t kWidth = 64;
    constexpr uint32_t kHeight = 48;
    constexpr uint32_t kViewRows = 40;
    std::vector<uint8_t> world(kWidth * kHeight, 7);

    for (uint32_t y = 0; y < kViewRows; ++y)
    {
        for (uint32_t x = 0; x < kWidth; ++x)
        {
            world[y * kWidth + x] = 50;
        }
    }

    world[5 * kWidth + 5] = variation.pixelInPictures;

    std::vector<uint8_t> final = world;

    for (uint32_t y = kViewRows; y < kHeight; ++y)
    {
        for (uint32_t x = 0; x < kWidth; ++x)
        {
            final[y * kWidth + x] = variation.overlayInFinal;
        }
    }

    FramePalette palette{};

    for (size_t i = 0; i < palette.size(); ++i)
    {
        palette[i] = Rgb{static_cast<uint8_t>(i), static_cast<uint8_t>(255 - i), 128};
    }

    const std::array<TraceProperty, 4> properties = {{
        {"writer", "the recorder"},
        {"flight", "track"},
        {"flight.file", "AIR1.TRK"},
        {"mode", "FM10"},
    }};
    FrameInputs inputs;

    inputs.add("step", TraceType::U32, 80);
    inputs.add("picture", TraceType::U32, 75);
    inputs.add("view", TraceType::U8, 2);
    inputs.add("view.left", TraceType::I16, 0);
    inputs.add("view.top", TraceType::I16, 0);
    inputs.add("view.right", TraceType::I16, kWidth - 1);
    inputs.add("view.bottom", TraceType::I16, kViewRows - 1);
    inputs.add("world.items", TraceType::U32, 2);

    // The drawing state every kind starts with, then each kind's own fields (frames.md "KIND and ITEM").
#define REBORN_STATE_FIELDS                                                                                            \
    TraceFieldSpec{"target", TraceType::U8, 1}, TraceFieldSpec{"centre.x", TraceType::I16, 2},                         \
        TraceFieldSpec{"centre.y", TraceType::I16, 2}, TraceFieldSpec{"clip.left", TraceType::I16, 2},                 \
        TraceFieldSpec{"clip.top", TraceType::I16, 2}, TraceFieldSpec{"clip.right", TraceType::I16, 2},                \
        TraceFieldSpec{"clip.bottom", TraceType::I16, 2}
    const std::array<TraceFieldSpec, 11> polygonFields = {{REBORN_STATE_FIELDS,
                                                           {"colour", TraceType::U8, 1},
                                                           {"colour2", TraceType::U8, 1},
                                                           {"fill", TraceType::U8, 1},
                                                           {"pattern", TraceType::U64, 8}}};
    const std::array<TraceFieldSpec, 2> pointFields = {{{"x", TraceType::I16, 2}, {"y", TraceType::I16, 2}}};
    const std::array<TraceFieldSpec, 10> pixelFields = {
        {REBORN_STATE_FIELDS, {"colour", TraceType::U8, 1}, {"x", TraceType::I32, 4}, {"y", TraceType::I32, 4}}};
    const std::array<TraceFieldSpec, 8> clearFields = {{REBORN_STATE_FIELDS, {"screen", TraceType::U8, 1}}};
#undef REBORN_STATE_FIELDS
    const std::array<FrameKindSpec, 3> kinds = {{
        {"polygon", polygonFields, pointFields},
        {"pixel", pixelFields, {}},
        {"frame.clear", clearFields, {}},
    }};

    MemorySink sink;
    FrameWriter writer(sink);
    FrameHeadSpec head;

    head.width = kWidth;
    head.height = kHeight;
    head.pixels = final;
    head.palette = &palette;
    head.properties = properties;
    head.inputs = &inputs;
    writer.begin(head);
    writer.writeWorld(world);
    writer.writeKinds(kinds);

    FrameValues record;

    const auto state = [&](int16_t centreX, int16_t centreY, int16_t clipBottom)
    {
        record.setInt(0, 1);
        record.setInt(1, centreX);
        record.setInt(2, centreY);
        record.setInt(3, 0);
        record.setInt(4, 0);
        record.setInt(5, kWidth - 1);
        record.setInt(6, clipBottom);
    };

    const auto polygon =
        [&](int16_t centreX, int16_t centreY, int16_t clipBottom, uint8_t colour, std::array<int16_t, 8> corners)
    {
        record.layOut(polygonFields);
        state(centreX, centreY, clipBottom);
        record.setInt(7, colour);
        record.setInt(8, 10);

        std::vector<uint8_t> points;
        FrameValues point;

        point.layOut(pointFields);

        for (size_t i = 0; i < corners.size(); i += 2)
        {
            point.setInt(0, corners[i]);
            point.setInt(1, corners[i + 1]);
            points.insert(points.end(), point.bytes().begin(), point.bytes().end());
        }

        writer.writeItem(0, record.bytes(), points);
    };

    // The world: a polygon past the view on every side, relative to the view's centre 32,20; the pixel at 5,5.
    polygon(32, 20, variation.worldClipBottom, 50, {-40, -30, 40, -30, 40, 30, -40, 30});
    record.layOut(pixelFields);
    state(32, 20, 39);
    record.setInt(7, 60);
    record.setInt(8, -27);
    record.setInt(9, -15);
    writer.writeItem(1, record.bytes());

    // The overlay: the rows below the view, in the frame's pixels.
    polygon(0, 0, kHeight - 1, 70, {-5, 40, 70, 40, 70, 60, -5, 60});

    if (variation.extraItem)
    {
        record.layOut(clearFields);
        state(0, 0, kHeight - 1);
        record.setInt(7, 1);
        writer.writeItem(2, record.bytes());
    }

    if (writer.finish() != FrameWriteError::None)
    {
        std::fprintf(stderr, "a replay sample was not written: %s\n",
                     std::string(frameWriteErrorText(writer.error())).c_str());
        std::exit(1);
    }

    return sink.bytes_;
}

} // namespace

// An RGB picture (a BMP of 24 bits, bottom up) of a frame's world (or its final picture) through its colours, with
// the pixels named changed: the modern renderer's picture as frame-diff --rgb reads it.
std::vector<uint8_t> rgbOf(const std::vector<uint8_t>& frame, bool world,
                           std::initializer_list<std::pair<uint32_t, uint32_t>> changed)
{
    FrameReader reader;

    if (reader.open(frame) != FrameError::None)
    {
        return {};
    }

    const FramePixels& pixels = world ? reader.world() : reader.frame();
    const uint32_t width = reader.width();
    const uint32_t height = reader.height();
    const uint32_t stride = (width * 3 + 3) & ~3u;
    std::vector<uint8_t> bmp(54 + static_cast<size_t>(stride) * height);

    const auto put32 = [&](size_t at, uint32_t value)
    {
        for (size_t i = 0; i < 4; ++i)
        {
            bmp[at + i] = static_cast<uint8_t>(value >> (8 * i));
        }
    };

    bmp[0] = 'B';
    bmp[1] = 'M';
    put32(2, static_cast<uint32_t>(bmp.size()));
    put32(10, 54);
    put32(14, 40);
    put32(18, width);
    put32(22, height);
    bmp[26] = 1;
    bmp[28] = 24;

    for (uint32_t y = 0; y < height; ++y)
    {
        for (uint32_t x = 0; x < width; ++x)
        {
            Rgb c = reader.colour(pixels.at(x, y));

            for (const auto& [cx, cy] : changed)
            {
                if (cx == x && cy == y)
                {
                    c.g = static_cast<uint8_t>(c.g ^ 0x40);
                }
            }

            const size_t at = 54 + static_cast<size_t>(height - 1 - y) * stride + static_cast<size_t>(x) * 3;

            bmp[at] = c.b;
            bmp[at + 1] = c.g;
            bmp[at + 2] = c.r;
        }
    }

    return bmp;
}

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
    ReplaySample gap;

    gap.worldClipBottom = 38;

    ReplaySample replayPixel;

    replayPixel.pixelInPictures = 61;

    ReplaySample overlayColour;

    overlayColour.overlayInFinal = 71;

    ReplaySample unknown;

    unknown.extraItem = true;
    ok = ok && save(folder / "replay-same.bmp", replayFrameOf({})) &&
         save(folder / "replay-gap.bmp", replayFrameOf(gap)) &&
         save(folder / "replay-pixel.bmp", replayFrameOf(replayPixel)) &&
         save(folder / "replay-overlay.bmp", replayFrameOf(overlayColour)) &&
         save(folder / "replay-unknown.bmp", replayFrameOf(unknown)) &&
         saveText(folder / "replay.txt", "step 80 file replay-same.bmp\nstep 160 file replay-pixel.bmp\n");

    // The RGB pictures of frame-diff --rgb: a's world as it is, with a pixel changed in the view (20,7) and one below
    // it (5,45, the overlay's rows); a's final picture.
    ok = ok && save(folder / "rgb-same.bmp", rgbOf(a, true, {})) &&
         save(folder / "rgb-pixels.bmp", rgbOf(a, true, {{20, 7}, {5, 45}})) &&
         save(folder / "rgb-frame.bmp", rgbOf(a, false, {})) &&
         saveText(folder / "rgb.txt",
                  "step 80 file rgb-same.bmp\nstep 80 view outside file rgb-pixels.bmp\nstep 160 file rgb-same.bmp\n");

    // Two frames whose overlays have another number of pixels (pixel.bmp's one more), for --overlay-is and
    // --overlay-not, each against a's final picture.
    ok = ok && saveText(folder / "overlays.txt", "step 80 file a.bmp\nstep 160 file pixel.bmp\n") &&
         saveText(folder / "rgb-overlays.txt", "step 80 file rgb-frame.bmp\nstep 160 file rgb-frame.bmp\n");

    // rgb.txt's pictures again for --rgb-both: the outside one now the same picture.
    ok = ok &&
         saveText(folder / "rgb-both.txt",
                  "step 80 file rgb-same.bmp\nstep 80 view outside file rgb-same.bmp\nstep 160 file rgb-same.bmp\n");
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
