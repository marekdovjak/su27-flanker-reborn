// The models (*.ssh in SHPLIB.LBB, or in the game folder): a head, the vertices, the faces of each kind, the parts
// with their commands and nested models, the levels of detail, the sides, the shadow and the colours, all found by
// 16-bit offsets that count from 4 bytes before the file's first byte (.claude/docs/models.md). Every part the
// drawing reads is checked when a model is opened, so a damaged model is refused with its reason and where it lies.
// Holds views of the bytes given.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::data
{

#pragma pack(push, 1)

// A model's head (0x1B bytes), the file's first bytes for its own model, a nested model's at its reference. The
// table offsets are 0 when the model has no such table.
struct REBORN_PACKED ModelHeadRecord
{
    uint8_t tag;        // 0x2E in every model of SCE 1.5; not read by the drawing
    uint8_t number;     // not read by the drawing
    uint8_t unused2;    // 0 in every model of SCE 1.5
    uint16_t size;      // the model's size, in its units: half of it is the object's half size
    uint16_t word5;     // not read by the drawing
    uint8_t shapeFlags; // byte 7: copied into the object kind (.claude/docs/data.md "The object kinds")
    uint8_t unused8;
    int16_t shift;               // the vertices are in units of 2^shift of the model's units
    std::array<uint8_t, 4> real; // a 32-bit float; not read by the drawing
    uint16_t levels;             // the levels of detail
    uint16_t vertices;
    uint16_t faces;
    uint16_t sides; // the face lists by the side the eye is on
    uint16_t shadow;
    uint16_t colours;
};

// A level of detail (7 bytes): drawn while the object is nearer than the distance of the level before.
struct REBORN_PACKED ModelLevelRecord
{
    uint16_t distance;
    uint8_t flags; // ModelLevelFlag
    uint16_t faceCount;
    uint16_t vertexCount;
};

// A vertex: x the nose, y up, z the right wing, in the model's units << shift.
struct REBORN_PACKED ModelVertexRecord
{
    int16_t x;
    int16_t y;
    int16_t z;
};

// The head every face of kinds 0..6 starts with: its kind, its corners' count and the offset of their vertex numbers.
struct REBORN_PACKED ModelFaceHead
{
    uint8_t kind;
    uint16_t cornerCount;
    uint16_t corners;
};

// A face of kinds 0, 1 and 6 (lines and lights).
struct REBORN_PACKED ModelLineRecord
{
    ModelFaceHead head;
    uint16_t colour;
};

// A face of kinds 2 and 4 (a polygon with a front and a back colour and its normal).
struct REBORN_PACKED ModelPolygonRecord
{
    ModelFaceHead head;
    uint16_t colour;
    uint16_t backColour;
    int16_t normal[3]; // x, y, z; 0x4000 = 1 (a C array: a std::array in a packed record warns on ARM)
};

// A face of kind 3 (a polygon with a pattern of two colours and an outline).
struct REBORN_PACKED ModelPatternedRecord
{
    ModelFaceHead head;
    uint16_t colour;
    uint16_t secondColour;  // 0xFFFF: the pattern's clear bits transparent
    uint16_t outlineColour; // 0xFFFF: none
    uint16_t pattern;       // the fill pattern's number
};

// A part (kinds 0x10..0x12): a model, an object kind's model or one named by a colour slot, under a transform of its
// own made by its commands. Its commands (ModelCommandRecord) follow.
struct REBORN_PACKED ModelPartRecord
{
    uint8_t kind;
    // Kind 0x10: the nested model's offset (0: the part is not drawn); 0x11: the object kind; 0x12: the colour slot.
    uint16_t reference;
    uint16_t visibility; // 0: always drawn; else a slot's bit that hides the part
    int16_t pivot[3];    // x, y, z
    uint16_t commandCount;
};

// A part's command: a word (bits 0..4 the operation, 5..7 an axis flipped after it, 8..10 where its value comes
// from, 15 the value negated) and its argument.
struct REBORN_PACKED ModelCommandRecord
{
    uint16_t word;
    uint16_t argument;
};

// A command's table (a value from a table, source 0x200): the slot whose value goes in, the count of points, then
// the points (ModelTablePoint).
struct REBORN_PACKED ModelCommandTableHead
{
    uint16_t slot;
    uint16_t count;
};

struct REBORN_PACKED ModelTablePoint
{
    int16_t x;
    int16_t y;
};

// A side (8 bytes): its normal, and the offset of the face list drawn when the eye is most in front of it.
struct REBORN_PACKED ModelSideRecord
{
    std::array<int16_t, 3> normal; // x, y, z
    uint16_t faces;                // a count, then the face numbers
};

// The shadow's head: the distance it is drawn within, its count of faces and of vertices; the face numbers follow.
struct REBORN_PACKED ModelShadowHead
{
    uint16_t distance;
    uint16_t faceCount;
    uint16_t vertexCount;
};

#pragma pack(pop)

static_assert(sizeof(ModelHeadRecord) == 0x1B);
static_assert(offsetof(ModelHeadRecord, tag) == 0x0);
static_assert(offsetof(ModelHeadRecord, number) == 0x1);
static_assert(offsetof(ModelHeadRecord, unused2) == 0x2);
static_assert(offsetof(ModelHeadRecord, size) == 0x3);
static_assert(offsetof(ModelHeadRecord, word5) == 0x5);
static_assert(offsetof(ModelHeadRecord, shapeFlags) == 0x7);
static_assert(offsetof(ModelHeadRecord, unused8) == 0x8);
static_assert(offsetof(ModelHeadRecord, shift) == 0x9);
static_assert(offsetof(ModelHeadRecord, real) == 0xB);
static_assert(offsetof(ModelHeadRecord, levels) == 0xF);
static_assert(offsetof(ModelHeadRecord, vertices) == 0x11);
static_assert(offsetof(ModelHeadRecord, faces) == 0x13);
static_assert(offsetof(ModelHeadRecord, sides) == 0x15);
static_assert(offsetof(ModelHeadRecord, shadow) == 0x17);
static_assert(offsetof(ModelHeadRecord, colours) == 0x19);
static_assert(sizeof(ModelLevelRecord) == 7);
static_assert(offsetof(ModelLevelRecord, distance) == 0);
static_assert(offsetof(ModelLevelRecord, flags) == 2);
static_assert(offsetof(ModelLevelRecord, faceCount) == 3);
static_assert(offsetof(ModelLevelRecord, vertexCount) == 5);
static_assert(sizeof(ModelVertexRecord) == 6);
static_assert(offsetof(ModelVertexRecord, x) == 0);
static_assert(offsetof(ModelVertexRecord, y) == 2);
static_assert(offsetof(ModelVertexRecord, z) == 4);
static_assert(sizeof(ModelFaceHead) == 5);
static_assert(offsetof(ModelFaceHead, kind) == 0);
static_assert(offsetof(ModelFaceHead, cornerCount) == 1);
static_assert(offsetof(ModelFaceHead, corners) == 3);
static_assert(sizeof(ModelLineRecord) == 7);
static_assert(offsetof(ModelLineRecord, colour) == 5);
static_assert(sizeof(ModelPolygonRecord) == 0xF);
static_assert(offsetof(ModelPolygonRecord, colour) == 5);
static_assert(offsetof(ModelPolygonRecord, backColour) == 7);
static_assert(offsetof(ModelPolygonRecord, normal) == 9);
static_assert(sizeof(ModelPatternedRecord) == 0xD);
static_assert(offsetof(ModelPatternedRecord, colour) == 5);
static_assert(offsetof(ModelPatternedRecord, secondColour) == 7);
static_assert(offsetof(ModelPatternedRecord, outlineColour) == 9);
static_assert(offsetof(ModelPatternedRecord, pattern) == 0xB);
static_assert(sizeof(ModelPartRecord) == 0xD);
static_assert(offsetof(ModelPartRecord, kind) == 0);
static_assert(offsetof(ModelPartRecord, reference) == 1);
static_assert(offsetof(ModelPartRecord, visibility) == 3);
static_assert(offsetof(ModelPartRecord, pivot) == 5);
static_assert(offsetof(ModelPartRecord, commandCount) == 0xB);
static_assert(sizeof(ModelCommandRecord) == 4);
static_assert(offsetof(ModelCommandRecord, word) == 0);
static_assert(offsetof(ModelCommandRecord, argument) == 2);
static_assert(sizeof(ModelCommandTableHead) == 4);
static_assert(offsetof(ModelCommandTableHead, slot) == 0);
static_assert(offsetof(ModelCommandTableHead, count) == 2);
static_assert(sizeof(ModelTablePoint) == 4);
static_assert(sizeof(ModelSideRecord) == 8);
static_assert(offsetof(ModelSideRecord, normal) == 0);
static_assert(offsetof(ModelSideRecord, faces) == 6);
static_assert(sizeof(ModelShadowHead) == 6);
static_assert(offsetof(ModelShadowHead, distance) == 0);
static_assert(offsetof(ModelShadowHead, faceCount) == 2);
static_assert(offsetof(ModelShadowHead, vertexCount) == 4);

// A model's offsets count from this many bytes before the file's first byte: offset n is the file's byte n - 4.
inline constexpr uint32_t kModelOffsetBase = 4;
// The nesting of parts' models this reader follows (SCE 1.5's deepest is 6), and the nested models it checks in one
// file, repeats included (SCE 1.5's most is 394): beyond either a model is refused.
inline constexpr int32_t kModelMaxNesting = 16;
inline constexpr int32_t kModelMaxNestedVisits = 4096;

// A face's kind (its first byte). The drawing passes over any other kind.
enum class ModelFaceKind : uint8_t
{
    Line = 0,            // an open polyline (at the levels with ModelLevelFlag::Lines)
    Loop = 1,            // a closed one
    Polygon = 2,         // a polygon with a front and a back colour and its normal
    Patterned = 3,       // a polygon with a pattern of two colours and an outline
    Detail = 4,          // as Polygon, drawn only at the levels with ModelLevelFlag::Detail
    Lights = 6,          // light points, drawn at night
    PartModel = 0x10,    // a part: a model at an offset in this one
    PartKind = 0x11,     // a part: an object kind's model
    PartSlotKind = 0x12, // a part: the object kind a colour slot names
};

// A level's flags. A model without levels draws with Lines | Lit.
enum ModelLevelFlag : uint8_t
{
    kModelLevelDetail = 1, // the faces of kind Detail too
    kModelLevelLines = 2,  // the lines and the patterned faces' outlines
    kModelLevelLit = 4,    // the lit colours shaded by their normals
};

// A part command's word: the operation (bits 0..4), the axes flipped after it, the source of its value, the negation.
enum ModelCommandBits : uint16_t
{
    kModelCommandOperation = 0x1F,
    kModelCommandFlip0 = 0x20,
    kModelCommandFlip1 = 0x40,
    kModelCommandFlip2 = 0x80,
    kModelCommandSource = 0x700,
    kModelCommandNegate = 0x8000,
};

// A command's source (its word & kModelCommandSource).
enum class ModelCommandSource : uint16_t
{
    Argument = 0,    // the argument itself
    Slot = 0x100,    // a slot (bit 15 of the argument: the scene's, else the model's colours), its low 6 bits
    Table = 0x200,   // a table at the argument's offset: a slot's value scaled or interpolated
    Random = 0x300,  // the drawing's random number below the argument
    Colours = 0x400, // the colours moved on by the argument's low 6 bits; the value kept
};

// A colour word's bits (a face's colour).
enum ModelColourBits : uint16_t
{
    kModelColourIndexed = 0x8000, // bits 0..13 index a slot: of the scene with bit 14, else the model's colours
    kModelColourScene = 0x4000,
    kModelColourNone = 0xFFFF, // a face of this colour is not drawn
};

enum class ModelError : uint8_t
{
    None,
    HeadCutShort,  // a model's head runs past the file
    BadOffset,     // a table's offset lies before the file (below 4)
    TableCutShort, // a table (levels, vertices, faces, sides, shadow, colours) runs past the file
    Count,         // a count above 0x7FFF (the drawing counts in 16 signed bits)
    Levels,        // a level names more faces or vertices than the model has
    FaceCutShort,  // a face, its corners or a part's commands run past the file
    Corner,        // a corner names no vertex of the model (a smooth polygon's corner also the vertex after it)
    CommandTable,  // a command's table past the file, or with no points
    SideFaces,     // a side's face list runs past the file
    Shadow,        // the shadow names a face or more vertices than the model has
    Nesting,       // a part's model nests in itself, deeper than kModelMaxNesting, or too many nested models
};

std::string_view modelErrorText(ModelError error);

// The bytes of a model's file and a model in it: the file's own or a nested part's.
class ModelShape;

// A face of a checked model: its kind and its fields, read where the drawing reads them.
class ModelFace
{
public:
    ModelFaceKind kind() const
    {
        return kind_;
    }

    // Where the face lies in the file.
    size_t place() const
    {
        return place_;
    }

    // The kinds 0..6.
    uint16_t cornerCount() const;
    uint16_t corner(int32_t index) const; // index < cornerCount()
    // A polygon (kinds 2 and 4) whose last corner repeats the one before (3 corners or more): smooth, a colour per
    // corner, each corner's normal the vertex after its own.
    bool smooth() const;
    ModelLineRecord line() const;           // kinds 0, 1, 6
    ModelPolygonRecord polygon() const;     // kinds 2, 4
    ModelPatternedRecord patterned() const; // kind 3
    // The kinds 0x10..0x12.
    ModelPartRecord part() const;
    ModelCommandRecord command(int32_t index) const; // index < part().commandCount

private:
    friend class ModelShape;
    std::span<const uint8_t> file_;
    size_t place_ = 0;
    ModelFaceKind kind_ = ModelFaceKind::Line;
};

// A command's table of a checked model.
class ModelCommandTable
{
public:
    ModelCommandTableHead head() const;
    ModelTablePoint point(int32_t index) const; // index < head().count

private:
    friend class ModelShape;
    std::span<const uint8_t> file_;
    size_t place_ = 0;
};

// A list of face numbers (a side's, the shadow's).
class ModelFaceList
{
public:
    uint16_t count() const
    {
        return count_;
    }

    uint16_t face(int32_t index) const; // index < count()

private:
    friend class ModelShape;
    std::span<const uint8_t> file_;
    size_t first_ = 0;
    uint16_t count_ = 0;
};

class ModelShape
{
public:
    const ModelHeadRecord& head() const
    {
        return head_;
    }

    // Where the head lies in the file.
    size_t place() const
    {
        return place_;
    }

    uint16_t levelCount() const;
    ModelLevelRecord level(int32_t index) const; // index < levelCount()
    uint16_t vertexCount() const;
    ModelVertexRecord vertex(int32_t index) const; // index < vertexCount()
    uint16_t faceCount() const;
    ModelFace face(int32_t index) const; // index < faceCount()
    uint16_t sideCount() const;
    ModelSideRecord side(int32_t index) const; // index < sideCount()
    ModelFaceList sideFaces(int32_t index) const;

    bool hasShadow() const
    {
        return head_.shadow != 0;
    }

    ModelShadowHead shadow() const; // hasShadow()
    ModelFaceList shadowFaces() const;
    uint16_t colourCount() const;
    uint16_t colour(int32_t index) const; // index < colourCount()

    // A part's nested model (a ModelPartRecord of kind 0x10 with a reference not 0).
    ModelShape nested(uint16_t reference) const;
    // A command's table (a command whose source is Table).
    ModelCommandTable commandTable(uint16_t offset) const;
    // The file's bytes from an offset of its tables (counted from 4 bytes before the file) to its end, as the
    // original reads on past a table; empty when the offset lies outside the file.
    std::span<const uint8_t> bytesFrom(uint16_t offset) const;

private:
    friend class Model;
    std::span<const uint8_t> file_;
    size_t place_ = 0;
    ModelHeadRecord head_{};
};

// A model's file, checked by open: every table, face, corner, part, command table, side and shadow the drawing reads
// lies in the file, every nested model too.
class Model
{
public:
    // The file's bytes; on an error badOffset() is where the faulty part starts. The bytes must live while it is used.
    ModelError open(std::span<const uint8_t> file);

    const ModelShape& root() const
    {
        return root_;
    }

    size_t badOffset() const
    {
        return badOffset_;
    }

    // The nested models checked, repeats included.
    int32_t nestedVisits() const
    {
        return nestedVisits_;
    }

private:
    ModelShape root_;
    size_t badOffset_ = 0;
    int32_t nestedVisits_ = 0;
};

} // namespace reborn::data
