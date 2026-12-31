#include "data/Model.h"

#include <bit>

namespace reborn::data
{

namespace
{
constexpr uint16_t kMaxCount = 0x7FFF;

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

// The file's byte of a model's offset (offset >= kModelOffsetBase).
constexpr size_t byteOf(uint16_t offset)
{
    return static_cast<size_t>(offset) - kModelOffsetBase;
}

bool fits(std::span<const uint8_t> file, size_t at, size_t size)
{
    return at <= file.size() && file.size() - at >= size;
}

bool isPart(uint8_t kind)
{
    return kind >= static_cast<uint8_t>(ModelFaceKind::PartModel) &&
           kind <= static_cast<uint8_t>(ModelFaceKind::PartSlotKind);
}

// Checks a model and its nested ones, as the drawing would read them.
class ModelChecker
{
public:
    explicit ModelChecker(std::span<const uint8_t> file) : file_(file) {}

    size_t badOffset() const
    {
        return badOffset_;
    }

    int32_t visits() const
    {
        return visits_;
    }

    ModelError check(size_t place, int32_t depth)
    {
        if (!fits(file_, place, sizeof(ModelHeadRecord)))
        {
            return fail(ModelError::HeadCutShort, place);
        }

        const ModelHeadRecord head = recordAt<ModelHeadRecord>(file_, place);

        ancestors_[static_cast<size_t>(depth)] = place;

        uint16_t vertexCount = 0;

        if (const ModelError error = table(head.vertices, place, sizeof(ModelVertexRecord), vertexCount);
            error != ModelError::None)
        {
            return error;
        }

        uint16_t faceCount = 0;

        if (const ModelError error = table(head.faces, place, 2, faceCount); error != ModelError::None)
        {
            return error;
        }

        uint16_t levelCount = 0;

        if (const ModelError error = table(head.levels, place, sizeof(ModelLevelRecord), levelCount);
            error != ModelError::None)
        {
            return error;
        }

        for (uint16_t i = 0; i < levelCount; ++i)
        {
            const size_t at = byteOf(head.levels) + 2 + sizeof(ModelLevelRecord) * i;
            const ModelLevelRecord level = recordAt<ModelLevelRecord>(file_, at);

            if (level.faceCount > faceCount || level.vertexCount > vertexCount)
            {
                return fail(ModelError::Levels, at);
            }
        }

        for (uint16_t i = 0; i < faceCount; ++i)
        {
            const size_t entry = byteOf(head.faces) + 2 + 2 * size_t{i};

            if (const ModelError error = face(read16(file_, entry), entry, vertexCount, depth);
                error != ModelError::None)
            {
                return error;
            }
        }

        uint16_t sideCount = 0;

        if (const ModelError error = table(head.sides, place, sizeof(ModelSideRecord), sideCount);
            error != ModelError::None)
        {
            return error;
        }

        for (uint16_t i = 0; i < sideCount; ++i)
        {
            const size_t at = byteOf(head.sides) + 2 + sizeof(ModelSideRecord) * i;
            const ModelSideRecord side = recordAt<ModelSideRecord>(file_, at);
            uint16_t count = 0;

            if (side.faces < kModelOffsetBase || !fits(file_, byteOf(side.faces), 2))
            {
                return fail(ModelError::SideFaces, at);
            }

            count = read16(file_, byteOf(side.faces));

            if (count > kMaxCount)
            {
                return fail(ModelError::Count, byteOf(side.faces));
            }

            if (!fits(file_, byteOf(side.faces) + 2, 2 * size_t{count}))
            {
                return fail(ModelError::SideFaces, byteOf(side.faces));
            }
        }

        if (head.shadow != 0)
        {
            if (head.shadow < kModelOffsetBase)
            {
                return fail(ModelError::BadOffset, place + offsetof(ModelHeadRecord, shadow));
            }

            const size_t at = byteOf(head.shadow);

            if (!fits(file_, at, sizeof(ModelShadowHead)))
            {
                return fail(ModelError::TableCutShort, at);
            }

            const ModelShadowHead shadow = recordAt<ModelShadowHead>(file_, at);

            if (shadow.faceCount > kMaxCount)
            {
                return fail(ModelError::Count, at);
            }

            if (!fits(file_, at + sizeof(ModelShadowHead), 2 * size_t{shadow.faceCount}))
            {
                return fail(ModelError::TableCutShort, at);
            }

            if (shadow.vertexCount > vertexCount)
            {
                return fail(ModelError::Shadow, at);
            }

            for (uint16_t i = 0; i < shadow.faceCount; ++i)
            {
                if (read16(file_, at + sizeof(ModelShadowHead) + 2 * size_t{i}) >= faceCount)
                {
                    return fail(ModelError::Shadow, at);
                }
            }
        }

        uint16_t colourCount = 0;

        return table(head.colours, place, 2, colourCount);
    }

private:
    ModelError fail(ModelError error, size_t at)
    {
        badOffset_ = at;
        return error;
    }

    // A table of a count (16 bits) and count entries; an offset of 0: no table, count 0.
    ModelError table(uint16_t offset, size_t place, size_t entry, uint16_t& count)
    {
        count = 0;

        if (offset == 0)
        {
            return ModelError::None;
        }

        if (offset < kModelOffsetBase)
        {
            return fail(ModelError::BadOffset, place);
        }

        const size_t at = byteOf(offset);

        if (!fits(file_, at, 2))
        {
            return fail(ModelError::TableCutShort, at);
        }

        count = read16(file_, at);

        if (count > kMaxCount)
        {
            return fail(ModelError::Count, at);
        }

        if (!fits(file_, at + 2, entry * count))
        {
            return fail(ModelError::TableCutShort, at);
        }

        return ModelError::None;
    }

    // A face at its offset (read from the faces' table at entry).
    ModelError face(uint16_t offset, size_t entry, uint16_t vertexCount, int32_t depth)
    {
        if (offset < kModelOffsetBase)
        {
            return fail(ModelError::BadOffset, entry);
        }

        const size_t at = byteOf(offset);

        if (!fits(file_, at, 1))
        {
            return fail(ModelError::FaceCutShort, at);
        }

        const uint8_t kind = file_[at];

        if (isPart(kind))
        {
            return part(at, kind, depth);
        }

        size_t size = 0;

        switch (static_cast<ModelFaceKind>(kind))
        {
        case ModelFaceKind::Line:
        case ModelFaceKind::Loop:
        case ModelFaceKind::Lights:
            size = sizeof(ModelLineRecord);
            break;
        case ModelFaceKind::Polygon:
        case ModelFaceKind::Detail:
            size = sizeof(ModelPolygonRecord);
            break;
        case ModelFaceKind::Patterned:
            size = sizeof(ModelPatternedRecord);
            break;
        default:
            return ModelError::None; // the drawing passes over it
        }

        if (!fits(file_, at, size))
        {
            return fail(ModelError::FaceCutShort, at);
        }

        const ModelFaceHead head = recordAt<ModelFaceHead>(file_, at);

        if (head.cornerCount > kMaxCount)
        {
            return fail(ModelError::Count, at);
        }

        if (head.corners < kModelOffsetBase || !fits(file_, byteOf(head.corners), 2 * size_t{head.cornerCount}))
        {
            return fail(ModelError::FaceCutShort, at);
        }

        const size_t corners = byteOf(head.corners);
        const bool polygon =
            kind == static_cast<uint8_t>(ModelFaceKind::Polygon) || kind == static_cast<uint8_t>(ModelFaceKind::Detail);
        const bool smooth = polygon && head.cornerCount > 2 &&
                            read16(file_, corners + 2 * (size_t{head.cornerCount} - 1)) ==
                                read16(file_, corners + 2 * (size_t{head.cornerCount} - 2));

        for (uint16_t i = 0; i < head.cornerCount; ++i)
        {
            const uint16_t vertex = read16(file_, corners + 2 * size_t{i});

            // A smooth polygon's corner (but the repeated last) reads its normal from the vertex after its own.
            const uint32_t needed = smooth && i + 1 < head.cornerCount ? uint32_t{vertex} + 1 : uint32_t{vertex};

            if (needed >= vertexCount)
            {
                return fail(ModelError::Corner, at);
            }
        }

        return ModelError::None;
    }

    ModelError part(size_t at, uint8_t kind, int32_t depth)
    {
        if (!fits(file_, at, sizeof(ModelPartRecord)))
        {
            return fail(ModelError::FaceCutShort, at);
        }

        const ModelPartRecord record = recordAt<ModelPartRecord>(file_, at);

        if (record.commandCount > kMaxCount)
        {
            return fail(ModelError::Count, at);
        }

        if (!fits(file_, at + sizeof(ModelPartRecord), sizeof(ModelCommandRecord) * record.commandCount))
        {
            return fail(ModelError::FaceCutShort, at);
        }

        for (uint16_t i = 0; i < record.commandCount; ++i)
        {
            const ModelCommandRecord command =
                recordAt<ModelCommandRecord>(file_, at + sizeof(ModelPartRecord) + sizeof(ModelCommandRecord) * i);

            if ((command.word & kModelCommandSource) != static_cast<uint16_t>(ModelCommandSource::Table))
            {
                continue;
            }

            if (command.argument < kModelOffsetBase || !fits(file_, byteOf(command.argument), 4))
            {
                return fail(ModelError::CommandTable, at);
            }

            const ModelCommandTableHead table = recordAt<ModelCommandTableHead>(file_, byteOf(command.argument));

            if (table.count == 0 || table.count > kMaxCount ||
                !fits(file_, byteOf(command.argument) + 4, sizeof(ModelTablePoint) * table.count))
            {
                return fail(ModelError::CommandTable, byteOf(command.argument));
            }
        }

        if (kind != static_cast<uint8_t>(ModelFaceKind::PartModel) || record.reference == 0)
        {
            return ModelError::None;
        }

        if (record.reference < kModelOffsetBase)
        {
            return fail(ModelError::BadOffset, at);
        }

        const size_t nested = byteOf(record.reference);

        for (int32_t i = 0; i <= depth; ++i)
        {
            if (ancestors_[static_cast<size_t>(i)] == nested)
            {
                return fail(ModelError::Nesting, at);
            }
        }

        if (depth + 1 >= kModelMaxNesting || ++visits_ > kModelMaxNestedVisits)
        {
            return fail(ModelError::Nesting, at);
        }

        return check(nested, depth + 1);
    }

    std::span<const uint8_t> file_;
    size_t badOffset_ = 0;
    int32_t visits_ = 0;
    std::array<size_t, kModelMaxNesting> ancestors_{};
};
} // namespace

std::string_view modelErrorText(ModelError error)
{
    switch (error)
    {
    case ModelError::None:
        return "no error";
    case ModelError::HeadCutShort:
        return "a model's head runs past the file";
    case ModelError::BadOffset:
        return "an offset lies before the file";
    case ModelError::TableCutShort:
        return "a table runs past the file";
    case ModelError::Count:
        return "a count above 32767";
    case ModelError::Levels:
        return "a level names more faces or vertices than the model has";
    case ModelError::FaceCutShort:
        return "a face, its corners or a part's commands run past the file";
    case ModelError::Corner:
        return "a corner names no vertex of the model";
    case ModelError::CommandTable:
        return "a command's table runs past the file or has no points";
    case ModelError::SideFaces:
        return "a side's face list runs past the file";
    case ModelError::Shadow:
        return "the shadow names a face or more vertices than the model has";
    case ModelError::Nesting:
        return "a part's model nests in itself, too deep or too often";
    }

    return "an unknown error";
}

uint16_t ModelFace::cornerCount() const
{
    return recordAt<ModelFaceHead>(file_, place_).cornerCount;
}

uint16_t ModelFace::corner(int32_t index) const
{
    return read16(file_, byteOf(recordAt<ModelFaceHead>(file_, place_).corners) + 2 * static_cast<size_t>(index));
}

bool ModelFace::smooth() const
{
    if (kind_ != ModelFaceKind::Polygon && kind_ != ModelFaceKind::Detail)
    {
        return false;
    }

    const uint16_t count = cornerCount();

    return count > 2 && corner(count - 1) == corner(count - 2);
}

ModelLineRecord ModelFace::line() const
{
    return recordAt<ModelLineRecord>(file_, place_);
}

ModelPolygonRecord ModelFace::polygon() const
{
    return recordAt<ModelPolygonRecord>(file_, place_);
}

ModelPatternedRecord ModelFace::patterned() const
{
    return recordAt<ModelPatternedRecord>(file_, place_);
}

ModelPartRecord ModelFace::part() const
{
    return recordAt<ModelPartRecord>(file_, place_);
}

ModelCommandRecord ModelFace::command(int32_t index) const
{
    return recordAt<ModelCommandRecord>(file_, place_ + sizeof(ModelPartRecord) +
                                                   sizeof(ModelCommandRecord) * static_cast<size_t>(index));
}

ModelCommandTableHead ModelCommandTable::head() const
{
    return recordAt<ModelCommandTableHead>(file_, place_);
}

ModelTablePoint ModelCommandTable::point(int32_t index) const
{
    return recordAt<ModelTablePoint>(file_, place_ + sizeof(ModelCommandTableHead) +
                                                sizeof(ModelTablePoint) * static_cast<size_t>(index));
}

uint16_t ModelFaceList::face(int32_t index) const
{
    return read16(file_, first_ + 2 * static_cast<size_t>(index));
}

uint16_t ModelShape::levelCount() const
{
    return head_.levels == 0 ? 0 : read16(file_, byteOf(head_.levels));
}

ModelLevelRecord ModelShape::level(int32_t index) const
{
    return recordAt<ModelLevelRecord>(file_,
                                      byteOf(head_.levels) + 2 + sizeof(ModelLevelRecord) * static_cast<size_t>(index));
}

uint16_t ModelShape::vertexCount() const
{
    return head_.vertices == 0 ? 0 : read16(file_, byteOf(head_.vertices));
}

ModelVertexRecord ModelShape::vertex(int32_t index) const
{
    return recordAt<ModelVertexRecord>(file_, byteOf(head_.vertices) + 2 +
                                                  sizeof(ModelVertexRecord) * static_cast<size_t>(index));
}

uint16_t ModelShape::faceCount() const
{
    return head_.faces == 0 ? 0 : read16(file_, byteOf(head_.faces));
}

std::span<const uint8_t> ModelShape::bytesFrom(uint16_t offset) const
{
    if (offset < kModelOffsetBase || offset - kModelOffsetBase >= file_.size())
    {
        return {};
    }

    return file_.subspan(offset - kModelOffsetBase);
}

ModelFace ModelShape::face(int32_t index) const
{
    ModelFace face;

    face.file_ = file_;
    face.place_ = byteOf(read16(file_, byteOf(head_.faces) + 2 + 2 * static_cast<size_t>(index)));
    face.kind_ = static_cast<ModelFaceKind>(file_[face.place_]);

    return face;
}

uint16_t ModelShape::sideCount() const
{
    return head_.sides == 0 ? 0 : read16(file_, byteOf(head_.sides));
}

ModelSideRecord ModelShape::side(int32_t index) const
{
    return recordAt<ModelSideRecord>(file_,
                                     byteOf(head_.sides) + 2 + sizeof(ModelSideRecord) * static_cast<size_t>(index));
}

ModelFaceList ModelShape::sideFaces(int32_t index) const
{
    ModelFaceList list;

    list.file_ = file_;

    const size_t at = byteOf(side(index).faces);

    list.count_ = read16(file_, at);
    list.first_ = at + 2;

    return list;
}

ModelShadowHead ModelShape::shadow() const
{
    return recordAt<ModelShadowHead>(file_, byteOf(head_.shadow));
}

ModelFaceList ModelShape::shadowFaces() const
{
    ModelFaceList list;

    list.file_ = file_;
    list.count_ = shadow().faceCount;
    list.first_ = byteOf(head_.shadow) + sizeof(ModelShadowHead);

    return list;
}

uint16_t ModelShape::colourCount() const
{
    return head_.colours == 0 ? 0 : read16(file_, byteOf(head_.colours));
}

uint16_t ModelShape::colour(int32_t index) const
{
    return read16(file_, byteOf(head_.colours) + 2 + 2 * static_cast<size_t>(index));
}

ModelShape ModelShape::nested(uint16_t reference) const
{
    ModelShape shape;

    shape.file_ = file_;
    shape.place_ = byteOf(reference);
    shape.head_ = recordAt<ModelHeadRecord>(file_, shape.place_);

    return shape;
}

ModelCommandTable ModelShape::commandTable(uint16_t offset) const
{
    ModelCommandTable table;

    table.file_ = file_;
    table.place_ = byteOf(offset);

    return table;
}

ModelError Model::open(std::span<const uint8_t> file)
{
    *this = Model();

    ModelChecker checker(file);
    const ModelError error = checker.check(0, 0);

    if (error != ModelError::None)
    {
        badOffset_ = checker.badOffset();
        return error;
    }

    nestedVisits_ = checker.visits();
    root_.file_ = file;
    root_.place_ = 0;
    root_.head_ = recordAt<ModelHeadRecord>(file, 0);

    return ModelError::None;
}

} // namespace reborn::data
