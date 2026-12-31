// Map blocks written by the tests (MapTests.cpp, sim's GroundTests.cpp): records, tiles, polygons, points and meshes
// in the layout of the game's *.map files (.claude/docs/map.md). Fixed arrays only: it builds on every platform.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>

namespace reborn::test
{

struct SampleVertex
{
    int16_t z = 0;
    int16_t x = 0;
    int16_t y = 0;
};

struct SampleFace
{
    std::array<int16_t, 3> normal{}; // z, x, y
    uint8_t count = 0;
    std::array<int16_t, 8> corners{};
};

// A mesh: its box is its vertices' unless given; every face is near (faceEndFar 0) unless set.
struct SampleMesh
{
    std::array<SampleVertex, 16> vertices{};
    size_t vertexCount = 0;
    std::array<SampleFace, 16> faces{};
    size_t faceCount = 0;
    int16_t faceEndLow = 0;
    int16_t faceEndFar = 0;
    int16_t faceRadius = 0x7FFF;
    bool boxGiven = false;
    std::array<int16_t, 3> boxMin{};
    std::array<int16_t, 3> boxMax{};

    void vertex(int16_t z, int16_t x, int16_t y)
    {
        vertices[vertexCount++] = {z, x, y};
    }

    void face(std::array<int16_t, 3> normal, std::initializer_list<int16_t> corners)
    {
        SampleFace& f = faces[faceCount++];

        f.normal = normal;
        f.count = 0;

        for (const int16_t c : corners)
        {
            f.corners[f.count++] = c;
        }
    }
};

class MapBytes
{
public:
    static constexpr size_t kCapacity = 16384;

    void clear()
    {
        size_ = 0;
    }

    size_t size() const
    {
        return size_;
    }

    std::span<const uint8_t> bytes() const
    {
        return std::span<const uint8_t>(data_.data(), size_);
    }

    std::span<const uint8_t> first(size_t size) const
    {
        return std::span<const uint8_t>(data_.data(), size);
    }

    uint8_t& at(size_t index)
    {
        return data_[index];
    }

    void u8(uint32_t value)
    {
        data_[size_++] = static_cast<uint8_t>(value);
    }

    void u16(uint32_t value)
    {
        u8(value);
        u8(value >> 8);
    }

    void set16(size_t at, uint32_t value)
    {
        data_[at] = static_cast<uint8_t>(value);
        data_[at + 1] = static_cast<uint8_t>(value >> 8);
    }

    uint16_t get16(size_t at) const
    {
        return static_cast<uint16_t>(data_[at] | (data_[at + 1] << 8));
    }

    // A record: its length (backfilled by endRecord) and its class number; returns where its length lies.
    size_t beginRecord(uint16_t classId)
    {
        const size_t at = size_;

        u16(0);
        u16(classId);

        return at;
    }

    void endRecord(size_t at)
    {
        set16(at, static_cast<uint32_t>(size_ - at - 2));
    }

    void absent()
    {
        u16(0);
    }

    // A tile of `count` items: beginTile, the items (each a record), endTile.
    struct TileMark
    {
        size_t record = 0;
        size_t items = 0;
        uint16_t count = 0;
    };

    TileMark beginTile(uint16_t count)
    {
        TileMark mark;

        mark.record = beginRecord(0x2003);
        mark.count = count;
        u16(count);
        u16(0);
        mark.items = size_;

        return mark;
    }

    void endTile(const TileMark& mark)
    {
        set16(mark.items - 2, static_cast<uint32_t>(size_ - mark.items - 2 * size_t{mark.count}));
        endRecord(mark.record);
    }

    // A polygon item of `count` points (z, x).
    void polygon(uint16_t style, uint16_t count)
    {
        const size_t at = beginRecord(0x2005);

        u16(style);
        u16(0);
        u16(0);
        u16(count);

        for (uint16_t i = 0; i < count; ++i)
        {
            u16(i * 10u);
            u16(i * 7u);
        }

        endRecord(at);
    }

    // A polygon item of the points given (z, x) with its detail size.
    void polygonAt(uint16_t style, uint16_t detail, std::span<const std::array<int16_t, 2>> points)
    {
        const size_t at = beginRecord(0x2005);

        u16(style);
        u16(0);
        u16(detail);
        u16(static_cast<uint16_t>(points.size()));

        for (const std::array<int16_t, 2>& p : points)
        {
            u16(static_cast<uint16_t>(p[0]));
            u16(static_cast<uint16_t>(p[1]));
        }

        endRecord(at);
    }

    // A points item of `count` points.
    void points(uint8_t colour, uint16_t count)
    {
        const size_t at = beginRecord(0x200E);

        u8(colour);
        u16(count);

        for (uint16_t i = 0; i < count; ++i)
        {
            u16(i);
            u16(i * 3u);
        }

        endRecord(at);
    }

    // A mesh item: the head, the face offsets, the vertices, the faces. Returns where its record's length lies.
    size_t mesh(const SampleMesh& mesh)
    {
        const size_t record = beginRecord(0x2006);
        const size_t item = record + 2;
        std::array<int16_t, 3> low{0x7FFF, 0x7FFF, 0x7FFF};
        std::array<int16_t, 3> high{-0x8000, -0x8000, -0x8000};

        for (size_t i = 0; i < mesh.vertexCount; ++i)
        {
            const std::array<int16_t, 3> v{mesh.vertices[i].z, mesh.vertices[i].x, mesh.vertices[i].y};

            for (size_t k = 0; k < 3; ++k)
            {
                low[k] = v[k] < low[k] ? v[k] : low[k];
                high[k] = v[k] > high[k] ? v[k] : high[k];
            }
        }

        if (mesh.boxGiven)
        {
            low = mesh.boxMin;
            high = mesh.boxMax;
        }

        const size_t bytesAt = size_;

        u16(0);   // the bytes, backfilled
        u16(100); // the radius

        for (const int16_t v : low)
        {
            u16(static_cast<uint16_t>(v));
        }

        for (const int16_t v : high)
        {
            u16(static_cast<uint16_t>(v));
        }

        for (size_t k = 0; k < 3; ++k)
        {
            u16(static_cast<uint16_t>((low[k] + high[k]) / 2));
        }

        u16(static_cast<uint16_t>(mesh.faceRadius));
        u16(static_cast<uint16_t>(mesh.vertexCount)); // low
        u16(static_cast<uint16_t>(mesh.vertexCount)); // far
        u16(static_cast<uint16_t>(mesh.vertexCount));
        u16(static_cast<uint16_t>(mesh.faceEndLow));
        u16(static_cast<uint16_t>(mesh.faceEndFar));
        u16(static_cast<uint16_t>(mesh.faceCount));

        const size_t verticesAt = size_;

        u16(0); // the vertices' offset, backfilled

        const size_t offsetsAt = size_;

        for (size_t i = 0; i < mesh.faceCount; ++i)
        {
            u16(0);
        }

        set16(verticesAt, static_cast<uint32_t>(size_ - item));

        for (size_t i = 0; i < mesh.vertexCount; ++i)
        {
            u16(static_cast<uint16_t>(mesh.vertices[i].z));
            u16(static_cast<uint16_t>(mesh.vertices[i].x));
            u16(static_cast<uint16_t>(mesh.vertices[i].y));
        }

        for (size_t i = 0; i < mesh.faceCount; ++i)
        {
            set16(offsetsAt + 2 * i, static_cast<uint32_t>(size_ - item));

            const SampleFace& f = mesh.faces[i];

            for (const int16_t n : f.normal)
            {
                u16(static_cast<uint16_t>(n));
            }

            u16(f.count);

            for (uint8_t k = 0; k < f.count; ++k)
            {
                u16(static_cast<uint16_t>(f.corners[k]));
            }
        }

        u16(0); // the game's meshes end with 2 bytes no offset names
        set16(bytesAt, static_cast<uint32_t>(size_ - item - 2));
        endRecord(record);

        return record;
    }

    // A region: its flags, the heights (all `height`, then the cells given) when flags & 1, a tile of one polygon.
    void region(uint16_t flags, int16_t height = 0)
    {
        u16(flags);

        if ((flags & 1) != 0)
        {
            u16(0);

            for (size_t i = 0; i < 16 + 256; ++i)
            {
                u16(static_cast<uint16_t>(height));
            }
        }

        const TileMark tile = beginTile(1);

        polygon(3, 4);
        endTile(tile);
    }

    // Where a region's (flags & 1) coarse heights start: the quarters' at +2, the cells' at +0x22 from it.
    static constexpr size_t kHeightsAt = 2;

    // Cell 5's two objects: z, x, y, kind (the first with a high bit the reader drops), heading.
    static constexpr std::array<uint16_t, 10> kCellObjects{100,    0xFF38, 30, 0x203, 0x1000,
                                                           0xE000, 0x2000, 0,  5,     0xFFFF};

    // A sub-block: its word, a tile of the meshes given, then 16 cells (cell 5 with a tile and objects, the others
    // absent).
    void subBlock(std::span<const SampleMesh> meshes)
    {
        u16(0);

        const TileMark tile = beginTile(static_cast<uint16_t>(meshes.size() + 1));

        polygon(1, 3);

        for (const SampleMesh& m : meshes)
        {
            mesh(m);
        }

        endTile(tile);

        for (int cell = 0; cell < 16; ++cell)
        {
            if (cell == 5)
            {
                const TileMark cellTile = beginTile(2);

                polygon(2, 5);
                points(7, 2);
                endTile(cellTile);

                const size_t objects = beginRecord(0x2004);

                u16(2);

                for (const uint16_t value : kCellObjects)
                {
                    u16(value);
                }

                endRecord(objects);
            }
            else
            {
                absent();
                absent();
            }
        }
    }

private:
    std::array<uint8_t, kCapacity> data_{};
    size_t size_ = 0;
};

} // namespace reborn::test
