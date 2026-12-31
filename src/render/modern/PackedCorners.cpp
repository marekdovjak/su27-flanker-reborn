#include "render/modern/PackedCorners.h"

#include "core/Bytes.h"

namespace reborn::render::modern
{

namespace
{
constexpr size_t kVectors = 5;
constexpr size_t kNumbers = 4; // of a vector
constexpr size_t kPlace = 0;
constexpr size_t kNormal = 1;
constexpr size_t kCentre = 3;
constexpr size_t kCorner = 4;
using Numbers = std::array<float, kVectors * kNumbers>;
static_assert(sizeof(Numbers) == sizeof(scene::GroundVertex));

Numbers numbersOf(const scene::GroundVertex& corner)
{
    Numbers numbers;

    core::copyBytes(reinterpret_cast<uint8_t*>(numbers.data()), reinterpret_cast<const uint8_t*>(&corner),
                    sizeof numbers);

    return numbers;
}

// The place counted from its tile's centre in the steps of the tile's level, a mesh's from its own in metres.
void fromCentre(Numbers& numbers)
{
    const bool mesh = numbers[kPlace * kNumbers + 3] >= static_cast<float>(scene::GroundKind::MeshNear);
    const float level = numbers[kCentre * kNumbers + 3];                                     // a mesh's: its radius
    const float steps = mesh ? 1.0f : (level < 1.0f ? 0.25f : (level < 3.0f ? 1.0f : 4.0f)); // a metre's

    for (size_t i = 0; i < 3; ++i)
    {
        float& number = numbers[kPlace * kNumbers + i];

        number = (number - numbers[kCentre * kNumbers + i]) * steps;
    }
}

// The numbers of a vector the shader reads: not a normal's fourth (the style) and not a corner's (spare).
uint8_t readOf(size_t vector)
{
    return vector == kNormal || vector == kCorner ? 3 : 4;
}

size_t bytesOf(PackedVector::Type type)
{
    switch (type)
    {
    case PackedVector::Type::Float:
        return sizeof(float);
    case PackedVector::Type::Short:
    case PackedVector::Type::Share:
        return sizeof(int16_t);
    case PackedVector::Type::Byte:
    case PackedVector::Type::UnsignedByte:
        break;
    }

    return sizeof(uint8_t);
}

// What a vector's numbers are over the corners.
struct Range
{
    float low = 0.0f;
    float high = 0.0f;
    bool whole = true;
    bool firstAlone = true; // the others all 0, as a vertex shader has what is not given

    void add(const float* numbers, size_t count)
    {
        for (size_t i = 0; i < count; ++i)
        {
            const float number = numbers[i];

            low = number < low ? number : low;
            high = number > high ? number : high;
            whole = whole && number >= -32768.0f && number <= 65535.0f &&
                    static_cast<float>(static_cast<int32_t>(number)) == number;
            firstAlone = firstAlone && (i == 0 || number == 0.0f);
        }
    }

    bool within(float least, float most) const
    {
        return whole && low >= least && high <= most;
    }
};

template <typename T>
void put(uint8_t* at, size_t index, T value)
{
    core::copyBytes(at + index * sizeof(T), reinterpret_cast<const uint8_t*>(&value), sizeof(T));
}
} // namespace

PackedLayout plainCorners()
{
    PackedLayout layout;

    for (size_t v = 0; v < kVectors; ++v)
    {
        layout.vectors[v] = {PackedVector::Type::Float, kNumbers, static_cast<uint8_t>(v * kNumbers * sizeof(float))};
    }

    layout.stride = static_cast<uint8_t>(sizeof(scene::GroundVertex));

    return layout;
}

PackedLayout packedCorners(std::span<const scene::GroundVertex> corners)
{
    using Type = PackedVector::Type;
    std::array<Range, kVectors> ranges{};
    Range tiled;

    for (const scene::GroundVertex& corner : corners)
    {
        Numbers numbers = numbersOf(corner);

        for (size_t v = 0; v < kVectors; ++v)
        {
            ranges[v].add(&numbers[v * kNumbers], readOf(v));
        }

        fromCentre(numbers);
        tiled.add(&numbers[kPlace * kNumbers], readOf(kPlace));
    }

    PackedLayout layout;

    if (!ranges[kPlace].within(-32768.0f, 32767.0f) && tiled.within(-32768.0f, 32767.0f))
    {
        layout.tiled = true;
        ranges[kPlace] = tiled;
    }

    size_t offset = 0;

    for (size_t v = 0; v < kVectors; ++v)
    {
        const Range& range = ranges[v];
        const Type type = range.within(-128.0f, 127.0f)       ? Type::Byte
                          : range.within(0.0f, 255.0f)        ? Type::UnsignedByte
                          : range.within(-32768.0f, 32767.0f) ? Type::Short
                          : v == kNormal                      ? Type::Share
                                                              : Type::Float;
        const uint8_t count = v == kCorner && range.firstAlone ? 1 : readOf(v);

        layout.vectors[v] = {type, count, static_cast<uint8_t>(offset)};
        offset += (count * bytesOf(type) + 3) / 4 * 4; // each at a multiple of 4 bytes, as the chips want it
    }

    layout.stride = static_cast<uint8_t>(offset);

    return layout;
}

size_t packCorners(std::span<scene::GroundVertex> corners, const PackedLayout& layout)
{
    uint8_t* const out = reinterpret_cast<uint8_t*>(corners.data());

    for (size_t c = 0; c < corners.size(); ++c)
    {
        Numbers numbers = numbersOf(corners[c]); // taken before what is written here reaches it

        if (layout.tiled)
        {
            fromCentre(numbers);
        }

        uint8_t* const at = out + c * layout.stride;

        core::setBytes(at, 0, layout.stride);

        for (size_t v = 0; v < kVectors; ++v)
        {
            const PackedVector& vector = layout.vectors[v];

            for (size_t i = 0; i < vector.count; ++i)
            {
                const float number = numbers[v * kNumbers + i];

                switch (vector.type)
                {
                case PackedVector::Type::Byte:
                    put(at + vector.offset, i, static_cast<int8_t>(number));
                    break;

                case PackedVector::Type::UnsignedByte:
                    put(at + vector.offset, i, static_cast<uint8_t>(number));
                    break;

                case PackedVector::Type::Short:
                    put(at + vector.offset, i, static_cast<int16_t>(number));
                    break;

                case PackedVector::Type::Share:
                {
                    const float share = number < -1.0f ? -1.0f : (number > 1.0f ? 1.0f : number);

                    put(at + vector.offset, i, static_cast<int16_t>(share * 32767.0f + (share < 0.0f ? -0.5f : 0.5f)));

                    break;
                }

                case PackedVector::Type::Float:
                    put(at + vector.offset, i, number);
                    break;
                }
            }
        }
    }

    return corners.size() * layout.stride;
}

} // namespace reborn::render::modern
