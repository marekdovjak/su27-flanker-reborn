// scene's radar screen against the original's own routines, run from the player's FSIM.LBB (Windows x86, with the game
// folder given to CMake as REBORN_GAME_DIR; without it the case says so and passes): the heading-up map's setup and its
// transform of a world point (.claude/docs/scene.md "The radar screen"). The screen's items are compared by
// InstrumentsOriginalTests.cpp.
#include "render/classic/Camera.h"
#include "scene/RadarScreen.h"
#include "sim/GameData.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <cstdio>
#include <cstring>
#include <map>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace reborn;
using reborn::test::OriginalImage;

namespace
{
// The routines and globals of SCE 1.5's FSIM.LBB.
constexpr uint32_t kMapSetup = 0x43B45B;            // RadarMap::setup (thiscall: the zoom and `ahead` on the stack)
constexpr uint32_t kMapToScreen = 0x43B58D;         // RadarMap::toScreen (thiscall: the two points on the stack)
constexpr uint32_t kPlayer = 0x481D50;              // the player's aircraft
constexpr uint32_t kPlayerHeading = kPlayer + 0x8D; // its heading, 14 bits a full turn
constexpr uint32_t kPlayerPosition = kPlayer + 0x13 + 0x12; // its pose's position

// The original's RadarMap, as its routines lay it out.
struct OriginalMap
{
    int16_t xFromX;
    int16_t yFromX;
    int16_t xFromZ;
    int16_t yFromZ;
    int32_t centreX;
    int32_t centreZ;
};

static_assert(sizeof(OriginalMap) == 16);

// The game's files read from the folder (as the other cases of this folder read them).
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

struct Random
{
    uint32_t state = 0x13579BDFu;

    uint32_t next()
    {
        state = state * 1664525u + 1013904223u;
        return state;
    }

    int32_t range(int32_t least, int32_t most)
    {
        return least + static_cast<int32_t>(next() % static_cast<uint32_t>(most - least + 1));
    }
};

class Harness
{
public:
    bool open()
    {
        const std::string folder = test::gameFolder();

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

        std::vector<uint8_t> scratch(2 * 0x10000);
        const sim::GameDataResult game = sim::loadGameData(files, data, scratch);

        if (game.error != sim::GameDataError::None)
        {
            error = "the game's data: " + std::string(game.file);
            return false;
        }

        loaded = true;

        return true;
    }

    template <typename T>
    T at(uint32_t address)
    {
        T value{};
        const uint8_t* const from = image.bytesAt(address);

        for (size_t i = 0; i < sizeof(T); ++i)
        {
            reinterpret_cast<uint8_t*>(&value)[i] = from[i];
        }

        return value;
    }

    template <typename T>
    void put(uint32_t address, const T& value)
    {
        uint8_t* const at = image.bytesAt(address);
        const uint8_t* const from = reinterpret_cast<const uint8_t*>(&value);

        for (size_t i = 0; i < sizeof(T); ++i)
        {
            at[i] = from[i];
        }
    }

    OriginalImage image;
    Folder files;
    sim::GameData data;
    bool loaded = false;
    std::string error;
};

Harness& harness()
{
    static Harness h;
    static const bool ok = h.open();

    (void)ok;

    return h;
}
} // namespace

// The radar screen's camera in SCE 1.5's FSIM.LBB and the fields its placement writes.
constexpr uint32_t kRadarCamera = 0x482FF0;
constexpr uint32_t kCameraView = 0x4;     // originX, originY, width, height, left, top, right, bottom
constexpr uint32_t kCameraScale = 0x1A;   // x, y, z
constexpr uint32_t kCameraHalf = 0x20;    // half width, half height
constexpr uint32_t kCameraPose = 0xA1;    // the axes (three Vec3s), then the position (Vec3i) at +0x12
constexpr uint32_t kCameraCorners = 0xE1; // left, top, right, bottom, distance
constexpr uint32_t kCameraOwn = 0x28;     // the camera's own transform: its pose (the inverse), its position at +0x12
constexpr uint32_t kCameraSetViewRect = 0x403080;
constexpr uint32_t kCameraSetCorners = 0x402E70;
constexpr uint32_t kCameraLookAlong = 0x402F70;

TEST_CASE("radar screen original: its camera placed as each look places it")
{
    Harness& h = harness();

    if (!h.loaded)
    {
        MESSAGE("skipped: " << h.error);
        return;
    }

    const uint32_t self = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(h.image.bytesAt(kRadarCamera)));
    size_t differences = 0;
    std::string first;
    Random random;
    const auto word = [&](uint32_t at) { return h.at<int16_t>(kRadarCamera + at); };

    for (int i = 0; i < 400; ++i)
    {
        const bool scope = (i & 1) != 0;
        const int16_t left = static_cast<int16_t>(random.range(-200, 600));
        const int16_t top = static_cast<int16_t>(random.range(-200, 400));
        const int32_t half = scope ? 400 : 100;
        const int32_t distance = scope ? random.range(1, 6400) : 0xC80;
        const int32_t shift = scope ? random.range(5, 8) : 7;

        // The corners are seeded so the first prepare does not divide by a span of 0 (the camera's own constructor,
        // which this harness does not run, leaves them set).
        const uint32_t seed[] = {static_cast<uint32_t>(static_cast<uint16_t>(-0x4000)),
                                 static_cast<uint32_t>(static_cast<uint16_t>(-0x4000)), uint32_t{0x4000},
                                 uint32_t{0x4000}, uint32_t{0x4000}};

        h.image.callThis(kCameraSetCorners, self, seed, 5);

        const uint32_t rect[] = {static_cast<uint32_t>(static_cast<uint16_t>(left)),
                                 static_cast<uint32_t>(static_cast<uint16_t>(top)),
                                 static_cast<uint32_t>(scene::kRadarScreenCameraWidth),
                                 static_cast<uint32_t>(scene::kRadarScreenCameraHeight)};

        h.image.callThis(kCameraSetViewRect, self, rect, 4);

        // The corners as the look's own helper makes them (the original's setCameraCorners).
        int32_t up = half * int32_t{word(kCameraView + 6)} / int32_t{word(kCameraView + 4)};

        up = up * int32_t{h.at<int16_t>(0x47E29A)} / int32_t{h.at<int16_t>(0x47E29C)};

        const uint32_t corners[] = {static_cast<uint32_t>(static_cast<uint16_t>(-half)),
                                    static_cast<uint32_t>(static_cast<uint16_t>(-up)),
                                    static_cast<uint32_t>(static_cast<uint16_t>(half)),
                                    static_cast<uint32_t>(static_cast<uint16_t>(up)), static_cast<uint32_t>(distance)};

        h.image.callThis(kCameraSetCorners, self, corners, 5);
        h.put(kRadarCamera + 0x18, static_cast<int16_t>(shift));

        // Where it looks: the TV along the fire control's direction (not normalised, flags 6), the scope straight down
        // with the player's nose reversed as its up (flags 0xFF).
        std::array<int32_t, 3> at{random.range(-8000000, 8000000), random.range(0, 400000),
                                  random.range(-8000000, 8000000)};
        std::array<int16_t, 3> forward{};
        std::array<int16_t, 3> upward{};
        uint32_t look = 0;

        if (scope)
        {
            forward = {0, static_cast<int16_t>(-0x4000), 0};

            core::fixed::Vector3s nose{static_cast<int16_t>(random.range(-0x4000, 0x4000)),
                                       static_cast<int16_t>(random.range(-0x4000, 0x4000)),
                                       static_cast<int16_t>(random.range(-0x4000, 0x4000))};

            core::fixed::normalize(nose);
            upward = {static_cast<int16_t>(-nose.x), static_cast<int16_t>(-nose.y), static_cast<int16_t>(-nose.z)};
            look = 0xFF;
        }
        else
        {
            core::fixed::Vector3s to{static_cast<int16_t>(random.range(-0x4000, 0x4000)),
                                     static_cast<int16_t>(random.range(-0x4000, 0x4000)),
                                     static_cast<int16_t>(random.range(-0x4000, 0x4000))};

            core::fixed::normalize(to);
            forward = {to.x, to.y, to.z};
            upward = {0, static_cast<int16_t>(-0x4000), 0};
            look = 6;
        }

        const uint32_t args[] = {static_cast<uint32_t>(reinterpret_cast<uintptr_t>(at.data())),
                                 static_cast<uint32_t>(reinterpret_cast<uintptr_t>(forward.data())),
                                 static_cast<uint32_t>(reinterpret_cast<uintptr_t>(upward.data())), look};

        h.image.callThis(kCameraLookAlong, self, args, 4);

        // Ours: the same calls in the same order.
        render::classic::Camera camera(scene::kRadarScreenCameraWidth, scene::kRadarScreenCameraHeight, 4, 3);

        camera.setViewRect(left, top, scene::kRadarScreenCameraWidth, scene::kRadarScreenCameraHeight);
        camera.setCorners(static_cast<int16_t>(-half), static_cast<int16_t>(-up), static_cast<int16_t>(half),
                          static_cast<int16_t>(up), distance);
        camera.distanceShift = static_cast<int16_t>(shift);
        camera.lookAlong({at[0], at[1], at[2]}, {forward[0], forward[1], forward[2]}, {upward[0], upward[1], upward[2]},
                         look);

        const auto check = [&](const char* what, int32_t theirs, int32_t ours)
        {
            if (theirs != ours && ++differences == 1)
            {
                first = std::string("state ") + std::to_string(i) + (scope ? " scope: " : " TV: ") + what +
                        " original " + std::to_string(theirs) + ", ours " + std::to_string(ours);
            }
        };

        check("origin x", word(kCameraView + 0), camera.view.originX);
        check("origin y", word(kCameraView + 2), camera.view.originY);
        check("view left", word(kCameraView + 8), camera.view.left);
        check("view top", word(kCameraView + 10), camera.view.top);
        check("view right", word(kCameraView + 12), camera.view.right);
        check("view bottom", word(kCameraView + 14), camera.view.bottom);
        check("scale x", word(kCameraScale + 0), camera.scale.x);
        check("scale y", word(kCameraScale + 2), camera.scale.y);
        check("scale z", word(kCameraScale + 4), camera.scale.z);
        check("half width", word(kCameraHalf + 0), camera.halfWidth);
        check("half height", word(kCameraHalf + 2), camera.halfHeight);
        check("corner left", word(kCameraCorners + 0), camera.corners.left);
        check("corner top", word(kCameraCorners + 2), camera.corners.top);
        check("corner right", word(kCameraCorners + 4), camera.corners.right);
        check("corner bottom", word(kCameraCorners + 6), camera.corners.bottom);
        check("corner distance", word(kCameraCorners + 8), camera.corners.distance);

        for (int a = 0; a < 3; ++a)
        {
            const core::fixed::Vector3s& axis = camera.pose.axes.axis[static_cast<size_t>(a)];
            const std::string name = "pose axis " + std::to_string(a);

            check((name + " x").c_str(), word(kCameraPose + 6 * static_cast<uint32_t>(a) + 0), axis.x);
            check((name + " y").c_str(), word(kCameraPose + 6 * static_cast<uint32_t>(a) + 2), axis.y);
            check((name + " z").c_str(), word(kCameraPose + 6 * static_cast<uint32_t>(a) + 4), axis.z);
        }

        check("pose x", h.at<int32_t>(kRadarCamera + kCameraPose + 0x12), camera.pose.position.x);
        check("pose y", h.at<int32_t>(kRadarCamera + kCameraPose + 0x16), camera.pose.position.y);
        check("pose z", h.at<int32_t>(kRadarCamera + kCameraPose + 0x1A), camera.pose.position.z);

        // The inverse pose, which every transform of the scene is built from.
        for (int a = 0; a < 3; ++a)
        {
            const core::fixed::Vector3s& axis = camera.own.pose.axes.axis[static_cast<size_t>(a)];
            const std::string name = "own axis " + std::to_string(a);

            check((name + " x").c_str(), word(kCameraOwn + 6 * static_cast<uint32_t>(a) + 0), axis.x);
            check((name + " y").c_str(), word(kCameraOwn + 6 * static_cast<uint32_t>(a) + 2), axis.y);
            check((name + " z").c_str(), word(kCameraOwn + 6 * static_cast<uint32_t>(a) + 4), axis.z);
        }

        check("own x", h.at<int32_t>(kRadarCamera + kCameraOwn + 0x12), camera.own.pose.position.x);
        check("own y", h.at<int32_t>(kRadarCamera + kCameraOwn + 0x16), camera.own.pose.position.y);
        check("own z", h.at<int32_t>(kRadarCamera + kCameraOwn + 0x1A), camera.own.pose.position.z);
    }

    MESSAGE(400, " placements compared (the camera, its corners, its scale and its inverse); ", differences, " differ");
    CHECK_MESSAGE(differences == 0, first);
}

TEST_CASE("radar screen original: a tile's transform through its camera, both looks")
{
    Harness& h = harness();

    if (!h.loaded)
    {
        MESSAGE("skipped: " << h.error);
        return;
    }

    constexpr uint32_t kPrepareTransform = 0x427220;
    const uint32_t cameraAt = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(h.image.bytesAt(kRadarCamera)));
    size_t differences = 0;
    std::string first;
    Random random;

    for (int i = 0; i < 2000; ++i)
    {
        // The camera placed as a look places it, then a tile's transform prepared through it.
        const bool scope = (i & 1) != 0;
        const int32_t half = scope ? 400 : 100;
        const int32_t distance = scope ? random.range(1, 6400) : 0xC80;
        const uint32_t seed[] = {static_cast<uint32_t>(static_cast<uint16_t>(-0x4000)),
                                 static_cast<uint32_t>(static_cast<uint16_t>(-0x4000)), uint32_t{0x4000},
                                 uint32_t{0x4000}, uint32_t{0x4000}};

        h.image.callThis(kCameraSetCorners, cameraAt, seed, 5);

        const uint32_t rect[] = {uint32_t{481}, uint32_t{339}, static_cast<uint32_t>(scene::kRadarScreenCameraWidth),
                                 static_cast<uint32_t>(scene::kRadarScreenCameraHeight)};

        h.image.callThis(kCameraSetViewRect, cameraAt, rect, 4);

        int32_t up = half * int32_t{scene::kRadarScreenCameraHeight} / int32_t{scene::kRadarScreenCameraWidth};

        up = up * int32_t{h.at<int16_t>(0x47E29A)} / int32_t{h.at<int16_t>(0x47E29C)};

        const uint32_t corners[] = {static_cast<uint32_t>(static_cast<uint16_t>(-half)),
                                    static_cast<uint32_t>(static_cast<uint16_t>(-up)),
                                    static_cast<uint32_t>(static_cast<uint16_t>(half)),
                                    static_cast<uint32_t>(static_cast<uint16_t>(up)), static_cast<uint32_t>(distance)};

        h.image.callThis(kCameraSetCorners, cameraAt, corners, 5);

        // A tile's pose: random axes made square, a place of the world's size.
        core::fixed::Axes axes{};

        for (auto& axis : axes.axis)
        {
            axis = {static_cast<int16_t>(random.range(-0x4000, 0x4000)),
                    static_cast<int16_t>(random.range(-0x4000, 0x4000)),
                    static_cast<int16_t>(random.range(-0x4000, 0x4000))};
        }

        core::fixed::orthonormalize(axes);

        const core::fixed::Vector3i place{random.range(-16000000, 16000000), random.range(-400000, 400000),
                                          random.range(-16000000, 16000000)};
        const uint8_t shift = static_cast<uint8_t>(random.range(1, 7));

        // The original's transform (0x79 bytes): its pose, then its camera at +0x24.
        std::array<uint8_t, 0x79> buffer{};

        std::memcpy(buffer.data(), &axes, sizeof axes);
        std::memcpy(buffer.data() + 0x12, &place, sizeof place);

        const uint32_t cameraPointer = cameraAt;

        std::memcpy(buffer.data() + 0x24, &cameraPointer, sizeof cameraPointer);

        const uint32_t args[] = {uint32_t{shift}};

        if (h.image
                .callThis(kPrepareTransform, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buffer.data())), args, 1)
                .exception != 0)
        {
            continue; // the original faulted on this state; ours may too
        }

        // Ours, through a camera placed the same way.
        render::classic::Camera camera(scene::kRadarScreenCameraWidth, scene::kRadarScreenCameraHeight, 4, 3);

        camera.setViewRect(481, 339, scene::kRadarScreenCameraWidth, scene::kRadarScreenCameraHeight);
        camera.setCorners(static_cast<int16_t>(-half), static_cast<int16_t>(-up), static_cast<int16_t>(half),
                          static_cast<int16_t>(up), distance);

        render::classic::Transform t;

        t.camera = &camera;
        t.pose.axes = axes;
        t.pose.position = place;
        t.prepare(shift);

        const auto word = [&](uint32_t at)
        {
            int16_t v{};

            std::memcpy(&v, buffer.data() + at, sizeof v);

            return v;
        };

        const auto byteAt = [&](uint32_t at) { return buffer[at]; };

        const auto check = [&](const char* what, int32_t theirs, int32_t ours)
        {
            if (theirs != ours && ++differences == 1)
            {
                first = std::string("state ") + std::to_string(i) + (scope ? " scope: " : " TV: ") + what +
                        " original " + std::to_string(theirs) + ", ours " + std::to_string(ours);
            }
        };

        check("shift", byteAt(0x68), t.shift);
        check("unit", byteAt(0x69), t.unit);
        check("extra shift", byteAt(0x6A), t.extraShift);
        check("eye x", word(0x6B), t.eye.x);
        check("eye y", word(0x6D), t.eye.y);
        check("eye z", word(0x6F), t.eye.z);

        for (int a = 0; a < 3; ++a)
        {
            const core::fixed::Vector3s& axis = t.scaled.axes.axis[static_cast<size_t>(a)];
            const uint32_t at = 0x2C + 6 * static_cast<uint32_t>(a);
            const std::string name = "scaled axis " + std::to_string(a);

            check((name + " x").c_str(), word(at + 0), axis.x);
            check((name + " y").c_str(), word(at + 2), axis.y);
            check((name + " z").c_str(), word(at + 4), axis.z);
        }

        int32_t sx{}, sy{}, sz{};

        std::memcpy(&sx, buffer.data() + 0x2C + 0x12, sizeof sx);
        std::memcpy(&sy, buffer.data() + 0x2C + 0x16, sizeof sy);
        std::memcpy(&sz, buffer.data() + 0x2C + 0x1A, sizeof sz);
        check("scaled x", sx, t.scaled.position.x);
        check("scaled y", sy, t.scaled.position.y);
        check("scaled z", sz, t.scaled.position.z);
    }

    MESSAGE(2000, " tile transforms compared; ", differences, " differ");
    CHECK_MESSAGE(differences == 0, first);
}

TEST_CASE("radar screen original: the map's setup and its transform, random headings and places")
{
    Harness& h = harness();

    if (!h.loaded)
    {
        MESSAGE("skipped: " << h.error);
        return;
    }

    Random random;
    size_t differences = 0;
    std::string first;

    const auto differ = [&](int i, const std::string& what)
    {
        if (++differences == 1)
        {
            first = "state " + std::to_string(i) + ": " + what;
        }
    };

    for (int i = 0; i < 20000; ++i)
    {
        scene::RadarScreenInputs in;

        in.heading = random.range(0, 0x3FFF);
        in.position = {random.range(-8000000, 8000000), random.range(0, 400000), random.range(-8000000, 8000000)};

        const int32_t zoom = random.range(3, 8);
        const bool ahead = (random.next() & 1) != 0;

        h.put(kPlayerHeading, static_cast<int32_t>(in.heading));
        h.put(kPlayerPosition, std::array<int32_t, 3>{in.position.x, in.position.y, in.position.z});

        // The original's map, then ours.
        OriginalMap theirs{};
        std::array<uint8_t, sizeof(OriginalMap)> buffer{};
        const uint32_t self = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(buffer.data()));
        const uint32_t args[] = {static_cast<uint32_t>(zoom), static_cast<uint32_t>(ahead ? 1 : 0)};

        if (h.image.callThis(kMapSetup, self, args, 2).exception != 0)
        {
            differ(i, "the original's setup faulted");
            continue;
        }

        for (size_t b = 0; b < buffer.size(); ++b)
        {
            reinterpret_cast<uint8_t*>(&theirs)[b] = buffer[b];
        }

        const scene::RadarScreenMap ours = scene::setupMap(in, zoom, ahead, h.data.trigTables());

        if (theirs.xFromX != ours.xFromX || theirs.yFromX != ours.yFromX || theirs.xFromZ != ours.xFromZ ||
            theirs.yFromZ != ours.yFromZ || theirs.centreX != ours.centreX || theirs.centreZ != ours.centreZ)
        {
            differ(i, "zoom " + std::to_string(zoom) + " ahead " + std::to_string(ahead ? 1 : 0) + " pos " +
                          std::to_string(in.position.x) + "," + std::to_string(in.position.z) + " heading " +
                          std::to_string(in.heading) + ": the map: original (" + std::to_string(theirs.xFromX) + "," +
                          std::to_string(theirs.yFromX) + "," + std::to_string(theirs.xFromZ) + "," +
                          std::to_string(theirs.yFromZ) + "," + std::to_string(theirs.centreX) + "," +
                          std::to_string(theirs.centreZ) + "), ours (" + std::to_string(ours.xFromX) + "," +
                          std::to_string(ours.yFromX) + "," + std::to_string(ours.xFromZ) + "," +
                          std::to_string(ours.yFromZ) + "," + std::to_string(ours.centreX) + "," +
                          std::to_string(ours.centreZ) + ")");

            continue;
        }

        // A point of the world through both transforms.
        for (int p = 0; p < 4; ++p)
        {
            const core::fixed::Vector3i at{random.range(-8000000, 8000000), random.range(0, 400000),
                                           random.range(-8000000, 8000000)};
            std::array<int32_t, 3> point{at.x, at.y, at.z};
            std::array<int16_t, 2> theirsOut{};
            const uint32_t outArgs[] = {static_cast<uint32_t>(reinterpret_cast<uintptr_t>(theirsOut.data())),
                                        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(point.data()))};

            if (h.image.callThis(kMapToScreen, self, outArgs, 2).exception != 0)
            {
                differ(i, "the original's transform faulted");
                break;
            }

            std::array<int16_t, 2> oursOut{};

            ours.toScreen(oursOut.data(), at);

            if (theirsOut != oursOut)
            {
                differ(i, "the point: original (" + std::to_string(theirsOut[0]) + "," + std::to_string(theirsOut[1]) +
                              "), ours (" + std::to_string(oursOut[0]) + "," + std::to_string(oursOut[1]) + ")");

                break;
            }
        }
    }

    MESSAGE(20000, " maps and 80,000 points compared; ", differences, " differ");
    CHECK_MESSAGE(differences == 0, first);
}
