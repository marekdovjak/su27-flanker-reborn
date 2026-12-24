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
#include <map>

#include <array>
#include <cstdint>
#include <memory>
#include <vector>
#include <string>

using namespace reborn;
using reborn::test::OriginalImage;

namespace
{
// The routines and globals of SCE 1.5's FSIM.LBB.
constexpr uint32_t kMapSetup = 0x43B45B;    // RadarMap::setup (thiscall: the zoom and `ahead` on the stack)
constexpr uint32_t kMapToScreen = 0x43B58D; // RadarMap::toScreen (thiscall: the two points on the stack)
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
            differ(i, "zoom " + std::to_string(zoom) + " ahead " + std::to_string(ahead ? 1 : 0) +
                          " pos " + std::to_string(in.position.x) + "," + std::to_string(in.position.z) +
                          " heading " + std::to_string(in.heading) + ": the map: original (" + std::to_string(theirs.xFromX) + "," + std::to_string(theirs.yFromX) +
                          "," + std::to_string(theirs.xFromZ) + "," + std::to_string(theirs.yFromZ) + "," +
                          std::to_string(theirs.centreX) + "," + std::to_string(theirs.centreZ) + "), ours (" +
                          std::to_string(ours.xFromX) + "," + std::to_string(ours.yFromX) + "," +
                          std::to_string(ours.xFromZ) + "," + std::to_string(ours.yFromZ) + "," +
                          std::to_string(ours.centreX) + "," + std::to_string(ours.centreZ) + ")");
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
