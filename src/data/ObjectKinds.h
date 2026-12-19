// The kinds of objects: shplib.bin of SHPLIB.LBB, a record per kind with its model's name, its box and the kind's
// numbers, kept for every kind whose model is found (.claude/docs/data.md "The object kinds"). Reads the bytes
// given; the models are found by the caller (ShapeLookup), as the original's loader finds them.
#pragma once

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::data
{

#pragma pack(push, 1)

// A record of shplib.bin (0x1D bytes).
struct REBORN_PACKED ShapeListRecord
{
    std::array<char, 9> name; // the model's name without its extension, up to its first 0 byte
    int16_t halfLength;       // the kind's box, in the model's units
    int16_t halfHeight;
    int16_t halfWidth;
    int16_t radius;       // metres
    int16_t height;       // the centre above the ground, in 1/4 m
    int16_t drawDistance; // farther than it the object is not drawn
    uint16_t flags;       // copied into an object's flags
    int16_t health;       // an object's health at the start
    uint8_t unused;
    uint8_t shapeFlags; // the model's byte 7 takes its place
    uint16_t wreck;     // the kind it becomes when destroyed; 0: it goes
};

#pragma pack(pop)

static_assert(sizeof(ShapeListRecord) == 0x1D);
static_assert(offsetof(ShapeListRecord, halfLength) == 0x09);
static_assert(offsetof(ShapeListRecord, halfHeight) == 0x0B);
static_assert(offsetof(ShapeListRecord, halfWidth) == 0x0D);
static_assert(offsetof(ShapeListRecord, radius) == 0x0F);
static_assert(offsetof(ShapeListRecord, height) == 0x11);
static_assert(offsetof(ShapeListRecord, drawDistance) == 0x13);
static_assert(offsetof(ShapeListRecord, flags) == 0x15);
static_assert(offsetof(ShapeListRecord, health) == 0x17);
static_assert(offsetof(ShapeListRecord, unused) == 0x19);
static_assert(offsetof(ShapeListRecord, shapeFlags) == 0x1A);
static_assert(offsetof(ShapeListRecord, wreck) == 0x1B);

// The shape list's file in SHPLIB.LBB, and the extension a model's name gets.
inline constexpr std::string_view kShapeListName = "shplib.bin";
inline constexpr std::string_view kShapeExtension = ".ssh";

// The kinds the original keeps: kind 0 is empty, record n of the list is kind n + 1.
inline constexpr size_t kObjectKinds = 363;

// The flags of an object kind that the original reads as such (ObjectKind.flags; bits 11..15 mean other things in an
// object's flags).
inline constexpr uint16_t kKindOwnBits = 0xF800;
// Of those, a cell object's detail level (>> 12): the cells keep an object of the kind while it is not above the
// object detail (.claude/docs/map.md "The cells' objects").
inline constexpr uint16_t kKindDetailBits = 0x3000;

struct ObjectKind
{
    bool hasShape = false; // its model was found: the kind is kept, else every number is 0
    int16_t radius = 0;
    int16_t height = 0;
    int16_t drawDistance = 0;
    uint16_t flags = 0;
    int16_t health = 0;
    uint8_t shapeFlags = 0; // the model's byte 7
    uint16_t wreck = 0;
    int16_t halfLength = 0;
    int16_t halfHeight = 0;
    int16_t halfWidth = 0;
};

using ObjectKindTable = std::array<ObjectKind, kObjectKinds>;

// A model's file, as the original's loader finds it (the libraries in their slots, then the game folder).
class ShapeLookup
{
public:
    enum class Result : uint8_t
    {
        Found,   // byte7 holds its byte 7
        Missing, // in no library and not in the folder: the kind stays empty
        Damaged, // its CRC is wrong or it is shorter than 8 bytes (the original's fatal error 5)
    };
    // The model of the name (with its extension).
    virtual Result find(std::string_view fileName, uint8_t& byte7) = 0;

protected:
    ~ShapeLookup() = default;
};

enum class ObjectKindsError : uint8_t
{
    None,
    CutShort,     // the list ends inside a record, or without the 0 byte that ends it
    NameTooLong,  // a model's name without its 0 byte in its 9 bytes
    ShapeDamaged, // a model the lookup found damaged (badRecord names it)
};

std::string_view objectKindsErrorText(ObjectKindsError error);

struct ObjectKindsResult
{
    ObjectKindsError error = ObjectKindsError::None;
    size_t badRecord = 0; // the record (from 0) of an error
    size_t records = 0;   // the records read
    size_t kept = 0;      // the kinds whose model was found
};

// Every kind from shplib.bin's bytes: the records until one starting with a 0 byte, at most kinds 1..362; a kind is
// kept when the lookup finds its model (its name with ".ssh" when the name has no extension). The table is cleared
// first.
ObjectKindsResult readObjectKinds(std::span<const uint8_t> shapeList, ShapeLookup& lookup, ObjectKindTable& kinds);

} // namespace reborn::data
