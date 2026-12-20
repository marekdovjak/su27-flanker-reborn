#include "render/classic/WorldDraw.h"

#include "core/FixedMath.h"
#include "core/X86.h"

namespace reborn::render::classic
{

namespace x86 = core::x86;
namespace fixed = core::fixed;
using core::fixed::Vector3i;
using x86::DivisionFault;

namespace
{
// The camera's flags the world's drawing reads (the time of day's windows set them, .claude/docs/models.md).
constexpr uint16_t kFlagSun = 0x2;
constexpr uint16_t kFlagGroundUnfilled = 0x4;
constexpr uint16_t kFlagGroundPoints = 0x8;
constexpr uint16_t kFlagStyleOneDots = 0x10;
constexpr uint16_t kFlagGroundDots = 0x200;
constexpr uint16_t kFlagMeshes = 0x1000;
constexpr uint16_t kFlagMeshesFar = 0x2000;
constexpr uint16_t kFlagRadarMap = 0x4000;
constexpr uint16_t kFlagMapView = 0x8000;

// The draw list's depths of the world's fixed items.
constexpr int32_t kDepthGroundBand = 0x7FFE;
constexpr int16_t kDepthSkyBands = 0x7FE1; // the sky's bands one nearer each from 0x7FE0
constexpr int32_t kDepthSun = 0x7F9B;
constexpr int32_t kDepthGroundPoints = 0x7F9B;
constexpr int32_t kDepthGroundDots = 0x7E0B;

// What the makers ask of the pool (the room an item is made with).
constexpr uint32_t kAskPolygon = 0x100D;
constexpr uint32_t kAskPoints = 0x100B;
constexpr uint32_t kAskImage = 0xC;
constexpr uint32_t kAskDots = 0x96;

constexpr uint8_t kOutlineColour = 14; // every outline: the original sets the item's colour, then 14
constexpr uint8_t kNoColour = 0xFF;
constexpr int16_t kTerrainDetail = 0; // the ground's detail: nothing in the original writes it
constexpr int16_t kStyleNeverDrawn = 5;
constexpr int16_t kStyleWithDots = 1;
constexpr int16_t kStyleAlwaysFilled = 8;
constexpr size_t kStyleOneDotSymbol = 3;
constexpr uint8_t kStyleOneDotColour = 0xE;

int16_t low16(int32_t value)
{
    return static_cast<int16_t>(value);
}

// a * b / c as the original's MulDivInt: a 32-bit product, a 32-bit quotient.
int32_t mulDivInt(int32_t a, int32_t b, int32_t c, DivisionFault& fault)
{
    const auto q = x86::idiv(int64_t{x86::mul(b, a)}, c);
    if (q.faulted())
    {
        fault = q.fault;
        return 0;
    }
    return q.quotient;
}

Vector3i add3(const Vector3i& a, const Vector3i& b)
{
    return {x86::add(a.x, b.x), x86::add(a.y, b.y), x86::add(a.z, b.z)};
}

Vector3i sub3(const Vector3i& a, const Vector3i& b)
{
    return {x86::sub(a.x, b.x), x86::sub(a.y, b.y), x86::sub(a.z, b.z)};
}

Vector3i sar3(const Vector3i& v, int32_t count)
{
    return {x86::sar(v.x, count), x86::sar(v.y, count), x86::sar(v.z, count)};
}

// A vector of 1.14 shorts times a 32-bit scale >> 14 (the whole products).
Vector3i scaled(const Vector3s& v, int32_t scale)
{
    return {fixed::mulShift14Wide(scale, v.x), fixed::mulShift14Wide(scale, v.y), fixed::mulShift14Wide(scale, v.z)};
}

} // namespace

uint32_t terrainOutcode(const Vector3s& scale, const Vector3s& v)
{
    uint32_t code = 0;
    const int32_t z = x86::sar(x86::mul(int32_t{v.z}, int32_t{scale.z}), 14);
    if (z < 1)
    {
        code = 0x10;
    }
    const int32_t x = x86::sar(x86::mul(int32_t{scale.x}, int32_t{v.x}), 14);
    if (x86::add(x, z) < 0)
    {
        code |= 1;
    }
    if (x86::sub(z, x) < 0)
    {
        code |= 2;
    }
    const int32_t y = x86::sar(x86::mul(int32_t{v.y}, int32_t{scale.y}), 14);
    if (x86::add(y, z) < 0)
    {
        code |= 4;
    }
    if (x86::sub(z, y) < 0)
    {
        code |= 8;
    }
    return code;
}

// ---- the map's blocks ----

const data::MapRegion* TerrainBlocks::region(uint16_t z, uint16_t x)
{
    return find(regions_, z, x, data::MapLevel::Region);
}

const data::MapSubBlock* TerrainBlocks::subBlock(uint16_t z, uint16_t x)
{
    return find(subBlocks_, z, x, data::MapLevel::SubBlock);
}

template <typename Block, size_t N>
const Block* TerrainBlocks::find(std::array<Kept<Block>, N>& kept, uint16_t z, uint16_t x, data::MapLevel level)
{
    const uint16_t cornerZ = data::mapBlockCorner(z, level);
    const uint16_t cornerX = data::mapBlockCorner(x, level);
    ++clock_;
    Kept<Block>* oldest = &kept[0];
    for (Kept<Block>& entry : kept)
    {
        if (entry.used && entry.z == cornerZ && entry.x == cornerX)
        {
            entry.lastUse = clock_;
            return entry.present ? &entry.block : nullptr;
        }
        if (!entry.used || (oldest->used && entry.lastUse < oldest->lastUse))
        {
            oldest = &entry;
        }
    }
    Kept<Block>& entry = *oldest;
    entry.used = true;
    entry.z = cornerZ;
    entry.x = cornerX;
    entry.lastUse = clock_;
    entry.present = false;
    const data::MapFileName name = data::mapFileName(cornerZ, cornerX, level);
    const std::span<const uint8_t> bytes = files_.mapFile(name.view());
    if (!bytes.empty())
    {
        const data::MapError error = entry.block.open(bytes);
        if (error == data::MapError::None)
        {
            entry.present = true;
        }
        else if (error_ == data::MapError::None)
        {
            error_ = error;
        }
    }
    return entry.present ? &entry.block : nullptr;
}

// ---- the world's drawing ----

WorldDraw::WorldDraw(const data::PictureTables& tables, TerrainBlocks& blocks, std::span<const uint8_t> sunPicture,
                     const ObjectModels* models)
    : tables_(tables), blocks_(blocks), sun_(sunPicture),
      camera_(static_cast<int16_t>(kFrameWidth), static_cast<int16_t>(kFrameHeight), 4, 3), models_(models)
{
    drawSeed_ = tables_.drawSeed;
    for (size_t i = 0; i < tables_.defaultModelColours.size(); ++i)
    {
        defaultColours_[2 * i] = static_cast<uint8_t>(tables_.defaultModelColours[i]);
        defaultColours_[2 * i + 1] = static_cast<uint8_t>(tables_.defaultModelColours[i] >> 8);
    }
    bands_ = tables_.skyBands;
    for (size_t i = 0; i < symbols_.size(); ++i)
    {
        symbols_[i] = tables_.dotSymbols[i].bytes;
    }
}

void WorldDraw::report(WorldAnomaly kind, std::string_view message)
{
    if (anomalyCounts_[static_cast<size_t>(kind)]++ == 0 && log_ != nullptr)
    {
        log_(logContext_, message);
    }
}

bool WorldDraw::add(const Item& item, int32_t bytes, int32_t depth, std::span<const int16_t> shorts)
{
    if (arenaUsed_ + shorts.size() > arena_.size())
    {
        report(WorldAnomaly::PoolNull, "the world's items: more points than the pool's bytes hold");
        return false;
    }
    const std::optional<uint32_t> number = list_.add(bytes, depth);
    if (!number)
    {
        return false;
    }
    Item& kept = items_[*number];
    kept = item;
    if (item.kind != DrawItemKind::Model)
    {
        kept.first = static_cast<uint32_t>(arenaUsed_); // a model's item keeps its number among the model items
    }
    for (const int16_t value : shorts)
    {
        arena_[arenaUsed_++] = value;
    }
    return true;
}

bool WorldDraw::addPolygon(const Item& head, std::span<const ScreenPoint> points, int32_t depth)
{
    std::array<int16_t, 2 * kClipPoints> shorts{};
    for (size_t i = 0; i < points.size(); ++i)
    {
        shorts[2 * i] = points[i].x;
        shorts[2 * i + 1] = points[i].y;
    }
    Item item = head;
    item.count = static_cast<int16_t>(points.size());
    const DrawItemKind kind = item.kind;
    const int32_t bytes = drawItemBytes(kind, item.count, 0);
    return add(item, bytes, depth, std::span<const int16_t>(shorts.data(), 2 * points.size()));
}

// A clipper's result: false (and the anomaly logged) where the original would not end or would raise its division
// fault (then thrown as the tile's fault).
bool WorldDraw::clipped(const ClipResult& result)
{
    switch (result.status)
    {
    case ClipStatus::Done:
        return true;
    case ClipStatus::DivisionFault:
        return false;
    default:
        report(WorldAnomaly::ClipDropped, "a polygon of the ground dropped where the original's clipper fails");
        return true;
    }
}

WorldDrawResult WorldDraw::draw(const WorldView& view, Painter& painter)
{
    WorldDrawResult result;
    view_ = &view;
    glare_ = 0;
    Rasteriser& raster = painter.rasteriser();

    // The view camera as the views placed it.
    camera_.flags = static_cast<int16_t>(view.cameraFlags);
    camera_.sunDir = view.sunDirection;
    camera_.sunLight = view.sunLight;
    camera_.ambient = view.ambient;
    if (camera_.setViewRect(view.left, view.top, view.width, view.height) != DivisionFault::None ||
        camera_.setCorners(view.cornerLeft, view.cornerTop, view.cornerRight, view.cornerBottom, view.cornerDistance) !=
            DivisionFault::None)
    {
        report(WorldAnomaly::CameraFault, "the view camera's preparation faults: no world drawn");
        return result;
    }
    camera_.view.right = view.right;
    camera_.view.bottom = view.bottom;
    camera_.setPose(view.pose.position, view.pose.axes.axis[2], view.pose.axes.axis[1], view.pose.axes.axis[0]);

    // ClipState_push: the view centre the view's, the clip rectangle narrowed to the view.
    const int16_t savedCentreX = raster.viewCentreX();
    const int16_t savedCentreY = raster.viewCentreY();
    const ClipRect savedClip = raster.clipRect();
    raster.setViewCentre(camera_.view.originX, camera_.view.originY);
    const bool visible = raster.narrowClipRect(
        int32_t{camera_.view.left} - camera_.view.originX, int32_t{camera_.view.top} - camera_.view.originY,
        int32_t{camera_.view.right} - camera_.view.originX, int32_t{camera_.view.bottom} - camera_.view.originY);
    if (visible)
    {
        result.drawn = true;
        list_.begin();
        arenaUsed_ = 0;
        modelItemCount_ = 0;
        painter_ = &painter;
        setSceneSlots();
        camera_.beginScene(root_);

        // World_draw: its own transform from the current one; the objects but the smoke, the trails and the effects,
        // the sky and the sun, the ground (with the cells' objects), then those.
        world_.beginFromCurrent(camera_);
        drawObjects(false);
        drawSky();
        drawSun();
        drawTerrain();
        drawObjects(true);
        world_.unlink();

        result.sort = list_.sort();
        result.entries = list_.count();
        for (const DrawEntry& entry : list_.entries())
        {
            painter.setDepth(entry.depth);
            drawItem(items_[entry.item], painter);
        }
        painter_ = nullptr;
        list_.end();
        camera_.endScene(root_);
    }
    raster.setViewCentre(savedCentreX, savedCentreY);
    raster.setClipRect(savedClip);
    result.glare = glare_;
    view_ = nullptr;
    return result;
}

// ---- the sky ----

void WorldDraw::drawSky()
{
    const Camera& c = camera_;
    int16_t depth = kDepthSkyBands;
    const int32_t bandCount = static_cast<int32_t>(tables_.skyBandCount());
    const auto bandAt = [&](int32_t index) -> data::SkyBandRecord*
    {
        if (index < 0 || index >= bandCount)
        {
            report(WorldAnomaly::TableIndex, "the sky's bands: a band past the table");
            return nullptr;
        }
        return &bands_[static_cast<size_t>(index)];
    };

    // The ground's bands' levels from the altitude: the last below everything, the others from -altitude / 2, each
    // next 3/4 of it, below everything under -0x4000.
    int16_t left = x86::sub(tables_.skyBandsHead.groundCount, int16_t{1});
    int32_t index = int32_t{tables_.skyBandsHead.groundFirst} + left;
    int32_t level = x86::neg(x86::sar(c.pose.position.y, 1));
    if (data::SkyBandRecord* band = bandAt(index))
    {
        band->level = static_cast<int16_t>(0x8201);
    }
    --index;
    for (left = x86::sub(left, int16_t{1}); left >= 0; left = x86::sub(left, int16_t{1}), --index)
    {
        if (data::SkyBandRecord* band = bandAt(index))
        {
            band->level = level >= -0x4000 ? low16(level) : static_cast<int16_t>(0x8201);
        }
        level = x86::sub(level, x86::sar(level, 2));
    }

    // The corners' elevations: the horizon's dip, the camera's pitch, the corner's offset at its distance.
    const uint32_t root = fixed::squareRoot(static_cast<uint32_t>(x86::sar(c.pose.position.y, 5)));
    const auto dip = x86::idiv(int64_t{x86::shl(int32_t{static_cast<int16_t>(root)}, 14)}, int32_t{1500});
    const auto dy = x86::idiv(int64_t{x86::mul(int32_t{c.corners.bottom}, int32_t{c.pose.axes.axis[1].y})},
                              int32_t{c.corners.distance});
    const auto dx = x86::idiv(int64_t{x86::mul(int32_t{c.corners.right}, int32_t{c.pose.axes.axis[0].y})},
                              int32_t{c.corners.distance});
    if (dy.faulted() || dx.faulted())
    {
        report(WorldAnomaly::CameraFault, "the sky's corners: a division fault (the corners' distance)");
        return;
    }
    const int16_t centre = x86::add(low16(dip.quotient), c.pose.axes.axis[2].y);
    const int16_t top = x86::sub(centre, low16(dy.quotient));
    const int16_t bottom = x86::add(centre, low16(dy.quotient));
    const std::array<int16_t, 4> at = {x86::sub(top, low16(dx.quotient)), x86::add(top, low16(dx.quotient)),
                                       x86::add(bottom, low16(dx.quotient)), x86::sub(bottom, low16(dx.quotient))};
    int16_t lowest = at[0];
    int16_t highest = at[0];
    int16_t highestCorner = 0;
    for (int16_t i = 1; i < 4; ++i)
    {
        const int16_t a = at[static_cast<size_t>(i)];
        if (a < lowest)
        {
            lowest = a;
        }
        if (highest < a)
        {
            highest = a;
            highestCorner = i;
        }
    }

    const auto half = [](int16_t size) { return x86::add(low16(int32_t{size} / 2), int16_t{1}); };
    const int16_t hw = half(c.view.width);
    const int16_t hh = half(c.view.height);
    const std::array<ScreenPoint, 4> corner = {ScreenPoint{x86::neg(hw), x86::neg(hh)}, ScreenPoint{hw, x86::neg(hh)},
                                               ScreenPoint{hw, hh}, ScreenPoint{x86::neg(hw), hh}};

    std::array<ScreenPoint, 10> slice{};
    int16_t first = 4;
    int16_t last = 4;
    slice[4] = corner[static_cast<size_t>(highestCorner)];
    int16_t leftCorner = static_cast<int16_t>((highestCorner - 1) & 3);
    int16_t leftFrom = highestCorner;
    int16_t rightCorner = static_cast<int16_t>((highestCorner + 1) & 3);
    int16_t rightFrom = highestCorner;

    int32_t b = 0;
    while (bandAt(b) != nullptr && bands_[static_cast<size_t>(b)].level >= highest)
    {
        ++b;
    }
    const data::SkyBandRecord* band = bandAt(b);
    if (band == nullptr)
    {
        return;
    }

    const auto bandItem = [](const data::SkyBandRecord& from)
    {
        Item item;
        item.kind = DrawItemKind::Polygon;
        item.fill = 1; // the software driver: the bands flat in the 4 x 4 pattern
        item.colour = from.colour;
        item.colour2 = from.colour2;
        item.outline = kNoColour;
        item.pattern = from.pattern;
        return item;
    };

    if (highest == lowest)
    {
        if (list_.allocate(kAskPolygon))
        {
            addPolygon(bandItem(*band), corner, kDepthGroundBand);
        }
        return;
    }
    int16_t cut = x86::add(highest, int16_t{1});
    if (cut <= lowest)
    {
        return;
    }
    // The point where the edge from `from` to `to` reaches the cut.
    const auto edgePoint = [&](int16_t from, int16_t to)
    {
        const int16_t part = x86::sub(cut, at[static_cast<size_t>(from)]);
        const int16_t whole = x86::sub(at[static_cast<size_t>(to)], at[static_cast<size_t>(from)]);
        const ScreenPoint a = corner[static_cast<size_t>(from)];
        const ScreenPoint z = corner[static_cast<size_t>(to)];
        const auto qx = x86::idiv(int64_t{x86::mul(int32_t{z.x} - a.x, int32_t{part})}, int32_t{whole});
        const auto qy = x86::idiv(int64_t{x86::mul(int32_t{z.y} - a.y, int32_t{part})}, int32_t{whole});
        return ScreenPoint{x86::add(a.x, low16(qx.quotient)), x86::add(a.y, low16(qy.quotient))};
    };
    do
    {
        if (band->level < 0)
        {
            while (int32_t{cut} - band->level < 0x200)
            {
                band = bandAt(++b);
                if (band == nullptr)
                {
                    return;
                }
            }
        }
        cut = band->level > lowest ? band->level : lowest;

        while (at[static_cast<size_t>(leftCorner)] > cut)
        {
            slice[static_cast<size_t>(--first)] = corner[static_cast<size_t>(leftCorner)];
            leftFrom = leftCorner;
            leftCorner = static_cast<int16_t>((leftCorner - 1) & 3);
        }
        --first;
        slice[static_cast<size_t>(first)] = at[static_cast<size_t>(leftCorner)] == cut
                                                ? corner[static_cast<size_t>(leftCorner)]
                                                : edgePoint(leftFrom, leftCorner);
        while (at[static_cast<size_t>(rightCorner)] > cut)
        {
            slice[static_cast<size_t>(++last)] = corner[static_cast<size_t>(rightCorner)];
            rightFrom = rightCorner;
            rightCorner = static_cast<int16_t>((rightCorner + 1) & 3);
        }
        ++last;
        slice[static_cast<size_t>(last)] = at[static_cast<size_t>(rightCorner)] == cut
                                               ? corner[static_cast<size_t>(rightCorner)]
                                               : edgePoint(rightFrom, rightCorner);

        if (list_.allocate(kAskPolygon))
        {
            const int32_t depthHere = cut >= 0 ? (depth = x86::sub(depth, int16_t{1})) : kDepthGroundBand;
            addPolygon(bandItem(*band),
                       std::span<const ScreenPoint>(slice.data() + first, static_cast<size_t>(last - first + 1)),
                       depthHere);
        }
        ++b;
        if (cut > lowest)
        {
            band = bandAt(b);
            if (band == nullptr)
            {
                return;
            }
        }
        slice[4] = slice[static_cast<size_t>(first)];
        slice[5] = slice[static_cast<size_t>(last)];
        first = 4;
        last = 5;
    } while (cut > lowest);
}

// ---- the sun ----

void WorldDraw::drawSun()
{
    const Camera& c = camera_;
    glare_ = 0;
    if ((view_->cameraFlags & kFlagSun) == 0)
    {
        return;
    }
    if (view_->cloudLayer && c.pose.position.y < x86::add(view_->cloudHeight, int32_t{0x3200}))
    {
        return;
    }
    const int32_t ahead = c.sunDirCamera.z;
    if (ahead < 0x346C)
    {
        return;
    }
    if (ahead > 0x3C23)
    {
        const auto q = x86::idiv(int64_t{x86::shl(int32_t{low16(ahead - 0x3C23)}, 14)}, int32_t{0x4AA});
        glare_ = x86::sar(x86::mul(q.quotient, view_->sunHeight), 14);
    }
    const int32_t across = x86::sar(x86::mul(int32_t{c.scale.x}, int32_t{c.sunDirCamera.x}), 14);
    const int32_t up = x86::sar(x86::mul(int32_t{c.scale.y}, int32_t{c.sunDirCamera.y}), 14);
    const int32_t depth = x86::sar(x86::mul(int32_t{c.scale.z}, ahead), 14);
    const auto x = x86::idiv(int64_t{x86::mul(int32_t{c.halfWidth}, across)}, depth);
    const auto y = x86::idiv(int64_t{x86::mul(int32_t{c.halfHeight}, up)}, depth);
    if (x.faulted() || y.faulted())
    {
        report(WorldAnomaly::CameraFault, "the sun's place: a division fault");
        return;
    }
    if (sun_.empty() || !list_.allocate(kAskImage))
    {
        return;
    }
    Item item;
    item.kind = DrawItemKind::Image;
    item.x = low16(x.quotient);
    item.y = low16(y.quotient);
    add(item, drawItemBytes(DrawItemKind::Image), kDepthSun, {});
}

// ---- the ground ----

void WorldDraw::drawTerrain()
{
    Camera& c = camera_;
    const Pose& current = c.current->pose;
    terrain_.pose.axes.axis[0] = current.axes.axis[2];
    terrain_.pose.axes.axis[1] = current.axes.axis[0];
    terrain_.pose.axes.axis[2] = current.axes.axis[1];
    terrain_.pose.position = current.position;
    terrain_.link(c);
    const Pose outer = terrain_.saved->pose;

    const uint16_t flags = static_cast<uint16_t>(c.flags);
    if ((flags & kFlagMapView) == 0 && (flags & kFlagRadarMap) != 0)
    {
        report(WorldAnomaly::RadarMap, "the radar screen's map is not drawn yet");
        terrain_.unlink();
        return;
    }
    focus_ = 0;
    blockZ_ = static_cast<uint16_t>(x86::sar(c.pose.position.z, 17) & 0xFFF0);
    blockX_ = static_cast<uint16_t>(x86::sar(c.pose.position.x, 17) & 0xFFF0);
    edgeZ_ = scaled(terrain_.pose.axes.axis[0], 0x200000);
    edgeX_ = scaled(terrain_.pose.axes.axis[1], 0x200000);
    drop_ = scaled(terrain_.pose.axes.axis[2], 0x200);

    // The square of regions around the camera and each level's reach, by the altitude.
    const int32_t altitude = c.pose.position.y;
    int32_t rings = 0;
    const auto ringsByAltitude = [altitude]()
    {
        if (altitude > 0x55F00)
        {
            return 4;
        }
        if (altitude > 0x27100)
        {
            return 3;
        }
        return (altitude > 0x7D00 ? 1 : 0) + 1;
    };
    if ((flags & kFlagMapView) != 0)
    {
        rings = altitude > 0x30D400 ? 16 : (altitude > 0x138800 ? 8 : ringsByAltitude());
        reach_ = {0xE947, 0x5DC, 0x5DC, 0x5DC, 0x5DC, 0, 0};
    }
    else
    {
        int16_t share = 0x4000;
        if (altitude < 0x2580)
        {
            share = 0x154F;
            if (altitude > 0xC80)
            {
                share = low16(x86::idiv(int64_t{x86::shl(int32_t{low16(altitude)}, 14)}, int32_t{0x2580}).quotient);
            }
        }
        const uint16_t near2 = static_cast<uint16_t>(x86::sar(x86::mul(int32_t{share}, int32_t{3000}), 14));
        const uint16_t near4 = static_cast<uint16_t>(x86::sar(x86::mul(int32_t{share}, int32_t{1500}), 14));
        reach_ = {0x57E4, near2, near2, near4, near4, 0xFA, 0xFA};
        rings = ringsByAltitude();
    }
    uint16_t more = 0x16B8;
    for (uint16_t& reach : reach_)
    {
        reach = static_cast<uint16_t>(reach + more);
        more = static_cast<uint16_t>(more >> 1);
    }

    const int32_t side = rings * 2 + 1;
    blockZ_ = static_cast<uint16_t>(blockZ_ - static_cast<uint16_t>(rings << 4));
    blockX_ = static_cast<uint16_t>(blockX_ - static_cast<uint16_t>(rings << 4));
    Vector3i row = {x86::shl(int32_t{static_cast<int16_t>(blockX_ + 8)}, 17), 0,
                    x86::shl(int32_t{static_cast<int16_t>(blockZ_ + 8)}, 17)};
    row = fixed::toOuter(outer, row);
    level_ = 0;
    for (int32_t r = side; r > 0; --r)
    {
        terrain_.pose.position = row;
        for (int32_t k = side; k > 0; --k)
        {
            drawTileTree(1);
            blockZ_ = static_cast<uint16_t>(blockZ_ + 0x10);
            terrain_.pose.position = add3(terrain_.pose.position, edgeZ_);
        }
        blockZ_ = static_cast<uint16_t>(blockZ_ - static_cast<uint16_t>(side << 4));
        blockX_ = static_cast<uint16_t>(blockX_ + 0x10);
        row = add3(row, edgeX_);
    }
    terrain_.unlink();
}

void WorldDraw::drawTileTree(int32_t visible)
{
    Camera& c = camera_;
    Vector3i& pos = terrain_.pose.position;
    const Vector3s centre = {low16(x86::sar(pos.x, 8)), low16(x86::sar(pos.y, 8)), low16(x86::sar(pos.z, 8))};
    const size_t level = static_cast<size_t>(level_);
    if (visible != 0)
    {
        const fixed::Quotient sphere = c.sphereVisible(centre, int32_t{tables_.tileRadii[level]});
        if (sphere.faulted())
        {
            report(WorldAnomaly::CameraFault, "a tile's sphere test faults: the tile left out");
            return;
        }
        visible = sphere.value;
        if (visible < 0)
        {
            return;
        }
        if (level_ > 2)
        {
            const int32_t shift = level_ + 8;
            const int16_t zx = low16(x86::sar(edgeZ_.x, shift));
            const int16_t zy = low16(x86::sar(edgeZ_.y, shift));
            const int16_t zz = low16(x86::sar(edgeZ_.z, shift));
            const int16_t xx = low16(x86::sar(edgeX_.x, shift));
            const int16_t xy = low16(x86::sar(edgeX_.y, shift));
            const int16_t xz = low16(x86::sar(edgeX_.z, shift));
            Vector3s corner = {low16(x86::sar(int32_t{centre.x} - xx - zx, 1)),
                               low16(x86::sar(int32_t{centre.y} - xy - zy, 1)),
                               low16(x86::sar(int32_t{centre.z} - xz - zz, 1))};
            uint32_t outside = terrainOutcode(c.scale, corner);
            corner = {x86::add(corner.x, zx), x86::add(corner.y, zy), x86::add(corner.z, zz)};
            outside &= terrainOutcode(c.scale, corner);
            corner = {x86::add(corner.x, xx), x86::add(corner.y, xy), x86::add(corner.z, xz)};
            outside &= terrainOutcode(c.scale, corner);
            corner = {x86::sub(corner.x, zx), x86::sub(corner.y, zy), x86::sub(corner.z, zz)};
            if ((terrainOutcode(c.scale, corner) & outside) != 0)
            {
                return;
            }
        }
    }
    tileDistance_ = static_cast<uint16_t>(fixed::approxLength3(centre.x, centre.y, int32_t{centre.z} - focus_));
    if (reach_[level] < tileDistance_)
    {
        return;
    }

    const auto prepare = [&](uint8_t shift)
    {
        terrain_.prepare(shift);
        if (static_cast<int16_t>(visible) == 0)
        {
            terrain_.projectToPixels();
        }
    };
    switch (level_)
    {
    case 0:
    {
        const data::MapRegion* region = blocks_.region(blockZ_, blockX_);
        if (region == nullptr || !region->tile().present())
        {
            break;
        }
        pos = sub3(pos, drop_);
        prepare(7);
        if (int32_t{terrain_.unit} - terrain_.shift >= 9)
        {
            return; // the position stays lowered (the original's)
        }
        if (drawTile(region->tile()))
        {
            pos = add3(pos, drop_);
        }
        break;
    }
    case 2:
    {
        subBlock_ = blocks_.subBlock(blockZ_, blockX_);
        if (subBlock_ == nullptr)
        {
            return;
        }
        if (!subBlock_->tile().present())
        {
            break;
        }
        const Vector3i quarter = {int32_t{low16(x86::sar(drop_.x, 2))}, int32_t{low16(x86::sar(drop_.y, 2))},
                                  int32_t{low16(x86::sar(drop_.z, 2))}};
        pos = sub3(pos, quarter);
        prepare(5);
        if (drawTile(subBlock_->tile()))
        {
            pos = add3(pos, quarter);
        }
        break;
    }
    case 4:
    {
        const size_t cell = static_cast<size_t>(((blockX_ & 3) << 2) | (blockZ_ & 3));
        prepare(3);
        const data::MapCell& here = subBlock_->cell(cell);
        // The cell's tile, then its objects (one catch around both: a fault in the tile leaves the objects out).
        if (!here.tile.present() || drawTile(here.tile))
        {
            drawCellObjects(here);
        }
        if ((static_cast<uint16_t>(c.flags) & kFlagGroundDots) == 0)
        {
            return;
        }
        break;
    }
    case 6:
        terrain_.prepare(1);
        drawGroundDots();
        return;
    default:
        break;
    }

    // The four quarters, from the corner one round, the block coordinates with them.
    const Vector3i saved = pos;
    const int32_t next = ++level_;
    const uint16_t step = static_cast<uint16_t>(x86::sar(int32_t{0x10}, next));
    const Vector3i alongZ = sar3(edgeZ_, next);
    const Vector3i alongX = sar3(edgeX_, next);
    pos.x = x86::sub(pos.x, x86::sar(x86::add(alongX.x, alongZ.x), 1));
    pos.y = x86::sub(pos.y, x86::sar(x86::add(alongZ.y, alongX.y), 1));
    pos.z = x86::sub(pos.z, x86::sar(x86::add(alongX.z, alongZ.z), 1));
    drawTileTree(visible);
    pos = add3(pos, alongZ);
    blockZ_ = static_cast<uint16_t>(blockZ_ + step);
    drawTileTree(visible);
    pos = add3(pos, alongX);
    blockX_ = static_cast<uint16_t>(blockX_ + step);
    drawTileTree(visible);
    pos = sub3(pos, alongZ);
    blockZ_ = static_cast<uint16_t>(blockZ_ - step);
    drawTileTree(visible);
    pos = sub3(pos, alongX);
    blockX_ = static_cast<uint16_t>(blockX_ - step);
    --level_;
    pos = saved;
}

// TerrainTile_drawItems: each item's draw. False when one faulted (the original's catch takes over: the rest of the
// tile is left out).
bool WorldDraw::drawTile(const data::TerrainTile& tile)
{
    data::TerrainItemCursor cursor = tile.items();
    data::TerrainItem item;
    while (cursor.next(item))
    {
        bool done = true;
        switch (item.classId)
        {
        case data::MapClass::Polygon:
            done = drawPolygon(item.polygon());
            break;
        case data::MapClass::Points:
            done = drawPoints(item.points());
            break;
        case data::MapClass::Mesh:
            done = drawMesh(item.mesh());
            break;
        default:
            break;
        }
        if (!done)
        {
            report(WorldAnomaly::Fault, "a division fault in a tile's items: the rest of the tile left out");
            return false;
        }
    }
    return true;
}

// TerrainPolygon_draw. False on a division fault.
bool WorldDraw::drawPolygon(const data::TerrainPolygon& polygon)
{
    const Camera& c = camera_;
    const uint16_t flags = static_cast<uint16_t>(c.flags);
    const data::TerrainPolygonHead& head = polygon.head();
    const int16_t style = head.style;
    if (style == kStyleNeverDrawn)
    {
        return true;
    }
    if (style < 0 || static_cast<size_t>(style) >= tables_.groundStyles.size())
    {
        report(WorldAnomaly::TableIndex, "a ground polygon's style past the table");
        return true;
    }
    const data::GroundStyleRecord& look = tables_.groundStyles[static_cast<size_t>(style)];
    const int32_t count = head.count < 0 ? 0 : head.count;
    if (count > static_cast<int32_t>(vertices2_.size()))
    {
        report(WorldAnomaly::ClipDropped, "a ground polygon of more corners than the original's buffer");
        return true;
    }
    for (int32_t i = 0; i < count; ++i)
    {
        const data::MapPointRecord point = polygon.point(i);
        vertices2_[static_cast<size_t>(i)] = Vertex2{point.z, point.x};
    }
    const auto clipOf = [&](int32_t corners, ClipResult& result)
    {
        result = terrain_.terrainPolygon(
            clip_, std::span<const Vertex2>(vertices2_.data(), static_cast<size_t>(corners)), true);
        return clipped(result);
    };
    const int32_t half = x86::sar(count + (count < 0 ? 1 : 0), 1);

    if (style == kStyleWithDots)
    {
        if ((flags & kFlagStyleOneDots) != 0)
        {
            if (!list_.allocate(kAskPoints))
            {
                return true;
            }
            ClipResult result{};
            if (!clipOf(half, result))
            {
                return false;
            }
            const int16_t made = result.status == ClipStatus::Done ? result.count : int16_t{0};
            Item item;
            item.kind = DrawItemKind::Points;
            item.colour = kStyleOneDotColour;
            item.symbol = static_cast<int16_t>(kStyleOneDotSymbol);
            std::array<int16_t, 2 * kClipPoints> shorts{};
            for (int16_t i = 0; i < made; ++i)
            {
                shorts[2 * static_cast<size_t>(i)] = clip_[static_cast<size_t>(i)].x;
                shorts[2 * static_cast<size_t>(i) + 1] = clip_[static_cast<size_t>(i)].y;
            }
            item.count = made;
            add(item, drawItemBytes(DrawItemKind::Points, made), look.depth,
                std::span<const int16_t>(shorts.data(), 2 * static_cast<size_t>(made)));
        }
        if ((flags & kFlagGroundUnfilled) != 0)
        {
            return true;
        }
    }
    else if (style != kStyleAlwaysFilled && (flags & kFlagGroundUnfilled) != 0)
    {
        return true;
    }

    int16_t detail = head.detailSize;
    if (!list_.allocate(kAskPolygon) || detail < kTerrainDetail)
    {
        return true;
    }
    // The level of detail: the detail size halved against the ground's detail.
    int32_t drawLevel = 0;
    detail = x86::sar(detail, 1);
    if (detail > kTerrainDetail)
    {
        detail = x86::sar(detail, 1);
        drawLevel = detail < kTerrainDetail ? 1 : 2;
    }
    Item item;
    item.kind = DrawItemKind::Polygon;
    ClipResult result{};
    if (drawLevel == 0)
    {
        // The outline of the first half of the corners.
        if (look.outlineColour == kNoColour)
        {
            return true;
        }
        if (!clipOf(half, result))
        {
            return false;
        }
        if (result.status != ClipStatus::Done || result.count == 0)
        {
            return true;
        }
        item.fill = 0;
        item.colour = kNoColour;
        item.colour2 = kNoColour;
        item.outline = look.outlineColour;
    }
    else
    {
        if (!clipOf(count, result))
        {
            return false;
        }
        if (result.status != ClipStatus::Done || result.count == 0)
        {
            return true;
        }
        item.fill = look.fillMode;
        item.colour = look.colour;
        item.colour2 = look.colour2;
        item.pattern = look.pattern;
        item.outline = kNoColour;
    }
    addPolygon(item, std::span<const ScreenPoint>(clip_.data(), static_cast<size_t>(result.count)), look.depth);
    return true;
}

// TerrainPoints_draw. False on a division fault.
bool WorldDraw::drawPoints(const data::TerrainPoints& points)
{
    const Camera& c = camera_;
    if ((static_cast<uint16_t>(c.flags) & kFlagGroundPoints) == 0)
    {
        return true;
    }
    if (!list_.allocate(kAskPoints))
    {
        report(WorldAnomaly::PoolNull, "the ground's points: the pool is full (the original writes through null)");
        return true;
    }
    const data::TerrainPointsHead& head = points.head();
    const int32_t count = head.count < 0 ? 0 : head.count;
    if (count > static_cast<int32_t>(vertices2_.size()))
    {
        report(WorldAnomaly::ClipDropped, "the ground's points: more than the original's buffer");
        return true;
    }
    for (int32_t i = 0; i < count; ++i)
    {
        const data::MapPointRecord point = points.point(i);
        vertices2_[static_cast<size_t>(i)] = Vertex2{point.z, point.x};
    }
    const ClipResult result =
        c.current->terrainPolygon(clip_, std::span<const Vertex2>(vertices2_.data(), static_cast<size_t>(count)), true);
    if (!clipped(result))
    {
        return false;
    }
    if (result.status != ClipStatus::Done || result.count == 0)
    {
        return true;
    }
    Item item;
    item.kind = DrawItemKind::Points;
    item.colour = tables_.colourRamps[head.colour & 0x1F];
    item.symbol = kTerrainDetail > 5 ? int16_t{-1} : static_cast<int16_t>(data::kTerrainPointSymbol);
    item.count = result.count;
    std::array<int16_t, 2 * kClipPoints> shorts{};
    for (int16_t i = 0; i < result.count; ++i)
    {
        shorts[2 * static_cast<size_t>(i)] = clip_[static_cast<size_t>(i)].x;
        shorts[2 * static_cast<size_t>(i) + 1] = clip_[static_cast<size_t>(i)].y;
    }
    add(item, drawItemBytes(DrawItemKind::Points, result.count), kDepthGroundPoints,
        std::span<const int16_t>(shorts.data(), 2 * static_cast<size_t>(result.count)));
    return true;
}

// TerrainMesh_draw in the software driver. False on a division fault.
bool WorldDraw::drawMesh(const data::TerrainMesh& mesh)
{
    Camera& c = camera_;
    const uint16_t flags = static_cast<uint16_t>(c.flags);
    if ((flags & kFlagMeshes) == 0)
    {
        return true;
    }
    const data::TerrainMeshRecord& head = mesh.head();
    const Vector3s centre = {head.centre[0], head.centre[1], head.centre[2]};
    int16_t depth = low16(terrain_.distanceTo(centre));
    if (depth > 0x4650)
    {
        return true;
    }
    if (!terrain_.projected)
    {
        Vector3s out{};
        if (c.sphereInView(out, centre, head.radius) < 0)
        {
            return true;
        }
    }
    const int16_t beyond = x86::sub(x86::sub(depth, head.radius), int16_t{0xFA0});
    size_t style = 0;
    int16_t needed = 0;
    int16_t start = 0;
    int16_t stop = 0;
    if (beyond < 0 && depth <= 5000)
    {
        needed = head.vertexCount;
        start = head.faceEndFar;
        stop = head.faceEnd;
    }
    else
    {
        if ((flags & kFlagMeshesFar) == 0)
        {
            needed = head.vertexCountLow;
            stop = head.faceEndLow;
        }
        else
        {
            needed = head.vertexCountFar;
            stop = head.faceEndFar;
            const int16_t steps = beyond >= 0x36B0 ? int16_t{7} : low16(int32_t{beyond} / 0x6D6);
            const int32_t at = int32_t{steps} + 1;
            if (at < 0 || static_cast<size_t>(at) >= tables_.meshStyles.size())
            {
                report(WorldAnomaly::TableIndex, "a mesh's far style past the table");
                return true;
            }
            style = static_cast<size_t>(at);
        }
        start = 0;
    }

    // The vertices the faces need into camera space (projected, or as corners).
    const size_t count = needed < 0 ? 0 : static_cast<size_t>(needed);
    if (count > vertices3_.size())
    {
        report(WorldAnomaly::VertexBuffer, "a mesh of more vertices than this code holds");
        return true;
    }
    if (!terrain_.projected && count > kMeshVertexBuffer)
    {
        report(WorldAnomaly::VertexBuffer, "a mesh's vertices past the original's buffer");
    }
    for (size_t i = 0; i < count; ++i)
    {
        const data::MapVertexRecord v = mesh.vertex(static_cast<int32_t>(i));
        vertices3_[i] = Vector3s{v.z, v.x, v.y};
    }
    const std::span<const Vector3s> vertices(vertices3_.data(), count);
    if (terrain_.projected)
    {
        if (terrain_.points(std::span<ScreenPoint>(projected_.data(), count), vertices) != DivisionFault::None)
        {
            return false;
        }
    }
    else if (count == 0 || (terrain_.corners(std::span<ClipCorner>(corners_.data(), count), vertices) & 0xFF00) != 0)
    {
        return true;
    }

    for (int16_t i = start; i < stop; i = x86::add(i, int16_t{1}))
    {
        const data::MeshFace face = mesh.face(i);
        if (!list_.allocate(kAskPolygon))
        {
            report(WorldAnomaly::PoolNull, "a mesh's face: the pool is full (the original writes through null)");
            return true;
        }
        if (int32_t{static_cast<uint16_t>(head.faceEndFar)} > i)
        {
            depth = x86::add(depth, int16_t{1});
        }
        else
        {
            const int16_t first = face.corner(0);
            if (first < 0 || static_cast<size_t>(first) >= count)
            {
                report(WorldAnomaly::VertexBuffer, "a mesh's face names a vertex not made");
                continue;
            }
            const Vector3s& corner = vertices3_[static_cast<size_t>(first)];
            depth = low16(terrain_.distanceTo(corner));
            const Vector3s normal = {face.normal[0], face.normal[1], face.normal[2]};
            const int32_t facing = terrain_.facing(corner, normal);
            if (facing < -5)
            {
                continue;
            }
            depth = x86::add(depth, low16(x86::sar(facing, 6)));
            style = 9 + static_cast<size_t>(i & 7);
        }
        const size_t corners = face.count < 0 ? 0 : static_cast<size_t>(face.count);
        if (corners > indices_.size())
        {
            report(WorldAnomaly::ClipDropped, "a mesh's face of more corners than an item holds");
            continue;
        }
        bool named = true;
        for (size_t k = 0; k < corners; ++k)
        {
            const int16_t index = face.corner(static_cast<int32_t>(k));
            named = named && index >= 0 && static_cast<size_t>(index) < count;
            indices_[k] = static_cast<uint16_t>(index);
        }
        if (!named)
        {
            report(WorldAnomaly::VertexBuffer, "a mesh's face names a vertex not made");
            continue;
        }
        const ClipResult result =
            terrain_.polygonFromVertices(clip_, std::span<const ClipCorner>(corners_.data(), count),
                                         std::span<const ScreenPoint>(projected_.data(), count),
                                         std::span<const uint16_t>(indices_.data(), corners), true);
        if (!clipped(result))
        {
            return false;
        }
        if (result.status != ClipStatus::Done || result.count <= 0)
        {
            continue;
        }
        const data::MeshStyleRecord& look = tables_.meshStyles[style];
        Item item;
        item.kind = DrawItemKind::Polygon;
        item.fill = 1;
        item.colour = look.colour;
        item.colour2 = look.colour2;
        item.pattern = look.pattern;
        item.outline = kNoColour;
        addPolygon(item, std::span<const ScreenPoint>(clip_.data(), static_cast<size_t>(result.count)), depth);
    }
    return true;
}

// DrawGroundDots: up to 24 of the table's points near the camera, each in view a dot whose symbol grows as it nears.
void WorldDraw::drawGroundDots()
{
    const Camera& c = camera_;
    if (terrain_.projected)
    {
        return;
    }
    const size_t count = tileDistance_ > 0x3E ? 8 : data::kGroundDotPoints;
    if (!list_.allocate(kAskDots))
    {
        return;
    }
    std::array<Vertex2, data::kGroundDotPoints> points{};
    for (size_t i = 0; i < count; ++i)
    {
        points[i] = Vertex2{tables_.groundDotPoints[i][0], tables_.groundDotPoints[i][1]};
    }
    std::array<ClipCorner, data::kGroundDotPoints> made{};
    (void)terrain_.corners(std::span<ClipCorner>(made.data(), count), std::span<const Vertex2>(points.data(), count));
    const int32_t shift = int32_t{terrain_.shift} + 10;
    std::array<int16_t, 3 * data::kGroundDotPoints> dots{};
    int16_t dotCount = 0;
    for (size_t i = 0; i < count; ++i)
    {
        const ClipCorner& p = made[i];
        if (p.code != 0)
        {
            continue;
        }
        const int32_t length = fixed::approxLength3(p.x, p.y, p.z);
        DivisionFault fault = DivisionFault::None;
        const int32_t x = mulDivInt(p.x, c.halfWidth, p.z, fault);
        const int32_t y = mulDivInt(p.y, c.halfHeight, p.z, fault);
        const size_t at = 3 * static_cast<size_t>(dotCount++);
        dots[at] = low16(6 - x86::sar(length, shift));
        dots[at + 1] = low16(x);
        dots[at + 2] = low16(y);
    }
    if (dotCount > 0)
    {
        Item item;
        item.kind = DrawItemKind::Dots;
        item.count = dotCount;
        add(item, drawItemBytes(DrawItemKind::Dots), kDepthGroundDots,
            std::span<const int16_t>(dots.data(), 3 * static_cast<size_t>(dotCount)));
    }
}

// ---- the items drawn ----

void WorldDraw::drawItem(const Item& item, Painter& painter)
{
    Rasteriser& raster = painter.rasteriser();
    const int16_t* shorts = arena_.data() + item.first;
    const size_t count = item.count < 0 ? 0 : static_cast<size_t>(item.count);
    const auto colourOf = [](uint8_t colour) { return static_cast<uint8_t>(kColourBase + colour); };
    switch (item.kind)
    {
    case DrawItemKind::Polygon:
    {
        for (size_t i = 0; i < count; ++i)
        {
            drawCorners_[i] = Corner{shorts[2 * i], shorts[2 * i + 1]};
        }
        const std::span<const Corner> corners(drawCorners_.data(), count);
        if (item.colour != kNoColour)
        {
            raster.setColour(colourOf(item.colour));
            raster.setColour2(colourOf(item.colour2));
            raster.setFillMode(item.fill);
            if (item.pattern < 0 || static_cast<size_t>(item.pattern) >= tables_.fillPatterns.size())
            {
                report(WorldAnomaly::TableIndex, "a polygon's pattern past the fill patterns");
                painter.setPattern(tables_.fillPatterns[0].data());
            }
            else
            {
                painter.setPattern(tables_.fillPatterns[static_cast<size_t>(item.pattern)].data());
            }
            painter.polygon(item.count, corners);
        }
        if (item.outline != kNoColour && count > 0)
        {
            raster.setColour(colourOf(kOutlineColour));
            for (size_t i = 1; i < count; ++i)
            {
                painter.lineClipped(corners[i - 1].x, corners[i - 1].y, corners[i].x, corners[i].y);
            }
            painter.lineClipped(corners[count - 1].x, corners[count - 1].y, corners[0].x, corners[0].y);
        }
        break;
    }
    case DrawItemKind::Points:
    {
        for (size_t i = 0; i < count; ++i)
        {
            drawCorners_[i] = Corner{shorts[2 * i], shorts[2 * i + 1]};
        }
        const std::span<const Corner> corners(drawCorners_.data(), count);
        if (item.symbol >= 0)
        {
            raster.setColour(colourOf(item.colour));
            painter.points(item.count, corners, symbols_[static_cast<size_t>(item.symbol)]);
        }
        else
        {
            painter.markers(item.count, corners, item.colour);
        }
        break;
    }
    case DrawItemKind::Dots:
    {
        // One colour for all the dots from the picture under the first: light grey over two of the day's colours,
        // else black.
        const uint8_t under = static_cast<uint8_t>(raster.readPixel(shorts[1], shorts[2]));
        const uint8_t colour = (under == 0xDC || under == 0xE2) ? 7 : 0;
        raster.setBitmapMode(0);
        raster.setColour(colourOf(colour));
        for (size_t i = 0; i < count; ++i)
        {
            const int16_t symbol = shorts[3 * i];
            if (symbol < 1)
            {
                painter.pixel(shorts[3 * i + 1], shorts[3 * i + 2], colour);
            }
            else
            {
                painter.symbol(symbols_[static_cast<size_t>(symbol & 7)], shorts[3 * i + 1], shorts[3 * i + 2]);
            }
        }
        break;
    }
    case DrawItemKind::Image:
        painter.picture(sun_, item.x, item.y);
        break;
    case DrawItemKind::Glyph:
        raster.setColour(colourOf(item.colour));
        painter.symbol(symbols_[4], item.x, item.y);
        break;
    case DrawItemKind::Pixel:
        painter.pixel(item.x, item.y, colourOf(item.colour));
        break;
    case DrawItemKind::Model:
        drawModelItem(modelItems_[item.first], painter);
        break;
    default:
        break;
    }
}

} // namespace reborn::render::classic
