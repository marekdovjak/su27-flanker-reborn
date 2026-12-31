// The 2D overlay against the reference frames (the desktop, with REBORN_GAME_DIR and REBORN_TRACES_DIR holding frames/;
// without them the case says so and passes): each flight of frames/flights.txt flown headless with the scene and its
// overlay (a picture after each step), and at each step its run1 manifest names (.claude/docs/scene.md "Tests"):
// - the primitives: ours item by item and field by field against the recorded ones after `world.items`, all of them (in
//   the cockpit view with the radar screen's, without its camera picture, which is counted: not built yet, M6e step
//   6); the slip balls,
//   which move on with each picture, moved by as many pictures as the original drew (about two a step);
// - the pixels: our overlay drawn by the rasteriser over the frame's own 3D world, against the frame's final picture,
//   wherever the two runs agree: the outside view's whole frame, the cockpit view's wherever no primitive of the radar
//   screen lies (each of its lines and polygons drawn into a mask, each symbol's, text's and picture's box); the map's
//   with its face stamped where the frame stamps it; none of a frame without the world (the map's kept picture, the
//   clock), whose kept pictures and faces the final pictures compare (tests/frames). The map's and the clock's digits
//   from the frame's recorded time (time.steps).
#define _CRT_SECURE_NO_WARNINGS // std::fopen, as the other platforms have it
#include "data/Font.h"
#include "data/Frame.h"
#include "data/FrameManifest.h"
#include "data/Trace.h"
#include "render/classic/OverlayDraw.h"
#include "render/classic/Rasteriser.h"
#include "scene/Instruments.h"
#include "scene/Scene.h"
#include "sim/HeadlessFlight.h"
#include "sim/World.h"
#include "unit/FrameFlightLimit.h"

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

namespace
{
#if defined(REBORN_GAME_DIR_STRING) && defined(REBORN_TRACES_DIR_STRING)
const char* const kGameDir = REBORN_GAME_DIR_STRING;
const char* const kTracesDir = REBORN_TRACES_DIR_STRING;
#else
const char* const kGameDir = nullptr;
const char* const kTracesDir = nullptr;
#endif

// The game folder as a path, empty without it (a path of a null pointer is undefined: GCC warns, -Wnonnull, where it
// sees the null).
std::filesystem::path gameDir()
{
    return kGameDir == nullptr ? std::filesystem::path() : std::filesystem::path(kGameDir);
}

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

class Folder final : public sim::GameFiles
{
public:
    std::span<const uint8_t> file(std::string_view name) override
    {
        auto found = files_.find(std::string(name));

        if (found == files_.end())
        {
            std::optional<std::vector<uint8_t>> bytes = readFile(gameDir() / std::string(name));

            found = files_.emplace(std::string(name), bytes ? std::move(*bytes) : std::vector<uint8_t>()).first;
        }

        return found->second;
    }

private:
    std::map<std::string, std::vector<uint8_t>> files_;
};

class Host final : public sim::FlightHost
{
public:
    void log(std::string_view line) override
    {
        lines += std::string(line) + "\n";
    }

    std::span<uint8_t> memory(size_t size) override
    {
        blocks_.push_back(std::make_unique<uint8_t[]>(size));
        return {blocks_.back().get(), size};
    }

    std::string lines;

private:
    std::vector<std::unique_ptr<uint8_t[]>> blocks_;
};

struct FlightLine
{
    std::string name;
    std::string file;
    bool play = false;
    int64_t steps = -1;
    uint32_t seed = 0;
    std::string keys;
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
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }

        if (line.empty() || line[0] == '#')
        {
            continue;
        }

        std::istringstream words(line);
        FlightLine flight;

        words >> flight.name >> flight.file;
        flight.play = flight.file.size() > 4 && flight.file.substr(flight.file.size() - 4) == ".TRK";

        std::string word;

        while (words >> word)
        {
            if (word == "fly")
            {
                // A track's file flown live as a mission, its step records not read.
                flight.play = false;

                continue;
            }

            const size_t equals = word.find('=');
            const std::string key = word.substr(0, equals);
            const std::string value = equals == std::string::npos ? std::string() : word.substr(equals + 1);

            if (key == "steps")
            {
                flight.steps = std::stoll(value);
            }
            else if (key == "seed")
            {
                flight.seed = static_cast<uint32_t>(std::stoul(value, nullptr, 16));
            }
            else if (key == "keys")
            {
                flight.keys = flight.keys.empty() ? value : value + "," + flight.keys;
            }
            else if (key == "view")
            {
                const size_t colon = value.find(':');
                const std::string script = colon == std::string::npos ? std::string() : value.substr(colon + 1);

                flight.keys = flight.keys.empty() ? script : flight.keys + "," + script;
            }
        }

        flights.push_back(flight);
    }

    return flights;
}

// The 32-bit FNV-1a hash the recorder names a symbol's rows, a font and a picture by (frames.md "KIND and ITEM").
uint32_t fnv1a(std::span<const uint8_t> bytes)
{
    uint32_t hash = 2166136261u;

    for (const uint8_t byte : bytes)
    {
        hash ^= byte;
        hash *= 16777619u;
    }

    return hash;
}

// A recorded frame's kinds' fields by name.
class Fields
{
public:
    explicit Fields(const data::FrameReader& frame)
    {
        for (uint16_t k = 0; k < frame.kindCount(); ++k)
        {
            const data::FrameKind& kind = frame.kind(k);
            std::map<std::string, data::TraceField, std::less<>> fields;

            for (size_t i = 0; i < kind.fieldCount; ++i)
            {
                const data::TraceField field = kind.field(i);

                fields.emplace(std::string(field.name), field);
            }

            std::map<std::string, data::TraceField, std::less<>> points;

            for (size_t i = 0; i < kind.pointFieldCount; ++i)
            {
                const data::TraceField field = kind.pointField(i);

                points.emplace(std::string(field.name), field);
            }

            names_.emplace_back(kind.name);
            fields_.push_back(std::move(fields));
            points_.push_back(std::move(points));
        }
    }

    const std::string& kind(const data::FrameItem& item) const
    {
        return names_[item.kind];
    }

    const std::map<std::string, data::TraceField, std::less<>>& fields(const data::FrameItem& item) const
    {
        return fields_[item.kind];
    }

    std::optional<int64_t> get(const data::FrameItem& item, std::string_view name) const
    {
        const auto& fields = fields_[item.kind];
        const auto found = fields.find(name);

        return found == fields.end() ? std::nullopt
                                     : std::optional<int64_t>(data::traceValue(found->second, item.record).asInt());
    }

    uint64_t bits(const data::FrameItem& item, std::string_view name) const
    {
        const auto& fields = fields_[item.kind];
        const auto found = fields.find(name);

        return found == fields.end() ? 0 : data::traceValue(found->second, item.record).bits();
    }

    std::optional<int64_t> point(const data::FrameItem& item, uint16_t place, std::string_view name) const
    {
        const auto& points = points_[item.kind];
        const auto found = points.find(name);

        return found == points.end()
                   ? std::nullopt
                   : std::optional<int64_t>(data::traceValue(found->second, item.point(place)).asInt());
    }

private:
    std::vector<std::string> names_;
    std::vector<std::map<std::string, data::TraceField, std::less<>>> fields_;
    std::vector<std::map<std::string, data::TraceField, std::less<>>> points_;
};

const char* kindName(scene::OverlayKind kind)
{
    switch (kind)
    {
    case scene::OverlayKind::Line:
        return "line";
    case scene::OverlayKind::Polygon:
        return "polygon";
    case scene::OverlayKind::Symbol:
        return "symbol";
    case scene::OverlayKind::Text:
        return "text";
    case scene::OverlayKind::Picture:
        return "picture";
    case scene::OverlayKind::Scene:
        return "scene";
    case scene::OverlayKind::Mirror:
        return "mirror";
    }

    return "?";
}

// Our item's fields as the recorder writes them.
std::map<std::string, int64_t> ourFields(const scene::OverlayItem& item, const scene::OverlayData& data)
{
    const scene::OverlayState& s = item.state;
    std::map<std::string, int64_t> f{
        {"target", 1},           {"centre.x", s.centreX},   {"centre.y", s.centreY},   {"clip.left", s.clip.x1},
        {"clip.top", s.clip.y1}, {"clip.right", s.clip.x2}, {"clip.bottom", s.clip.y2}};

    switch (item.kind)
    {
    case scene::OverlayKind::Line:
        f["colour"] = s.colour;
        f["x1"] = item.x1;
        f["y1"] = item.y1;
        f["x2"] = item.x2;
        f["y2"] = item.y2;
        break;

    case scene::OverlayKind::Polygon:
    {
        f["colour"] = s.colour;
        f["colour2"] = s.colour2;
        f["fill"] = s.fill;

        uint64_t pattern = 0;

        for (size_t i = 0; i < 8; ++i)
        {
            pattern |= static_cast<uint64_t>(s.pattern[i]) << (8 * i);
        }

        f["pattern"] = static_cast<int64_t>(pattern);

        break;
    }

    case scene::OverlayKind::Symbol:
    {
        f["colour"] = s.colour;
        f["bitmap_mode"] = s.bitmapMode;
        f["x"] = item.x1;
        f["y"] = item.y1;

        data::Symbol symbol;

        symbol.open(item.symbol);

        const data::SymbolHeadRecord& head = symbol.head();

        f["width"] = head.width;
        f["height"] = symbol.rows();
        f["hot.x"] = head.hotX;
        f["hot.y"] = head.hotY;
        f["row_bytes"] = head.bytesPerRow;

        // The rows as drawn: each byte's bits reversed unless prepared already.
        std::vector<uint8_t> rows(item.symbol.begin() + sizeof(data::SymbolHeadRecord), item.symbol.end());

        if ((head.height & data::kSymbolDrawingOrder) == 0)
        {
            for (uint8_t& b : rows)
            {
                b = data::reversedBits(b);
            }
        }

        f["bits.hash"] = fnv1a(rows);

        break;
    }

    case scene::OverlayKind::Text:
        f["colour"] = s.colour;
        f["bitmap_mode"] = s.bitmapMode;
        f["x"] = item.x1;
        f["y"] = item.y1;
        f["count"] = item.count;
        f["font"] = static_cast<int64_t>(s.font);
        f["font.height"] = s.fontBytes.size() >= 6 ? (s.fontBytes[4] | s.fontBytes[5] << 8) : 0;
        f["font.hash"] = fnv1a(s.fontBytes);
        break;

    case scene::OverlayKind::Picture:
        f["x"] = item.x1;
        f["y"] = item.y1;
        f["head"] = item.picture.size() >= 2 ? (item.picture[0] | item.picture[1] << 8) : 0;
        f["width"] = item.picture.size() >= 4 ? (item.picture[2] | item.picture[3] << 8) : 0;
        f["height"] = item.picture.size() >= 6 ? (item.picture[4] | item.picture[5] << 8) : 0;
        f["size"] = static_cast<int64_t>(item.picture.size());
        f["hash"] = fnv1a(item.picture);
        break;

    case scene::OverlayKind::Scene:
    case scene::OverlayKind::Mirror:
        break; // no field of their own: the camera's picture is drawn there
    }

    (void)data;

    return f;
}

struct FlightResult
{
    std::string name;
    std::string error;
    uint32_t frames = 0;        // frames of the two runs compared
    uint32_t itemsCompared = 0; // our items against theirs
    uint32_t itemsDiffer = 0;   // items with a field that differs
    uint32_t screenItems = 0;   // theirs of the radar screen's camera picture (not compared, M6e step 6)
    uint32_t countDiffer = 0;   // a count of items that differs
    uint64_t pixelsCompared = 0;
    uint64_t pixelsDiffer = 0;
    uint64_t pixelsLeftOut = 0;            // the radar screen's camera picture's and the runs' noise
    uint32_t agreedSteps = 0;              // the frames compared are those before it (FrameFlightLimit.h)
    bool notYet = false;                   // no frame before it
    std::string first;                     // the first difference
    std::map<std::string, uint32_t> kinds; // our items by kind
};

class Pictures final : public sim::PictureListener
{
public:
    Pictures(const std::filesystem::path& folder, const data::FrameManifest& manifest, FlightResult& result,
             sim::GameFiles& files, sim::FlightHost& host)
        : folder_(folder), manifest_(manifest), result_(result), files_(files), host_(host)
    {
        snapshot_ = std::make_unique<scene::FrameSnapshot>();
        overlay_ = std::make_unique<scene::OverlayList>();
        data_ = std::make_unique<scene::OverlayData>();
    }

    void firstPicture(sim::World& world) override
    {
        const scene::OverlayDataError error =
            data_->load(files_, world.game, host_, scene_.cockpitPictures, world.mirrors);

        if (error != scene::OverlayDataError::None)
        {
            result_.error = std::string(scene::overlayDataErrorText(error)) + ": " + std::string(data_->file());
        }

        scene_.attach(world, snapshot_.get());
        map_ = &world.game.map;
        loadClock_ = world.clock;
        scene_.overlayData = data_.get();
        scene_.overlay = overlay_.get();
        scene_.firstPicture(world);
    }

    void picture(sim::World& world) override
    {
        // The step whose state the picture draws (the scene's snapshot's): its frames read first, so that the overlay
        // starts from the state run 1's 3D world left.
        const uint32_t step = static_cast<uint32_t>(world.clock - loadClock_ - 1u);

        moveSlipBalls(world, step);

        std::optional<data::FrameManifestEntry> entry;

        for (size_t i = 0; i < manifest_.count(); ++i)
        {
            if (manifest_.entry(i).step == step)
            {
                entry = manifest_.entry(i);
            }
        }

        if (!entry || !read(*entry))
        {
            scene_.picture(world);
            return;
        }

        scene_.overlayStart = worldEnd(frames_[0]);

        // The map's and the clock's digits show the time (the recorded time.steps): in the clock's fast time the
        // original's ran ahead of the steps the recording's pictures came at (verification.md "M6e's references").
        const uint32_t steps = world.frameClock.steps;
        const std::optional<data::FrameInput> view = frames_[0].input("view");
        const std::optional<data::FrameInput> time = frames_[0].input("time.steps");

        if (view && time && (view->value.asInt() == 10 || view->value.asInt() == 11))
        {
            world.frameClock.steps = static_cast<uint32_t>(time->value.asInt());
        }

        scene_.picture(world);
        world.frameClock.steps = steps;

        if (snapshot_->step != step)
        {
            result_.error = "the snapshot's step " + std::to_string(snapshot_->step) + ", ours " + std::to_string(step);
        }

        for (size_t r = 0; r < 2; ++r)
        {
            compareRun(frames_[r], frames_[1 - r], "run" + std::to_string(r + 1) + "/" + fileName_);
        }
    }

    void pictureEnd(sim::World& world, bool coloursChanged) override
    {
        scene_.pictureEnd(world, coloursChanged);
    }

private:
    // How many pictures the original had drawn by a step: straight between the frames recorded (their input `picture`).
    int64_t picturesBy(int64_t step) const
    {
        std::pair<int64_t, int64_t> before(0, 0);

        for (const std::pair<int64_t, int64_t>& at : recordedPictures_)
        {
            if (step <= at.first)
            {
                return before.second + (at.second - before.second) * (step - before.first) / (at.first - before.first);
            }

            before = at;
        }

        return before.second + step - before.first;
    }

    // The slip balls moved on by the pictures the original drew in the step beside the one drawn here.
    void moveSlipBalls(const sim::World& world, int64_t step)
    {
        if (recordedPictures_.empty())
        {
            for (size_t i = 0; i < manifest_.count(); ++i)
            {
                if (manifest_.entry(i).step > 0 && read(manifest_.entry(i)))
                {
                    recordedPictures_.emplace_back(manifest_.entry(i).step, frames_[0].input("picture")->value.asInt());
                }
            }
        }

        scene::InstrumentState& kept = scene_.cockpitShown.instruments;
        const int32_t slip = world.player.slip;

        for (int64_t extra = picturesBy(step) - picturesBy(step - 1); extra > 1; --extra)
        {
            if (kept.shown[static_cast<size_t>(scene::Instrument::Climb)])
            {
                kept.climbSlip = scene::nextClimbSlip(kept.climbSlip, slip);
            }

            if (kept.shown[static_cast<size_t>(scene::Instrument::Attitude)])
            {
                kept.attitudeSlip = scene::nextAttitudeSlip(kept.attitudeSlip, slip);
            }
        }
    }

    void differ(const std::string& what)
    {
        if (result_.first.empty())
        {
            result_.first = what;
        }
    }

    bool read(const data::FrameManifestEntry& entry)
    {
        char name[64];
        const size_t length = data::frameFileName(entry.step, entry.view, name);

        fileName_ = entry.file.empty() ? std::string(name, length) : std::string(entry.file);

        for (size_t r = 0; r < 2; ++r)
        {
            std::optional<std::vector<uint8_t>> bytes = readFile(folder_ / ("run" + std::to_string(r + 1)) / fileName_);

            frames_[r].close();

            if (!bytes)
            {
                result_.error = "run" + std::to_string(r + 1) + "/" + fileName_ + " cannot be read";
                return false;
            }

            bytes_[r] = std::move(*bytes);

            if (frames_[r].open(bytes_[r]) != data::FrameError::None || !frames_[r].hasItems())
            {
                result_.error = "run" + std::to_string(r + 1) + "/" + fileName_ + " cannot be read";
                return false;
            }
        }

        return true;
    }

    // The drawing state the 3D world left: its last polygon's second colour, fill mode and pattern, the last bitmap
    // mode. The pattern from the overlay's own first polygon where that is a solid one (its pattern is not drawn, only
    // still set): the original sets a pattern too for a face that it then draws nothing of, which no primitive records.
    static scene::OverlayState worldEnd(const data::FrameReader& frame)
    {
        const Fields fields(frame);
        const uint32_t worldItems = worldItemsOf(frame);
        scene::OverlayState start;
        data::FrameItemCursor cursor = frame.items();
        data::FrameItem item;

        const auto patternOf = [&](const data::FrameItem& polygon)
        {
            const uint64_t pattern = fields.bits(polygon, "pattern");

            for (size_t i = 0; i < 8; ++i)
            {
                start.pattern[i] = static_cast<uint8_t>(pattern >> (8 * i));
            }
        };

        while (cursor.next(item))
        {
            const bool polygon = fields.kind(item) == "polygon";

            if (item.index >= worldItems)
            {
                if (polygon)
                {
                    if (*fields.get(item, "fill") == 0)
                    {
                        patternOf(item);
                    }

                    break;
                }

                continue;
            }

            if (polygon)
            {
                start.colour2 = static_cast<uint8_t>(*fields.get(item, "colour2"));
                start.fill = static_cast<uint8_t>(*fields.get(item, "fill"));
                patternOf(item);
            }

            if (const std::optional<int64_t> mode = fields.get(item, "bitmap_mode"))
            {
                start.bitmapMode = static_cast<uint8_t>(*mode);
            }
        }

        return start;
    }

    // The primitives of a frame's 3D world (none without the world: the map's kept picture, the clock).
    static uint32_t worldItemsOf(const data::FrameReader& frame)
    {
        const std::optional<data::FrameInput> items = frame.input("world.items");

        return items ? static_cast<uint32_t>(items->value.asInt()) : 0u;
    }

    // Our overlay against a run's frame; `pair` the other run, whose disagreements are noise.
    void compareRun(const data::FrameReader& theirs, const data::FrameReader& pair, const std::string& where)
    {
        ++result_.frames;

        const Fields fields(theirs);
        const uint32_t worldItems = worldItemsOf(theirs);
        const bool cockpit = theirs.input("view")->value.asInt() == 1;

        // The radar screen's camera picture apart: its primitives have the screen's view centre and the camera's own
        // narrowed clip (a pixel short of the screen's box each way). The screen's own items are compared.
        std::vector<data::FrameItem> items;
        std::vector<data::FrameItem> screen;
        std::vector<data::FrameItem> mirrors; // the mirrors' worlds, drawn into their own pictures (target 0)
        std::optional<std::pair<int64_t, int64_t>> offset; // the cockpit picture's
        data::FrameItemCursor cursor = theirs.items();
        data::FrameItem item;
        std::vector<std::pair<int64_t, int64_t>> stamps; // the map's face stamped over its world

        while (cursor.next(item))
        {
            if (item.index < worldItems)
            {
                continue;
            }

            // The kept pictures copied and the faces stamped are the picture's, not the overlay's (the final
            // pictures compare them, tests/frames).
            const std::string& kindName = fields.kind(item);

            if (fields.get(item, "target").value_or(1) == 0)
            {
                mirrors.push_back(item);
                continue;
            }

            if (kindName == "frame.restore" || kindName == "frame.clear" || kindName == "stamp")
            {
                if (kindName == "stamp")
                {
                    stamps.emplace_back(fields.get(item, "a").value_or(0), fields.get(item, "b").value_or(0));
                }

                continue;
            }

            const std::pair<int64_t, int64_t> centre(fields.get(item, "centre.x").value_or(0),
                                                     fields.get(item, "centre.y").value_or(0));

            if (!offset)
            {
                offset = centre;
            }

            const bool atScreen =
                cockpit && centre.first == offset->first + 0x223 && centre.second == offset->second + 0x193;
            const bool onScreen = atScreen && fields.get(item, "clip.right").value_or(0) == centre.first + 0x41;

            (onScreen ? screen : items).push_back(item);
        }

        const scene::OverlayList& ours = *overlay_;

        // Our items but the radar screen's camera marker and the mirrors', which draw no primitive of their own (their
        // cameras' are the reference's `screen` and `mirrors`, left out above).
        std::vector<const scene::OverlayItem*> drawn;
        std::vector<const scene::OverlayItem*> mirrorItems;

        for (size_t i = 0; i < ours.count(); ++i)
        {
            if (ours.item(i).kind == scene::OverlayKind::Mirror)
            {
                mirrorItems.push_back(&ours.item(i));
                continue;
            }

            if (ours.item(i).kind == scene::OverlayKind::Scene)
            {
                continue;
            }

            drawn.push_back(&ours.item(i));
            result_.kinds[kindName(ours.item(i).kind)]++;
        }

        if (drawn.size() != items.size())
        {
            ++result_.countDiffer;
            differ(where + ": " + std::to_string(items.size()) + " items recorded, " + std::to_string(drawn.size()) +
                   " ours");
        }

        const size_t compared = drawn.size() < items.size() ? drawn.size() : items.size();

        result_.screenItems += static_cast<uint32_t>(screen.size());

        for (size_t i = 0; i < compared; ++i)
        {
            ++result_.itemsCompared;

            const data::FrameItem& t = items[i];
            const scene::OverlayItem& o = *drawn[i];
            std::string problem;

            // The pattern the radar screen left stays for the polygons after it (none of them is drawn in it).
            std::optional<int64_t> screenPattern;

            for (const data::FrameItem& s : screen)
            {
                if (s.index < t.index && fields.kind(s) == "polygon")
                {
                    screenPattern = static_cast<int64_t>(fields.bits(s, "pattern"));
                }
            }

            if (fields.kind(t) != kindName(o.kind))
            {
                problem = "kind " + fields.kind(t) + " ours " + kindName(o.kind);
            }
            else
            {
                std::map<std::string, int64_t> mine = ourFields(o, *data_);

                // What a mirror's world left of the drawing state, for the fields the item inherits from it (scene.md
                // "The mirrors"): its last polygon's second colour, fill and pattern, its last bitmap mode.
                for (const data::FrameItem& m : mirrors)
                {
                    if (m.index > t.index)
                    {
                        break;
                    }

                    const uint8_t inherited = o.state.inherited;
                    const bool polygon = fields.kind(m) == "polygon";

                    const auto take = [&](uint8_t bit, const char* field, int64_t value)
                    {
                        if ((inherited & bit) != 0 && mine.count(field) != 0)
                        {
                            mine[field] = value;
                        }
                    };

                    if (polygon)
                    {
                        take(scene::kInheritedColour2, "colour2", fields.get(m, "colour2").value_or(0));
                        take(scene::kInheritedFill, "fill", fields.get(m, "fill").value_or(0));
                        take(scene::kInheritedPattern, "pattern", static_cast<int64_t>(fields.bits(m, "pattern")));
                    }
                    else if (const std::optional<int64_t> mode = fields.get(m, "bitmap_mode"))
                    {
                        take(scene::kInheritedBitmapMode, "bitmap_mode", *mode);
                    }
                }

                if (screenPattern && mine.count("pattern") != 0)
                {
                    mine["pattern"] = *screenPattern;
                }

                for (const auto& [field, value] : mine)
                {
                    const std::optional<int64_t> recorded =
                        field == "pattern" ? std::optional<int64_t>(static_cast<int64_t>(fields.bits(t, field)))
                                           : fields.get(t, field);

                    if (recorded && *recorded != value)
                    {
                        problem += field + " " + std::to_string(*recorded) + " ours " + std::to_string(value) + "; ";
                    }
                }

                if (o.kind == scene::OverlayKind::Polygon)
                {
                    if (t.pointCount != o.cornerCount)
                    {
                        problem += "corners " + std::to_string(t.pointCount);
                    }

                    for (uint16_t p = 0; p < t.pointCount && p < o.cornerCount; ++p)
                    {
                        if (*fields.point(t, p, "x") != o.corners[p].x || *fields.point(t, p, "y") != o.corners[p].y)
                        {
                            problem += "corner " + std::to_string(p) + "; ";
                        }
                    }
                }

                if (o.kind == scene::OverlayKind::Text)
                {
                    std::string recordedText;
                    std::string ourText;

                    for (uint16_t p = 0; p < t.pointCount; ++p)
                    {
                        recordedText += static_cast<char>(*fields.point(t, p, "c"));
                        ourText += p < o.text.size() ? o.text[p] : '?';
                    }

                    if (recordedText != ourText)
                    {
                        problem += "text \"" + recordedText + "\" ours \"" + ourText + "\"";
                    }
                }
            }

            if (!problem.empty())
            {
                ++result_.itemsDiffer;
                differ(where + " item " + std::to_string(t.index) + " (" + fields.kind(t) + "): " + problem);
            }
        }

        // The pixels: our overlay over the frame's 3D world (the map's face stamped on it); none without it.
        if (!theirs.hasWorld())
        {
            return;
        }

        const uint32_t width = theirs.width();
        const uint32_t height = theirs.height();
        std::vector<uint8_t> target(static_cast<size_t>(width) * height);

        for (uint32_t y = 0; y < height; ++y)
        {
            for (uint32_t x = 0; x < width; ++x)
            {
                target[static_cast<size_t>(y) * width + x] = theirs.world().at(x, y);
            }
        }

        // The map's world always has its face: at the map's entry the harness records no stamp (its hooks of the
        // drawing's slots are filled again after them, verification.md "M6e's references").
        if (stamps.empty() && theirs.input("view") && theirs.input("view")->value.asInt() == 10)
        {
            stamps.emplace_back(534, 408);
        }

        for (const auto& [sx, sy] : stamps)
        {
            const data::MapTables& m = *map_;

            for (int64_t r = 0; r < m.stampHeight; ++r)
            {
                for (int64_t c = 0; c < m.stampWidth; ++c)
                {
                    const uint8_t v = m.stampPixels[static_cast<size_t>((m.stampHeight - 1 - r) * m.stampWidth + c)];
                    const int64_t x = sx + c;
                    const int64_t y = sy + r;

                    if (v != data::kStampTransparent && x >= 0 && y >= 0 && x < int64_t{width} && y < int64_t{height})
                    {
                        target[static_cast<size_t>(y) * width + static_cast<size_t>(x)] = v;
                    }
                }
            }
        }

        render::classic::Rasteriser raster;

        raster.setTarget({target.data(), static_cast<uint32_t>(target.size()), static_cast<uint16_t>(width)});
        render::classic::drawOverlay(raster, ours);

        // The camera picture's pixels left out: its lines and polygons drawn into a mask, the boxes of the rest; the
        // mirrors' boxes within their clips (their pictures copied there).
        std::vector<uint8_t> mask(target.size(), 0);

        for (const scene::OverlayItem* m : mirrorItems)
        {
            const scene::OverlayClip& clip = m->state.clip;

            for (int64_t y = clip.y1 < 0 ? 0 : clip.y1; y <= clip.y2 && y < int64_t{height}; ++y)
            {
                for (int64_t x = clip.x1 < 0 ? 0 : clip.x1; x <= clip.x2 && x < int64_t{width}; ++x)
                {
                    mask[static_cast<size_t>(y) * width + static_cast<size_t>(x)] = 1;
                }
            }
        }

        if (cockpit)
        {
            render::classic::Rasteriser masker;

            masker.setTarget({mask.data(), static_cast<uint32_t>(mask.size()), static_cast<uint16_t>(width)});
            masker.setColour(1);
            masker.setColour2(1);
            masker.setFillMode(0);

            for (const data::FrameItem& t : screen)
            {
                const auto get = [&](const char* name) { return fields.get(t, name).value_or(0); };
                const int16_t cx = static_cast<int16_t>(get("centre.x"));
                const int16_t cy = static_cast<int16_t>(get("centre.y"));
                const render::classic::ClipRect clip{
                    static_cast<int16_t>(get("clip.left")), static_cast<int16_t>(get("clip.top")),
                    static_cast<int16_t>(get("clip.right")), static_cast<int16_t>(get("clip.bottom"))};

                masker.setViewCentre(cx, cy);
                masker.setClipRect(clip);

                const std::string& kind = fields.kind(t);

                if (kind == "line")
                {
                    masker.lineClipped(static_cast<int32_t>(get("x1")), static_cast<int32_t>(get("y1")),
                                       static_cast<int32_t>(get("x2")), static_cast<int32_t>(get("y2")));
                }
                else if (kind == "polygon")
                {
                    std::vector<render::classic::Corner> corners(t.pointCount);

                    for (uint16_t p = 0; p < t.pointCount; ++p)
                    {
                        corners[p] = {static_cast<int16_t>(*fields.point(t, p, "x")),
                                      static_cast<int16_t>(*fields.point(t, p, "y"))};
                    }

                    masker.polygon(t.pointCount, corners);
                }
                else
                {
                    // A symbol's, a text's or a picture's: its box (a picture's the clip's), within the clip.
                    int64_t x1 = clip.x1;
                    int64_t y1 = clip.y1;
                    int64_t x2 = clip.x2;
                    int64_t y2 = clip.y2;

                    if (kind == "symbol")
                    {
                        x1 = cx + get("x") - get("hot.x");
                        y1 = cy + get("y") - get("hot.y");
                        x2 = x1 + get("width") - 1;
                        y2 = y1 + get("height") - 1;
                    }
                    else if (kind == "text")
                    {
                        x1 = cx + get("x");
                        y1 = cy + get("y");
                        x2 = x1 + 8 * get("count") - 1;
                        y2 = y1 + get("font.height") - 1;
                    }

                    for (int64_t y = y1 > clip.y1 ? y1 : clip.y1; y <= y2 && y <= clip.y2; ++y)
                    {
                        for (int64_t x = x1 > clip.x1 ? x1 : clip.x1; x <= x2 && x <= clip.x2; ++x)
                        {
                            if (x >= 0 && y >= 0 && x < int64_t{width} && y < int64_t{height})
                            {
                                mask[static_cast<size_t>(y) * width + static_cast<size_t>(x)] = 1;
                            }
                        }
                    }
                }
            }
        }

        for (uint32_t y = 0; y < height; ++y)
        {
            for (uint32_t x = 0; x < width; ++x)
            {
                const size_t at = static_cast<size_t>(y) * width + x;
                const uint8_t final = theirs.frame().at(x, y);

                if (mask[at] != 0 || final != pair.frame().at(x, y))
                {
                    ++result_.pixelsLeftOut;
                    continue;
                }

                ++result_.pixelsCompared;

                if (target[at] != final)
                {
                    ++result_.pixelsDiffer;
                    differ(where + ": pixel (" + std::to_string(x) + ", " + std::to_string(y) + ") theirs " +
                           std::to_string(final) + " ours " + std::to_string(target[at]));
                }
            }
        }
    }

    std::filesystem::path folder_;
    const data::FrameManifest& manifest_;
    FlightResult& result_;
    sim::GameFiles& files_;
    sim::FlightHost& host_;
    scene::Scene scene_;
    std::unique_ptr<scene::FrameSnapshot> snapshot_;
    std::unique_ptr<scene::OverlayList> overlay_;
    std::unique_ptr<scene::OverlayData> data_;
    uint32_t loadClock_ = 0;
    const data::MapTables* map_ = nullptr;
    std::vector<std::pair<int64_t, int64_t>> recordedPictures_; // run 1's: a step, the pictures drawn by it
    data::FrameReader frames_[2];
    std::vector<uint8_t> bytes_[2];
    std::string fileName_;
};

FlightResult runOne(const FlightLine& line, const std::filesystem::path& framesFolder)
{
    FlightResult result;

    result.name = line.name;

    const std::filesystem::path folder = framesFolder / line.name;
    const std::optional<std::vector<uint8_t>> manifestBytes = readFile(folder / "run1" / "manifest.txt");

    if (!manifestBytes)
    {
        result.error = "no run1/manifest.txt";
        return result;
    }

    // Only the frames of the steps the flight's simulation agrees to (FrameFlightLimit.h).
    result.agreedSteps = reborn::test::agreedSteps(line.name);

    const std::string manifestText = reborn::test::framesCompared( // the manifest's names view it
        std::string(manifestBytes->begin(), manifestBytes->end()), line.name, result.agreedSteps);

    if (manifestText.find("\nstep ") == std::string::npos && manifestText.rfind("step ", 0) != 0)
    {
        result.notYet = true;
        return result;
    }

    auto manifest = std::make_unique<data::FrameManifest>();

    if (manifest->parse(manifestText) != data::FrameManifestError::None)
    {
        result.error = "run1/manifest.txt cannot be read";
        return result;
    }

    std::optional<std::vector<uint8_t>> file = readFile(gameDir() / "MISSION" / line.file);

    if (!file)
    {
        file = readFile(gameDir() / line.file);
    }

    if (!file)
    {
        result.error = "no " + line.file;
        return result;
    }

    Folder files;
    Host host;
    Pictures pictures(folder, *manifest, result, files, host);
    sim::FlightSetup setup;

    setup.play = line.play;
    setup.path = line.file;
    setup.file = *file;
    setup.keys = line.keys;
    setup.steps = line.steps;
    setup.seed = line.seed;
    setup.split = 0;
    setup.writer = "reborn-tests 1";
    setup.pictures = &pictures;
    setup.drawnPrediction = false;
    setup.mirrors = reborn::test::mirrorsFlight(line.name) ? sim::MirrorsUse::On : sim::MirrorsUse::Off;

    const sim::FlightOutcome outcome = sim::runFlight(files, setup, host);

    if (outcome.exitCode != 0)
    {
        result.error = "the flight did not run: " + host.lines;
    }

    return result;
}
} // namespace

TEST_CASE("reference frames: the 2D overlay's primitives and pixels against the recorded frames")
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
        report << r.name << ": " << r.frames << " frames of the two runs; items " << (r.itemsCompared - r.itemsDiffer)
               << "/" << r.itemsCompared << " the same (";

        for (const auto& [kind, count] : r.kinds)
        {
            report << kind << " " << count << " ";
        }

        report << "ours), " << r.screenItems << " of the radar screen's camera picture; pixels "
               << (r.pixelsCompared - r.pixelsDiffer) << "/" << r.pixelsCompared << " the same, " << r.pixelsLeftOut
               << " left out";

        if (!r.first.empty())
        {
            report << "\n  first: " << r.first;
        }

        if (!r.error.empty())
        {
            report << "\n  ERROR " << r.error;
        }

        report << "\n";
    }

    MESSAGE(report.str());

    for (const FlightResult& r : results)
    {
        if (r.notYet)
        {
            MESSAGE(r.name, ": no frame before step ", r.agreedSteps, ", where its simulation stops agreeing");
            continue;
        }

        CHECK_MESSAGE(r.error.empty(), r.name, ": ", r.error);
        CHECK_MESSAGE(r.frames > 0, r.name, ": no frame compared");
        CHECK_MESSAGE(r.itemsDiffer == 0, r.name, ": ", r.first);
        CHECK_MESSAGE(r.countDiffer == 0, r.name, ": ", r.first);
        CHECK_MESSAGE(r.pixelsDiffer == 0, r.name, ": ", r.first);
    }
}
