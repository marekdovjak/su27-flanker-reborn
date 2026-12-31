// The rear-view mirrors against the original's own Mirror_load and Mirror_draw, run from the player's FSIM.LBB
// (Windows x86, with the game folder given to CMake as REBORN_GAME_DIR; without it the case says so and passes): the
// mirror's eye, its camera's corners, view rectangle and scale, its place, box and picture's row from its file (the
// game's three and random ones, with random screen aspects), and the copy of its picture through its spans into the
// frame from random view centres and clips, the scene's drawing left out (.claude/docs/scene.md "The mirrors").
#include "data/MirrorFile.h"
#include "render/classic/Rasteriser.h"
#include "render/classic/SpanCopy.h"
#include "scene/Mirrors.h"
#include "scene/Views.h"
#include "sim/GameData.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace reborn;
using reborn::test::OriginalImage;

namespace
{
// The routines and globals of SCE 1.5's FSIM.LBB.
constexpr uint32_t kMirrorLoad = 0x42C6F0;   // thiscall ()
constexpr uint32_t kMirrorDraw = 0x42C920;   // thiscall ()
constexpr uint32_t kLoadDataFile = 0x40F4B0; // cdecl (name, out): the file's bytes
constexpr uint32_t kOperatorNew = 0x432030;  // cdecl (size)
constexpr uint32_t kDrawScene = 0x4504D7;    // thiscall (camera): the scene left out
constexpr uint32_t kMirrorFlags = 0x4645D0;
constexpr uint32_t kScreenAspect = 0x47E29A; // two shorts
constexpr uint32_t kSoftwareTarget = 0x47E290;
constexpr uint32_t kSoftwareStride = 0x47E298;
constexpr uint32_t kViewCentre = 0x47E2A2; // x, y
constexpr uint32_t kClipRect = 0x47E2A6;   // x1, y1, x2, y2

// A mirror's fields.
constexpr uint32_t kItemX = 0x4;
constexpr uint32_t kItemBox = 0x8;
constexpr uint32_t kCamera = 0x10;
constexpr uint32_t kCameraView = kCamera + 0x4; // originX, originY, width, height, left, top, right, bottom
constexpr uint32_t kCameraScale = kCamera + 0x1A;
constexpr uint32_t kCameraCorners = kCamera + 0xE1; // left, top, right, bottom, distance
constexpr uint32_t kCameraPose = kCamera + 0xA1;    // the camera's pose, which its preparation inverts
constexpr uint32_t kEye = 0x115;
constexpr uint32_t kData = 0x133;
constexpr uint32_t kBuffer = 0x137;
constexpr uint32_t kStride = 0x13B;
constexpr size_t kMirrorSize = 0x168;

constexpr int32_t kFrameWidth = 640;
constexpr int32_t kFrameHeight = 480;

class Folder final : public sim::GameFiles
{
public:
    std::span<const uint8_t> file(std::string_view name) override
    {
        const auto found = files_.find(std::string(name));

        if (found != files_.end())
        {
            return found->second;
        }

        std::vector<uint8_t> bytes;
        std::FILE* file = nullptr;

        if (fopen_s(&file, (reborn::test::gameFolder() + "/" + std::string(name)).c_str(), "rb") == 0 &&
            file != nullptr)
        {
            uint8_t buffer[65536];
            size_t got = 0;

            while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
            {
                bytes.insert(bytes.end(), buffer, buffer + got);
            }

            std::fclose(file);
        }

        return files_.emplace(std::string(name), std::move(bytes)).first->second;
    }

private:
    std::map<std::string, std::vector<uint8_t>> files_;
};

class Random
{
public:
    uint32_t next()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;

        return state_;
    }

    int32_t range(int32_t from, int32_t to) // inclusive
    {
        return from + static_cast<int32_t>(next() % static_cast<uint32_t>(to - from + 1));
    }

private:
    uint32_t state_ = 0x4D495252u;
};

uint32_t addressOf(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

// What the patched routines hand out: the file's bytes and the picture's memory.
const uint8_t* loadedFile = nullptr;
std::vector<uint8_t> newMemory;
uint32_t newSize = 0;
size_t copiedPixels = 0; // what the original's copies wrote, all of them: the comparison is not of empty frames

extern "C" const uint8_t* __cdecl loadFile(const char*, void*)
{
    return loadedFile;
}

extern "C" uint8_t* __cdecl allocate(uint32_t size)
{
    newSize = size;
    newMemory.assign(size + 16, 0);

    return newMemory.data();
}

void __fastcall drawNothing(void*, void*) {}

// `mov eax, target; jmp eax` over the routine's first bytes.
void redirect(OriginalImage& image, uint32_t routine, const void* target)
{
    uint8_t* code = image.bytesAt(routine);
    const uint32_t address = addressOf(target);

    code[0] = 0xB8;
    std::memcpy(code + 1, &address, 4);
    code[5] = 0xFF;
    code[6] = 0xE0;
}

template <typename T>
T get(const uint8_t* bytes, uint32_t at)
{
    T value{};

    std::memcpy(&value, bytes + at, sizeof value);

    return value;
}

template <typename T>
void put(uint8_t* bytes, uint32_t at, T value)
{
    std::memcpy(bytes + at, &value, sizeof value);
}

// A mirror file's bytes from its head and spans.
std::vector<uint8_t> fileBytes(const data::MirrorFile& mirror)
{
    std::vector<uint8_t> bytes(data::kMirrorSpansAt + sizeof(data::MirrorSpan) * mirror.spanCount);

    std::memcpy(bytes.data(), &mirror.head, sizeof mirror.head);
    std::memcpy(bytes.data() + data::kMirrorSpansAt, mirror.spans.data(), sizeof(data::MirrorSpan) * mirror.spanCount);

    return bytes;
}

struct Original
{
    OriginalImage image;
    sim::GameData game;
    std::string error;

    bool load()
    {
        const std::string folder = reborn::test::gameFolder();

        if (folder.empty())
        {
            error = "no game folder (REBORN_GAME_DIR)";
            return false;
        }

        if (!image.load(folder + "/FSIM.LBB"))
        {
            error = image.error();
            return false;
        }

        Folder files;
        std::vector<uint8_t> scratch(2 * 0x10000);
        const sim::GameDataResult read = sim::loadGameData(files, game, scratch);

        if (read.error != sim::GameDataError::None)
        {
            error = "the game's data: " + std::string(read.file);
            return false;
        }

        redirect(image, kLoadDataFile, reinterpret_cast<const void*>(&loadFile));
        redirect(image, kOperatorNew, reinterpret_cast<const void*>(&allocate));
        redirect(image, kDrawScene, reinterpret_cast<const void*>(&drawNothing));

        return true;
    }
};

// Mirror_load of the file, compared with this program's eye, corners and picture's row.
void compareLoad(Original& o, const data::MirrorFile& mirror, const std::array<int16_t, 2>& aspect)
{
    const std::vector<uint8_t> bytes = fileBytes(mirror);

    loadedFile = bytes.data();

    std::array<uint8_t, kMirrorSize> self{};

    for (uint32_t axis = 0; axis < 3; ++axis) // as the mirror's construction leaves it: the axes the unit ones
    {
        put(self.data(), kCameraPose + 6 * axis + 2 * axis, int16_t{0x4000});
    }

    o.image.bytesAt(kMirrorFlags)[0] = 1;
    put(o.image.bytesAt(kScreenAspect), 0, aspect[0]);
    put(o.image.bytesAt(kScreenAspect), 2, aspect[1]);

    const data::MirrorHead& head = mirror.head;

    CAPTURE(head.width);
    CAPTURE(head.height);
    CAPTURE(head.halfSize);
    CAPTURE(aspect[0]);
    CAPTURE(aspect[1]);

    const auto result = o.image.callThis(kMirrorLoad, addressOf(self.data()));

    REQUIRE(result.exception == 0);
    CHECK(get<uint32_t>(self.data(), kData) == addressOf(bytes.data()));
    CHECK(get<int16_t>(self.data(), kItemX) == head.x);
    CHECK(get<int16_t>(self.data(), kItemX + 2) == head.y);
    CHECK(get<int16_t>(self.data(), kItemBox) == 0);
    CHECK(get<int16_t>(self.data(), kItemBox + 2) == 0);
    CHECK(get<int16_t>(self.data(), kItemBox + 4) == head.width);
    CHECK(get<int16_t>(self.data(), kItemBox + 6) == head.height);
    CHECK(get<int32_t>(self.data(), kStride) == mirror.stride());
    CHECK(get<uint32_t>(self.data(), kBuffer) == addressOf(newMemory.data()));
    CHECK(newSize == static_cast<uint32_t>(mirror.stride() * head.height));

    const core::fixed::Pose eye = scene::mirrorEye(mirror, o.game.trigTables());

    for (uint32_t axis = 0; axis < 3; ++axis)
    {
        CHECK(get<int16_t>(self.data(), kEye + 6 * axis) == eye.axes.axis[axis].x);
        CHECK(get<int16_t>(self.data(), kEye + 6 * axis + 2) == eye.axes.axis[axis].y);
        CHECK(get<int16_t>(self.data(), kEye + 6 * axis + 4) == eye.axes.axis[axis].z);
    }

    CHECK(get<int32_t>(self.data(), kEye + 0x12) == eye.position.x);
    CHECK(get<int32_t>(self.data(), kEye + 0x16) == eye.position.y);
    CHECK(get<int32_t>(self.data(), kEye + 0x1A) == eye.position.z);

    const scene::ViewCorners corners = scene::mirrorCorners(mirror, aspect);

    CHECK(get<int16_t>(self.data(), kCameraCorners) == corners.left);
    CHECK(get<int16_t>(self.data(), kCameraCorners + 2) == corners.top);
    CHECK(get<int16_t>(self.data(), kCameraCorners + 4) == corners.right);
    CHECK(get<int16_t>(self.data(), kCameraCorners + 6) == corners.bottom);
    CHECK(get<int16_t>(self.data(), kCameraCorners + 8) == corners.distance);

    scene::ViewRect rect;

    rect.set(0, 0, head.width, head.height);
    CHECK(get<int16_t>(self.data(), kCameraView + 4) == rect.width);
    CHECK(get<int16_t>(self.data(), kCameraView + 6) == rect.height);
    CHECK(get<int16_t>(self.data(), kCameraView + 8) == rect.left);
    CHECK(get<int16_t>(self.data(), kCameraView + 0xA) == rect.top);
    CHECK(get<int16_t>(self.data(), kCameraView + 0xC) == rect.right);
    CHECK(get<int16_t>(self.data(), kCameraView + 0xE) == rect.bottom);

    core::fixed::Vector3s scale{};

    if (scene::cameraScale(corners, scale))
    {
        CHECK(get<int16_t>(self.data(), kCameraScale) == scale.x);
        CHECK(get<int16_t>(self.data(), kCameraScale + 2) == scale.y);
        CHECK(get<int16_t>(self.data(), kCameraScale + 4) == scale.z);
    }
}

// Random spans within a box: rows in order, some rows with two spans, some without.
data::MirrorFile randomMirror(Random& random)
{
    data::MirrorFile mirror;
    data::MirrorHead& head = mirror.head;

    head.x = static_cast<int16_t>(random.range(-200, 600));
    head.y = static_cast<int16_t>(random.range(-100, 300));
    head.width = static_cast<int16_t>(random.range(1, 400));
    head.height = static_cast<int16_t>(random.range(1, 300));
    head.eyeX = static_cast<int16_t>(random.range(-2000, 2000));
    head.eyeY = static_cast<int16_t>(random.range(-500, 500));
    head.eyeZ = static_cast<int16_t>(random.range(-500, 500));
    head.pitch = static_cast<int16_t>(random.range(-0x4000, 0x4000));
    head.heading = static_cast<int16_t>(random.range(-0x8000, 0x7FFF));
    head.halfSize = static_cast<int16_t>(random.range(100, 8000));
    head.showsPlayer = static_cast<int16_t>(random.range(0, 1));

    size_t count = 0;

    for (int16_t y = 0; y < head.height && count + 2 <= data::kMirrorSpansMax; ++y)
    {
        const int32_t spans = random.range(0, 9) == 0 ? 0 : (random.range(0, 4) == 0 ? 2 : 1);
        int32_t from = 0;

        for (int32_t s = 0; s < spans && from < head.width; ++s)
        {
            const int32_t x1 = random.range(from, head.width - 1);
            const int32_t x2 = random.range(x1, head.width - 1);

            mirror.spans[count++] = {y, static_cast<int16_t>(x1), static_cast<int16_t>(x2)};
            from = x2 + 1;
        }
    }

    mirror.spanCount = count;
    head.spanCount = static_cast<int16_t>(count);

    return mirror;
}

// Mirror_draw's copy of a picture through the spans from a view centre and a clip, the scene left out; against
// copySpans in the box the cockpit's list gives the mirror there.
void compareCopy(Original& o, const data::MirrorFile& mirror, Random& random)
{
    if (mirror.spanCount == 0)
    {
        return;
    }

    const data::MirrorHead& head = mirror.head;
    const std::vector<uint8_t> bytes = fileBytes(mirror);
    const int32_t stride = mirror.stride();

    // The picture a row past its height, as the original reads it at the clip's bottom.
    std::vector<uint8_t> picture(static_cast<size_t>(stride) * (head.height + 1));

    for (uint8_t& b : picture)
    {
        b = static_cast<uint8_t>(random.next() | 1);
    }

    // The centre that puts the box within the frame, a clip within the frame that meets it.
    const int16_t centreX = static_cast<int16_t>(random.range(-head.x, kFrameWidth - 1 - head.width - head.x));
    const int16_t centreY = static_cast<int16_t>(random.range(-head.y, kFrameHeight - 1 - head.height - head.y));
    const int32_t boxLeft = centreX + head.x;
    const int32_t boxTop = centreY + head.y;
    render::classic::ClipRect clip;

    clip.x1 = static_cast<int16_t>(random.range(0, boxLeft + head.width));
    clip.x2 = static_cast<int16_t>(random.range(std::max<int32_t>(clip.x1, boxLeft), kFrameWidth - 1));
    clip.y1 = static_cast<int16_t>(random.range(0, boxTop + head.height));
    clip.y2 = static_cast<int16_t>(random.range(std::max<int32_t>(clip.y1, boxTop), kFrameHeight - 1));

    std::vector<uint8_t> original(static_cast<size_t>(kFrameWidth) * kFrameHeight, 0);
    std::vector<uint8_t> own = original;
    std::array<uint8_t, kMirrorSize> self{};

    for (uint32_t axis = 0; axis < 3; ++axis)
    {
        put(self.data(), kCameraPose + 6 * axis + 2 * axis, int16_t{0x4000});
    }

    put(self.data(), kItemX, head.x);
    put(self.data(), kItemX + 2, head.y);
    put(self.data(), kItemBox + 4, head.width);
    put(self.data(), kItemBox + 6, head.height);
    put(self.data(), kData, addressOf(bytes.data()));
    put(self.data(), kBuffer, addressOf(picture.data()));
    put(self.data(), kStride, static_cast<uint32_t>(stride));
    o.image.bytesAt(kMirrorFlags)[0] = 2;
    put(o.image.bytesAt(kSoftwareTarget), 0, addressOf(original.data()));
    put(o.image.bytesAt(kSoftwareStride), 0, static_cast<uint16_t>(kFrameWidth));
    put(o.image.bytesAt(kViewCentre), 0, centreX);
    put(o.image.bytesAt(kViewCentre), 2, centreY);
    put(o.image.bytesAt(kClipRect), 0, clip);

    const auto result = o.image.callThis(kMirrorDraw, addressOf(self.data()));

    REQUIRE(result.exception == 0);

    // The list's box: the centre moved by the mirror's place, the clip narrowed to its box.
    const int16_t x = static_cast<int16_t>(centreX + head.x);
    const int16_t y = static_cast<int16_t>(centreY + head.y);
    render::classic::ClipRect box = clip;

    box.x1 = std::max<int16_t>(box.x1, x);
    box.y1 = std::max<int16_t>(box.y1, y);
    box.x2 = std::min<int16_t>(box.x2, static_cast<int16_t>(x + head.width));
    box.y2 = std::min<int16_t>(box.y2, static_cast<int16_t>(y + head.height));

    const render::classic::ClipRect local{static_cast<int16_t>(box.x1 - x), static_cast<int16_t>(box.y1 - y),
                                          static_cast<int16_t>(box.x2 - x), static_cast<int16_t>(box.y2 - y)};
    const render::classic::Target frame{own.data(), static_cast<uint32_t>(own.size()),
                                        static_cast<uint16_t>(kFrameWidth)};

    render::classic::copySpans(std::span<const data::MirrorSpan>(mirror.spans.data(), mirror.spanCount), picture,
                               stride, frame, box.y1, x, local);
    CAPTURE(head.width);
    CAPTURE(head.height);
    CAPTURE(centreX);
    CAPTURE(centreY);
    CAPTURE(clip.x1);
    CAPTURE(clip.y1);
    CAPTURE(clip.x2);
    CAPTURE(clip.y2);

    size_t differ = 0;

    for (size_t i = 0; i < own.size(); ++i)
    {
        differ += own[i] != original[i] ? 1u : 0u;
        copiedPixels += original[i] != 0 ? 1u : 0u;
    }

    CHECK(differ == 0);

    // The original's view centre and clip put back.
    CHECK(get<int16_t>(o.image.bytesAt(kViewCentre), 0) == centreX);
    CHECK(get<int16_t>(o.image.bytesAt(kViewCentre), 2) == centreY);
}
} // namespace

TEST_CASE("mirrors against the original: Mirror_load's eye, corners and picture, Mirror_draw's copy through its spans")
{
    Original o;

    if (!o.load())
    {
        MESSAGE("skipped: " << o.error);
        return;
    }

    const std::array<int16_t, 2> gameAspect = o.game.views.screenAspect;
    Random random;

    for (size_t i = 0; i < o.game.mirrors.size(); ++i)
    {
        REQUIRE(o.game.mirrors[i].has_value());
        compareLoad(o, *o.game.mirrors[i], gameAspect);

        for (int32_t n = 0; n < 200; ++n)
        {
            compareCopy(o, *o.game.mirrors[i], random);
        }
    }

    for (int32_t n = 0; n < 2000; ++n)
    {
        const data::MirrorFile mirror = randomMirror(random);
        const std::array<int16_t, 2> aspect{static_cast<int16_t>(random.range(1, 40)),
                                            static_cast<int16_t>(random.range(1, 40))};

        compareLoad(o, mirror, aspect);
        compareCopy(o, mirror, random);
    }

    MESSAGE(copiedPixels << " pixels copied by the original");
    CHECK(copiedPixels > 1000000);
}
