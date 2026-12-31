// The world's drawing (the sky, the sun, the ground) against the reference frames (the desktop, with REBORN_GAME_DIR
// and REBORN_TRACES_DIR holding frames/; without them the case says so and passes): every frame of both runs of every
// flight of frames/flights.txt drawn from its own recorded inputs (the camera, the time of day's flags and sun), its
// primitives compared with the recorded world's primitives (the objects, drawn by M4 step 8, left out) and, where the
// lists are the same, its world picture with the recorded one inside the view (.claude/docs/render-classic.md
// "Tests").
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/Frame.h"
#include "data/FrameManifest.h"
#include "data/Library.h"
#include "data/PictureTables.h"
#include "render/classic/Primitives.h"
#include "render/classic/WorldDraw.h"

#include <doctest/doctest.h>

#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace reborn;
using render::classic::Painter;
using render::classic::Primitive;
using render::classic::Rasteriser;
using render::classic::WorldDraw;
using render::classic::WorldView;
using scene::TerrainBlocks;

namespace
{
#if defined(REBORN_GAME_DIR_STRING) && defined(REBORN_TRACES_DIR_STRING)
const char* const kGameDir = REBORN_GAME_DIR_STRING;
const char* const kTracesDir = REBORN_TRACES_DIR_STRING;
#else
const char* const kGameDir = nullptr;
const char* const kTracesDir = nullptr;
#endif

std::optional<std::vector<uint8_t>> readFile(const std::filesystem::path& path)
{
    std::FILE* file = std::fopen(path.string().c_str(), "rb");

    if (file == nullptr)
    {
        return std::nullopt;
    }

    std::vector<uint8_t> bytes;
    uint8_t buffer[65536];
    size_t got = 0;

    while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
    {
        bytes.insert(bytes.end(), buffer, buffer + got);
    }

    std::fclose(file);

    return bytes;
}

// The map's blocks of a library, each read once.
class LibraryMapFiles final : public sim::MapFiles
{
public:
    explicit LibraryMapFiles(const data::Library& library) : library_(library) {}

    std::span<const uint8_t> mapFile(std::string_view name) override
    {
        auto found = blocks_.find(std::string(name));

        if (found == blocks_.end())
        {
            std::vector<uint8_t> bytes;

            if (const std::optional<data::LibraryEntry> entry = library_.find(name))
            {
                bytes.resize(entry->size);

                if (library_.read(*entry, bytes) != data::LibraryRead::Ok)
                {
                    bytes.clear();
                }
            }

            found = blocks_.emplace(std::string(name), std::move(bytes)).first;
        }

        return found->second;
    }

private:
    const data::Library& library_;
    std::map<std::string, std::vector<uint8_t>> blocks_;
};

// The primitives a painter hands over, as frame records.
struct Record
{
    uint16_t kind = 0; // our kinds' index (the recorder's order)
    std::vector<uint8_t> record;
    std::vector<uint8_t> points;
    int32_t depth = 0; // ours: the draw list's depth of the item that drew it (not compared)

    bool operator==(const Record& other) const
    {
        return kind == other.kind && record == other.record && points == other.points;
    }
};

class Recorder final : public render::classic::PrimitiveSink
{
public:
    void add(const Primitive& primitive) override
    {
        data::FrameValues values;
        std::array<uint8_t, 4 * render::classic::kFramePrimitiveMaxPoints> points{};
        size_t pointBytes = 0;
        Record r;

        r.kind = static_cast<uint16_t>(primitive.kind);
        r.depth = primitive.depth;

        if (render::classic::framePrimitiveRecord(primitive, values, points, pointBytes))
        {
            r.record.assign(values.bytes().begin(), values.bytes().end());
            r.points.assign(points.begin(), points.begin() + static_cast<std::ptrdiff_t>(pointBytes));
        }

        records.push_back(std::move(r));
    }

    std::vector<Record> records;
};

// A record in words: its kind's fields and values (the frame's kind of that name), its points.
std::string describe(const data::FrameKind& kind, const Record& r)
{
    std::ostringstream text;

    text << kind.name;

    for (size_t i = 0; i < kind.fieldCount; ++i)
    {
        const data::TraceField field = kind.field(i);

        if (static_cast<size_t>(field.offset) + field.size <= r.record.size())
        {
            text << " " << field.name << "=" << data::traceValue(field, r.record).asInt();
        }
    }

    if (kind.pointSize == 4)
    {
        text << ";";

        for (size_t at = 0; at + 4 <= r.points.size(); at += 4)
        {
            const int16_t x = static_cast<int16_t>(r.points[at] | (r.points[at + 1] << 8));
            const int16_t y = static_cast<int16_t>(r.points[at + 2] | (r.points[at + 3] << 8));

            text << " (" << x << "," << y << ")";
        }
    }

    return text.str();
}

struct FlightLine
{
    std::string name;
};

std::vector<FlightLine> readFlights(const std::filesystem::path& path)
{
    std::vector<FlightLine> flights;
    const std::optional<std::vector<uint8_t>> bytes = readFile(path);

    if (!bytes)
    {
        return flights;
    }

    std::istringstream text(std::string(bytes->begin(), bytes->end()));
    std::string line;

    while (std::getline(text, line))
    {
        if (line.empty() || line[0] == '#' || line[0] == '\r')
        {
            continue;
        }

        std::istringstream words(line);
        FlightLine flight;

        words >> flight.name;
        flights.push_back(flight);
    }

    return flights;
}

struct FlightResult
{
    std::string name;
    std::string error;
    uint32_t frames = 0;        // frames drawn (both runs)
    uint32_t sameCamera = 0;    // our camera's scale and half sizes the recorded ones
    uint32_t sameList = 0;      // our primitives exactly the recorded world's
    uint32_t inOrder = 0;       // ours all found among theirs in order (theirs with objects between)
    uint32_t samePixels = 0;    // of sameList: the world's picture the same inside the view
    uint32_t ourPrimitives = 0; // ours, and of them found in order
    uint32_t foundPrimitives = 0;
    std::string firstCamera;
    std::string firstList;   // the first frame whose list differs where theirs has no more than ours
    std::string firstOrder;  // the first frame where ours are not all found in order
    std::string firstPixels; // the first frame of the same list whose pixels differ
    uint32_t sameGlare = 0;
    std::string firstGlare;
    std::string firstLeftSymbol;
    std::map<std::string, uint32_t> theirsLeft; // theirs not ours (the objects'), by kind
    std::map<std::string, uint32_t> anomalies;
};

int64_t inputOf(const data::FrameReader& frame, const char* name)
{
    const std::optional<data::FrameInput> found = frame.input(name);

    return found ? found->value.asInt() : 0;
}

// The world's view of a frame from its recorded inputs.
WorldView viewOf(const data::FrameReader& frame)
{
    WorldView v;
    const auto s16 = [&frame](const char* name) { return static_cast<int16_t>(inputOf(frame, name)); };

    v.pose.position = {static_cast<int32_t>(inputOf(frame, "camera.position.x")),
                       static_cast<int32_t>(inputOf(frame, "camera.position.y")),
                       static_cast<int32_t>(inputOf(frame, "camera.position.z"))};
    v.pose.axes.axis[0] = {s16("camera.pose.axis0.x"), s16("camera.pose.axis0.y"), s16("camera.pose.axis0.z")};
    v.pose.axes.axis[1] = {s16("camera.pose.axis1.x"), s16("camera.pose.axis1.y"), s16("camera.pose.axis1.z")};
    v.pose.axes.axis[2] = {s16("camera.pose.axis2.x"), s16("camera.pose.axis2.y"), s16("camera.pose.axis2.z")};
    v.left = s16("view.left");
    v.top = s16("view.top");
    v.width = s16("view.width");
    v.height = s16("view.height");
    v.right = s16("view.right");
    v.bottom = s16("view.bottom");
    v.cornerLeft = s16("camera.corner.left");
    v.cornerTop = s16("camera.corner.top");
    v.cornerRight = s16("camera.corner.right");
    v.cornerBottom = s16("camera.corner.bottom");
    v.cornerDistance = s16("camera.corner.distance");
    v.cameraFlags = static_cast<uint16_t>(inputOf(frame, "camera.flags"));
    v.sunDirection = {s16("sun.direction.x"), s16("sun.direction.y"), s16("sun.direction.z")};
    v.sunLight = s16("sun.light");
    v.ambient = s16("ambient");
    v.sunHeight = static_cast<int32_t>(inputOf(frame, "sun.height"));

    return v;
}

const char* const kAnomalyNames[] = {"clip dropped",  "fault",     "pool null",   "table index",
                                     "vertex buffer", "radar map", "camera fault"};

FlightResult runOne(const FlightLine& line, const std::filesystem::path& framesFolder)
{
    FlightResult result;

    result.name = line.name;

    const std::filesystem::path game(kGameDir);
    const std::optional<std::vector<uint8_t>> fsim = readFile(game / "FSIM.LBB");
    const std::optional<std::vector<uint8_t>> map = readFile(game / "MAP.LBB");
    const std::optional<std::vector<uint8_t>> map0 = readFile(game / "MAP0.LBB");

    if (!fsim || !map || !map0)
    {
        result.error = "no FSIM.LBB, MAP.LBB or MAP0.LBB";
        return result;
    }

    const std::optional<data::PictureTables> tables = data::readPictureTables(*fsim);
    data::Library mapLibrary;
    data::Library demoLibrary;

    if (!tables || mapLibrary.open(*map) != data::LibraryError::None ||
        demoLibrary.open(*map0) != data::LibraryError::None)
    {
        result.error = "the picture's tables or the map's libraries do not read";
        return result;
    }

    std::vector<uint8_t> target(640 * 480);
    std::vector<uint8_t> expected(640 * 480);

    for (const char* run : {"run1", "run2"})
    {
        const std::filesystem::path folder = framesFolder / line.name / run;
        const std::optional<std::vector<uint8_t>> manifestBytes = readFile(folder / "manifest.txt");

        if (!manifestBytes)
        {
            continue;
        }

        const std::string manifestText(manifestBytes->begin(), manifestBytes->end());
        auto manifest = std::make_unique<data::FrameManifest>();

        if (manifest->parse(manifestText) != data::FrameManifestError::None)
        {
            result.error = std::string(run) + "/manifest.txt cannot be read";
            return result;
        }

        // One drawing for the run (its symbols prepared as the original's are once drawn).
        std::unique_ptr<LibraryMapFiles> files;
        std::unique_ptr<TerrainBlocks> blocks;
        std::unique_ptr<WorldDraw> draw;

        for (size_t f = 0; f < manifest->count(); ++f)
        {
            const data::FrameManifestEntry& entry = manifest->entry(f);
            char name[64];
            const size_t length = data::frameFileName(entry.step, entry.view, name);
            const std::string fileName = entry.file.empty() ? std::string(name, length) : std::string(entry.file);
            const std::optional<std::vector<uint8_t>> bytes = readFile(folder / fileName);
            data::FrameReader theirs;

            if (!bytes || theirs.open(*bytes) != data::FrameError::None || !theirs.hasItems())
            {
                result.error = std::string(run) + "/" + fileName + " cannot be read";
                continue;
            }

            if (!theirs.hasWorld())
            {
                continue; // no 3D world drawn (the map's kept picture, the clock)
            }

            if (!draw)
            {
                const std::optional<std::string_view> flight = theirs.property("flight");
                const std::optional<std::string_view> mode = theirs.property("mode");
                const bool demo = flight && *flight == "track" && mode && *mode == "FM10";

                files = std::make_unique<LibraryMapFiles>(demo ? demoLibrary : mapLibrary);
                blocks = std::make_unique<TerrainBlocks>(*files);
                draw = std::make_unique<WorldDraw>(*tables, *blocks, std::span<const uint8_t>());
            }

            ++result.frames;

            const std::string where = std::string(run) + " step " + std::to_string(entry.step);

            // The target: the recorded world outside the view, 0 inside.
            const WorldView view = viewOf(theirs);
            const data::FramePixels& world = theirs.world();

            for (uint32_t y = 0; y < 480; ++y)
            {
                for (uint32_t x = 0; x < 640; ++x)
                {
                    const bool inside = static_cast<int32_t>(x) >= view.left && static_cast<int32_t>(x) <= view.right &&
                                        static_cast<int32_t>(y) >= view.top && static_cast<int32_t>(y) <= view.bottom;

                    expected[y * 640 + x] = world.at(x, y);
                    target[y * 640 + x] = inside ? 0 : world.at(x, y);
                }
            }

            Rasteriser raster;

            raster.setTarget({target.data(), static_cast<uint32_t>(target.size()), 640});

            Recorder recorder;
            Painter painter(raster, &recorder);
            const render::classic::WorldDrawResult drawResult = draw->draw(view, painter);

            if (drawResult.glare == inputOf(theirs, "sun.glare"))
            {
                ++result.sameGlare;
            }
            else if (result.firstGlare.empty())
            {
                result.firstGlare = where + ": theirs " + std::to_string(inputOf(theirs, "sun.glare")) + ", ours " +
                                    std::to_string(drawResult.glare);
            }

            const render::classic::Camera& camera = draw->camera();

            if (camera.scale.x == inputOf(theirs, "camera.scale.x") &&
                camera.scale.y == inputOf(theirs, "camera.scale.y") &&
                camera.scale.z == inputOf(theirs, "camera.scale.z") &&
                camera.halfWidth == inputOf(theirs, "camera.half.width") &&
                camera.halfHeight == inputOf(theirs, "camera.half.height"))
            {
                ++result.sameCamera;
            }
            else if (result.firstCamera.empty())
            {
                result.firstCamera = where;
            }

            // Theirs: the world's primitives, their kinds by name as ours.
            const size_t worldItems = static_cast<size_t>(inputOf(theirs, "world.items"));
            std::vector<Record> recorded;
            std::vector<const data::FrameKind*> kinds;
            data::FrameItemCursor cursor = theirs.items();
            data::FrameItem item;

            while (recorded.size() < worldItems && cursor.next(item))
            {
                const data::FrameKind& kind = theirs.kind(item.kind);
                Record r;

                r.kind = 0xFFFF;

                const std::span<const data::FrameKindSpec> ours = render::classic::framePrimitiveKinds();

                for (size_t k = 0; k < ours.size(); ++k)
                {
                    if (ours[k].name == kind.name)
                    {
                        r.kind = static_cast<uint16_t>(k);
                    }
                }

                r.record.assign(item.record.begin(), item.record.end());
                r.points.assign(item.points.begin(), item.points.end());
                recorded.push_back(std::move(r));
                kinds.push_back(&kind);
            }

            const std::vector<Record>& drawn = recorder.records;

            const auto kindOf = [&theirs](const Record& r) -> const data::FrameKind&
            {
                const std::string_view name = render::classic::framePrimitiveKinds()[r.kind].name;

                for (uint16_t k = 0; k < theirs.kindCount(); ++k)
                {
                    if (theirs.kind(k).name == name)
                    {
                        return theirs.kind(k);
                    }
                }

                return theirs.kind(0);
            };

            // Ours found among theirs as the sort leaves them: the items of one depth as a block in the order of
            // the depths, in any order inside it (the original's quicksort orders the items of one depth by what
            // else the list holds), theirs of the objects anywhere between.
            std::vector<size_t> groupStart;

            for (size_t i = 0; i < drawn.size(); ++i)
            {
                if (i == 0 || drawn[i].depth != drawn[i - 1].depth)
                {
                    groupStart.push_back(i);
                }
            }

            groupStart.push_back(drawn.size());

            std::vector<bool> used(drawn.size(), false);
            size_t group = 0;
            size_t left = groupStart.size() > 1 ? groupStart[1] - groupStart[0] : 0;
            size_t found = 0;

            for (size_t i = 0; i < recorded.size() && group + 1 < groupStart.size(); ++i)
            {
                for (size_t k = groupStart[group]; k < groupStart[group + 1]; ++k)
                {
                    if (!used[k] && recorded[i] == drawn[k])
                    {
                        used[k] = true;
                        ++found;

                        if (--left == 0)
                        {
                            ++group;
                            left = group + 1 < groupStart.size() ? groupStart[group + 1] - groupStart[group] : 0;
                        }

                        break;
                    }
                }
            }

            if (found == drawn.size())
            {
                // Theirs left over: the objects' (step 8).
                std::vector<bool> taken(recorded.size(), false);

                for (size_t k = 0; k < drawn.size(); ++k)
                {
                    for (size_t i = 0; i < recorded.size(); ++i)
                    {
                        if (!taken[i] && recorded[i] == drawn[k])
                        {
                            taken[i] = true;
                            break;
                        }
                    }
                }

                for (size_t i = 0; i < recorded.size(); ++i)
                {
                    if (!taken[i])
                    {
                        ++result.theirsLeft[std::string(kinds[i]->name)];

                        if (kinds[i]->name == "symbol" && result.firstLeftSymbol.empty())
                        {
                            result.firstLeftSymbol =
                                where + " #" + std::to_string(i) + ": " + describe(*kinds[i], recorded[i]);
                        }
                    }
                }
            }

            result.ourPrimitives += static_cast<uint32_t>(drawn.size());
            result.foundPrimitives += static_cast<uint32_t>(found);

            if (found == drawn.size())
            {
                ++result.inOrder;
            }
            else if (result.firstOrder.empty())
            {
                size_t missing = groupStart[group];

                while (used[missing])
                {
                    ++missing;
                }

                std::ostringstream text;

                text << where << ": " << found << " of our " << drawn.size() << " found among their " << recorded.size()
                     << "; ours #" << missing << " (depth " << drawn[missing].depth
                     << ") not: " << describe(kindOf(drawn[missing]), drawn[missing]);

                size_t alike = 0;

                for (size_t k = 0; k < recorded.size() && alike < 3; ++k)
                {
                    if (recorded[k].kind == drawn[missing].kind &&
                        recorded[k].points.size() == drawn[missing].points.size() && recorded[k].record.size() >= 16 &&
                        drawn[missing].record.size() >= 16 &&
                        std::equal(recorded[k].record.begin() + 13, recorded[k].record.begin() + 16,
                                   drawn[missing].record.begin() + 13))
                    {
                        ++alike;
                        text << "\n      theirs #" << k << " alike: " << describe(*kinds[k], recorded[k]);
                    }
                }

                result.firstOrder = text.str();
            }

            if (drawn == recorded)
            {
                ++result.sameList;

                size_t differ = 0;

                for (int32_t y = view.top; y <= view.bottom; ++y)
                {
                    for (int32_t x = view.left; x <= view.right; ++x)
                    {
                        const size_t at = static_cast<size_t>(y) * 640 + static_cast<size_t>(x);

                        differ += target[at] != expected[at] ? 1 : 0;
                    }
                }

                if (differ == 0)
                {
                    ++result.samePixels;
                }
                else if (result.firstPixels.empty())
                {
                    result.firstPixels = where + ": " + std::to_string(differ) + " pixels differ";
                }
            }
            else if (recorded.size() <= drawn.size() && result.firstList.empty())
            {
                std::ostringstream text;

                text << where << ": ours " << drawn.size() << ", theirs " << recorded.size();

                for (size_t i = 0; i < drawn.size() && i < recorded.size(); ++i)
                {
                    if (!(drawn[i] == recorded[i]))
                    {
                        text << "; first at #" << i << "\n      ours:   " << describe(kindOf(drawn[i]), drawn[i])
                             << "\n      theirs: " << describe(*kinds[i], recorded[i]);

                        break;
                    }
                }

                result.firstList = text.str();
            }
        }

        if (draw)
        {
            for (size_t a = 0; a < std::size(kAnomalyNames); ++a)
            {
                const uint32_t n = draw->anomalies(static_cast<render::classic::WorldAnomaly>(a));

                if (n != 0)
                {
                    result.anomalies[kAnomalyNames[a]] += n;
                }
            }
        }
    }

    return result;
}
} // namespace

TEST_CASE("world drawing: the sky, the sun and the ground against the reference frames' primitives and pictures")
{
    if (kGameDir == nullptr || kTracesDir == nullptr)
    {
        MESSAGE("skipped: no game folder or traces folder (REBORN_GAME_DIR, REBORN_TRACES_DIR)");
        return;
    }

    const std::filesystem::path framesFolder = std::filesystem::path(kTracesDir) / "frames";
    const std::vector<FlightLine> flights = readFlights(framesFolder / "flights.txt");

    if (flights.empty())
    {
        MESSAGE("skipped: no reference frames (", framesFolder.string(), "/flights.txt)");
        return;
    }

    std::vector<FlightResult> results(flights.size());
    std::vector<std::thread> threads;

    for (size_t i = 0; i < flights.size(); ++i)
    {
        threads.emplace_back([&, i]() { results[i] = runOne(flights[i], framesFolder); });
    }

    for (std::thread& thread : threads)
    {
        thread.join();
    }

    std::ostringstream report;

    for (const FlightResult& r : results)
    {
        report << r.name << ": " << r.frames << " frames; camera " << r.sameCamera << " same; primitives the same "
               << r.sameList << ", ours in order among theirs " << r.inOrder << " (" << r.foundPrimitives << "/"
               << r.ourPrimitives << " primitives); pictures the same " << r.samePixels << "/" << r.sameList;

        if (!r.error.empty())
        {
            report << " ERROR " << r.error;
        }

        report << "; glare " << r.sameGlare << " same";

        for (const auto& [name, n] : r.anomalies)
        {
            report << "; " << name << " " << n;
        }

        report << "; theirs left (the objects'):";

        for (const auto& [name, n] : r.theirsLeft)
        {
            report << " " << name << " " << n;
        }

        report << "\n";

        if (!r.firstLeftSymbol.empty())
        {
            report << "  their first symbol left: " << r.firstLeftSymbol << "\n";
        }

        if (!r.firstGlare.empty())
        {
            report << "  glare first differs: " << r.firstGlare << "\n";
        }

        if (!r.firstCamera.empty())
        {
            report << "  camera first differs: " << r.firstCamera << "\n";
        }

        if (!r.firstOrder.empty())
        {
            report << "  not in order: " << r.firstOrder << "\n";
        }

        if (!r.firstList.empty())
        {
            report << "  list differs: " << r.firstList << "\n";
        }

        if (!r.firstPixels.empty())
        {
            report << "  pixels: " << r.firstPixels << "\n";
        }
    }

    MESSAGE(report.str());

    for (const FlightResult& r : results)
    {
        CHECK_MESSAGE(r.error.empty(), r.name, ": ", r.error);
        CHECK_MESSAGE(r.frames > 0, r.name, ": no frame drawn");
        CHECK_MESSAGE(r.sameCamera == r.frames, r.name, ": the camera, ", r.firstCamera);
        CHECK_MESSAGE(r.inOrder == r.frames, r.name, ": ", r.firstOrder);
        CHECK_MESSAGE(r.sameGlare == r.frames, r.name, ": the glare, ", r.firstGlare);
        CHECK_MESSAGE(r.samePixels == r.sameList, r.name, ": ", r.firstPixels);
    }
}
