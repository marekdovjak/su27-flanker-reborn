#include "render/map/MapObjects.h"

#include <algorithm>
#include <cmath>

namespace reborn::render::map
{

using namespace gl;

namespace
{
constexpr const char* kVertex =
    "attribute vec3 place;\n" // metres: north, up, east
    "attribute vec4 colour;\n"
    "attribute float size;\n" // its piece's, metres
    "uniform vec2 offset;\n"  // MapGround's: the cell's centre from the view's middle
    "uniform vec3 scale;\n"
    "uniform vec2 depth;\n"
    "uniform vec2 middle;\n"
    "uniform vec3 share;\n" // a piece's opacity by its size: times x less y, at most 1, times z
    "varying vec4 vColour;\n"
    "void main()\n"
    "{\n"
    "    vColour = vec4(colour.rgb, colour.a * clamp(size * share.x - share.y, 0.0, 1.0) * share.z);\n"
    "    gl_Position = vec4((place.z + offset.y) * scale.y, (place.x + offset.x) * scale.x,\n"
    "                       depth.x + depth.y * place.y, 1.0 - place.y * scale.z);\n"
    "    gl_Position.xy += middle * gl_Position.w;\n"
    "}\n";
constexpr const char* kFragment = "#ifdef GL_ES\n"
                                  "precision mediump float;\n"
                                  "#endif\n"
                                  "varying vec4 vColour;\n"
                                  "void main()\n"
                                  "{\n"
                                  "    fragmentColour = vColour;\n"
                                  "}\n";
constexpr const char* kAttributes[] = {"place", "colour", "size"};

const void* bytesFrom(size_t offset)
{
    return reinterpret_cast<const void*>(static_cast<uintptr_t>(offset));
}
} // namespace

MapObjects::~MapObjects()
{
    destroy();
}

bool MapObjects::create(const Functions& functions, char* log, size_t logSize)
{
    destroy();
    program_ = makeProgram(functions, kVertex, kFragment, kAttributes, 3, log, logSize);

    if (program_ == 0)
    {
        return false;
    }

    gl_ = &functions;
    offset_ = gl_->getUniformLocation(program_, "offset");
    scale_ = gl_->getUniformLocation(program_, "scale");
    depth_ = gl_->getUniformLocation(program_, "depth");
    middle_ = gl_->getUniformLocation(program_, "middle");
    share_ = gl_->getUniformLocation(program_, "share");

    return true;
}

void MapObjects::destroy()
{
    if (gl_ == nullptr)
    {
        return;
    }

    setObjects(nullptr);
    gl_->deleteProgram(program_);
    program_ = 0;
    gl_ = nullptr;
}

void MapObjects::setObjects(const MapObjectSet* set)
{
    if (gl_ == nullptr)
    {
        return;
    }

    for (Cell& cell : cells_)
    {
        freeCell(cell);
    }

    set_ = set;
    cells_.clear();
    cells_.resize(set != nullptr ? set->cells.size() : 0);
}

void MapObjects::freeCell(Cell& cell)
{
    for (const Part& part : cell.parts)
    {
        gl_->deleteBuffers(1, &part.vertices);
        gl_->deleteBuffers(1, &part.indices);
    }

    madeCells_ -= cell.made ? 1 : 0;
    cell = Cell{};
}

size_t MapObjects::makeCell(size_t index)
{
    const Functions& f = *gl_;
    Cell& cell = cells_[index];

    makeMapCell(*set_, set_->cells[index], making_);

    size_t corners = 0;

    for (MapCellPart& from : making_)
    {
        Part& part = cell.parts.emplace_back();

        part.list = from.list;
        part.steps = std::move(from.steps);
        f.genBuffers(1, &part.vertices);
        f.bindBuffer(kArrayBuffer, part.vertices);
        f.bufferData(kArrayBuffer, static_cast<GLsizeiptr>(from.vertices.size() * sizeof(MapObjectVertex)),
                     from.vertices.data(), kStaticDraw);
        f.genBuffers(1, &part.indices);
        f.bindBuffer(kElementArrayBuffer, part.indices);
        f.bufferData(kElementArrayBuffer, static_cast<GLsizeiptr>(from.indices.size() * sizeof(uint16_t)),
                     from.indices.data(), kStaticDraw);
        corners += from.vertices.size();
    }

    cell.made = true;
    ++madeCells_;

    return corners;
}

// The cells not seen for the longest given back.
void MapObjects::freeOld()
{
    while (madeCells_ > kMostCells)
    {
        Cell* oldest = nullptr;

        for (Cell& cell : cells_)
        {
            if (cell.made && cell.shown != picture_ && (oldest == nullptr || cell.shown < oldest->shown))
            {
                oldest = &cell;
            }
        }

        if (oldest == nullptr)
        {
            return; // all of them are in view
        }

        freeCell(*oldest);
    }
}

bool MapObjects::draw(const MapView& view, int32_t width, int32_t height, float highest, bool whole)
{
    drawn_ = 0;

    const double across = view.metresPerPixel * std::max(width, height);

    if (gl_ == nullptr || set_ == nullptr || width <= 0 || height <= 0 || across >= kFarthest)
    {
        return false;
    }

    ++picture_;

    const MapLens lens = lensOf(view, width, height, highest);

    inView_.clear();

    for (size_t i = 0; i < cells_.size(); ++i)
    {
        const MapObjectCell& cell = set_->cells[i];

        if (lens.sees(cell.north - view.north, cell.east - view.east, cell.reach))
        {
            inView_.push_back(i);
            cells_[i].shown = picture_;
        }
    }

    // The nearest to the middle first.
    const auto apart = [&](size_t i)
    { return std::hypot(set_->cells[i].north - view.north, set_->cells[i].east - view.east); };

    std::sort(inView_.begin(), inView_.end(), [&](size_t a, size_t b) { return apart(a) < apart(b); });

    size_t corners = 0;
    bool more = false;

    for (const size_t i : inView_)
    {
        if (cells_[i].made)
        {
            continue;
        }

        if (!whole && corners >= kCornersAtOnce)
        {
            more = true;
            break;
        }

        corners += makeCell(i);
    }

    freeOld();

    const Functions& f = *gl_;

    f.useProgram(program_);
    lens.set(f, scale_, depth_, middle_);

    const double least = kLeastPixels * view.metresPerPixel;
    const double full = kFullPixels * view.metresPerPixel;
    const double seen = std::clamp((kFarthest - across) / (kFarthest - kWhole), 0.0, 1.0);

    f.uniform3f(share_, static_cast<float>(1.0 / (full - least)), static_cast<float>(least / (full - least)),
                static_cast<float>(seen));
    f.enable(kDepthTest);
    f.depthFunc(kLequal);
    f.enable(kCullFace); // a face is drawn on its own side alone
    f.blendFunc(kSrcAlpha, kOneMinusSrcAlpha);

    for (GLuint i = 0; i < 3; ++i)
    {
        f.enableVertexAttribArray(i);
    }

    for (size_t list = 0; list < kMapObjectLists; ++list)
    {
        for (const size_t i : inView_)
        {
            const MapObjectCell& cell = set_->cells[i];
            bool placed = false;

            for (const Part& part : cells_[i].parts)
            {
                const uint32_t end =
                    static_cast<size_t>(part.list) == list ? indicesFrom(part.steps, static_cast<float>(least)) : 0;

                if (end == 0)
                {
                    continue;
                }

                if (!placed)
                {
                    placed = true;
                    f.uniform2f(offset_, static_cast<float>(cell.north - view.north),
                                static_cast<float>(cell.east - view.east));
                }

                f.bindBuffer(kArrayBuffer, part.vertices);
                f.vertexAttribPointer(0, 3, kFloat, kFalse, sizeof(MapObjectVertex), nullptr);
                f.vertexAttribPointer(1, 4, kUnsignedByte, kTrue, sizeof(MapObjectVertex),
                                      bytesFrom(offsetof(MapObjectVertex, rgba)));
                f.vertexAttribPointer(2, 1, kFloat, kFalse, sizeof(MapObjectVertex),
                                      bytesFrom(offsetof(MapObjectVertex, size)));
                f.bindBuffer(kElementArrayBuffer, part.indices);

                const GLenum mode = part.list == MapObjectList::Lines ? kLines : kTriangles;

                // What is opaque without blending, then what comes in.
                const uint32_t opaque = seen >= 1.0 && part.list != MapObjectList::Clear
                                            ? indicesFrom(part.steps, static_cast<float>(full))
                                            : 0;

                if (opaque > 0)
                {
                    f.disable(kBlend);
                    f.drawElements(mode, static_cast<GLsizei>(opaque), kUnsignedShort, nullptr);
                }

                if (end > opaque)
                {
                    f.enable(kBlend);
                    f.drawElements(mode, static_cast<GLsizei>(end - opaque), kUnsignedShort,
                                   bytesFrom(opaque * sizeof(uint16_t)));
                }
            }

            drawn_ += placed && list == 0 ? 1 : 0;
        }
    }

    for (GLuint i = 0; i < 3; ++i)
    {
        f.disableVertexAttribArray(i);
    }

    f.disable(kBlend);
    f.disable(kCullFace);
    f.disable(kDepthTest);
    f.bindBuffer(kArrayBuffer, 0);
    f.bindBuffer(kElementArrayBuffer, 0);

    return more;
}

} // namespace reborn::render::map
