// data's models and symbols on files written here: a model with every table, face kind, a part with its commands and
// table and a nested model read whole; every damaged case refused with its reason and place; every byte changed and
// every length cut: refused or read, never past the bytes; the nesting's limits. Every platform. The game's own:
// PictureDataGameTests.cpp (the desktop, with the game).
#include "data/Model.h"
#include "data/Symbol.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <span>

using namespace reborn::data;

namespace
{
// A model's bytes, written with the offsets of the format (a byte's offset is the byte + 4).
class ModelBytes
{
public:
    static constexpr size_t kCapacity = 8192;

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

    // The offset of the next byte.
    uint16_t here() const
    {
        return static_cast<uint16_t>(size_ + kModelOffsetBase);
    }

    // A head with every table offset 0 (set later with set16 at place + the field's offset); returns its place.
    size_t head(uint16_t size, int16_t shift)
    {
        const size_t place = size_;

        u8(0x2E);
        u8(0x1F);
        u8(0);
        u16(size);
        u16(3000);
        u8(0x19); // byte 7
        u8(0);
        u16(static_cast<uint16_t>(shift));

        for (int i = 0; i < 4 + 12; ++i)
        {
            u8(0);
        }

        return place;
    }

private:
    std::array<uint8_t, kCapacity> data_{};
    size_t size_ = 0;
};

// Static: a Symbian thread's stack should not carry the bytes.
ModelBytes g_bytes;
ModelBytes g_copy;

void copyBytes()
{
    g_copy.clear();

    for (const uint8_t b : g_bytes.bytes())
    {
        g_copy.u8(b);
    }
}

// The places of the sample's parts.
struct SamplePlaces
{
    size_t levels = 0;
    size_t vertices = 0;
    size_t faces = 0;
    std::array<size_t, 5> face{};
    std::array<size_t, 5> corners{};
    size_t table = 0;
    size_t nested = 0;
    size_t nestedFace = 0;
    size_t sides = 0;
    size_t sideList = 0;
    size_t shadow = 0;
    size_t colours = 0;
};

// A model of 5 vertices, 2 levels, 5 faces (a polygon, a patterned polygon, a line, a smooth detail polygon, a part
// with a table command and a nested model of a lights face), a side, a shadow and 3 colours.
SamplePlaces writeSample()
{
    SamplePlaces p;

    g_bytes.clear();

    const size_t root = g_bytes.head(607, 0);

    p.levels = g_bytes.size();
    g_bytes.set16(root + 0xF, g_bytes.here());
    g_bytes.u16(2);

    for (const std::array<uint16_t, 4> level : {std::array<uint16_t, 4>{3000, 5, 5, 5}, {1000, 2, 2, 4}})
    {
        g_bytes.u16(level[0]);
        g_bytes.u8(level[1]);
        g_bytes.u16(level[2]);
        g_bytes.u16(level[3]);
    }

    p.vertices = g_bytes.size();
    g_bytes.set16(root + 0x11, g_bytes.here());
    g_bytes.u16(5);

    for (const std::array<int16_t, 3> v :
         {std::array<int16_t, 3>{0, 0, 0}, {100, 0, 0}, {0, 100, 0}, {0, 0, 100}, {10, -20, 30}})
    {
        for (const int16_t c : v)
        {
            g_bytes.u16(static_cast<uint16_t>(c));
        }
    }

    // The corner lists.
    const std::array<std::array<uint16_t, 5>, 4> cornerLists{
        {{3, 0, 1, 2, 0}, {4, 0, 1, 2, 3}, {2, 3, 4, 0, 0}, {4, 0, 1, 2, 2}}};

    for (size_t i = 0; i < cornerLists.size(); ++i)
    {
        p.corners[i] = g_bytes.size();

        for (uint16_t k = 1; k <= cornerLists[i][0]; ++k)
        {
            g_bytes.u16(cornerLists[i][k]);
        }
    }

    // The faces.
    p.face[0] = g_bytes.size();
    g_bytes.u8(2);
    g_bytes.u16(3);
    g_bytes.u16(static_cast<uint32_t>(p.corners[0] + kModelOffsetBase));
    g_bytes.u16(0x4123);
    g_bytes.u16(0xFFFF);

    for (const int16_t n : std::array<int16_t, 3>{0, 0x4000, 0})
    {
        g_bytes.u16(static_cast<uint16_t>(n));
    }

    p.face[1] = g_bytes.size();
    g_bytes.u8(3);
    g_bytes.u16(4);
    g_bytes.u16(static_cast<uint32_t>(p.corners[1] + kModelOffsetBase));
    g_bytes.u16(1);
    g_bytes.u16(0xFFFF);
    g_bytes.u16(2);
    g_bytes.u16(8);
    p.face[2] = g_bytes.size();
    g_bytes.u8(0);
    g_bytes.u16(2);
    g_bytes.u16(static_cast<uint32_t>(p.corners[2] + kModelOffsetBase));
    g_bytes.u16(5);
    p.face[3] = g_bytes.size();
    g_bytes.u8(4);
    g_bytes.u16(4);
    g_bytes.u16(static_cast<uint32_t>(p.corners[3] + kModelOffsetBase));
    g_bytes.u16(0x8001);
    g_bytes.u16(0xC002);

    for (const int16_t n : std::array<int16_t, 3>{0x4000, 0, 0})
    {
        g_bytes.u16(static_cast<uint16_t>(n));
    }

    p.face[4] = g_bytes.size();
    g_bytes.u8(0x10);
    g_bytes.u16(0); // the nested model's offset, set below
    g_bytes.u16(0x8012);

    for (const int16_t n : std::array<int16_t, 3>{1, -2, 3})
    {
        g_bytes.u16(static_cast<uint16_t>(n));
    }

    g_bytes.u16(2);
    g_bytes.u16(0x020A); // roll by a table's value
    g_bytes.u16(0);      // the table's offset, set below
    g_bytes.u16(0x0085); // scale, axis 2 flipped
    g_bytes.u16(0x2000);

    p.table = g_bytes.size();
    g_bytes.set16(p.face[4] + 0xD + 2, g_bytes.here());
    g_bytes.u16(0x8003);
    g_bytes.u16(2);

    for (const int16_t n : std::array<int16_t, 4>{0, 0, 100, 0x1000})
    {
        g_bytes.u16(static_cast<uint16_t>(n));
    }

    p.faces = g_bytes.size();
    g_bytes.set16(root + 0x13, g_bytes.here());
    g_bytes.u16(5);

    for (const size_t face : p.face)
    {
        g_bytes.u16(static_cast<uint32_t>(face + kModelOffsetBase));
    }

    // The nested model: 3 vertices and a lights face.
    p.nested = g_bytes.head(40, 1);
    g_bytes.set16(p.face[4] + 1, static_cast<uint32_t>(p.nested + kModelOffsetBase));
    g_bytes.set16(p.nested + 0x11, g_bytes.here());
    g_bytes.u16(3);

    for (int i = 0; i < 9; ++i)
    {
        g_bytes.u16(static_cast<uint32_t>(i));
    }

    const size_t nestedCorners = g_bytes.size();

    for (const uint16_t c : std::array<uint16_t, 3>{0, 1, 2})
    {
        g_bytes.u16(c);
    }

    p.nestedFace = g_bytes.size();
    g_bytes.u8(6);
    g_bytes.u16(3);
    g_bytes.u16(static_cast<uint32_t>(nestedCorners + kModelOffsetBase));
    g_bytes.u16(0x8002);
    g_bytes.set16(p.nested + 0x13, g_bytes.here());
    g_bytes.u16(1);
    g_bytes.u16(static_cast<uint32_t>(p.nestedFace + kModelOffsetBase));

    // A side and its face list, the shadow, the colours.
    p.sideList = g_bytes.size();
    g_bytes.u16(2);
    g_bytes.u16(0);
    g_bytes.u16(3);
    p.sides = g_bytes.size();
    g_bytes.set16(root + 0x15, g_bytes.here());
    g_bytes.u16(1);

    for (const int16_t n : std::array<int16_t, 3>{0, 0, 0x4000})
    {
        g_bytes.u16(static_cast<uint16_t>(n));
    }

    g_bytes.u16(static_cast<uint32_t>(p.sideList + kModelOffsetBase));
    p.shadow = g_bytes.size();
    g_bytes.set16(root + 0x17, g_bytes.here());
    g_bytes.u16(2000);
    g_bytes.u16(1);
    g_bytes.u16(3);
    g_bytes.u16(0);
    p.colours = g_bytes.size();
    g_bytes.set16(root + 0x19, g_bytes.here());
    g_bytes.u16(3);

    for (const uint16_t c : std::array<uint16_t, 3>{0x0010, 0x0201, 0xFFFF})
    {
        g_bytes.u16(c);
    }

    return p;
}

// Reads everything of an opened model (and its nested ones), as the drawing would; a read past the bytes would fault
// in the span's checks.
int32_t walk(const ModelShape& shape, int32_t depth)
{
    int32_t sum = 0;

    for (int32_t i = 0; i < shape.levelCount(); ++i)
    {
        sum += shape.level(i).faceCount;
    }

    for (int32_t i = 0; i < shape.vertexCount(); ++i)
    {
        sum += shape.vertex(i).x;
    }

    for (int32_t i = 0; i < shape.faceCount(); ++i)
    {
        const ModelFace face = shape.face(i);

        switch (face.kind())
        {
        case ModelFaceKind::Line:
        case ModelFaceKind::Loop:
        case ModelFaceKind::Lights:
            sum += face.line().colour;
            break;

        case ModelFaceKind::Polygon:
        case ModelFaceKind::Detail:
            sum += face.polygon().normal[1] + (face.smooth() ? 1 : 0);
            break;

        case ModelFaceKind::Patterned:
            sum += face.patterned().pattern;
            break;

        case ModelFaceKind::PartModel:
        case ModelFaceKind::PartKind:
        case ModelFaceKind::PartSlotKind:
        {
            const ModelPartRecord part = face.part();

            for (int32_t c = 0; c < part.commandCount; ++c)
            {
                const ModelCommandRecord command = face.command(c);

                if ((command.word & kModelCommandSource) == static_cast<uint16_t>(ModelCommandSource::Table))
                {
                    const ModelCommandTable table = shape.commandTable(command.argument);

                    for (int32_t k = 0; k < table.head().count; ++k)
                    {
                        sum += table.point(k).y;
                    }
                }
            }

            if (face.kind() == ModelFaceKind::PartModel && part.reference != 0 && depth < kModelMaxNesting)
            {
                sum += walk(shape.nested(part.reference), depth + 1);
            }

            continue;
        }

        default:
            continue;
        }

        for (int32_t k = 0; k < face.cornerCount(); ++k)
        {
            sum += shape.vertex(face.corner(k)).y;
        }
    }

    for (int32_t i = 0; i < shape.sideCount(); ++i)
    {
        const ModelFaceList list = shape.sideFaces(i);

        for (int32_t k = 0; k < list.count(); ++k)
        {
            sum += list.face(k);
        }
    }

    if (shape.hasShadow())
    {
        const ModelFaceList list = shape.shadowFaces();

        for (int32_t k = 0; k < list.count(); ++k)
        {
            sum += shape.face(list.face(k)).cornerCount();
        }
    }

    for (int32_t i = 0; i < shape.colourCount(); ++i)
    {
        sum += shape.colour(i);
    }

    return sum;
}

ModelError openModel(std::span<const uint8_t> bytes, size_t* bad = nullptr)
{
    Model model;
    const ModelError error = model.open(bytes);

    if (bad != nullptr)
    {
        *bad = model.badOffset();
    }

    return error;
}
} // namespace

TEST_CASE("models: a model with every table, face kind, part and a nested model reads whole")
{
    const SamplePlaces p = writeSample();
    Model model;

    REQUIRE(model.open(g_bytes.bytes()) == ModelError::None);
    CHECK(model.nestedVisits() == 1);

    const ModelShape& root = model.root();

    CHECK(root.place() == 0);
    CHECK(root.head().size == 607);
    CHECK(root.head().shapeFlags == 0x19);
    CHECK(root.head().shift == 0);

    REQUIRE(root.levelCount() == 2);
    CHECK(root.level(0).distance == 3000);
    CHECK(root.level(0).flags == (kModelLevelDetail | kModelLevelLit));
    CHECK(root.level(1).flags == kModelLevelLines);
    CHECK(root.level(1).faceCount == 2);
    CHECK(root.level(1).vertexCount == 4);

    REQUIRE(root.vertexCount() == 5);
    CHECK(root.vertex(4).x == 10);
    CHECK(root.vertex(4).y == -20);
    CHECK(root.vertex(4).z == 30);

    REQUIRE(root.faceCount() == 5);

    const ModelFace polygon = root.face(0);

    CHECK(polygon.kind() == ModelFaceKind::Polygon);
    CHECK(polygon.place() == p.face[0]);
    CHECK(polygon.cornerCount() == 3);
    CHECK(polygon.corner(2) == 2);
    CHECK(polygon.polygon().colour == 0x4123);
    CHECK(polygon.polygon().backColour == kModelColourNone);
    CHECK(polygon.polygon().normal[1] == 0x4000);
    CHECK_FALSE(polygon.smooth());

    const ModelFace patterned = root.face(1);

    CHECK(patterned.kind() == ModelFaceKind::Patterned);
    CHECK(patterned.patterned().secondColour == 0xFFFF);
    CHECK(patterned.patterned().outlineColour == 2);
    CHECK(patterned.patterned().pattern == 8);
    CHECK_FALSE(patterned.smooth());

    const ModelFace line = root.face(2);

    CHECK(line.kind() == ModelFaceKind::Line);
    CHECK(line.line().colour == 5);
    CHECK(line.corner(1) == 4);

    const ModelFace detail = root.face(3);

    CHECK(detail.kind() == ModelFaceKind::Detail);
    CHECK(detail.smooth());
    CHECK(detail.polygon().backColour == 0xC002);

    const ModelFace part = root.face(4);

    CHECK(part.kind() == ModelFaceKind::PartModel);

    const ModelPartRecord record = part.part();

    CHECK(size_t{record.reference} == p.nested + kModelOffsetBase);
    CHECK(record.visibility == 0x8012);
    CHECK(record.pivot[1] == -2);
    REQUIRE(record.commandCount == 2);
    CHECK((part.command(0).word & kModelCommandSource) == static_cast<uint16_t>(ModelCommandSource::Table));
    CHECK((part.command(0).word & kModelCommandOperation) == 0xA);
    CHECK((part.command(1).word & kModelCommandFlip2) != 0);
    CHECK(part.command(1).argument == 0x2000);

    const ModelCommandTable table = root.commandTable(part.command(0).argument);

    CHECK(table.head().slot == 0x8003);
    REQUIRE(table.head().count == 2);
    CHECK(table.point(1).x == 100);
    CHECK(table.point(1).y == 0x1000);

    const ModelShape nested = root.nested(record.reference);

    CHECK(nested.place() == p.nested);
    CHECK(nested.head().size == 40);
    CHECK(nested.head().shift == 1);
    CHECK(nested.levelCount() == 0);
    REQUIRE(nested.vertexCount() == 3);
    CHECK(nested.vertex(2).z == 8);
    REQUIRE(nested.faceCount() == 1);
    CHECK(nested.face(0).kind() == ModelFaceKind::Lights);
    CHECK(nested.face(0).line().colour == 0x8002);
    CHECK(nested.sideCount() == 0);
    CHECK_FALSE(nested.hasShadow());
    CHECK(nested.colourCount() == 0);

    REQUIRE(root.sideCount() == 1);
    CHECK(root.side(0).normal[2] == 0x4000);

    const ModelFaceList side = root.sideFaces(0);

    REQUIRE(side.count() == 2);
    CHECK(side.face(1) == 3);
    REQUIRE(root.hasShadow());
    CHECK(root.shadow().distance == 2000);
    CHECK(root.shadow().vertexCount == 3);
    REQUIRE(root.shadowFaces().count() == 1);
    CHECK(root.shadowFaces().face(0) == 0);
    REQUIRE(root.colourCount() == 3);
    CHECK(root.colour(1) == 0x0201);
    CHECK(walk(root, 0) != 0);

    // A model with no tables at all reads (nothing to draw).
    g_bytes.clear();
    g_bytes.head(1, 0);
    REQUIRE(model.open(g_bytes.bytes()) == ModelError::None);
    CHECK(model.root().faceCount() == 0);
    CHECK(model.root().vertexCount() == 0);
    CHECK(model.root().levelCount() == 0);
}

TEST_CASE("models: a damaged model is refused with its reason and place")
{
    const SamplePlaces p = writeSample();

    copyBytes();

    auto reset = []
    {
        g_bytes.clear();

        for (const uint8_t b : g_copy.bytes())
        {
            g_bytes.u8(b);
        }
    };

    size_t bad = 0;

    auto error = [&](size_t at, uint32_t value)
    {
        reset();
        g_bytes.set16(at, value);

        return openModel(g_bytes.bytes(), &bad);
    };

    const uint32_t past = static_cast<uint32_t>(g_copy.size() + kModelOffsetBase);

    CHECK(openModel(g_copy.first(0x1A), &bad) == ModelError::HeadCutShort);
    CHECK(bad == 0);
    CHECK(error(0x11, 2) == ModelError::BadOffset);
    CHECK(error(0x11, past) == ModelError::TableCutShort);
    CHECK(error(0x11, past - 1) == ModelError::TableCutShort); // the count's second byte past the end
    CHECK(error(p.vertices, 0x8000) == ModelError::Count);
    CHECK(bad == p.vertices);
    CHECK(error(p.vertices, 0x7FFF) == ModelError::TableCutShort);
    CHECK(error(p.levels, 0x4000) == ModelError::TableCutShort);
    CHECK(error(p.levels + 2 + 3, 6) == ModelError::Levels); // a level of 6 faces
    CHECK(bad == p.levels + 2);
    CHECK(error(p.levels + 2 + 5, 6) == ModelError::Levels); // of 6 vertices
    CHECK(error(p.faces, 0x7FFF) == ModelError::TableCutShort);
    CHECK(error(p.faces + 2, 3) == ModelError::BadOffset);
    CHECK(bad == p.faces + 2);
    CHECK(error(p.faces + 2, past) == ModelError::FaceCutShort);
    CHECK(error(p.faces + 2, past - 6) == ModelError::FaceCutShort); // a polygon cut short
    CHECK(error(p.face[0] + 1, 0x7FFF) == ModelError::FaceCutShort); // its corners past the end
    CHECK(bad == p.face[0]);
    CHECK(error(p.face[0] + 1, 0x8000) == ModelError::Count);
    CHECK(error(p.face[0] + 3, 1) == ModelError::FaceCutShort);
    CHECK(error(p.corners[0] + 2, 5) == ModelError::Corner);
    CHECK(bad == p.face[0]);
    CHECK(error(p.corners[2] + 2, 0xFFFF) == ModelError::Corner);

    // The smooth polygon's normal is the vertex after its corner: corner 4 of 5 vertices reads vertex 5.
    CHECK(error(p.corners[3], 4) == ModelError::Corner);
    CHECK(error(p.corners[3] + 6, 4) == ModelError::None); // not smooth any more: vertex 4 alone

    // The part: its commands past the end, its table past the end or of no points, its model nested in itself.
    CHECK(error(p.face[4] + 0xB, 0x4000) == ModelError::FaceCutShort);
    CHECK(error(p.face[4] + 0xB, 0x8000) == ModelError::Count);
    CHECK(error(p.face[4] + 0xD + 2, past) == ModelError::CommandTable);
    CHECK(bad == p.face[4]);
    CHECK(error(p.face[4] + 0xD + 2, 1) == ModelError::CommandTable);
    CHECK(error(p.table + 2, 0) == ModelError::CommandTable);
    CHECK(bad == p.table);
    CHECK(error(p.table + 2, 0x4000) == ModelError::CommandTable);
    CHECK(error(p.face[4] + 1, kModelOffsetBase) == ModelError::Nesting); // the root itself
    CHECK(bad == p.face[4]);
    CHECK(error(p.face[4] + 1, 2) == ModelError::BadOffset);
    CHECK(error(p.face[4] + 1, past - 4) == ModelError::HeadCutShort);
    CHECK(error(p.face[4] + 1, 0) == ModelError::None); // a part of no model is not drawn
    CHECK(error(p.face[4], 0x11) == ModelError::None);  // an object kind's model: the kind is not checked here

    // A face kind the drawing passes over.
    CHECK(error(p.face[2], 0x7) == ModelError::None);

    // The nested model's own damage.
    CHECK(error(p.nested + 0x11, past) == ModelError::TableCutShort);

    // The sides, the shadow, the colours.
    CHECK(error(p.sides, 0x4000) == ModelError::TableCutShort);
    CHECK(error(p.sides + 2 + 6, past) == ModelError::SideFaces);
    CHECK(bad == p.sides + 2);
    CHECK(error(p.sides + 2 + 6, 1) == ModelError::SideFaces);
    CHECK(error(p.sideList, 0x4000) == ModelError::SideFaces);
    CHECK(error(p.sideList, 0x8000) == ModelError::Count);
    CHECK(error(p.sideList + 2, 9) == ModelError::None); // a face number past the faces is passed over
    CHECK(error(0x17, past - 2) == ModelError::TableCutShort);
    CHECK(error(0x17, 3) == ModelError::BadOffset);
    CHECK(error(p.shadow + 2, 0x4000) == ModelError::TableCutShort);
    CHECK(error(p.shadow + 2, 0x8000) == ModelError::Count);
    CHECK(error(p.shadow + 4, 6) == ModelError::Shadow);
    CHECK(bad == p.shadow);
    CHECK(error(p.shadow + 6, 5) == ModelError::Shadow);
    CHECK(error(p.colours, 4) == ModelError::TableCutShort);

    // Every error has its words.
    for (uint8_t e = 0; e <= static_cast<uint8_t>(ModelError::Nesting); ++e)
    {
        CHECK(modelErrorText(static_cast<ModelError>(e)) != "an unknown error");
    }
}

TEST_CASE("models: every length cut and every byte changed: refused or read, never past the bytes")
{
    writeSample();
    copyBytes();

    for (size_t size = 0; size < g_copy.size(); ++size)
    {
        // The colours' table is the last: any cut leaves a table past the end.
        CHECK(openModel(g_copy.first(size)) != ModelError::None);
    }

    size_t opened = 0;

    for (size_t at = 0; at < g_copy.size(); ++at)
    {
        for (const uint8_t flip : {uint8_t{0x01}, uint8_t{0x80}, uint8_t{0xFF}})
        {
            g_bytes.at(at) = static_cast<uint8_t>(g_copy.bytes()[at] ^ flip);

            Model model;

            if (model.open(g_bytes.bytes()) == ModelError::None)
            {
                ++opened;
                walk(model.root(), 0);
            }

            g_bytes.at(at) = g_copy.bytes()[at];
        }
    }

    CHECK(opened > 0); // a changed colour or normal still reads
}

TEST_CASE("models: the nesting's limits")
{
    // A chain of nested models, each with two parts naming the next: `levels` deep, 2 + 4 + ... visits.
    auto chain = [](int32_t levels)
    {
        g_bytes.clear();

        std::array<size_t, 40> heads{};

        for (int32_t i = 0; i <= levels; ++i)
        {
            heads[static_cast<size_t>(i)] = g_bytes.head(10, 0);
        }

        for (int32_t i = 0; i < levels; ++i)
        {
            const size_t head = heads[static_cast<size_t>(i)];
            std::array<size_t, 2> parts{};

            for (size_t& part : parts)
            {
                part = g_bytes.size();
                g_bytes.u8(0x10);
                g_bytes.u16(static_cast<uint32_t>(heads[static_cast<size_t>(i) + 1] + kModelOffsetBase));

                for (int k = 0; k < 5; ++k)
                {
                    g_bytes.u16(0);
                }
            }

            g_bytes.set16(head + 0x13, g_bytes.here());
            g_bytes.u16(2);
            g_bytes.u16(static_cast<uint32_t>(parts[0] + kModelOffsetBase));
            g_bytes.u16(static_cast<uint32_t>(parts[1] + kModelOffsetBase));
        }

        Model model;
        const ModelError error = model.open(g_bytes.bytes());

        return std::array<int32_t, 2>{static_cast<int32_t>(error), model.nestedVisits()};
    };

    CHECK(chain(1)[1] == 2);
    CHECK(chain(10)[0] == static_cast<int32_t>(ModelError::None));
    CHECK(chain(10)[1] == 2046);
    CHECK(chain(11)[0] == static_cast<int32_t>(ModelError::None)); // 4094 visits
    CHECK(chain(12)[0] == static_cast<int32_t>(ModelError::Nesting));

    // A chain of single parts: 15 deep reads, 16 is refused.
    auto single = [](int32_t levels)
    {
        g_bytes.clear();

        std::array<size_t, 40> heads{};

        for (int32_t i = 0; i <= levels; ++i)
        {
            heads[static_cast<size_t>(i)] = g_bytes.head(10, 0);
        }

        for (int32_t i = 0; i < levels; ++i)
        {
            const size_t part = g_bytes.size();

            g_bytes.u8(0x10);
            g_bytes.u16(static_cast<uint32_t>(heads[static_cast<size_t>(i) + 1] + kModelOffsetBase));

            for (int k = 0; k < 5; ++k)
            {
                g_bytes.u16(0);
            }

            g_bytes.set16(heads[static_cast<size_t>(i)] + 0x13, g_bytes.here());
            g_bytes.u16(1);
            g_bytes.u16(static_cast<uint32_t>(part + kModelOffsetBase));
        }

        Model model;

        return model.open(g_bytes.bytes());
    };

    CHECK(single(kModelMaxNesting - 1) == ModelError::None);
    CHECK(single(kModelMaxNesting) == ModelError::Nesting);
}

TEST_CASE("symbols: the head, the rows and their order, damaged ones")
{
    // 10 x 2 pixels, 2 bytes a row: the first row's leftmost pixel and its tenth, the second row's second.
    std::array<uint8_t, 14 + 1> bytes{10, 0, 2, 0, 5, 0, 0xFF, 0xFF, 2, 0, 0x80, 0x40, 0x40, 0x00, 0xEE};
    Symbol symbol;

    REQUIRE(symbol.open(bytes) == SymbolError::None);
    CHECK(symbol.head().width == 10);
    CHECK(symbol.rows() == 2);
    CHECK(symbol.head().hotX == 5);
    CHECK(symbol.head().hotY == -1);
    CHECK(symbol.size() == 14);
    CHECK(symbol.pixel(0, 0));
    CHECK_FALSE(symbol.pixel(1, 0));
    CHECK(symbol.pixel(9, 0));
    CHECK(symbol.pixel(1, 1));
    CHECK_FALSE(symbol.pixel(0, 1));

    // In drawing order (bit 15 of the height) the low bit is the leftmost.
    bytes[3] = 0x80;
    REQUIRE(symbol.open(bytes) == SymbolError::None);
    CHECK(symbol.rows() == 2);
    CHECK(symbol.pixel(7, 0));
    CHECK_FALSE(symbol.pixel(0, 0));
    CHECK(symbol.pixel(14, 0));
    bytes[3] = 0;

    CHECK(symbol.open(std::span<const uint8_t>(bytes.data(), 9)) == SymbolError::HeadCutShort);
    CHECK(symbol.open(std::span<const uint8_t>(bytes.data(), 13)) == SymbolError::RowsCutShort);
    bytes[0] = 17; // wider than its 16 bits a row
    CHECK(symbol.open(bytes) == SymbolError::Size);
    bytes[0] = 0xFF;
    bytes[1] = 0xFF; // a width below 0
    CHECK(symbol.open(bytes) == SymbolError::Size);
    bytes[0] = 0;
    bytes[1] = 0;
    bytes[9] = 0x80; // bytes per row below 0
    CHECK(symbol.open(bytes) == SymbolError::Size);

    for (uint8_t e = 0; e <= static_cast<uint8_t>(SymbolError::RowsCutShort); ++e)
    {
        CHECK(symbolErrorText(static_cast<SymbolError>(e)) != "an unknown error");
    }
}
