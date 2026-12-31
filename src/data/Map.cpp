#include "data/Map.h"

namespace reborn::data
{

namespace
{
constexpr size_t kRecordHead = sizeof(MapRecordHead);
constexpr size_t kTileHead = sizeof(TerrainTileHead);
constexpr size_t kMeshHead = sizeof(TerrainMeshRecord);
constexpr size_t kFaceHead = sizeof(MeshFaceRecord);
constexpr size_t kVertex = sizeof(MapVertexRecord);
constexpr size_t kPolygonHead = 10; // the class number, the style, a word, the detail size, the count of points
constexpr size_t kPointsHead = 5;   // the class number, the colour, the count of points
constexpr size_t kPoint = 4;        // z, x

uint16_t read16(std::span<const uint8_t> bytes, size_t at)
{
    return static_cast<uint16_t>(bytes[at] | (bytes[at + 1] << 8));
}

template <typename Record>
Record recordAt(std::span<const uint8_t> bytes, size_t at)
{
    std::array<uint8_t, sizeof(Record)> plain;

    for (size_t i = 0; i < plain.size(); ++i)
    {
        plain[i] = bytes[at + i];
    }

    return std::bit_cast<Record>(plain);
}

char hexDigit(uint32_t value)
{
    return "0123456789abcdef"[value & 0xF];
}

// Checks a polygon's or points' item: its length is its head's and its points'.
MapError checkPointsItem(std::span<const uint8_t> item, size_t head, size_t countAt)
{
    if (item.size() < head)
    {
        return MapError::ItemLength;
    }

    const int16_t count = static_cast<int16_t>(read16(item, countAt));

    if (count < 0 || item.size() != head + kPoint * static_cast<size_t>(count))
    {
        return MapError::ItemLength;
    }

    return MapError::None;
}
} // namespace

// Reads the records of a block's file, every part checked against the bytes.
class MapBlockReader
{
public:
    explicit MapBlockReader(std::span<const uint8_t> file) : file_(file) {}

    size_t offset() const
    {
        return offset_;
    }

    size_t badOffset() const
    {
        return badOffset_;
    }

    bool atEnd() const
    {
        return offset_ == file_.size();
    }

    MapError fail(MapError error, size_t at)
    {
        badOffset_ = at;
        return error;
    }

    MapError read16(uint16_t& value)
    {
        if (file_.size() - offset_ < 2)
        {
            return fail(MapError::CutShort, offset_);
        }

        value = data::read16(file_, offset_);
        offset_ += 2;

        return MapError::None;
    }

    MapError heights(RegionHeightsRecord& heights)
    {
        if (file_.size() - offset_ < sizeof(RegionHeightsRecord))
        {
            return fail(MapError::CutShort, offset_);
        }

        heights = recordAt<RegionHeightsRecord>(file_, offset_);
        offset_ += sizeof(RegionHeightsRecord);

        return MapError::None;
    }

    // An object's record of the class: its length (0: absent), its class number, its body. The body is given from
    // after the class number; `present` tells an absent record.
    MapError record(MapClass expected, bool& present, std::span<const uint8_t>& body)
    {
        const size_t start = offset_;
        uint16_t length = 0;

        if (const MapError error = read16(length); error != MapError::None)
        {
            return error;
        }

        present = length != 0;
        body = {};

        if (!present)
        {
            return MapError::None;
        }

        if (length < 2)
        {
            return fail(MapError::RecordLength, start);
        }

        if (file_.size() - offset_ < length)
        {
            return fail(MapError::CutShort, start);
        }

        if (data::read16(file_, offset_) != static_cast<uint16_t>(expected))
        {
            return fail(MapError::WrongClass, start);
        }

        body = file_.subspan(offset_ + 2, static_cast<size_t>(length) - 2);
        offset_ += length;

        return MapError::None;
    }

    // A tile's record: its head and its items, each item of a class a tile holds and checked.
    MapError tile(TerrainTile& tile)
    {
        const size_t start = offset_;
        bool present = false;
        std::span<const uint8_t> body;

        if (const MapError error = record(MapClass::Tile, present, body); error != MapError::None)
        {
            return error;
        }

        tile = TerrainTile();

        if (!present)
        {
            return MapError::None;
        }

        const size_t bodyStart = start + kRecordHead;

        if (body.size() < kTileHead)
        {
            return fail(MapError::RecordLength, start);
        }

        const TerrainTileHead head = recordAt<TerrainTileHead>(body, 0);

        if (head.count < 0)
        {
            return fail(MapError::TileCount, bodyStart);
        }

        const std::span<const uint8_t> items = body.subspan(kTileHead);
        size_t at = 0;
        uint32_t lengths = 0;

        for (int32_t i = 0; i < head.count; ++i)
        {
            const size_t itemStart = bodyStart + kTileHead + at;

            if (items.size() - at < kRecordHead)
            {
                return fail(MapError::RecordLength, itemStart);
            }

            const uint16_t length = data::read16(items, at);

            if (length < 2 || items.size() - at - 2 < length)
            {
                return fail(MapError::RecordLength, itemStart);
            }

            const std::span<const uint8_t> item = items.subspan(at + 2, length);

            if (const MapError error = checkItem(item); error != MapError::None)
            {
                return fail(error, itemStart);
            }

            lengths += length;
            at += 2 + static_cast<size_t>(length);
        }

        if (at != items.size())
        {
            return fail(MapError::RecordLength, start);
        }

        if (lengths != head.itemBytes)
        {
            return fail(MapError::TileBytes, bodyStart);
        }

        tile.present_ = true;
        tile.count_ = head.count;
        tile.items_ = items;

        return MapError::None;
    }

private:
    static MapError checkItem(std::span<const uint8_t> item)
    {
        switch (static_cast<MapClass>(data::read16(item, 0)))
        {
        case MapClass::Polygon:
            return checkPointsItem(item, kPolygonHead, 8);

        case MapClass::Points:
            return checkPointsItem(item, kPointsHead, 3);

        case MapClass::Mesh:
        {
            TerrainMesh mesh;

            return mesh.open(item);
        }

        default:
            break;
        }

        return MapError::UnknownItem;
    }

    std::span<const uint8_t> file_;
    size_t offset_ = 0;
    size_t badOffset_ = 0;
};

MapFileName mapFileName(uint16_t blockZ, uint16_t blockX, MapLevel level)
{
    MapFileName name;
    const uint32_t z = (blockZ >> 4) & 0xFFF;
    const uint32_t x = (blockX >> 4) & 0xFFF;
    size_t at = 0;

    for (const uint32_t value : {z, x})
    {
        name.text[at++] = hexDigit(value >> 8);
        name.text[at++] = hexDigit(value >> 4);
        name.text[at++] = hexDigit(value);
    }

    if (level != MapLevel::Region)
    {
        name.text[at++] = hexDigit((blockX & 0xC) | ((blockZ & 0xC) >> 2));
    }

    for (const char c : {'.', 'm', 'a', 'p'})
    {
        name.text[at++] = c;
    }

    name.length = static_cast<uint8_t>(at);

    return name;
}

std::string_view mapErrorText(MapError error)
{
    switch (error)
    {
    case MapError::None:
        return "no error";
    case MapError::CutShort:
        return "the block is cut short";
    case MapError::AfterEnd:
        return "bytes after the block's last part";
    case MapError::RecordLength:
        return "a record's length is not what its parts read";
    case MapError::WrongClass:
        return "a record of another class than its place holds";
    case MapError::UnknownItem:
        return "a tile's item of a class a tile does not hold";
    case MapError::TileCount:
        return "a tile's count of items is below 0";
    case MapError::TileBytes:
        return "a tile's figure of its items' bytes is not theirs";
    case MapError::ItemLength:
        return "a polygon's or points' length is not that of its points";
    case MapError::MeshCutShort:
        return "a mesh's head, face offsets or vertices run past its item";
    case MapError::MeshSize:
        return "a mesh's byte count is not its item's";
    case MapError::MeshCounts:
        return "a mesh's counts are below 0 or out of order";
    case MapError::MeshFace:
        return "a mesh's face runs past its item or has fewer than 3 corners";
    case MapError::MeshCorner:
        return "a mesh's face names a vertex it does not have";
    case MapError::CellObjects:
        return "a cell's objects: a wrong count or length, or a kind beyond the kinds";
    }

    return "an unknown error";
}

MapError TerrainMesh::open(std::span<const uint8_t> item)
{
    *this = TerrainMesh();

    if (item.size() < kMeshHead)
    {
        return MapError::MeshCutShort;
    }

    const TerrainMeshRecord head = recordAt<TerrainMeshRecord>(item, 0);

    if (static_cast<size_t>(head.bytes) + 2 != item.size())
    {
        return MapError::MeshSize;
    }

    if (head.vertexCountLow < 0 || head.vertexCountLow > head.vertexCountFar ||
        head.vertexCountFar > head.vertexCount || head.faceEndLow < 0 || head.faceEndFar < 0 ||
        head.faceEndLow > head.faceEnd || head.faceEndFar > head.faceEnd)
    {
        return MapError::MeshCounts;
    }

    const size_t faces = static_cast<size_t>(head.faceEnd);
    const size_t vertices = static_cast<size_t>(head.vertexCount);

    if (item.size() - kMeshHead < 2 * faces || head.verticesOffset > item.size() ||
        (item.size() - head.verticesOffset) / kVertex < vertices)
    {
        return MapError::MeshCutShort;
    }

    for (size_t i = 0; i < faces; ++i)
    {
        const size_t at = read16(item, kMeshHead + 2 * i);

        if (at > item.size() || item.size() - at < kFaceHead)
        {
            return MapError::MeshFace;
        }

        const MeshFaceRecord face = recordAt<MeshFaceRecord>(item, at);

        if (face.count < 3 || (item.size() - at - kFaceHead) / 2 < static_cast<size_t>(face.count))
        {
            return MapError::MeshFace;
        }

        for (int32_t k = 0; k < face.count; ++k)
        {
            const int16_t corner = static_cast<int16_t>(read16(item, at + kFaceHead + 2 * static_cast<size_t>(k)));

            if (corner < 0 || corner >= head.vertexCount)
            {
                return MapError::MeshCorner;
            }
        }
    }

    item_ = item;
    head_ = head;

    return MapError::None;
}

TerrainMesh TerrainMesh::ofChecked(std::span<const uint8_t> item)
{
    TerrainMesh mesh;

    mesh.item_ = item;
    mesh.head_ = recordAt<TerrainMeshRecord>(item, 0);

    return mesh;
}

uint16_t TerrainMesh::faceOffset(int32_t index) const
{
    return read16(item_, kMeshHead + 2 * static_cast<size_t>(index));
}

MeshFace TerrainMesh::face(int32_t index) const
{
    const size_t at = faceOffset(index);
    const MeshFaceRecord record = recordAt<MeshFaceRecord>(item_, at);
    MeshFace face;

    face.normal = record.normal;
    face.count = record.count;
    face.corners = item_.subspan(at + kFaceHead, 2 * static_cast<size_t>(record.count));

    return face;
}

MapVertexRecord TerrainMesh::vertex(int32_t index) const
{
    return recordAt<MapVertexRecord>(item_, head_.verticesOffset + kVertex * static_cast<size_t>(index));
}

bool TerrainItemCursor::next(TerrainItem& item)
{
    if (left_ <= 0)
    {
        return false;
    }

    const uint16_t length = read16(items_, offset_);

    item.bytes = items_.subspan(offset_ + 2, length);
    item.classId = static_cast<MapClass>(read16(item.bytes, 0));
    offset_ += 2 + static_cast<size_t>(length);
    --left_;

    return true;
}

TerrainItemCursor TerrainTile::items() const
{
    TerrainItemCursor cursor;

    cursor.items_ = items_;
    cursor.left_ = count_;

    return cursor;
}

MapError MapRegion::open(std::span<const uint8_t> file)
{
    *this = MapRegion();

    MapBlockReader reader(file);
    MapError error = reader.read16(flags_);

    if (error == MapError::None && hasHeights())
    {
        error = reader.heights(heights_);
    }

    if (error == MapError::None)
    {
        error = reader.tile(tile_);
    }

    if (error == MapError::None && !reader.atEnd())
    {
        error = reader.fail(MapError::AfterEnd, reader.offset());
    }

    if (error != MapError::None)
    {
        const size_t bad = reader.badOffset();

        *this = MapRegion();
        badOffset_ = bad;
    }

    return error;
}

MapError MapSubBlock::open(std::span<const uint8_t> file)
{
    *this = MapSubBlock();

    MapBlockReader reader(file);
    uint16_t word = 0;
    MapError error = reader.read16(word);

    word_ = static_cast<int16_t>(word);

    if (error == MapError::None)
    {
        error = reader.tile(tile_);
    }

    for (size_t i = 0; i < kCells && error == MapError::None; ++i)
    {
        error = reader.tile(cells_[i].tile);

        if (error == MapError::None)
        {
            const size_t at = reader.offset();

            error = reader.record(MapClass::CellObjects, cells_[i].hasObjects, cells_[i].objects);

            CellObjectList list;

            if (error == MapError::None && cells_[i].hasObjects &&
                (error = list.open(cells_[i].objects)) != MapError::None)
            {
                error = reader.fail(error, at);
            }
        }
    }

    if (error == MapError::None && !reader.atEnd())
    {
        error = reader.fail(MapError::AfterEnd, reader.offset());
    }

    if (error != MapError::None)
    {
        const size_t bad = reader.badOffset();

        *this = MapSubBlock();
        badOffset_ = bad;
    }

    return error;
}

MapError CellObjectList::open(std::span<const uint8_t> body)
{
    *this = CellObjectList();

    if (body.size() < 2)
    {
        return MapError::CellObjects;
    }

    const int16_t count = static_cast<int16_t>(read16(body, 0));

    if (count < 0 || count > kCellObjectsMax ||
        body.size() != 2 + sizeof(CellObjectRecord) * static_cast<size_t>(count))
    {
        return MapError::CellObjects;
    }

    for (int16_t i = 0; i < count; ++i)
    {
        const CellObjectRecord entry =
            recordAt<CellObjectRecord>(body, 2 + sizeof(CellObjectRecord) * static_cast<size_t>(i));

        if ((entry.kind & kCellObjectKindBits) >= kObjectKinds)
        {
            return MapError::CellObjects;
        }
    }

    body_ = body;
    count_ = count;

    return MapError::None;
}

CellObjectRecord CellObjectList::entry(int32_t index) const
{
    return recordAt<CellObjectRecord>(body_, 2 + sizeof(CellObjectRecord) * static_cast<size_t>(index));
}

CellObjectList MapCell::objectList() const
{
    CellObjectList list;

    list.open(objects);

    return list;
}

bool cellObjectKept(const CellObjectRecord& entry, const ObjectKindTable& kinds, int32_t objectDetail)
{
    const ObjectKind& kind = kinds[entry.kind & kCellObjectKindBits];

    return kind.hasShape && static_cast<int32_t>((kind.flags & kKindDetailBits) >> 12) <= (objectDetail & 3);
}

} // namespace reborn::data
