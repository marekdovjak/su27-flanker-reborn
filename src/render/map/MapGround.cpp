#include "render/map/MapGround.h"

#include "data/Map.h"
#include "render/map/MapLight.h"
#include "scene/GroundMeshes.h"
#include "scene/PictureLooks.h"
#include "scene/TerrainBlocks.h"
#include "sim/Ground.h"

#include <algorithm>
#include <cmath>
#include <span>

namespace reborn::render::map
{

using namespace gl;

namespace
{
constexpr const char* kVertex =
    "attribute vec3 place;\n" // metres: north, up, east
    "attribute vec4 colour;\n"
    "uniform vec2 offset;\n" // the part's centre from the view's middle: north, east
    "uniform vec3 scale;\n"  // clip units a metre: north, east; 1 over the camera's height
    "uniform vec2 depth;\n"  // clip z at sea level and what a metre up adds
    "uniform vec2 middle;\n" // the view's middle on the target, in clip units
    "varying vec3 vColour;\n"
    "void main()\n"
    "{\n"
    "    vColour = colour.rgb;\n"
    "    gl_Position = vec4((place.z + offset.y) * scale.y, (place.x + offset.x) * scale.x,\n"
    "                       depth.x + depth.y * place.y, 1.0 - place.y * scale.z);\n"
    "    gl_Position.xy += middle * gl_Position.w;\n"
    "}\n";
constexpr const char* kFragment = "#ifdef GL_ES\n"
                                  "precision mediump float;\n"
                                  "#endif\n"
                                  "varying vec3 vColour;\n"
                                  "void main()\n"
                                  "{\n"
                                  "    fragmentColour = vec4(vColour, 1.0);\n"
                                  "}\n";
constexpr const char* kAttributes[] = {"place", "colour"};

constexpr float kRegionMetres = 65536.0f;
constexpr float kAmbient = 0.45f;
// A face under another in almost one plane (scene.md "The ground's meshes") is drawn this much lower a layer (metres).
constexpr float kLayerDown = 0.6f;
constexpr size_t kPartVertices = 65536;
// The highest an object of the map stands over the ground (metres), with room: the depth holds it.
constexpr float kOverHills = 400.0f;

struct Making
{
    scene::GroundChunkBuilder builder;
    std::vector<scene::GroundVertex> vertices =
        std::vector<scene::GroundVertex>(scene::GroundChunkBuilder::kChunkVertices);
    std::vector<uint32_t> indices = std::vector<uint32_t>(scene::GroundChunkBuilder::kChunkIndices);
    std::vector<uint32_t> sorted = std::vector<uint32_t>(scene::GroundChunkBuilder::kChunkIndices);
};

uint8_t channel(float v)
{
    return static_cast<uint8_t>(std::clamp(v, 0.0f, 255.0f) + 0.5f);
}

// A polygon's two colours seen as one, by the share of the pattern's 4 x 4 bits that are set (the first colour's), as
// the smooth look mixes them.
data::Rgb mixed(const data::Rgb& a, const data::Rgb& b, const data::PictureTables& tables, size_t pattern)
{
    int set = 16;

    if (pattern < data::kFillPatterns)
    {
        set = 0;

        for (size_t row = 0; row < 4; ++row)
        {
            for (int bit = 0; bit < 4; ++bit)
            {
                set += (tables.fillPatterns[pattern][row] >> bit) & 1;
            }
        }
    }

    const auto mix = [set](uint8_t x, uint8_t y) { return static_cast<uint8_t>((x * set + y * (16 - set) + 8) / 16); };

    return {mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b)};
}

size_t slot(float index)
{
    return static_cast<size_t>(std::clamp(index + 0.5f, 0.0f, 255.0f));
}

MapVertex shaded(const scene::GroundVertex& v, const data::PictureTables& tables, const data::FramePalette& palette,
                 float down)
{
    MapVertex out;

    out.north = v.x;
    out.up = v.y - down;
    out.east = v.z;

    const data::Rgb c = v.kind < 0.5f
                            ? mixed(palette[slot(v.colour)], palette[slot(v.colour2)], tables, slot(v.pattern))
                            : palette[slot(v.shade)];
    float light = 1.0f;

    if (v.kind > 2.5f)
    {
        const float facing = v.nx * kMapLight[0] + v.ny * kMapLight[1] + v.nz * kMapLight[2];

        light = (kAmbient + (1.0f - kAmbient) * std::max(facing, 0.0f)) / (kAmbient + (1.0f - kAmbient) * kMapLight[1]);
        light = std::clamp(light, 0.45f, 1.4f);
    }

    out.rgba[0] = channel(static_cast<float>(c.r) * light);
    out.rgba[1] = channel(static_cast<float>(c.g) * light);
    out.rgba[2] = channel(static_cast<float>(c.b) * light);

    return out;
}

// Whether the smooth look draws it at any zoom: a polygon, a mesh's near faces and their skirts.
bool drawn(const scene::GroundVertex& v)
{
    const auto kind = static_cast<scene::GroundKind>(static_cast<int>(v.kind + 0.5f));

    return kind == scene::GroundKind::Polygon || kind == scene::GroundKind::MeshNear ||
           kind == scene::GroundKind::MeshSkirt;
}

// Triangles put into parts of the region.
class PartWriter
{
public:
    PartWriter(MapMesh& mesh, int32_t north, int32_t east, std::span<const scene::GroundVertex> vertices,
               const data::PictureTables& tables, const data::FramePalette& palette)
        : mesh_(mesh), north_(north), east_(east), vertices_(vertices), tables_(tables), palette_(palette),
          place_(vertices.size())
    {
    }

    void begin(bool relief, float down)
    {
        if (part_ == kNone || mesh_.parts[part_].relief != relief)
        {
            open(relief);
        }

        down_ = down;
        std::fill(place_.begin(), place_.end(), kNone);
    }

    void triangle(const uint32_t* corners)
    {
        if (!drawn(vertices_[corners[0]]))
        {
            return;
        }

        if (mesh_.parts[part_].vertices.size() + 3 > kPartVertices)
        {
            open(mesh_.parts[part_].relief);
            std::fill(place_.begin(), place_.end(), kNone);
        }

        MapPart& part = mesh_.parts[part_];

        for (int i = 0; i < 3; ++i)
        {
            size_t& place = place_[corners[i]];

            if (place == kNone)
            {
                place = part.vertices.size();
                part.vertices.push_back(shaded(vertices_[corners[i]], tables_, palette_, down_));
            }

            part.indices.push_back(static_cast<uint16_t>(place));
        }
    }

private:
    static constexpr size_t kNone = static_cast<size_t>(-1);

    void open(bool relief)
    {
        part_ = mesh_.parts.size();

        MapPart part;

        part.north = north_;
        part.east = east_;
        part.relief = relief;
        mesh_.parts.push_back(std::move(part));
    }

    MapMesh& mesh_;
    int32_t north_;
    int32_t east_;
    std::span<const scene::GroundVertex> vertices_;
    const data::PictureTables& tables_;
    const data::FramePalette& palette_;
    std::vector<size_t> place_;
    size_t part_ = kNone;
    float down_ = 0.0f;
};

const void* bytesFrom(size_t offset)
{
    return reinterpret_cast<const void*>(static_cast<uintptr_t>(offset));
}
} // namespace

MapMesh makeMapMesh(sim::MapFiles& files, const data::PictureTables& tables, const data::FramePalette& palette)
{
    MapMesh mesh;
    const size_t seaColour = (tables.groundStyles[scene::kStyleSea].colour + data::kGameColourBase) & 0xFF;

    mesh.sea[0] = palette[seaColour].r;
    mesh.sea[1] = palette[seaColour].g;
    mesh.sea[2] = palette[seaColour].b;

    // The land at sea level is what the map's polygons leave: the game shows its lowest band there. Under each region
    // a square of it, all of them before the polygons, which may reach over their region's edge.
    const size_t bandCount = std::min(tables.skyBandCount(), tables.skyBands.size());
    const data::Rgb land =
        bandCount > 0 ? scene::bandColour(tables, tables.skyBands[bandCount - 1], palette) : data::Rgb{};

    mesh.parts.emplace_back();

    const auto making = std::make_unique<Making>();

    making->builder.setTables(tables);

    scene::TerrainBlocks blocks(files);
    bool any = false;

    // The map lies around the world's middle; its block coordinates wrap in 16 bits.
    constexpr int kRegions = 32;

    for (int i = -kRegions; i < kRegions; ++i)
    {
        for (int k = -kRegions; k < kRegions; ++k)
        {
            const uint16_t z = static_cast<uint16_t>(16 * i);
            const uint16_t x = static_cast<uint16_t>(16 * k);
            const data::MapRegion* region = blocks.region(z, x);
            scene::GroundChunkBuilder& builder = making->builder;

            builder.begin(z, x, making->vertices, making->indices);

            bool present = region != nullptr;

            if (region != nullptr)
            {
                builder.addRegion(*region);
            }

            for (int s = 0; s < 16; ++s)
            {
                const uint16_t subZ = static_cast<uint16_t>(z + 4 * (s & 3));
                const uint16_t subX = static_cast<uint16_t>(x + 4 * (s >> 2));

                if (const data::MapSubBlock* sub = blocks.subBlock(subZ, subX))
                {
                    present = true;
                    builder.addSubBlock(subZ, subX, *sub);
                }
            }

            if (!present)
            {
                continue;
            }

            builder.finish(making->sorted);

            const int32_t north = data::mapBlockCentre(x, data::MapLevel::Region) / 32;
            const int32_t east = data::mapBlockCentre(z, data::MapLevel::Region) / 32;
            const int32_t half = static_cast<int32_t>(kRegionMetres) / 2;

            mesh.south = any ? std::min(mesh.south, north - half) : north - half;
            mesh.north = any ? std::max(mesh.north, north + half) : north + half;
            mesh.west = any ? std::min(mesh.west, east - half) : east - half;
            mesh.east = any ? std::max(mesh.east, east + half) : east + half;
            any = true;

            {
                MapPart& under = mesh.parts.front();
                const auto first = static_cast<uint16_t>(under.vertices.size());

                for (int corner = 0; corner < 4; ++corner)
                {
                    MapVertex v;

                    v.north = static_cast<float>(north + ((corner & 1) != 0 ? half : -half));
                    v.east = static_cast<float>(east + ((corner & 2) != 0 ? half : -half));
                    v.rgba[0] = land.r;
                    v.rgba[1] = land.g;
                    v.rgba[2] = land.b;
                    under.vertices.push_back(v);
                }

                for (const int corner : {0, 1, 2, 2, 1, 3})
                {
                    under.indices.push_back(static_cast<uint16_t>(first + corner));
                }
            }

            mesh.highest = std::max(mesh.highest, builder.highest());

            const std::span<const scene::GroundVertex> vertices(making->vertices.data(), builder.vertexCount());
            PartWriter writer(mesh, north, east, vertices, tables, palette);
            const uint32_t* indices = making->indices.data();
            const size_t flat = builder.flatIndexCount();
            const size_t plain = builder.indexCount() - builder.contestedIndexCount();

            writer.begin(false, 0.0f);

            for (size_t at = 0; at < flat; at += 3)
            {
                writer.triangle(indices + at);
            }

            writer.begin(true, 0.0f);

            for (size_t at = flat; at < plain; at += 3)
            {
                writer.triangle(indices + at);
            }

            // The simulation's order of the faces in almost one plane: the same from everywhere.
            std::vector<int32_t> keys(builder.contested().size());
            std::vector<uint8_t> layers(builder.contested().size());
            const uint32_t used = scene::contestedLayers(builder.contested(), builder.rivals(), nullptr, keys, layers);

            for (uint32_t layer = 0; layer < used; ++layer)
            {
                writer.begin(true, kLayerDown * static_cast<float>(layer));

                for (size_t face = 0; face < layers.size(); ++face)
                {
                    const scene::ContestedFace& contested = builder.contested()[face];

                    for (uint32_t at = 0; layers[face] == layer && at < contested.indexCount; at += 3)
                    {
                        writer.triangle(indices + plain + contested.firstIndex + at);
                    }
                }
            }
        }
    }

    std::erase_if(mesh.parts, [](const MapPart& part) { return part.indices.empty(); });

    return mesh;
}

MapLens lensOf(const MapView& view, int32_t width, int32_t height, float highest)
{
    MapLens lens;

    lens.halfNorth = view.metresPerPixel * height / 2.0;
    lens.halfEast = view.metresPerPixel * width / 2.0;
    lens.asideNorth = std::abs(view.above) * view.metresPerPixel;
    lens.asideEast = std::abs(view.right) * view.metresPerPixel;
    lens.over = view.height > 0.0 ? static_cast<float>(1.0 / view.height) : 0.0f;

    // From a little below the sea to over what stands on the highest hill, whatever the camera's height.
    float top = highest + kOverHills;

    if (view.height > 0.0)
    {
        top = std::min(top, static_cast<float>(view.height * 0.9)); // a hill's top above the camera is not drawn
    }

    const float topShare = 1.0f - top * lens.over;
    constexpr float kSeaDepth = 0.9f;

    lens.depthAtSea = kSeaDepth;
    lens.depthUp = (-0.98f * topShare - kSeaDepth) / top;
    lens.middleX = static_cast<float>(2.0 * view.right / width);
    lens.middleY = static_cast<float>(2.0 * view.above / height);

    return lens;
}

bool MapLens::sees(double north, double east, double reach) const
{
    return std::abs(north) - reach <= halfNorth + asideNorth && std::abs(east) - reach <= halfEast + asideEast;
}

void MapLens::set(const Functions& f, GLint scale, GLint depth, GLint middle) const
{
    f.uniform3f(scale, static_cast<float>(1.0 / halfNorth), static_cast<float>(1.0 / halfEast), over);
    f.uniform2f(depth, depthAtSea, depthUp);
    f.uniform2f(middle, middleX, middleY);
}

MapGround::~MapGround()
{
    destroy();
}

bool MapGround::create(const Functions& functions, char* log, size_t logSize)
{
    destroy();
    program_ = makeProgram(functions, kVertex, kFragment, kAttributes, 2, log, logSize);

    if (program_ == 0)
    {
        return false;
    }

    gl_ = &functions;
    offset_ = gl_->getUniformLocation(program_, "offset");
    scale_ = gl_->getUniformLocation(program_, "scale");
    depth_ = gl_->getUniformLocation(program_, "depth");
    middle_ = gl_->getUniformLocation(program_, "middle");

    return true;
}

void MapGround::freeParts()
{
    for (const Part& part : parts_)
    {
        gl_->deleteBuffers(1, &part.vertices);
        gl_->deleteBuffers(1, &part.indices);
    }

    parts_.clear();
}

void MapGround::destroy()
{
    if (gl_ == nullptr)
    {
        return;
    }

    freeParts();
    gl_->deleteProgram(program_);
    program_ = 0;
    gl_ = nullptr;
}

void MapGround::setMesh(const MapMesh& mesh)
{
    if (gl_ == nullptr)
    {
        return;
    }

    freeParts();

    const Functions& f = *gl_;

    for (int i = 0; i < 3; ++i)
    {
        sea_[i] = static_cast<float>(mesh.sea[i]) / 255.0f;
    }

    highest_ = mesh.highest;

    // All at sea level first: a region's polygons may reach over its edge.
    for (const bool relief : {false, true})
    {
        for (const MapPart& from : mesh.parts)
        {
            if (from.relief != relief)
            {
                continue;
            }

            Part part;

            part.north = from.north;
            part.east = from.east;
            part.relief = relief;
            part.count = static_cast<int32_t>(from.indices.size());

            for (const MapVertex& v : from.vertices)
            {
                part.reach = std::max({part.reach, std::abs(v.north), std::abs(v.east)});
            }

            f.genBuffers(1, &part.vertices);
            f.bindBuffer(kArrayBuffer, part.vertices);
            f.bufferData(kArrayBuffer, static_cast<GLsizeiptr>(from.vertices.size() * sizeof(MapVertex)),
                         from.vertices.data(), kStaticDraw);
            f.genBuffers(1, &part.indices);
            f.bindBuffer(kElementArrayBuffer, part.indices);
            f.bufferData(kElementArrayBuffer, static_cast<GLsizeiptr>(from.indices.size() * sizeof(uint16_t)),
                         from.indices.data(), kStaticDraw);
            parts_.push_back(part);
        }
    }

    f.bindBuffer(kArrayBuffer, 0);
    f.bindBuffer(kElementArrayBuffer, 0);
}

void MapGround::draw(const MapView& view, int32_t width, int32_t height)
{
    drawn_ = 0;

    if (gl_ == nullptr || width <= 0 || height <= 0)
    {
        return;
    }

    const Functions& f = *gl_;

    f.viewport(0, 0, width, height);
    f.disable(kScissorTest);
    f.disable(kBlend);
    f.disable(kCullFace);
    f.disable(kStencilTest);
    f.colorMask(kTrue, kTrue, kTrue, kTrue);
    f.depthMask(kTrue);
    f.clearColor(sea_[0], sea_[1], sea_[2], 1.0f);
    f.clear(kColorBufferBit | kDepthBufferBit);

    if (parts_.empty())
    {
        return;
    }

    const MapLens lens = lensOf(view, width, height, highest_);

    f.useProgram(program_);
    lens.set(f, scale_, depth_, middle_);
    f.enableVertexAttribArray(0);
    f.enableVertexAttribArray(1);
    f.disable(kDepthTest);

    bool relief = false;

    for (const Part& part : parts_)
    {
        const double north = part.north - view.north;
        const double east = part.east - view.east;

        if (!lens.sees(north, east, part.reach))
        {
            continue;
        }

        if (part.relief && !relief)
        {
            relief = true;
            f.enable(kDepthTest);
            f.depthFunc(kLequal);
        }

        f.uniform2f(offset_, static_cast<float>(north), static_cast<float>(east));
        f.bindBuffer(kArrayBuffer, part.vertices);
        f.vertexAttribPointer(0, 3, kFloat, kFalse, sizeof(MapVertex), nullptr);
        f.vertexAttribPointer(1, 4, kUnsignedByte, kTrue, sizeof(MapVertex), bytesFrom(offsetof(MapVertex, rgba)));
        f.bindBuffer(kElementArrayBuffer, part.indices);
        f.drawElements(kTriangles, part.count, kUnsignedShort, nullptr);
        ++drawn_;
    }

    f.disableVertexAttribArray(0);
    f.disableVertexAttribArray(1);
    f.disable(kDepthTest);
    f.bindBuffer(kArrayBuffer, 0);
    f.bindBuffer(kElementArrayBuffer, 0);
}

} // namespace reborn::render::map
