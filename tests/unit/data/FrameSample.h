// A made-up frame written as a recorded frame, with the variations the tests need (a pixel changed, the overlay
// changed, a colour, an input, a corner moved, an item missing, the list cut short, a newer writer's additions). Used
// by the unit tests on every platform and by tests/tools/FrameSamples.cpp, which writes the frames tools/frame-diff's
// ctest cases compare. The values mean nothing: they only change from pixel to pixel and item to item.
#pragma once

#include "data/Frame.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::test
{

struct SampleFrame
{
    std::string_view writer = "reborn tests";
    std::string_view mode = "FM15";
    uint32_t width = 16;
    uint32_t height = 12;
    uint32_t step = 80;
    // The bottom rows are the overlay (the cockpit, the HUD): the frame has them, the world's frame not; the view's
    // rectangle ends above them.
    uint32_t overlayRows = 3;
    bool world = true;
    bool items = true;
    uint32_t itemCount = 6;
    // The final frame's pixel (x, y) changed by `changeBy` (the world's too with `changeWorld`).
    int64_t changeX = -1;
    int64_t changeY = -1;
    int32_t changeBy = 1;
    bool changeWorld = false;
    // The overlay's pixels changed (the frame's bottom rows): a picture that differs only outside the view.
    bool otherOverlay = false;
    // A colour of the palette changed.
    int32_t changeColour = -1;
    // camera.position.x changed by this.
    int32_t changeInput = 0;
    // view as i16, not u8.
    bool otherInputType = false;
    // The point `cornerPoint` of the item `cornerItem` moved right by `cornerBy`.
    int64_t cornerItem = -1;
    uint32_t cornerPoint = 0;
    int32_t cornerBy = 1;
    // The item at this place left out (the ones after it move up).
    int64_t dropItem = -1;
    // A later writer: an input of a type this code does not know, a field `shade` of the polygons and a point field
    // `z`, a property `note.newer`, a block of an unknown tag after the inputs.
    bool newer = false;
};

inline uint8_t sampleWorldPixel(const SampleFrame&, uint32_t x, uint32_t y)
{
    return static_cast<uint8_t>(10 + (x * 5 + y * 3) % 200);
}

inline uint8_t sampleFramePixel(const SampleFrame& frame, uint32_t x, uint32_t y)
{
    if (y >= frame.height - frame.overlayRows)
    {
        return static_cast<uint8_t>(frame.otherOverlay ? 250 : 246 + (x % 4)); // the overlay
    }

    return sampleWorldPixel(frame, x, y);
}

inline data::Rgb sampleColour(uint32_t index)
{
    return data::Rgb{static_cast<uint8_t>(index), static_cast<uint8_t>(255 - index), static_cast<uint8_t>(index * 3)};
}

// The kinds of the sample's items: their numbers in kSampleKinds.
inline constexpr uint16_t kSamplePolygon = 0;
inline constexpr uint16_t kSampleLine = 1;
inline constexpr uint16_t kSamplePixel = 2;

// Item n: its kind and points.
inline uint16_t sampleItemKind(uint32_t item)
{
    constexpr std::array<uint16_t, 6> kKinds = {kSamplePolygon, kSamplePolygon, kSampleLine,
                                                kSamplePixel,   kSamplePolygon, kSampleLine};

    return kKinds[item % kKinds.size()];
}

inline uint16_t sampleItemPoints(uint32_t item)
{
    const uint16_t kind = sampleItemKind(item);

    return kind == kSamplePolygon ? static_cast<uint16_t>(3 + item % 3) : kind == kSampleLine ? 2 : 0;
}

inline data::FrameWriteError writeSampleFrame(data::TraceSink& sink, const SampleFrame& frame)
{
    using data::FrameWriteError;
    using data::TraceType;

    // The pixels at most 64 x 64.
    std::array<uint8_t, 64 * 64> pixels{};
    std::array<uint8_t, 64 * 64> world{};

    if (frame.width > 64 || frame.height > 64)
    {
        return FrameWriteError::BadSize;
    }

    for (uint32_t y = 0; y < frame.height; ++y)
    {
        for (uint32_t x = 0; x < frame.width; ++x)
        {
            const bool changed = x == frame.changeX && y == frame.changeY;
            const size_t at = static_cast<size_t>(y) * frame.width + x;

            pixels[at] = static_cast<uint8_t>(sampleFramePixel(frame, x, y) + (changed ? frame.changeBy : 0));
            world[at] = static_cast<uint8_t>(sampleWorldPixel(frame, x, y) +
                                             (changed && frame.changeWorld ? frame.changeBy : 0));
        }
    }

    data::FramePalette palette{};

    for (uint32_t i = 0; i < palette.size(); ++i)
    {
        palette[i] = sampleColour(i);
    }

    if (frame.changeColour >= 0)
    {
        palette[static_cast<size_t>(frame.changeColour)].g ^= 0x40;
    }

    const std::array<data::TraceProperty, 6> properties = {{
        {"writer", frame.writer},
        {"flight", "track"},
        {"flight.file", "AIR1.TRK"},
        {"mode", frame.mode},
        {"view.name", "cockpit"},
        {"note.newer", "a later writer"},
    }};

    data::FrameInputs inputs;

    inputs.add("step", TraceType::U32, frame.step);
    inputs.add("time.ms", TraceType::U64, frame.step * 62 + 7);
    inputs.add("picture", TraceType::U32, frame.step / 2 + 3);
    inputs.add("view", frame.otherInputType ? TraceType::I16 : TraceType::U8, 1);
    inputs.add("view.left", TraceType::I16, 0);
    inputs.add("view.top", TraceType::I16, 0);
    inputs.add("view.right", TraceType::I16, frame.width - 1);
    inputs.add("view.bottom", TraceType::I16, frame.height - 1 - frame.overlayRows);
    inputs.add("camera.position.x", TraceType::I32, -123456 + frame.changeInput);
    inputs.add("camera.position.y", TraceType::I32, 6500);
    inputs.add("camera.pose.axis0.x", TraceType::I16, 0x4000);
    inputs.add("sun.light", TraceType::I32, 0x2A00);
    inputs.addFloat("prediction.ms", 0.0f);
    inputs.addDouble("note.scale", 1.25);

    if (frame.newer)
    {
        const std::array<uint8_t, 3> blob = {7, 8, 9};

        inputs.addBytes("extra.blob", 200, blob);
    }

    data::FrameHeadSpec head;

    head.width = frame.width;
    head.height = frame.height;
    head.pixels = std::span<const uint8_t>(pixels.data(), static_cast<size_t>(frame.width) * frame.height);
    head.palette = &palette;
    head.properties = std::span<const data::TraceProperty>(properties.data(), frame.newer ? 6 : 5);
    head.inputs = &inputs;

    data::FrameWriter writer(sink);
    FrameWriteError error = writer.begin(head);

    if (error != FrameWriteError::None)
    {
        return error;
    }

    if (frame.newer)
    {
        // A block of a tag a later version might add: "XTRA", 3 bytes.
        const std::array<uint8_t, 11> block = {'X', 'T', 'R', 'A', 3, 0, 0, 0, 7, 8, 9};

        if (!sink.write(block))
        {
            return FrameWriteError::SinkFailed;
        }
    }

    if (frame.world)
    {
        error =
            writer.writeWorld(std::span<const uint8_t>(world.data(), static_cast<size_t>(frame.width) * frame.height));
    }

    if (frame.items && error == FrameWriteError::None)
    {
        constexpr std::array<data::TraceFieldSpec, 7> kPolygon = {{
            {"colour", TraceType::U8, 0},
            {"fill", TraceType::U8, 0},
            {"pattern", TraceType::U32, 0},
            {"clip.left", TraceType::I16, 0},
            {"clip.top", TraceType::I16, 0},
            {"clip.right", TraceType::I16, 0},
            {"clip.bottom", TraceType::I16, 0},
        }};
        constexpr std::array<data::TraceFieldSpec, 8> kNewerPolygon = {{
            {"colour", TraceType::U8, 0},
            {"fill", TraceType::U8, 0},
            {"pattern", TraceType::U32, 0},
            {"clip.left", TraceType::I16, 0},
            {"clip.top", TraceType::I16, 0},
            {"clip.right", TraceType::I16, 0},
            {"clip.bottom", TraceType::I16, 0},
            {"shade", TraceType::U8, 0},
        }};
        constexpr std::array<data::TraceFieldSpec, 2> kPoint = {{
            {"x", TraceType::I16, 0},
            {"y", TraceType::I16, 0},
        }};
        constexpr std::array<data::TraceFieldSpec, 3> kNewerPoint = {{
            {"x", TraceType::I16, 0},
            {"y", TraceType::I16, 0},
            {"z", TraceType::I32, 0},
        }};
        constexpr std::array<data::TraceFieldSpec, 1> kLine = {{{"colour", TraceType::U8, 0}}};
        constexpr std::array<data::TraceFieldSpec, 3> kPixel = {{
            {"colour", TraceType::U8, 0},
            {"x", TraceType::I16, 0},
            {"y", TraceType::I16, 0},
        }};
        const std::span<const data::TraceFieldSpec> polygon =
            frame.newer ? std::span<const data::TraceFieldSpec>(kNewerPolygon) : kPolygon;
        const std::span<const data::TraceFieldSpec> point =
            frame.newer ? std::span<const data::TraceFieldSpec>(kNewerPoint) : kPoint;
        const std::array<data::FrameKindSpec, 3> kinds = {{
            {"polygon", polygon, point},
            {"line", kLine, point},
            {"pixel", kPixel, {}},
        }};

        error = writer.writeKinds(kinds);

        data::FrameValues record;
        data::FrameValues pointValues;

        pointValues.layOut(point);

        std::array<uint8_t, 16 * 8> points{};

        for (uint32_t item = 0; item < frame.itemCount && error == FrameWriteError::None; ++item)
        {
            if (item == frame.dropItem)
            {
                continue;
            }

            const uint16_t kind = sampleItemKind(item);

            record.layOut(kinds[kind].fields);
            record.setInt(0, static_cast<int64_t>(20 + item)); // colour

            if (kind == kSamplePolygon)
            {
                record.setInt(1, item % 3);                             // fill
                record.setInt(2, static_cast<int64_t>(0xA5A5u * item)); // pattern
                record.setInt(3, 0);
                record.setInt(4, 0);
                record.setInt(5, frame.width - 1);
                record.setInt(6, frame.height - 1);
                record.setInt(7, 9); // shade (newer)
            }
            else if (kind == kSamplePixel)
            {
                record.setInt(1, item);
                record.setInt(2, item * 2);
            }

            const uint16_t count = sampleItemPoints(item);
            size_t size = 0;

            for (uint16_t p = 0; p < count; ++p)
            {
                const bool moved = item == frame.cornerItem && p == frame.cornerPoint;

                pointValues.setInt(0, static_cast<int64_t>(item * 3 + p) + (moved ? frame.cornerBy : 0));
                pointValues.setInt(1, static_cast<int64_t>(p * 5) - static_cast<int64_t>(item));
                pointValues.setInt(2, -1); // z (newer)

                for (const uint8_t byte : pointValues.bytes())
                {
                    points[size++] = byte;
                }
            }

            error = writer.writeItem(kind, record.bytes(), std::span<const uint8_t>(points.data(), size));
        }
    }

    if (error != FrameWriteError::None)
    {
        return error;
    }

    return writer.finish();
}

} // namespace reborn::test
