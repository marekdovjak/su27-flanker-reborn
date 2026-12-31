// A recorded frame of the picture: this project's own file of an 8-bit frame, an 8-bit BMP any viewer shows, followed
// by the picture's inputs, optionally the 3D world's frame before the 2D overlay and the 2D primitives the scene gave
// the rasteriser, in versioned tagged blocks (.claude/docs/frames.md). Written by this program and by the recorder of
// the references, compared by tools/frame-diff. The writer streams into a TraceSink; the reader takes a frame given
// whole as bytes. Reads and writes no file itself.
#pragma once

#include "data/Palette.h"
#include "data/Trace.h"

#include "core/Types.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::data
{

#pragma pack(push, 1)
// The BMP's file head (BITMAPFILEHEADER).
struct REBORN_PACKED BmpFileHeadRecord
{
    std::array<char, 2> magic; // "BM"
    uint32_t fileSize;         // a frame: the BMP part's size, where the frame's own part starts
    uint16_t reserved1;
    uint16_t reserved2;
    uint32_t pixelOffset; // where the rows start
};

// The BMP's info head (BITMAPINFOHEADER).
struct REBORN_PACKED BmpInfoHeadRecord
{
    uint32_t size; // 40
    int32_t width;
    int32_t height; // > 0: the rows bottom up; < 0: top down
    uint16_t planes;
    uint16_t bitCount;
    uint32_t compression; // 0: none
    uint32_t imageSize;
    int32_t xPixelsPerMetre;
    int32_t yPixelsPerMetre;
    uint32_t coloursUsed; // 0: all 2^bitCount
    uint32_t coloursImportant;
};

// The head of the frame's own part, right after the BMP's rows.
struct REBORN_PACKED FrameFileHeadRecord
{
    std::array<char, 8> magic; // "REBORNFR"
    uint16_t version;          // the format's version (kFrameVersion)
    uint16_t reserved;         // written 0, not read
};
#pragma pack(pop)

static_assert(sizeof(BmpFileHeadRecord) == 14);
static_assert(offsetof(BmpFileHeadRecord, magic) == 0);
static_assert(offsetof(BmpFileHeadRecord, fileSize) == 2);
static_assert(offsetof(BmpFileHeadRecord, reserved1) == 6);
static_assert(offsetof(BmpFileHeadRecord, reserved2) == 8);
static_assert(offsetof(BmpFileHeadRecord, pixelOffset) == 10);
static_assert(sizeof(BmpInfoHeadRecord) == 40);
static_assert(offsetof(BmpInfoHeadRecord, size) == 0);
static_assert(offsetof(BmpInfoHeadRecord, width) == 4);
static_assert(offsetof(BmpInfoHeadRecord, height) == 8);
static_assert(offsetof(BmpInfoHeadRecord, planes) == 12);
static_assert(offsetof(BmpInfoHeadRecord, bitCount) == 14);
static_assert(offsetof(BmpInfoHeadRecord, compression) == 16);
static_assert(offsetof(BmpInfoHeadRecord, imageSize) == 20);
static_assert(offsetof(BmpInfoHeadRecord, xPixelsPerMetre) == 24);
static_assert(offsetof(BmpInfoHeadRecord, yPixelsPerMetre) == 28);
static_assert(offsetof(BmpInfoHeadRecord, coloursUsed) == 32);
static_assert(offsetof(BmpInfoHeadRecord, coloursImportant) == 36);
static_assert(sizeof(FrameFileHeadRecord) == 12);
static_assert(offsetof(FrameFileHeadRecord, magic) == 0);
static_assert(offsetof(FrameFileHeadRecord, version) == 8);
static_assert(offsetof(FrameFileHeadRecord, reserved) == 10);

// The version this code writes and the only one it reads. Additions an older reader can walk past (a property, an
// input, a field of a kind, a type of a new code, a block of a new tag) keep the version.
inline constexpr uint16_t kFrameVersion = 1;
inline constexpr std::array<char, 8> kFrameMagic = {'R', 'E', 'B', 'O', 'R', 'N', 'F', 'R'};
// Where a frame's BMP rows start: the two heads and 256 colours of 4 bytes.
inline constexpr uint32_t kFramePixelOffset = 14 + 40 + 256 * 4;
// The largest width and height of a frame or a mask.
inline constexpr uint32_t kFrameMaxSide = 4096;
// The most inputs of a frame.
inline constexpr size_t kFrameMaxInputs = 256;
// The most kinds of primitives, and the most fields of a kind's item or of its point.
inline constexpr size_t kFrameMaxKinds = 64;
inline constexpr size_t kFrameMaxKindFields = 32;
// The largest record of an item or of a point.
inline constexpr size_t kFrameMaxRecord = 256;

// The input keys the format requires (frames.md "INPT: the picture's inputs").
inline constexpr std::string_view kFrameStep = "step";
inline constexpr std::string_view kFramePicture = "picture";

// A frame's pixels: an index per pixel, rows of `stride` bytes, top down or (a BMP's) bottom up.
struct FramePixels
{
    std::span<const uint8_t> bytes;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t stride = 0;
    bool bottomUp = false;

    // x < width, y < height; y = 0 the top row.
    uint8_t at(uint32_t x, uint32_t y) const
    {
        const uint32_t row = bottomUp ? height - 1 - y : y;

        return bytes[static_cast<size_t>(row) * stride + x];
    }
};

// The bytes of a row of an 8-bit BMP: the width rounded up to 4.
inline constexpr uint32_t bmpStride(uint32_t width)
{
    return (width + 3) & ~uint32_t{3};
}

enum class BmpError : uint8_t
{
    None,
    NotBmp,  // no "BM", or shorter than the two heads
    Form,    // not an uncompressed 8-bit BMP of 1..kFrameMaxSide pixels a side with its own colours
    CutShort // the colours or the rows past the file's end
};

std::string_view bmpErrorText(BmpError error);

// An uncompressed 8-bit BMP (a frame's first part, or a mask from any editor).
struct Bmp8
{
    FramePixels pixels;
    std::span<const uint8_t> colours; // 4 bytes each: blue, green, red, 0
    uint32_t colourCount = 0;
    uint32_t fileSize = 0;    // the file head's
    uint32_t pixelOffset = 0; // where the rows start
    int32_t heightField = 0;  // the info head's height (> 0 bottom up)

    // The colour of an index (black past the BMP's colours).
    Rgb colour(uint8_t index) const;
};

BmpError readBmp8(std::span<const uint8_t> bytes, Bmp8& bmp);

// An uncompressed BMP of 24 or 32 bits (blue, green, red[, unused] a pixel): a picture of RGB colours, as the modern
// renderer's pictures and the program's captures are written.
struct BmpRgb
{
    std::span<const uint8_t> bytes; // the rows
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t stride = 0;
    uint32_t pixelBytes = 3;
    bool bottomUp = true;

    // x < width, y < height; y = 0 the top row.
    Rgb at(uint32_t x, uint32_t y) const
    {
        const uint32_t row = bottomUp ? height - 1 - y : y;
        const size_t at = static_cast<size_t>(row) * stride + static_cast<size_t>(x) * pixelBytes;

        return Rgb{bytes[at + 2], bytes[at + 1], bytes[at]};
    }
};

BmpError readBmpRgb(std::span<const uint8_t> bytes, BmpRgb& bmp);

// Writes an 8-bit BMP as a frame's first part: bottom up, 256 colours, the rows at kFramePixelOffset. `pixels` top
// down, width x height, no padding.
bool writeBmp8(TraceSink& sink, uint32_t width, uint32_t height, std::span<const uint8_t> pixels,
               const FramePalette& palette);

// An input of the picture: its name and its value.
struct FrameInput
{
    std::string_view name;
    TraceValue value;
};

// A kind of 2D primitive as a frame names it: the fields of its item and of each of its points.
struct FrameKind
{
    std::string_view name;
    uint16_t fieldCount = 0;
    uint16_t recordSize = 0;
    uint16_t pointFieldCount = 0;
    uint16_t pointSize = 0;
    std::span<const uint8_t> fieldBytes; // the fields' definitions as the file holds them
    std::span<const uint8_t> pointFieldBytes;

    TraceField field(size_t index) const;
    TraceField pointField(size_t index) const;
    std::optional<size_t> findField(std::string_view name) const;
    std::optional<size_t> findPointField(std::string_view name) const;
};

// A primitive: its kind, its record and its points.
struct FrameItem
{
    uint32_t index = 0; // its place in the list
    uint16_t kind = 0;
    std::span<const uint8_t> record;
    uint16_t pointCount = 0;
    uint16_t pointSize = 0;
    std::span<const uint8_t> points;

    std::span<const uint8_t> point(uint16_t place) const
    {
        return points.subspan(static_cast<size_t>(place) * pointSize, pointSize);
    }
};

enum class FrameError : uint8_t
{
    None,
    NotBmp,           // no BMP's heads
    BmpForm,          // not the BMP this format writes (8 bits, 256 colours, bottom up, its rows right after them)
    BmpCutShort,      // the BMP's rows past the file's end
    NotFrame,         // no REBORNFR after the BMP's rows: a plain BMP
    UnknownVersion,   // a version this code does not read
    BlockCutShort,    // the file ends inside a block's head or its bytes
    NoHeadBlock,      // the first block is not HEAD
    BadProperty,      // the properties cut short, a key that is no name, a key twice
    MissingProperty,  // a property the format requires is not there
    BadPropertyValue, // flight or mode with a value the format does not know
    BadInputs,        // the inputs cut short, a name that is no name or twice, size 0, a known type of another size
    MissingInput,     // step or picture missing, or not u32
    MisplacedBlock,   // INPT, WRLD or KIND twice or out of order; ITEM before KIND; no INPT before the rest
    BadWorld,         // the world's frame is not width x height bytes
    BadKinds,         // the kinds cut short, a name twice, too many kinds or fields, a record over the limit
    BadItem,          // an item of a kind not listed, or its size not its kind's record and points
    NoEnd,            // the file stops before END
    BadEnd,           // END's size, or its count of items not the file's
    AfterEnd,         // bytes after END
};

std::string_view frameErrorText(FrameError error);

// Walks the items of an opened frame in their order.
class FrameItemCursor
{
public:
    // The next item; false after the last.
    bool next(FrameItem& item);

private:
    friend class FrameReader;
    std::span<const uint8_t> file_;
    const FrameKind* kinds_ = nullptr;
    size_t offset_ = 0;
    size_t end_ = 0;
    uint32_t index_ = 0;
};

class FrameReader
{
public:
    // The frame in the bytes, every part checked; on an error it stays closed and errorOffset() names the byte where
    // the part or block found wrong starts. The bytes must live while the reader is open.
    FrameError open(std::span<const uint8_t> file);
    void close();

    bool isOpen() const
    {
        return open_;
    }

    // The version in the frame part's head (also after UnknownVersion).
    uint16_t version() const
    {
        return version_;
    }

    size_t errorOffset() const
    {
        return errorOffset_;
    }

    uint32_t width() const
    {
        return frame_.width;
    }

    uint32_t height() const
    {
        return frame_.height;
    }

    // The final frame (the BMP's rows) and its 256 colours.
    const FramePixels& frame() const
    {
        return frame_;
    }

    Rgb colour(uint8_t index) const;

    uint16_t propertyCount() const
    {
        return propertyCount_;
    }

    TraceProperty property(uint16_t index) const;
    std::optional<std::string_view> property(std::string_view key) const;

    uint16_t inputCount() const
    {
        return inputCount_;
    }

    FrameInput input(uint16_t index) const;
    std::optional<FrameInput> input(std::string_view name) const;

    // The 3D world's frame before the 2D overlay, when the file holds it (top down, the frame's size).
    bool hasWorld() const
    {
        return hasWorld_;
    }

    const FramePixels& world() const
    {
        return world_;
    }

    // The 2D primitives, when the file holds them (a KIND block, maybe no items).
    bool hasItems() const
    {
        return hasKinds_;
    }

    uint16_t kindCount() const
    {
        return kindCount_;
    }

    const FrameKind& kind(uint16_t index) const
    {
        return kinds_[index];
    }

    uint32_t itemCount() const
    {
        return itemCount_;
    }

    FrameItemCursor items() const;

private:
    FrameError fail(FrameError error, size_t offset);
    FrameError readHead(std::span<const uint8_t> block, size_t offset);
    FrameError readInputs(std::span<const uint8_t> block, size_t offset);
    FrameError readKinds(std::span<const uint8_t> block, size_t offset);

    std::span<const uint8_t> file_;
    std::span<const uint8_t> colours_;
    std::span<const uint8_t> properties_;
    std::span<const uint8_t> inputs_;
    FramePixels frame_;
    FramePixels world_;
    std::array<FrameKind, kFrameMaxKinds> kinds_{};
    size_t firstItemBlock_ = 0;
    size_t endOffset_ = 0;
    size_t errorOffset_ = 0;
    uint32_t itemCount_ = 0;
    uint16_t propertyCount_ = 0;
    uint16_t inputCount_ = 0;
    uint16_t kindCount_ = 0;
    uint16_t version_ = 0;
    bool hasWorld_ = false;
    bool hasKinds_ = false;
    bool open_ = false;
};

enum class FrameWriteError : uint8_t
{
    None,
    SinkFailed,       // the sink took not all the bytes
    BadSize,          // a width or height of 0 or over kFrameMaxSide, pixels not width x height
    BadProperty,      // a key that is no name, a key twice, a value longer than 65535 bytes
    MissingProperty,  // a property the format requires
    BadPropertyValue, // flight or mode with a value the format does not know
    BadInputs,        // an input that is no name or twice, a type of the wrong size, too many
    MissingInput,     // step or picture missing, or not u32
    BadKinds,         // a kind or field that is no name or twice, too many, a record over the limit
    BadItem,          // a kind not listed, a record or points not the kind's sizes, more than 65535 points
    OutOfOrder,       // a call in the wrong place: the world after the kinds, an item before them, ...
};

std::string_view frameWriteErrorText(FrameWriteError error);

// The values of a record laid out from its fields (an item's or a point's), set by field index; they stay until set
// again or laid out anew.
class FrameValues
{
public:
    // The record's layout; the values all 0. False (and no fields) for a name that is no name or twice, a known type of
    // another size, more than kFrameMaxKindFields fields or kFrameMaxRecord bytes.
    bool layOut(std::span<const TraceFieldSpec> fields);

    // An integer field: the value's low bytes (wrapped to the type).
    bool setInt(size_t field, int64_t value);
    bool setFloat(size_t field, float value);
    bool setDouble(size_t field, double value);
    // Any field: exactly its size's bytes.
    bool setBytes(size_t field, std::span<const uint8_t> bytes);

    std::span<const uint8_t> bytes() const
    {
        return std::span<const uint8_t>(bytes_.data(), size_);
    }

private:
    bool put(size_t field, uint64_t bits, bool integer, uint8_t type);

    std::array<uint8_t, kFrameMaxKindFields> types_{};
    std::array<uint8_t, kFrameMaxKindFields> sizes_{};
    std::array<uint16_t, kFrameMaxKindFields> offsets_{};
    std::array<uint8_t, kFrameMaxRecord> bytes_{};
    uint16_t count_ = 0;
    uint16_t size_ = 0;
};

// The picture's inputs, given to the writer: each a name, a type and a value, in the order added.
class FrameInputs
{
public:
    static constexpr size_t kMaxBytes = 8192;

    // An integer input: the value's low bytes (wrapped to the type).
    bool add(std::string_view name, TraceType type, int64_t value);
    bool addFloat(std::string_view name, float value);
    bool addDouble(std::string_view name, double value);
    // Any type, a code this code does not know too: the bytes are its value and its size.
    bool addBytes(std::string_view name, uint8_t type, std::span<const uint8_t> bytes);

    uint16_t count() const
    {
        return count_;
    }

    // The first add that failed stays: false until clear.
    bool ok() const
    {
        return ok_;
    }

    void clear();
    // The INPT block's bytes: the count and the entries.
    std::span<const uint8_t> bytes() const;

private:
    bool put(std::string_view name, uint8_t type, uint8_t size, uint64_t bits, std::span<const uint8_t> raw);

    std::array<uint8_t, kMaxBytes> bytes_{};
    size_t size_ = 2;
    uint16_t count_ = 0;
    bool ok_ = true;
};

// A kind of primitive given to the writer.
struct FrameKindSpec
{
    std::string_view name;
    std::span<const TraceFieldSpec> fields;
    std::span<const TraceFieldSpec> pointFields;
};

// What the head of a frame holds, given to the writer.
struct FrameHeadSpec
{
    uint32_t width = 0;
    uint32_t height = 0;
    std::span<const uint8_t> pixels; // the final frame, top down, width x height
    const FramePalette* palette = nullptr;
    std::span<const TraceProperty> properties;
    const FrameInputs* inputs = nullptr;
};

// Writes a frame into a sink as it goes: begin (the BMP, the frame part's head, HEAD, INPT), then optionally
// writeWorld, then optionally writeKinds and writeItem for each item, then finish. The first error stays: every later
// call returns it.
class FrameWriter
{
public:
    explicit FrameWriter(TraceSink& sink) : sink_(sink) {}

    FrameWriteError begin(const FrameHeadSpec& head);
    // The 3D world's frame before the 2D overlay: top down, the frame's size.
    FrameWriteError writeWorld(std::span<const uint8_t> pixels);
    // The kinds of the primitives that follow.
    FrameWriteError writeKinds(std::span<const FrameKindSpec> kinds);
    // A primitive: its kind (an index into the kinds), its record (FrameValues laid out from the kind's fields) and
    // its points' records one after another.
    FrameWriteError writeItem(uint16_t kind, std::span<const uint8_t> record, std::span<const uint8_t> points = {});
    // The END block.
    FrameWriteError finish();

    FrameWriteError error() const
    {
        return error_;
    }

    uint32_t itemCount() const
    {
        return itemCount_;
    }

private:
    enum class State : uint8_t
    {
        Idle,
        Begun,
        World,
        Items,
        Finished,
    };

    FrameWriteError fail(FrameWriteError error);
    bool put(std::span<const uint8_t> bytes);
    bool putBlockHead(std::string_view tag, uint32_t size);
    bool put8(uint8_t value);
    bool put16(uint16_t value);
    bool put32(uint32_t value);
    bool putString(std::string_view text);

    TraceSink& sink_;
    std::array<uint16_t, kFrameMaxKinds> recordSizes_{};
    std::array<uint16_t, kFrameMaxKinds> pointSizes_{};
    uint32_t width_ = 0;
    uint32_t height_ = 0;
    uint32_t itemCount_ = 0;
    uint16_t kindCount_ = 0;
    FrameWriteError error_ = FrameWriteError::None;
    State state_ = State::Idle;
};

} // namespace reborn::data
