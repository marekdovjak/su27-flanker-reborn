// render/classic's scene under the smooth driver against the original's own scene routines, run from the player's
// FSIM.LBB (Windows x86, with the game folder given to CMake as REBORN_GAME_DIR; without it the cases say so and pass):
// the sky's bands (Sky_draw), the terrain's meshes (TerrainMesh_draw), the models with their parts and shadows
// (DrawModel as ModelItem_draw calls it) and the smoke's puffs (SmokeItem_draw), with the driver's mode the OpenGL
// driver's (8) and the software one's (1). The draw items the routines make are sorted (DrawList_sort) and drawn by
// their own routines; the driver's table is caught: every call, its arguments and the drawing state, compared one by
// one with the painter's primitives under PaintDriver::Smooth and ::Software (.claude/docs/render-classic.md "Tests").
#include "core/Pose.h"
#include "data/FsimTables.h"
#include "data/Map.h"
#include "data/PictureTables.h"
#include "render/classic/Primitives.h"
#include "render/classic/WorldDraw.h"
#include "scene/ObjectModels.h"
#include "scene/TerrainBlocks.h"
#include "sim/GameData.h"
#include "sim/Ground.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <array>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace reborn;
using namespace reborn::render::classic;
using reborn::core::fixed::Axes;
using reborn::core::fixed::Pose;
using reborn::core::fixed::Vector3i;
using reborn::core::fixed::Vector3s;
using reborn::test::OriginalImage;
using reborn::test::OriginalResult;

namespace reborn::render::classic
{
// The world's drawing reached routine by routine (WorldDraw's friend): its camera placed as draw() places it and its
// scene begun, a mesh, a model's item or a puff drawn, the list sorted and drawn.
class WorldDrawProbe
{
public:
    static void begin(WorldDraw& d, const WorldView& view, Painter& painter)
    {
        d.view_ = &view;
        d.glare_ = 0;

        Camera& c = d.camera_;

        c.flags = static_cast<int16_t>(view.cameraFlags);
        c.sunDir = view.sunDirection;
        c.sunLight = view.sunLight;
        c.ambient = view.ambient;
        (void)c.setViewRect(view.left, view.top, view.width, view.height);
        (void)c.setCorners(view.cornerLeft, view.cornerTop, view.cornerRight, view.cornerBottom, view.cornerDistance);
        c.view.right = view.right;
        c.view.bottom = view.bottom;
        c.setPose(view.pose.position, view.pose.axes.axis[2], view.pose.axes.axis[1], view.pose.axes.axis[0]);

        Rasteriser& raster = painter.rasteriser();

        raster.setViewCentre(c.view.originX, c.view.originY);
        raster.setClipRect({static_cast<int16_t>(c.view.left - c.view.originX),
                            static_cast<int16_t>(c.view.top - c.view.originY),
                            static_cast<int16_t>(c.view.right - c.view.originX),
                            static_cast<int16_t>(c.view.bottom - c.view.originY)});
        d.list_.begin();
        d.arenaUsed_ = 0;
        d.modelItemCount_ = 0;
        d.painter_ = &painter;
        d.smooth_ = painter.smooth();
        d.slots_.set(d.tables_, view.cameraFlags, view.clock);
        c.beginScene(d.root_);
    }

    static void sky(WorldDraw& d)
    {
        d.drawSky();
    }

    static Camera& camera(WorldDraw& d)
    {
        return d.camera_;
    }

    static Transform& terrain(WorldDraw& d)
    {
        return d.terrain_;
    }

    static const std::array<int16_t, data::kSceneSlots>& slots(const WorldDraw& d)
    {
        return d.slots_.slots();
    }

    static uint32_t& seed(WorldDraw& d)
    {
        return d.drawSeed_;
    }

    static bool mesh(WorldDraw& d, const data::TerrainMesh& mesh)
    {
        return d.drawMesh(mesh);
    }

    static void model(WorldDraw& d, uint32_t kind, int16_t clip, int16_t lodDistance, const Pose& pose,
                      int16_t stateCount, const std::array<uint8_t, 256>& states, Painter& painter)
    {
        auto item = std::make_unique<WorldDraw::ModelItem>();

        item->kind = kind;
        item->clip = clip;
        item->lodDistance = lodDistance;
        item->pose = pose;
        item->stateCount = stateCount;
        item->states = states;
        d.drawModelItem(*item, painter);
    }

    static void puff(WorldDraw& d, int16_t x, int16_t y, int16_t size, int16_t pattern, uint8_t colour, uint8_t colour2,
                     Painter& painter)
    {
        WorldDraw::Item item;

        item.kind = DrawItemKind::Smoke;
        item.x = x;
        item.y = y;
        item.size = size;
        item.pattern = pattern;
        item.colour = colour;
        item.colour2 = colour2;
        d.drawPuff(item, painter);
    }

    static void finish(WorldDraw& d, Painter& painter)
    {
        (void)d.list_.sort();

        for (const DrawEntry& entry : d.list_.entries())
        {
            painter.setDepth(entry.depth);
            d.drawItem(d.items_[entry.item], painter);
        }

        d.list_.end();
        d.painter_ = nullptr;
        d.camera_.endScene(d.root_);
        d.view_ = nullptr;
    }

    static uint32_t anomalies(const WorldDraw& d)
    {
        uint32_t n = 0;

        for (const uint32_t count : d.anomalyCounts_)
        {
            n += count;
        }

        return n;
    }
};
} // namespace reborn::render::classic

namespace
{
// The routines and globals of SCE 1.5's FSIM.LBB. "this": the object in ecx, the arguments on the stack.
constexpr uint32_t kSkyDraw = 0x42D9A0;          // this (the sky's object: not read)
constexpr uint32_t kTerrainMeshDraw = 0x424C50;  // this (the mesh)
constexpr uint32_t kDrawModel = 0x44E65C;        // this (the model; colours*, lod)
constexpr uint32_t kSmokeItemDraw = 0x454830;    // this (the item)
constexpr uint32_t kPrepareTransform = 0x427220; // this (transform; shift)
constexpr uint32_t kSortDrawList = 0x450335;     // cdecl (list*, first, last)
constexpr uint32_t kPoolBegin = 0x458ED0;        // cdecl (pool*, bytes)
constexpr uint32_t kPoolEnd = 0x458EF0;          // cdecl ()
constexpr uint32_t kTransformVertices2 = 0x44ADD1;
constexpr uint32_t kTransformVertices3 = 0x44B000;
constexpr uint32_t kTransformPoints2 = 0x44AEEB;
constexpr uint32_t kTransformPoints3 = 0x44B137;

constexpr uint32_t kCurrentCamera = 0x462414;
constexpr uint32_t kSceneSlots = 0x462C88; // 62 slots, then the drawing's seed
constexpr uint32_t kDrawSeed = 0x462D04;
constexpr uint32_t kDriverMode = 0x465654;
constexpr uint32_t kModelDistance = 0x465E10;
constexpr uint32_t kModelDrawFlags = 0x465E14;
constexpr uint32_t kModelBase = 0x465EA0;
constexpr uint32_t kDrawPool = 0x468FC8;
constexpr uint32_t kColourTables = 0x47BAC8; // the view camera's tables (data::kColourTablesAddress)
constexpr uint32_t kCentre = 0x47E2A2;
constexpr uint32_t kColour = 0x47E2AE;
constexpr uint32_t kColour2 = 0x47E2AF;
constexpr uint32_t kFillMode = 0x47E2B2;
constexpr uint32_t kPattern = 0x47E2B4;
constexpr uint32_t kDriverFlags = 0x47E2DC;
constexpr uint32_t kSwPolygon = 0x47E318;
constexpr uint32_t kColourBaseAddress = 0x47E35C;
constexpr uint32_t kObjectKinds = 0x47E9A8; // 363 kinds of 0x12 bytes, the model's handle first
constexpr uint32_t kObjectKindSize = 0x12;
constexpr uint32_t kDriver = 0x482D68;
constexpr uint32_t kFtolImport = 0x51C488;

constexpr uint16_t kModeSmooth = 8;
constexpr uint16_t kModeSoftware = 1;
constexpr uint16_t kSmokeFlag = 0x10;
constexpr int16_t kOne = 0x4000;

class Random
{
public:
    explicit Random(uint32_t seed) : state_(seed) {}
    uint32_t next()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;

        return state_;
    }

    int32_t range(int32_t low, int32_t high) // low..high
    {
        return low + static_cast<int32_t>(next() % static_cast<uint32_t>(high - low + 1));
    }

    bool chance(uint32_t percent)
    {
        return next() % 100 < percent;
    }

private:
    uint32_t state_;
};

std::string text(const char* format, ...)
{
    char buffer[1024];
    va_list arguments;

    va_start(arguments, format);
    std::vsnprintf(buffer, sizeof buffer, format, arguments);
    va_end(arguments);

    return buffer;
}

uint32_t address(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

template <typename T>
void put(uint8_t* bytes, size_t at, const T& value)
{
    std::memcpy(bytes + at, &value, sizeof(T));
}

template <typename T>
T get(const uint8_t* bytes, size_t at)
{
    T value{};

    std::memcpy(&value, bytes + at, sizeof(T));

    return value;
}

void putPose(uint8_t* bytes, size_t at, const Pose& p)
{
    std::memcpy(bytes + at, &p.axes, sizeof(Axes));
    std::memcpy(bytes + at + 0x12, &p.position, sizeof(Vector3i));
}

// ---- a call as both sides make it ----

struct Call
{
    PrimitiveKind kind = PrimitiveKind::Polygon;
    uint8_t colour = 0;
    uint8_t colour2 = 0;
    uint8_t fill = 0;
    uint64_t pattern = 0;
    std::vector<Corner> points;
    std::vector<uint8_t> colours;
    size_t known = 0; // the colours the scene wrote
    int32_t closed = 0;
    int32_t x = 0;
    int32_t y = 0;
    int32_t x2 = 0;
    int32_t y2 = 0;
    int16_t width = 0;
    int16_t height = 0;
    int16_t rowBytes = 0;
    uint32_t hash = 0;
};

const char* kindName(PrimitiveKind kind)
{
    const std::span<const data::FrameKindSpec> kinds = framePrimitiveKinds(true);

    return static_cast<size_t>(kind) < kinds.size() ? kinds[static_cast<size_t>(kind)].name.data() : "?";
}

std::string describe(const Call& c)
{
    std::string s = text("%s colour %u", kindName(c.kind), c.colour);

    switch (c.kind)
    {
    case PrimitiveKind::Polygon:
    case PrimitiveKind::SmoothPolygon:
    case PrimitiveKind::SmokePolygon:
        s += text(" colour2 %u fill %u pattern %016llx", c.colour2, c.fill, static_cast<unsigned long long>(c.pattern));
        [[fallthrough]];

    case PrimitiveKind::Polyline:
        s += text(" closed %d, %zu points:", c.closed, c.points.size());

        for (size_t i = 0; i < c.points.size() && i < 12; ++i)
        {
            s += text(" (%d %d", c.points[i].x, c.points[i].y);
            s += i < c.colours.size() ? text(" c%u)", c.colours[i]) : std::string(")");
        }

        break;

    case PrimitiveKind::Line:
        s += text(" (%d %d) (%d %d)", c.x, c.y, c.x2, c.y2);
        break;

    default:
        s += text(" (%d %d) symbol %d x %d / %d %08x", c.x, c.y, c.width, c.height, c.rowBytes, c.hash);
        break;
    }

    return s;
}

// The symbol's head and rows as the painter hashes them (reversed when not prepared).
void symbolOf(Call& c, const uint8_t* bytes)
{
    c.width = get<int16_t>(bytes, 0);

    const uint16_t height = get<uint16_t>(bytes, 2);

    c.height = static_cast<int16_t>(height & 0x7FFF);
    c.rowBytes = get<int16_t>(bytes, 8);

    const size_t rows = c.height > 0 && c.rowBytes > 0 ? static_cast<size_t>(c.height) * c.rowBytes : 0;

    c.hash = primitiveHash(std::span<const uint8_t>(bytes + 10, rows), (height & 0x8000) == 0);
}

// Our primitives, kept as calls.
class Kept final : public PrimitiveSink
{
public:
    void add(const Primitive& p) override
    {
        Call c;

        c.kind = p.kind;
        c.colour = p.colour;
        c.colour2 = p.colour2;
        c.fill = p.fill;
        c.pattern = p.pattern;
        c.points.assign(p.points.begin(), p.points.end());
        c.colours.assign(p.colours.begin(), p.colours.end());
        c.known = p.knownColours;
        c.closed = p.closed;
        c.x = p.x;
        c.y = p.y;
        c.x2 = p.x2;
        c.y2 = p.y2;
        c.width = p.width;
        c.height = p.height;
        c.rowBytes = p.rowBytes;
        c.hash = p.hash;
        calls.push_back(std::move(c));
    }

    std::vector<Call> calls;
};

// The comparison of many scenes: counts them, the calls and the differences, keeps the first difference's description.
class Comparison
{
public:
    explicit Comparison(const char* name) : name_(name) {}

    void scene(const std::vector<Call>& ours, const std::vector<Call>& theirs, const std::string& what)
    {
        ++scenes_;
        calls_ += theirs.size();

        for (const Call& c : theirs)
        {
            ++kinds_[static_cast<size_t>(c.kind)];
        }

        std::string why;
        const size_t n = ours.size() < theirs.size() ? ours.size() : theirs.size();

        for (size_t i = 0; i < n && why.empty(); ++i)
        {
            why = differs(ours[i], theirs[i]);

            if (!why.empty())
            {
                why = text("call %zu of %zu: %s\n  ours:  %s\n  their: %s", i, theirs.size(), why.c_str(),
                           describe(ours[i]).c_str(), describe(theirs[i]).c_str());
            }
        }

        if (why.empty() && ours.size() != theirs.size())
        {
            why = text("%zu calls, the original's %zu", ours.size(), theirs.size());

            if (n < ours.size())
            {
                why += "\n  ours next:  " + describe(ours[n]);
            }

            if (n < theirs.size())
            {
                why += "\n  their next: " + describe(theirs[n]);
            }
        }

        if (!why.empty() && differences_++ == 0)
        {
            first_ = what + ": " + why;
        }
    }

    // A scene where this program's drawing met a division fault or read past what it holds: the original is not run
    // there (a fault inside the original's own frame of exceptions ends the process: the system does not unwind a
    // handler in a mapped image, SafeSEH), and its reading past is not followed.
    void skip()
    {
        ++skipped_;
    }

    // A case compared elsewhere: its difference's description, "" when none.
    void sceneOf(const std::string& why, const std::string& what)
    {
        ++scenes_;
        ++calls_;

        if (!why.empty() && differences_++ == 0)
        {
            first_ = what + ": " + why;
        }
    }

    void check() const
    {
        std::string kinds;

        for (size_t k = 0; k < kinds_.size(); ++k)
        {
            if (kinds_[k] != 0)
            {
                kinds += text(" %s %llu", kindName(static_cast<PrimitiveKind>(k)), kinds_[k]);
            }
        }

        MESSAGE(std::string(name_) << ": " << scenes_ << " scenes (" << skipped_ << " more left out: a fault or a read "
                                   << "past), " << calls_ << " calls:" << kinds
                                   << (past_ != 0 ? text("; %llu smooth faces' colours read past theirs", past_)
                                                  : std::string()));

        if (differences_ != 0)
        {
            MESSAGE(std::string(name_) << ": " << differences_ << " differ, the first: " << first_);
        }

        CHECK(scenes_ > 0);
        CHECK(differences_ == 0);
    }

private:
    std::string differs(const Call& a, const Call& b)
    {
        if (a.kind != b.kind)
        {
            return "the kind";
        }

        if (a.colour != b.colour)
        {
            return "the colour";
        }

        switch (a.kind)
        {
        case PrimitiveKind::Polygon:
        case PrimitiveKind::SmoothPolygon:
        case PrimitiveKind::SmokePolygon:
        case PrimitiveKind::Polyline:
            if (a.kind != PrimitiveKind::Polyline &&
                (a.colour2 != b.colour2 || a.fill != b.fill || a.pattern != b.pattern))
            {
                return "the second colour, the fill or the pattern";
            }

            if (a.closed != b.closed)
            {
                return "the closing argument";
            }

            if (a.points.size() != b.points.size())
            {
                return "the count";
            }

            for (size_t i = 0; i < a.points.size(); ++i)
            {
                if (a.points[i].x != b.points[i].x || a.points[i].y != b.points[i].y)
                {
                    return text("corner %zu", i);
                }
            }

            if (a.kind == PrimitiveKind::SmoothPolygon)
            {
                for (size_t i = 0; i < a.known && i < b.colours.size(); ++i)
                {
                    if (i >= a.colours.size() || a.colours[i] != b.colours[i])
                    {
                        return text("corner %zu's colour", i);
                    }
                }

                if (a.known < b.colours.size())
                {
                    ++past_;
                }
            }

            return {};

        case PrimitiveKind::Line:
            return a.x != b.x || a.y != b.y || a.x2 != b.x2 || a.y2 != b.y2 ? "the line's ends" : "";

        case PrimitiveKind::Pixel:
        case PrimitiveKind::Marker:
            return a.x != b.x || a.y != b.y ? "the place" : "";

        case PrimitiveKind::Symbol:
        case PrimitiveKind::Point:
            return a.x != b.x || a.y != b.y || a.width != b.width || a.height != b.height || a.rowBytes != b.rowBytes ||
                           a.hash != b.hash
                       ? "the place or the symbol"
                       : "";

        default:
            return "a kind not compared";
        }
    }

    const char* name_;
    uint64_t scenes_ = 0;
    uint64_t calls_ = 0;
    uint64_t differences_ = 0;
    uint64_t past_ = 0;
    uint64_t skipped_ = 0;
    std::array<uint64_t, static_cast<size_t>(PrimitiveKind::Count)> kinds_{};
    std::string first_;
};

// ---- the game's files ----

std::optional<std::vector<uint8_t>> readWhole(const std::string& path)
{
    std::FILE* file = nullptr;

    if (fopen_s(&file, path.c_str(), "rb") != 0 || file == nullptr)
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
            std::optional<std::vector<uint8_t>> bytes = readWhole(reborn::test::gameFolder() + "/" + std::string(name));

            found = files_.emplace(std::string(name), bytes ? std::move(*bytes) : std::vector<uint8_t>()).first;
        }

        return found->second;
    }

private:
    std::map<std::string, std::vector<uint8_t>> files_;
};

class NoMap final : public sim::MapFiles
{
public:
    std::span<const uint8_t> mapFile(std::string_view) override
    {
        return {};
    }
};

// ---- the original's side ----

struct Original
{
    OriginalImage image;
    std::string error;
    data::PictureTables tables;
    data::TrigTableData trig{};
    Folder folder;
    NoMap noMap;
    sim::GameData game;
    std::vector<uint8_t> arena;
    scene::ObjectModels models;
    std::vector<uint32_t> modelKinds;         // the kinds with a model
    std::vector<std::vector<uint8_t>> copies; // each kind's model file, as the original's start keeps them
    std::vector<uint8_t> pool;
    std::vector<DrawEntry> list;
    std::vector<Call> calls;
    bool smooth = true; // the driver's mode the hooks follow
    std::unique_ptr<scene::TerrainBlocks> blocks;
    std::unique_ptr<WorldDraw> draw;

    template <typename T>
    void set(uint32_t place, T value)
    {
        std::memcpy(image.bytesAt(place), &value, sizeof value);
    }

    template <typename T>
    T read(uint32_t place)
    {
        T value{};

        std::memcpy(&value, image.bytesAt(place), sizeof value);

        return value;
    }

    // A runtime address of the image as the file names it.
    uint32_t fileAddress(uint32_t runtime) const
    {
        return runtime - address(image.at(0x400000)) + 0x400000;
    }
};

Original& original();

// The drawing state as a call of the polygon's kinds reads it.
Call& record(PrimitiveKind kind)
{
    Original& o = original();
    Call c;

    c.kind = kind;
    c.colour = o.read<uint8_t>(kColour);
    c.colour2 = o.read<uint8_t>(kColour2);
    c.fill = o.read<uint8_t>(kFillMode);

    const uint32_t pattern = o.read<uint32_t>(kPattern);

    if (pattern != 0)
    {
        std::memcpy(&c.pattern, reinterpret_cast<const void*>(static_cast<uintptr_t>(pattern)), 8);
    }

    o.calls.push_back(std::move(c));

    return o.calls.back();
}

void corners(Call& c, int32_t count, const int16_t* xy)
{
    for (int32_t i = 0; i < count; ++i)
    {
        c.points.push_back(Corner{xy[2 * i], xy[2 * i + 1]});
    }
}

void __cdecl hookPolygon(int32_t count, const int16_t* xy)
{
    Original& o = original();

    // The smooth driver draws a polygon after the smoke's flag as its fan and clears the flag.
    const uint16_t flags = o.read<uint16_t>(kDriverFlags);
    const bool smoke = o.smooth && (flags & kSmokeFlag) != 0;

    if (smoke)
    {
        o.set<uint16_t>(kDriverFlags, static_cast<uint16_t>(flags & ~kSmokeFlag));
    }

    corners(record(smoke ? PrimitiveKind::SmokePolygon : PrimitiveKind::Polygon), count, xy);
}

void __cdecl hookSoftwarePolygon(int32_t count, const int16_t* xy)
{
    corners(record(PrimitiveKind::Polygon), count, xy);
}

void __cdecl hookSmoothPolygon(int32_t count, const int16_t* xy, const uint8_t* colours)
{
    Call& c = record(PrimitiveKind::SmoothPolygon);

    corners(c, count, xy);
    c.colours.assign(colours, colours + (count > 0 ? count : 0));
}

void __cdecl hookLine(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    Call& c = record(PrimitiveKind::Line);

    c.x = x1;
    c.y = y1;
    c.x2 = x2;
    c.y2 = y2;
}

void __cdecl hookPolyline(int32_t count, const int16_t* xy, int32_t closed)
{
    Original& o = original();

    if (o.smooth)
    {
        Call& c = record(PrimitiveKind::Polyline);

        corners(c, count, xy);
        c.closed = closed;

        return;
    }

    // The software's: count - 1 lines, and the last point back to the first when closed.
    int32_t i = 0;

    for (; i + 1 < count; ++i)
    {
        hookLine(xy[2 * i], xy[2 * i + 1], xy[2 * i + 2], xy[2 * i + 3]);
    }

    if (closed != 0 && count > 0)
    {
        hookLine(xy[2 * i], xy[2 * i + 1], xy[0], xy[1]);
    }
}

void __cdecl hookPoints(int32_t count, const int16_t* xy, const uint8_t* symbol)
{
    for (int32_t i = 0; i < count; ++i)
    {
        Call& c = record(original().smooth ? PrimitiveKind::Point : PrimitiveKind::Symbol);

        c.x = xy[2 * i];
        c.y = xy[2 * i + 1];
        symbolOf(c, symbol);
    }
}

void __cdecl hookMarkers(int32_t count, const int16_t* xy, uint32_t colour)
{
    for (int32_t i = 0; i < count; ++i)
    {
        Call& c = record(original().smooth ? PrimitiveKind::Marker : PrimitiveKind::Pixel);

        c.colour = static_cast<uint8_t>(colour);
        c.x = xy[2 * i];
        c.y = xy[2 * i + 1];
    }
}

void __cdecl hookSpan(int32_t x, int32_t y, uint32_t colour)
{
    Call& c = record(PrimitiveKind::Pixel);

    c.colour = static_cast<uint8_t>(colour);
    c.x = x;
    c.y = y;
}

void __cdecl hookGlyph(const uint8_t* symbol, int32_t x, int32_t y)
{
    Call& c = record(PrimitiveKind::Symbol);

    c.x = x;
    c.y = y;
    symbolOf(c, symbol);
}

void __cdecl hookNothing() {}

Original& original()
{
    static Original* loaded = nullptr;

    if (loaded != nullptr)
    {
        return *loaded;
    }

    Original* o = loaded = new Original;
    const std::string folder = reborn::test::gameFolder();

    if (folder.empty())
    {
        o->error = "no game folder (REBORN_GAME_DIR)";
        return *o;
    }

    const std::string path = folder + "/FSIM.LBB";

    if (!o->image.load(path))
    {
        o->error = o->image.error();
        return *o;
    }

    const std::optional<std::vector<uint8_t>> fsim = readWhole(path);
    const std::optional<data::PictureTables> tables = fsim ? data::readPictureTables(*fsim) : std::nullopt;
    const std::optional<data::TrigTableData> trig = fsim ? data::readTrigTables(*fsim) : std::nullopt;

    if (!tables || !trig)
    {
        o->error = path + ": the tables cannot be read";
        return *o;
    }

    o->tables = *tables;
    o->trig = *trig;

    std::vector<uint8_t> scratch(2 * 0x10000);

    if (sim::loadGameData(o->folder, o->game, scratch).error != sim::GameDataError::None)
    {
        o->error = "the game's data cannot be read";
        return *o;
    }

    o->arena.resize(4 * 1024 * 1024);

    if (scene::loadObjectModels(o->folder, o->game, o->arena, o->models).error != scene::ObjectModelsError::None)
    {
        o->error = "the objects' models cannot be read";
        return *o;
    }

    // MSVCRT's own _ftol (the meshes' colours).
    const HMODULE msvcrt = LoadLibraryA("msvcrt.dll");
    void* ftol = msvcrt != nullptr ? reinterpret_cast<void*>(GetProcAddress(msvcrt, "_ftol")) : nullptr;

    if (ftol == nullptr)
    {
        o->error = "msvcrt.dll's _ftol not found";
        return *o;
    }

    o->set<uint32_t>(kFtolImport, address(ftol));
    o->set<uint8_t>(kColourBaseAddress, render::classic::kColourBase);

    // Every kind's model where the original's start puts its handle (MapBlock_data gives the handle back).
    for (uint32_t kind = 0; kind < data::kObjectKinds; ++kind)
    {
        uint8_t* record = o->image.bytesAt(kObjectKinds + kind * kObjectKindSize);

        put<uint32_t>(record, 0, 0);
    }

    o->copies.resize(data::kObjectKinds);

    for (uint32_t kind = 0; kind < data::kObjectKinds; ++kind)
    {
        const data::ModelShape* shape = o->models.shape(kind);

        if (shape == nullptr)
        {
            continue;
        }

        const std::span<const uint8_t> file = shape->bytesFrom(static_cast<uint16_t>(data::kModelOffsetBase));

        o->copies[kind].assign(file.begin(), file.end());
        o->copies[kind].resize(file.size() + 256, 0);
        put<uint32_t>(o->image.bytesAt(kObjectKinds + kind * kObjectKindSize), 0, address(o->copies[kind].data()));

        if (kind != 0)
        {
            o->modelKinds.push_back(kind);
        }
    }

    // The driver's table caught.
    for (uint32_t slot = 0; slot < 24; ++slot)
    {
        o->set<uint32_t>(kDriver + 4 * slot, address(reinterpret_cast<const void*>(&hookNothing)));
    }

    o->set<uint32_t>(kDriver + 4 * 1, address(reinterpret_cast<const void*>(&hookLine)));
    o->set<uint32_t>(kDriver + 4 * 2, address(reinterpret_cast<const void*>(&hookPolyline)));
    o->set<uint32_t>(kDriver + 4 * 3, address(reinterpret_cast<const void*>(&hookPoints)));
    o->set<uint32_t>(kDriver + 4 * 8, address(reinterpret_cast<const void*>(&hookMarkers)));
    o->set<uint32_t>(kDriver + 4 * 11, address(reinterpret_cast<const void*>(&hookSmoothPolygon)));
    o->set<uint32_t>(kDriver + 4 * 12, address(reinterpret_cast<const void*>(&hookGlyph)));
    o->set<uint32_t>(kDriver + 4 * 15, address(reinterpret_cast<const void*>(&hookPolygon)));
    o->set<uint32_t>(kDriver + 4 * 16, address(reinterpret_cast<const void*>(&hookSpan)));
    o->set<uint32_t>(kSwPolygon, address(reinterpret_cast<const void*>(&hookSoftwarePolygon)));

    o->pool.resize(kDrawPoolBytes + 0x2000);
    o->list.resize(kDrawListLength + 1);
    o->blocks = std::make_unique<scene::TerrainBlocks>(o->noMap);
    o->draw = std::make_unique<WorldDraw>(o->tables, *o->blocks, std::span<const uint8_t>(), &o->models);

    return *o;
}

bool available()
{
    if (!original().error.empty())
    {
        MESSAGE("skipped: " << original().error);
        return false;
    }

    return true;
}

// A camera in the original's layout (0x105 bytes), written from this program's whole; its current transform given.
struct RawCamera
{
    alignas(4) uint8_t bytes[0x110] = {};

    uint32_t self() const
    {
        return address(bytes);
    }
};

// A transform in the original's layout (0x79 bytes).
struct RawTransform
{
    alignas(4) uint8_t bytes[0x80] = {};

    uint32_t self() const
    {
        return address(bytes);
    }
};

void writeTransform(RawTransform& raw, const Transform& t, uint32_t camera, uint32_t saved)
{
    Original& o = original();

    putPose(raw.bytes, 0x00, t.pose);
    put(raw.bytes, 0x1E, uint32_t{t.projected ? 1u : 0u});
    put(raw.bytes, 0x22, t.clip);
    put(raw.bytes, 0x24, camera);
    put(raw.bytes, 0x28, saved);
    putPose(raw.bytes, 0x2C, t.scaled);
    putPose(raw.bytes, 0x4A, t.applied);
    raw.bytes[0x68] = t.shift;
    raw.bytes[0x69] = t.unit;
    raw.bytes[0x6A] = t.extraShift;
    put(raw.bytes, 0x6B, t.eye);
    put(raw.bytes, 0x71, address(o.image.at(t.projected ? kTransformPoints2 : kTransformVertices2)));
    put(raw.bytes, 0x75, address(o.image.at(t.projected ? kTransformPoints3 : kTransformVertices3)));
}

// The camera, its own transform inside it, its tables (the image's own), its draw list (empty).
void writeCamera(RawCamera& raw, const Camera& c)
{
    Original& o = original();

    std::memset(raw.bytes, 0, sizeof raw.bytes);
    put(raw.bytes, 0x04, c.view);
    put(raw.bytes, 0x14, c.flags);
    put(raw.bytes, 0x16, c.unknown16);
    put(raw.bytes, 0x18, c.distanceShift);
    put(raw.bytes, 0x1A, c.scale);
    put(raw.bytes, 0x20, c.halfWidth);
    put(raw.bytes, 0x22, c.halfHeight);
    put(raw.bytes, 0x24, raw.self() + 0x28);

    RawTransform own;

    writeTransform(own, c.own, 0, 0);
    std::memcpy(raw.bytes + 0x28, own.bytes, 0x79);
    putPose(raw.bytes, 0xA1, c.pose);
    putPose(raw.bytes, 0xBF, c.flattened);
    put(raw.bytes, 0xDD, address(o.image.bytesAt(kColourTables)));
    put(raw.bytes, 0xE1, c.corners);
    put(raw.bytes, 0xEB, c.sunLight);
    put(raw.bytes, 0xED, c.ambient);
    put(raw.bytes, 0xEF, c.sunDirCamera);
    put(raw.bytes, 0xF5, c.sunDir);
    put(raw.bytes, 0xFF, address(o.list.data()));
    put(raw.bytes, 0x103, int16_t{0});
}

// The original's scene begun: the pool, the camera current, the driver's mode.
void beginTheirs(RawCamera& camera, bool smooth)
{
    Original& o = original();

    o.calls.clear();
    o.smooth = smooth;
    o.set<uint16_t>(kDriverMode, smooth ? kModeSmooth : kModeSoftware);
    o.set<uint16_t>(kDriverFlags, 0);
    o.set<uint8_t>(kColour, 0);
    o.set<uint8_t>(kColour2, 0);
    o.set<uint8_t>(kFillMode, 0);
    o.set<uint32_t>(kPattern, 0);
    o.set<uint32_t>(kDrawPool, address(o.pool.data()));

    const uint32_t args[] = {address(o.pool.data()), uint32_t{kDrawPoolBytes}};

    o.image.callStack(kPoolBegin, args, 2);
    o.set<uint32_t>(kCurrentCamera, camera.self());
}

// Its list sorted and every item drawn by its own routine, the pool ended.
void finishTheirs(RawCamera& camera)
{
    Original& o = original();
    const int16_t count = get<int16_t>(camera.bytes, 0x103);

    if (count > 1)
    {
        const uint32_t args[] = {address(o.list.data()), 0, static_cast<uint32_t>(count - 1)};

        o.image.callStack(kSortDrawList, args, 3);
    }

    for (int16_t i = 0; i < count; ++i)
    {
        // The entry's item: its offset in the pool.
        const uint32_t item = address(o.pool.data()) + static_cast<uint32_t>(o.list[static_cast<size_t>(i)].item);
        const uint32_t table = get<uint32_t>(reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(item)), 0);
        const uint32_t routine = get<uint32_t>(reinterpret_cast<const uint8_t*>(static_cast<uintptr_t>(table)), 4);

        o.image.callThis(o.fileAddress(routine), item);
    }

    o.image.callStack(kPoolEnd, nullptr, 0);
}

Axes randomAxes(Random& random)
{
    return core::fixed::axesFromAngles(original().trig.tables(), random.range(0, 0xFFFF), random.range(0, 0xFFFF),
                                       random.range(0, 0xFFFF));
}

// A view of the outside views' kinds: the whole frame, above the status line, above the cockpit's panel.
WorldView randomView(Random& random)
{
    WorldView v;
    static const int16_t heights[] = {480, 462, 368};

    v.left = 0;
    v.top = 0;
    v.width = 640;
    v.height = heights[random.next() % 3];
    v.right = 639;
    v.bottom = static_cast<int16_t>(v.height - 1);

    const int16_t aspect = static_cast<int16_t>(random.chance(80) ? 7500 : random.range(3000, 9000));

    v.cornerLeft = -10000;
    v.cornerTop = static_cast<int16_t>(-aspect);
    v.cornerRight = 10000;
    v.cornerBottom = aspect;
    v.cornerDistance = static_cast<int16_t>(random.chance(70) ? 10000 : random.range(4000, 30000));

    const int32_t altitudes[] = {random.range(0, 3000), random.range(0, 100000), random.range(0, 0x400000)};

    v.pose.position = {random.range(0, 0x7FFFFF), altitudes[random.next() % 3], random.range(0, 0x7FFFFF)};
    v.pose.axes = randomAxes(random);

    Vector3s sun = {static_cast<int16_t>(random.range(-0x4000, 0x4000)),
                    static_cast<int16_t>(random.range(-0x4000, 0x4000)),
                    static_cast<int16_t>(random.range(-0x4000, 0x4000))};

    core::fixed::normalize(sun);
    v.sunDirection = sun;
    v.sunLight = static_cast<int16_t>(random.range(0, 0x4000));
    v.ambient = static_cast<int16_t>(random.range(0, 0x4000));
    v.clock = random.next();

    return v;
}

struct Painting
{
    std::array<uint8_t, 640 * 480> target{};
    Rasteriser raster;
    Kept kept;

    std::unique_ptr<Painter> painter(bool smooth)
    {
        raster.setTarget({target.data(), static_cast<uint32_t>(target.size()), 640});
        raster.setColour(0);
        raster.setColour2(0);
        raster.setFillMode(0);
        raster.setPattern(nullptr);
        kept.calls.clear();

        return std::make_unique<Painter>(raster, &kept, smooth ? PaintDriver::Smooth : PaintDriver::Software);
    }
};

std::string viewText(const WorldView& v, bool smooth)
{
    return text("%s view %dx%d corners %d %d @%d, at (%d %d %d) axes (%d %d %d)(%d %d %d)(%d %d %d)",
                smooth ? "smooth" : "software", v.width, v.height, v.cornerRight, v.cornerBottom, v.cornerDistance,
                v.pose.position.x, v.pose.position.y, v.pose.position.z, v.pose.axes.axis[0].x, v.pose.axes.axis[0].y,
                v.pose.axes.axis[0].z, v.pose.axes.axis[1].x, v.pose.axes.axis[1].y, v.pose.axes.axis[1].z,
                v.pose.axes.axis[2].x, v.pose.axes.axis[2].y, v.pose.axes.axis[2].z);
}

} // namespace

TEST_CASE("original: the sky's bands under the smooth and the software driver (Sky_draw, PolygonItem_draw)")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Comparison sky("Sky_draw");
    Random random(0x5C1E5u);
    auto painting = std::make_unique<Painting>();

    for (int i = 0; i < 100000; ++i)
    {
        const bool smooth = random.chance(80);
        WorldView view = randomView(random);

        view.cameraFlags = static_cast<uint16_t>(random.next() & ~uint32_t{0x4002}); // no sun, no radar's map

        // Ours: drawSky between the scene's start and its list drawn.
        const std::unique_ptr<Painter> painter = painting->painter(smooth);
        WorldDraw& d = *o.draw;

        WorldDrawProbe::begin(d, view, *painter);

        RawCamera camera;

        writeCamera(camera, WorldDrawProbe::camera(d));

        const uint32_t anomalies = WorldDrawProbe::anomalies(d);

        WorldDrawProbe::sky(d);
        WorldDrawProbe::finish(d, *painter);

        if (WorldDrawProbe::anomalies(d) != anomalies)
        {
            sky.skip(); // a fault or a read past a table: the original's not run (see kinds of skips above)
            continue;
        }

        // Theirs: the same camera, Sky_draw, the list sorted and drawn.
        beginTheirs(camera, smooth);

        uint8_t skyObject[0x40] = {};
        const OriginalResult r = o.image.callThis(kSkyDraw, address(skyObject));

        finishTheirs(camera);
        CHECK(r.exception == 0);
        sky.scene(painting->kept.calls, o.calls, viewText(view, smooth));
    }

    sky.check();
}

namespace
{
// A mesh's bytes as the map holds it: its head, the faces' offsets, the vertices, the faces; the low faces name the
// low vertices, the far faces the far ones, the near faces any.
std::vector<uint8_t> randomMesh(Random& random)
{
    const int16_t vertices = static_cast<int16_t>(random.range(3, 160));
    const int16_t farVertices = static_cast<int16_t>(random.range(3, vertices));
    const int16_t lowVertices = static_cast<int16_t>(random.range(3, farVertices));
    const int16_t faceEnd = static_cast<int16_t>(random.range(1, 60));
    const int16_t faceEndFar = static_cast<int16_t>(random.range(0, faceEnd));
    const int16_t faceEndLow = static_cast<int16_t>(random.range(0, faceEndFar));
    const int32_t reach = random.chance(30) ? 3000 : random.range(50, 1500);
    const bool flat = random.chance(10);
    const bool level = random.chance(15);

    std::vector<uint8_t> b(sizeof(data::TerrainMeshRecord) + 2 * static_cast<size_t>(faceEnd));

    const auto u16 = [&b](int32_t v)
    {
        b.push_back(static_cast<uint8_t>(v));
        b.push_back(static_cast<uint8_t>(v >> 8));
    };

    const uint16_t verticesOffset = static_cast<uint16_t>(b.size());

    for (int16_t i = 0; i < vertices; ++i)
    {
        u16(random.range(-reach, reach)); // z
        u16(random.range(-reach, reach)); // x

        int32_t height = flat ? 0 : random.range(level ? 0 : -reach / 8, reach / 3);

        if (random.chance(10))
        {
            height = 0;
        }

        if (level)
        {
            height = 40;
        }

        u16(height);
    }

    std::vector<uint16_t> offsets;

    for (int16_t f = 0; f < faceEnd; ++f)
    {
        offsets.push_back(static_cast<uint16_t>(b.size()));

        const int16_t most = f < faceEndLow ? lowVertices : f < faceEndFar ? farVertices : vertices;
        Vector3s normal = {static_cast<int16_t>(random.range(-0x4000, 0x4000)),
                           static_cast<int16_t>(random.range(-0x4000, 0x4000)),
                           static_cast<int16_t>(random.range(-0x4000, 0x4000))};

        core::fixed::normalize(normal);
        u16(normal.x);
        u16(normal.y);
        u16(normal.z);

        const int16_t count = static_cast<int16_t>(random.range(3, 7));

        u16(count);

        for (int16_t k = 0; k < count; ++k)
        {
            u16(random.range(0, most - 1));
        }
    }

    data::TerrainMeshRecord head{};

    head.classId = 0x2006;
    head.bytes = static_cast<uint16_t>(b.size() - 2);
    head.radius = static_cast<int16_t>(reach * 3 / 2);
    head.boxMin = {static_cast<int16_t>(-reach), static_cast<int16_t>(-reach), 0};
    head.boxMax = {static_cast<int16_t>(reach), static_cast<int16_t>(reach), static_cast<int16_t>(reach / 3)};
    head.centre = {static_cast<int16_t>(random.range(-reach / 4, reach / 4)),
                   static_cast<int16_t>(random.range(-reach / 4, reach / 4)), static_cast<int16_t>(reach / 8)};
    head.faceRadius = static_cast<int16_t>(reach);
    head.vertexCountLow = lowVertices;
    head.vertexCountFar = farVertices;
    head.vertexCount = vertices;
    head.faceEndLow = faceEndLow;
    head.faceEndFar = faceEndFar;
    head.faceEnd = faceEnd;
    head.verticesOffset = verticesOffset;
    std::memcpy(b.data(), &head, sizeof head);

    for (size_t f = 0; f < offsets.size(); ++f)
    {
        std::memcpy(b.data() + sizeof head + 2 * f, &offsets[f], 2);
    }

    return b;
}
} // namespace

TEST_CASE("original: the terrain's meshes under the smooth and the software driver (TerrainMesh_draw)")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Comparison meshes("TerrainMesh_draw");
    Random random(0x3E5Au);
    auto painting = std::make_unique<Painting>();
    uint64_t refused = 0;

    for (int i = 0; i < 60000; ++i)
    {
        const bool smooth = random.chance(80);
        const std::vector<uint8_t> bytes = randomMesh(random);
        data::TerrainMesh mesh;

        if (mesh.open(bytes) != data::MapError::None)
        {
            ++refused;
            continue;
        }

        WorldView view = randomView(random);

        view.cameraFlags = static_cast<uint16_t>(0x1000 | (random.chance(50) ? 0x2000 : 0));

        // The tile's frame in camera space: turned any way, ahead of the camera, its vertices in 2^shift units.
        static const uint8_t shifts[] = {1, 3, 5, 7};
        const uint8_t shift = shifts[random.next() % 4];
        Pose tile{};

        tile.axes = randomAxes(random);

        const int32_t ahead = random.chance(60) ? random.range(1000, 60000) : random.range(-20000, 400000);

        tile.position = {random.range(-ahead, ahead), random.range(-ahead, ahead), ahead};

        const std::unique_ptr<Painter> painter = painting->painter(smooth);
        WorldDraw& d = *o.draw;

        WorldDrawProbe::begin(d, view, *painter);

        Camera& c = WorldDrawProbe::camera(d);
        Transform& t = WorldDrawProbe::terrain(d);

        t.begin(c, tile, shift);

        if (random.chance(25))
        {
            t.projectToPixels();
        }

        RawCamera camera;

        writeCamera(camera, c);

        RawTransform transform;

        writeTransform(transform, t, camera.self(), camera.self() + 0x28);
        put(camera.bytes, 0x24, transform.self());

        const uint32_t anomalies = WorldDrawProbe::anomalies(d);
        const bool whole = WorldDrawProbe::mesh(d, mesh); // false: a division fault (the tile's anomaly)

        t.unlink();
        WorldDrawProbe::finish(d, *painter);

        if (!whole || WorldDrawProbe::anomalies(d) != anomalies)
        {
            meshes.skip();
            continue;
        }

        std::vector<uint8_t> theirMesh(bytes.size() + 2 + 64, 0);

        std::memcpy(theirMesh.data() + 2, bytes.data(), bytes.size()); // its vtable before it, unread
        beginTheirs(camera, smooth);

        const OriginalResult r = o.image.callThis(kTerrainMeshDraw, address(theirMesh.data()));

        finishTheirs(camera);
        CHECK(r.exception == 0);
        meshes.scene(painting->kept.calls, o.calls,
                     text("%s shift %u ahead %d projected %d faces %d/%d/%d", smooth ? "smooth" : "software", shift,
                          ahead, t.projected ? 1 : 0, mesh.head().faceEndLow, mesh.head().faceEndFar,
                          mesh.head().faceEnd));
    }

    MESSAGE("meshes refused by the map's checks: " << refused);
    meshes.check();
}

TEST_CASE("original: the models under the smooth and the software driver (DrawModel, DrawModelParts)")
{
    if (!available())
    {
        return;
    }

    Original& o = original();

    REQUIRE(!o.modelKinds.empty());

    Comparison models("DrawModel");
    Random random(0x30DE15u);
    auto painting = std::make_unique<Painting>();
    uint64_t seeds = 0;

    for (int i = 0; i < 60000; ++i)
    {
        const bool smooth = random.chance(80);
        const uint32_t kind = o.modelKinds[random.next() % o.modelKinds.size()];
        WorldView view = randomView(random);

        view.cameraFlags = static_cast<uint16_t>(random.next() & ~uint32_t{0x4002}) | (random.chance(60) ? 1 : 0);

        // The object in camera space, turned any way, ahead within its kind's sizes.
        const int32_t size = o.models.shape(kind)->head().size;
        const int32_t ahead = random.range(size / 2 + 50, 40 * size + 4000);
        Pose pose{};

        pose.axes = randomAxes(random);
        pose.position = {random.range(-ahead, ahead), random.range(-ahead, ahead), ahead};

        const int16_t clip = random.chance(50) ? int16_t{0} : int16_t{0x1F};
        const int16_t lod =
            static_cast<int16_t>(random.chance(70) ? random.range(0, ahead >> 5) : random.range(0, 0x7FFF));
        std::array<uint8_t, 256> states{};
        int16_t stateCount = 0;

        if (random.chance(20))
        {
            stateCount = static_cast<int16_t>(random.range(1, 40));

            for (int16_t s = 0; s < stateCount; ++s)
            {
                const uint16_t word =
                    static_cast<uint16_t>(random.chance(50) ? random.range(0, 0x7FFF) : random.next());

                std::memcpy(states.data() + 2 * s, &word, 2);
            }
        }

        const uint32_t seed = random.next();

        const std::unique_ptr<Painter> painter = painting->painter(smooth);
        WorldDraw& d = *o.draw;

        WorldDrawProbe::begin(d, view, *painter);

        Camera& c = WorldDrawProbe::camera(d);
        RawCamera camera;

        writeCamera(camera, c);

        RawTransform root;

        writeTransform(root, *c.current, camera.self(), camera.self() + 0x28);
        put(camera.bytes, 0x24, root.self());
        WorldDrawProbe::seed(d) = seed;

        const uint32_t anomalies = WorldDrawProbe::anomalies(d);

        WorldDrawProbe::model(d, kind, clip, lod, pose, stateCount, states, *painter);

        const uint32_t ourSeed = WorldDrawProbe::seed(d);
        const std::array<int16_t, data::kSceneSlots> slots = WorldDrawProbe::slots(d);

        WorldDrawProbe::finish(d, *painter);

        if (WorldDrawProbe::anomalies(d) != anomalies)
        {
            models.skip();
            continue;
        }

        // Theirs as ModelItem_draw calls DrawModel: a transform of the item's pose linked and prepared at shift 0.
        beginTheirs(camera, smooth);

        for (size_t s = 0; s < 62; ++s)
        {
            o.set<int16_t>(kSceneSlots + static_cast<uint32_t>(2 * s), slots[s]);
        }

        o.set<uint32_t>(kDrawSeed, seed);

        RawTransform item;
        Transform plain;

        plain.pose = pose;
        writeTransform(item, plain, camera.self(), root.self());
        put(camera.bytes, 0x24, item.self());

        const uint32_t shiftArgs[] = {0};

        o.image.callThis(kPrepareTransform, item.self(), shiftArgs, 1);
        put(item.bytes, 0x22, clip);
        o.set<uint32_t>(kModelDrawFlags, 1);
        o.set<uint32_t>(kModelDistance, static_cast<uint16_t>(lod));

        uint8_t* model = o.copies[kind].data();

        o.set<uint32_t>(kModelBase, address(model) - 4);

        std::array<uint8_t, 256> theirStates = states;
        const uint32_t args[] = {stateCount == 0 ? 0u : address(theirStates.data()), 1};
        const OriginalResult r = o.image.callThis(kDrawModel, address(model), args, 2);

        put(camera.bytes, 0x24, root.self());
        o.image.callStack(kPoolEnd, nullptr, 0);
        CHECK(r.exception == 0);

        if (o.read<uint32_t>(kDrawSeed) != ourSeed)
        {
            ++seeds;
        }

        models.scene(painting->kept.calls, o.calls,
                     text("kind %u, %s, ahead %d, clip %d, lod %d, states %d, flags %04x, fault %08x", kind,
                          smooth ? "smooth" : "software", ahead, clip, lod, stateCount, view.cameraFlags, r.exception));
    }

    CHECK(seeds == 0);
    models.check();
}

TEST_CASE("original: the smoke's puffs under the smooth and the software driver (SmokeItem_draw)")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    Comparison puffs("SmokeItem_draw");
    Random random(0x5340CEu);
    auto painting = std::make_unique<Painting>();

    for (int i = 0; i < 200000; ++i)
    {
        const bool smooth = random.chance(70);
        const int16_t x = static_cast<int16_t>(random.range(-400, 400));
        const int16_t y = static_cast<int16_t>(random.range(-300, 300));
        const int16_t size = static_cast<int16_t>(random.chance(90) ? random.range(0, 700) : random.next());
        const int16_t pattern = static_cast<int16_t>(random.range(0, 16));
        const uint8_t colour = static_cast<uint8_t>(random.range(0, 15));
        const uint8_t colour2 = static_cast<uint8_t>(random.chance(50) ? 0 : random.range(1, 15));
        const std::unique_ptr<Painter> painter = painting->painter(smooth);

        painter->rasteriser().setViewCentre(320, 240);
        painter->rasteriser().setClipRect({-320, -240, 319, 239});
        WorldDrawProbe::puff(*o.draw, x, y, size, pattern, colour, colour2, *painter);

        const bool markLeft = painter->smokeMarked() && smooth;

        CHECK_FALSE(markLeft);

        o.calls.clear();
        o.smooth = smooth;
        o.set<uint16_t>(kDriverMode, smooth ? kModeSmooth : kModeSoftware);
        o.set<uint16_t>(kDriverFlags, 0);
        o.set<uint8_t>(kColour, 0);
        o.set<uint8_t>(kColour2, 0);
        o.set<uint8_t>(kFillMode, 0);
        o.set<uint32_t>(kPattern, 0);
        o.set<int16_t>(kCentre, 320);
        o.set<int16_t>(kCentre + 2, 240);
        alignas(4) uint8_t item[0x10] = {};
        put(item, 4, x);
        put(item, 6, y);
        put(item, 8, size);
        put(item, 0xA, pattern);
        put(item, 0xC, static_cast<int16_t>(colour | (colour2 << 4)));
        o.image.callThis(kSmokeItemDraw, address(item));
        puffs.scene(painting->kept.calls, o.calls,
                    text("%s (%d %d) size %d pattern %d colours %u %u", smooth ? "smooth" : "software", x, y, size,
                         pattern, colour, colour2));

        const bool flagLeft = (o.read<uint16_t>(kDriverFlags) & kSmokeFlag) != 0;

        CHECK(flagLeft == !smooth);
    }

    puffs.check();
}

// ---- the driver's own routines: what each call hands to GL ----

namespace
{
// The OpenGL driver's routines (cdecl) and the globals they read.
constexpr uint32_t kGlPolygon = 0x43DF07;    // (count, points*)
constexpr uint32_t kGlSmoothPoly = 0x43E63B; // (count, points*, colours*)
constexpr uint32_t kGlLine = 0x43E91B;       // (x1, y1, x2, y2)
constexpr uint32_t kGlPolyline = 0x43EC1D;   // (count, points*, closed)
constexpr uint32_t kGlPoint = 0x43EEA3;      // (count, points*, symbol*)
constexpr uint32_t kGlMarker = 0x43F421;     // (count, points*, colour)
constexpr uint32_t kGlSpan = 0x43F5B7;       // (x, y, colour)
constexpr uint32_t kRgbTable = 0x46489C;     // 4 bytes an entry: the palette's from entry 10 (r, g, b, unused)
constexpr uint32_t kScreenWidth = 0x46507C;
constexpr uint32_t kScreenHeight = 0x465080;
constexpr uint32_t kGlSmoothShading = 0x4656B0; // the driver's own records of GL's state
constexpr uint32_t kGlStippleEnabled = 0x4656B4;
constexpr uint32_t kGlBlendEnabled = 0x4656B8;
constexpr uint32_t kGlStippleCount = 0x465710;
constexpr uint32_t kGlStippleCurrent = 0x465714;

constexpr uint32_t kGlBlend = 0xBE2;
constexpr uint32_t kGlStipple = 0xB42;
constexpr uint32_t kGlSmooth = 0x1D01;

// The GL calls of one glBegin .. glEnd, with GL's state then.
struct GlVertex
{
    float x;
    float y;
    std::array<uint8_t, 4> rgba;
};

struct GlBatch
{
    uint32_t mode = 0;
    bool blend = false;
    bool stipple = false;
    bool smooth = false;
    float pointSize = 1.0f;
    std::array<uint8_t, 128> mask{};
    std::vector<GlVertex> vertices;
};

struct GlState
{
    bool blend = false;
    bool stipple = false;
    bool smooth = false;
    float pointSize = 1.0f;
    std::array<uint8_t, 128> mask{};
    std::vector<std::array<float, 2>> stack{{0.0f, 0.0f}};
    std::array<uint8_t, 4> rgba{};
    bool inside = false;
    uint32_t unknown = 0; // calls this test does not follow (none expected)
    std::vector<GlBatch> batches;
};

GlState g_gl;

void glVertex(float x, float y)
{
    if (g_gl.inside && !g_gl.batches.empty())
    {
        g_gl.batches.back().vertices.push_back({x + g_gl.stack.back()[0], y + g_gl.stack.back()[1], g_gl.rgba});
    }
}

void __stdcall hookBegin(uint32_t mode)
{
    GlBatch b;

    b.mode = mode;
    b.blend = g_gl.blend;
    b.stipple = g_gl.stipple;
    b.smooth = g_gl.smooth;
    b.pointSize = g_gl.pointSize;
    b.mask = g_gl.mask;
    g_gl.batches.push_back(std::move(b));
    g_gl.inside = true;
}

void __stdcall hookEnd()
{
    g_gl.inside = false;
}

void __stdcall hookVertex2s(int16_t x, int16_t y)
{
    glVertex(x, y);
}

void __stdcall hookVertex2sv(const int16_t* v)
{
    glVertex(v[0], v[1]);
}

void __stdcall hookColor3ubv(const uint8_t* c)
{
    g_gl.rgba = {c[0], c[1], c[2], 0xFF};
}

void __stdcall hookColor4ub(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    g_gl.rgba = {r, g, b, a};
}

void __stdcall hookEnable(uint32_t cap)
{
    g_gl.blend = cap == kGlBlend ? true : g_gl.blend;
    g_gl.stipple = cap == kGlStipple ? true : g_gl.stipple;
}

void __stdcall hookDisable(uint32_t cap)
{
    g_gl.blend = cap == kGlBlend ? false : g_gl.blend;
    g_gl.stipple = cap == kGlStipple ? false : g_gl.stipple;
}

void __stdcall hookShadeModel(uint32_t mode)
{
    g_gl.smooth = mode == kGlSmooth;
}

void __stdcall hookPushMatrix()
{
    g_gl.stack.push_back(g_gl.stack.back());
}

void __stdcall hookPopMatrix()
{
    if (g_gl.stack.size() > 1)
    {
        g_gl.stack.pop_back();
    }
}

void __stdcall hookTranslatef(float x, float y, float)
{
    g_gl.stack.back()[0] += x;
    g_gl.stack.back()[1] += y;
}

void __stdcall hookPointSize(float size)
{
    g_gl.pointSize = size;
}

void __stdcall hookPolygonStipple(const uint8_t* mask)
{
    std::memcpy(g_gl.mask.data(), mask, g_gl.mask.size());
}

void __stdcall hookPixelStorei(uint32_t, int32_t) {}
void __stdcall hookUnknown()
{
    ++g_gl.unknown;
}

// The GL imports the routines above call, pointed at the hooks.
void hookGl(Original& o)
{
    const auto at = [&o](uint32_t place, auto* hook)
    { o.set<uint32_t>(place, address(reinterpret_cast<const void*>(hook))); };

    at(0x51C544, &hookBegin);
    at(0x51C554, &hookEnd);
    at(0x51C550, &hookVertex2s);
    at(0x51C54C, &hookVertex2sv);
    at(0x51C530, &hookColor3ubv);
    at(0x51C548, &hookColor4ub);
    at(0x51C538, &hookEnable);
    at(0x51C4D0, &hookDisable);
    at(0x51C534, &hookShadeModel);
    at(0x51C53C, &hookPushMatrix);
    at(0x51C558, &hookPopMatrix);
    at(0x51C540, &hookTranslatef);
    at(0x51C51C, &hookPointSize);
    at(0x51C52C, &hookPolygonStipple);
    at(0x51C4FC, &hookPixelStorei);
    o.set<int32_t>(kScreenWidth, 640);
    o.set<int32_t>(kScreenHeight, 480);
    o.set<int32_t>(kGlSmoothShading, 0);
    o.set<int32_t>(kGlStippleEnabled, 0);
    o.set<int32_t>(kGlBlendEnabled, 0);
    o.set<int32_t>(kGlStippleCount, 0);
    o.set<int32_t>(kGlStippleCurrent, 0);
    o.set<uint16_t>(kDriverFlags, 0);
    o.set<uint8_t>(kColourBaseAddress, render::classic::kColourBase);
    g_gl = GlState{};
}

// The RGB table's entries made to name themselves: entry i's red i, green and blue from it.
std::array<uint8_t, 4> rgbOf(uint32_t index)
{
    return {static_cast<uint8_t>(index), static_cast<uint8_t>(index * 7 + 3), static_cast<uint8_t>(index * 13 + 5), 0};
}

// The table's place a look's palette entry reads (entry 10 is the table's first).
std::array<uint8_t, 4> rgbOfEntry(uint16_t entry)
{
    return rgbOf(static_cast<uint32_t>(entry - render::classic::kColourBase));
}

std::string batchText(const GlBatch& b)
{
    std::string s = text("mode %u blend %d stipple %d smooth %d point %.0f:", b.mode, b.blend, b.stipple, b.smooth,
                         static_cast<double>(b.pointSize));

    for (size_t i = 0; i < b.vertices.size() && i < 14; ++i)
    {
        const GlVertex& v = b.vertices[i];

        s += text(" (%.0f %.0f #%u a%u)", static_cast<double>(v.x), static_cast<double>(v.y), v.rgba[0], v.rgba[3]);
    }

    return s;
}

// The batches a look gives: none, or one of its shape's mode with its vertices and colours.
std::vector<GlBatch> expected(const Primitive& p, const SmoothLook& look, const std::array<uint8_t, 128>& mask)
{
    std::vector<GlBatch> out;

    if (look.shape == SmoothShape::None)
    {
        return out;
    }

    GlBatch b;
    const auto vertex = [&](int32_t x, int32_t y, std::array<uint8_t, 4> rgba)
    { b.vertices.push_back({static_cast<float>(x + look.offsetX), static_cast<float>(y + look.offsetY), rgba}); };
    std::array<uint8_t, 4> rgba = rgbOfEntry(look.entry);

    rgba[3] = look.alpha;

    const std::span<const Corner> drawn =
        look.shape == SmoothShape::Lines ? std::span<const Corner>() : p.points.subspan(look.first, look.count);

    b.blend = look.blend;
    b.stipple = look.stipple;
    b.pointSize = look.pointSize == 0 ? 1.0f : static_cast<float>(look.pointSize);

    switch (look.shape)
    {
    case SmoothShape::Polygon:
        b.mode = 9;

        for (const Corner& c : drawn)
        {
            vertex(c.x, c.y, rgba);
        }

        if (look.stipple)
        {
            b.mask = mask;
        }

        break;

    case SmoothShape::Shaded:
        b.mode = 9;
        b.smooth = true;

        for (size_t i = 0; i < drawn.size(); ++i)
        {
            std::array<uint8_t, 4> corner = rgbOf(p.colours[i]);

            corner[3] = 0xFF;
            vertex(drawn[i].x, drawn[i].y, corner);
        }

        break;

    case SmoothShape::Fan:
    {
        b.mode = 6;
        b.smooth = true;
        rgba[3] = 0xFF;
        vertex(look.centre.x, look.centre.y, rgba);
        rgba[3] = 0;

        for (const Corner& c : drawn)
        {
            vertex(c.x, c.y, rgba);
        }

        vertex(drawn[0].x, drawn[0].y, rgba);

        break;
    }

    case SmoothShape::Lines:
        b.mode = 1;
        vertex(p.x, p.y, rgba);
        vertex(p.x2, p.y2, rgba);
        break;

    case SmoothShape::LineStrip:
        b.mode = 3;

        for (const Corner& c : drawn)
        {
            vertex(c.x, c.y, rgba);
        }

        break;

    case SmoothShape::Points:
        b.mode = 0;
        vertex(p.x, p.y, rgba);
        break;

    default:
        break;
    }

    out.push_back(std::move(b));

    return out;
}

// The two lists of batches the same, the state that matters to each shape compared ("" when they are).
std::string batchesDiffer(const std::vector<GlBatch>& ours, const std::vector<GlBatch>& theirs)
{
    if (ours.size() != theirs.size())
    {
        return text("%zu batches, the original's %zu", ours.size(), theirs.size()) +
               (theirs.empty() ? std::string() : "\n  their: " + batchText(theirs[0])) +
               (ours.empty() ? std::string() : "\n  ours:  " + batchText(ours[0]));
    }

    for (size_t i = 0; i < ours.size(); ++i)
    {
        const GlBatch& a = ours[i];
        const GlBatch& b = theirs[i];
        bool same = a.mode == b.mode && a.vertices.size() == b.vertices.size();

        // The state each mode's look depends on: polygons their blending, stipple and shading; points their size.
        if (a.mode == 9 || a.mode == 6)
        {
            same = same && a.blend == b.blend && a.stipple == b.stipple && a.smooth == b.smooth;
            same = same && (!a.stipple || a.mask == b.mask);
        }
        else
        {
            same = same && !b.blend && (a.mode != 0 || a.pointSize == b.pointSize);
        }

        for (size_t k = 0; same && k < a.vertices.size(); ++k)
        {
            const GlVertex& u = a.vertices[k];
            const GlVertex& v = b.vertices[k];

            // A polygon's alpha only when blended (opaque ones set no alpha).
            const bool alpha = a.blend || a.mode == 6;

            same = u.x == v.x && u.y == v.y && u.rgba[0] == v.rgba[0] && u.rgba[1] == v.rgba[1] &&
                   u.rgba[2] == v.rgba[2] && (!alpha || u.rgba[3] == v.rgba[3]);
        }

        if (!same)
        {
            return "\n  ours:  " + batchText(a) + (a.stipple && a.mask != b.mask ? " (another stipple)" : "") +
                   "\n  their: " + batchText(b);
        }
    }

    return {};
}

uint64_t randomPattern(Random& random, const std::array<uint64_t, 24>& pool)
{
    if (random.chance(80))
    {
        return pool[random.next() % pool.size()];
    }

    return (static_cast<uint64_t>(random.next()) << 32) | random.next();
}

// Corners on the screen and off it, a first corner on its neighbours' column or row now and then, wholly beyond one
// side now and then.
std::vector<Corner> randomCorners(Random& random, int32_t count)
{
    std::vector<Corner> c(static_cast<size_t>(count));
    const int32_t spread = random.chance(70) ? 330 : 900;

    for (Corner& k : c)
    {
        k = {static_cast<int16_t>(random.range(-spread, spread)), static_cast<int16_t>(random.range(-spread, spread))};
    }

    if (count >= 3 && random.chance(30))
    {
        c[1].x = c[0].x;
        c[c.size() - 1].x = random.chance(80) ? c[1].x : c[0].x + 1;
    }
    else if (count >= 3 && random.chance(30))
    {
        c[1].y = c[0].y;
        c[c.size() - 1].y = random.chance(80) ? c[1].y : c[0].y - 1;
    }

    if (random.chance(10))
    {
        const int16_t side = static_cast<int16_t>(random.chance(50) ? 321 : -321);

        for (Corner& k : c)
        {
            if (random.chance(50))
            {
                k.x = static_cast<int16_t>(side + (side > 0 ? 1 : -1) * random.range(0, 50));
            }
            else
            {
                k.y = static_cast<int16_t>((side > 0 ? 241 : -241) + (side > 0 ? 1 : -1) * random.range(0, 50));
            }
        }
    }

    return c;
}
} // namespace

TEST_CASE("original: how the OpenGL driver draws each call against smoothLook (Gl_polygon, Gl_smoothPoly, Gl_line, "
          "Gl_polyline, Gl_point, Gl_marker, Gl_span)")
{
    if (!available())
    {
        return;
    }

    Original& o = original();

    // The RGB table as it names itself (the image's own bytes put back after).
    std::array<uint8_t, 1024> savedTable{};

    std::memcpy(savedTable.data(), o.image.bytesAt(kRgbTable), savedTable.size());

    for (uint32_t i = 0; i < 256; ++i)
    {
        const std::array<uint8_t, 4> rgb = rgbOf(i);

        std::memcpy(o.image.bytesAt(kRgbTable + 4 * i), rgb.data(), 4);
    }

    hookGl(o);

    Random random(0x6C5Du);
    std::array<uint64_t, 24> pool{};

    for (uint64_t& p : pool)
    {
        p = (static_cast<uint64_t>(random.next()) << 32) | random.next();
    }

    SmoothStipples stipples;
    Comparison looks("the OpenGL driver");
    std::array<uint64_t, 8> shapes{};
    uint64_t staleStipples = 0;

    alignas(8) std::array<uint8_t, 8> pattern{};

    static uint8_t symbol[16] = {2, 0, 2, 0, 0, 0, 0, 0, 1, 0, 0xC0, 0xC0};

    for (int i = 0; i < 400000; ++i)
    {
        Primitive p;
        const uint32_t which = random.next() % 100;

        p.colour = static_cast<uint8_t>(random.next());

        const bool centred = random.chance(50);

        p.centreX = static_cast<int16_t>(centred ? 320 : random.range(0, 639));
        p.centreY = static_cast<int16_t>(centred ? 240 : random.range(0, 479));

        // The scene's polygons have 3 corners or more (the driver reads the second and the last corner of any).
        const int32_t count = random.range(which < 60 ? 3 : 1, 12);
        std::vector<Corner> corners = randomCorners(random, count);
        std::vector<uint8_t> colours(corners.size());

        for (uint8_t& c : colours)
        {
            c = static_cast<uint8_t>(random.next());
        }

        p.points = corners;
        o.set<uint8_t>(kColour, p.colour);
        o.set<int16_t>(kCentre, p.centreX);
        o.set<int16_t>(kCentre + 2, p.centreY);
        g_gl.batches.clear();

        uint64_t inEffect = 0;
        std::vector<uint32_t> args;
        uint32_t routine = 0;

        if (which < 45)
        {
            const bool smoke = which < 10;

            p.kind = smoke ? PrimitiveKind::SmokePolygon : PrimitiveKind::Polygon;

            static const uint8_t fills[] = {0, 0, 6, 6, 6, 1, 2, 3, 4, 5, 7};

            p.fill = fills[random.next() % std::size(fills)];
            p.pattern = randomPattern(random, pool);
            std::memcpy(pattern.data(), &p.pattern, 8);
            o.set<uint8_t>(kFillMode, p.fill);
            o.set<uint32_t>(kPattern, address(pattern.data()));
            o.set<uint16_t>(kDriverFlags, smoke ? kSmokeFlag : 0);
            routine = kGlPolygon;
            args = {static_cast<uint32_t>(count), address(corners.data())};
        }
        else if (which < 60)
        {
            p.kind = PrimitiveKind::SmoothPolygon;
            p.colours = colours;
            routine = kGlSmoothPoly;
            args = {static_cast<uint32_t>(count), address(corners.data()), address(colours.data())};
        }
        else if (which < 70)
        {
            p.kind = PrimitiveKind::Line;
            p.points = {};
            p.x = corners[0].x;
            p.y = corners[0].y;
            p.x2 = random.range(-700, 700);
            p.y2 = random.range(-500, 500);
            routine = kGlLine;
            args = {static_cast<uint32_t>(p.x), static_cast<uint32_t>(p.y), static_cast<uint32_t>(p.x2),
                    static_cast<uint32_t>(p.y2)};
        }
        else if (which < 80)
        {
            p.kind = PrimitiveKind::Polyline;
            p.closed = random.chance(50) ? 1 : 0;
            routine = kGlPolyline;
            args = {static_cast<uint32_t>(count), address(corners.data()), static_cast<uint32_t>(p.closed)};
        }
        else
        {
            static const PrimitiveKind kinds[] = {PrimitiveKind::Point, PrimitiveKind::Marker, PrimitiveKind::Pixel};

            p.kind = kinds[(which - 80) % 3];
            p.points = {};
            p.x = corners[0].x;
            p.y = corners[0].y;

            const uint32_t argument = random.next() & 0xFF;

            if (p.kind != PrimitiveKind::Point)
            {
                p.colour = static_cast<uint8_t>(argument);
            }

            routine = p.kind == PrimitiveKind::Point ? kGlPoint : p.kind == PrimitiveKind::Marker ? kGlMarker : kGlSpan;
            args = p.kind == PrimitiveKind::Pixel
                       ? std::vector<uint32_t>{static_cast<uint32_t>(p.x), static_cast<uint32_t>(p.y), argument}
                       : std::vector<uint32_t>{1, address(corners.data()),
                                               p.kind == PrimitiveKind::Point ? address(symbol) : argument};
        }

        const SmoothLook look = smoothLook(p);

        ++shapes[static_cast<size_t>(look.shape)];

        if (look.shape == SmoothShape::Polygon && look.stipple)
        {
            inEffect = stipples.use(p.pattern);
            staleStipples += inEffect != p.pattern ? 1 : 0;
        }

        const OriginalResult r = o.image.callStack(routine, args.data(), static_cast<uint32_t>(args.size()));

        CHECK(r.exception == 0);

        const std::string why = batchesDiffer(expected(p, look, SmoothStipples::mask(inEffect)), g_gl.batches);

        looks.sceneOf(why, text("call %d (%s colour %u fill %u centre %d %d, %d corners)", i, kindName(p.kind),
                                p.colour, p.fill, p.centreX, p.centreY, count));

        if (p.kind == PrimitiveKind::SmokePolygon)
        {
            const bool flagLeft = (o.read<uint16_t>(kDriverFlags) & kSmokeFlag) != 0;

            CHECK(flagLeft == (look.shape == SmoothShape::None));
        }
    }

    std::memcpy(o.image.bytesAt(kRgbTable), savedTable.data(), savedTable.size());
    MESSAGE("the OpenGL driver's shapes: none " << shapes[0] << ", polygon " << shapes[1] << ", shaded " << shapes[2]
                                                << ", fan " << shapes[3] << ", lines " << shapes[4] << ", line strip "
                                                << shapes[5] << ", points " << shapes[6] << "; " << staleStipples
                                                << " stippled with another pattern's stipple (the cache's slip)");
    CHECK(g_gl.unknown == 0);
    looks.check();
}
