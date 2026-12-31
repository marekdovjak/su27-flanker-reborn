// The ground's corners packed (src/render/modern/PackedCorners.cpp; render-modern.md "The corners packed"): what the
// vertex shader reads back of them is what they were.
#include "render/modern/PackedCorners.h"

#include "unit/Test.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace modern = reborn::render::modern;
namespace scene = reborn::scene;
using Type = modern::PackedVector::Type;

namespace
{
using Vector = std::array<float, 4>;

template <typename T>
float numberAt(const uint8_t* at)
{
    T value;

    memcpy(&value, at, sizeof value);

    return static_cast<float>(value);
}

// A corner's vectors as OpenGL gives them to the shader, the place as the shader makes it (ModernGround.cpp).
std::array<Vector, 5> readBack(const uint8_t* corner, const modern::PackedLayout& layout)
{
    std::array<Vector, 5> read{};

    for (size_t v = 0; v < read.size(); ++v)
    {
        const modern::PackedVector& vector = layout.vectors[v];

        read[v] = {0.0f, 0.0f, 0.0f, 1.0f};

        for (size_t i = 0; i < vector.count; ++i)
        {
            const uint8_t* const at = corner + vector.offset;

            read[v][i] = vector.type == Type::Byte           ? numberAt<int8_t>(at + i)
                         : vector.type == Type::UnsignedByte ? numberAt<uint8_t>(at + i)
                         : vector.type == Type::Short        ? numberAt<int16_t>(at + 2 * i)
                         : vector.type == Type::Share        ? numberAt<int16_t>(at + 2 * i) / 32767.0f
                                                             : numberAt<float>(at + 4 * i);
        }
    }

    if (layout.tiled)
    {
        const float level = read[3][3];
        const float metres = read[0][3] > 2.5f ? 1.0f : (level < 1.0f ? 4.0f : (level < 3.0f ? 1.0f : 0.25f));

        for (size_t i = 0; i < 3; ++i)
        {
            read[0][i] = read[3][i] + read[0][i] * metres;
        }
    }

    return read;
}

// The corners packed and read back: every number the shader reads as it was, a normal's to its rounding.
modern::PackedLayout checkPacked(const std::vector<scene::GroundVertex>& corners)
{
    std::vector<scene::GroundVertex> packed = corners;
    const modern::PackedLayout layout = modern::packedCorners(corners);

    REQUIRE(layout.stride % 4 == 0);
    REQUIRE(layout.stride <= sizeof(scene::GroundVertex));
    CHECK(modern::packCorners(packed, layout) == corners.size() * layout.stride);

    const uint8_t* const bytes = reinterpret_cast<const uint8_t*>(packed.data());

    for (size_t c = 0; c < corners.size(); ++c)
    {
        CAPTURE(c);

        const std::array<Vector, 5> read = readBack(bytes + c * layout.stride, layout);
        const scene::GroundVertex& v = corners[c];

        CHECK(read[0] == Vector{v.x, v.y, v.z, v.kind});
        CHECK(read[1][0] == doctest::Approx(v.nx).epsilon(0.0001));
        CHECK(read[1][1] == doctest::Approx(v.ny).epsilon(0.0001));
        CHECK(read[1][2] == doctest::Approx(v.nz).epsilon(0.0001));
        CHECK(read[2] == Vector{v.shade, v.colour, v.colour2, v.pattern});
        CHECK(read[3] == Vector{v.centreX, v.centreY, v.centreZ, v.levelOrRadius});
        CHECK(read[4][0] == v.cornerX);
        CHECK(read[4][1] == v.cornerY);
        CHECK(read[4][2] == v.size);
    }

    return layout;
}

scene::GroundVertex flatCorner(float x, float z, float centreX, float centreZ, float level)
{
    scene::GroundVertex v;

    v.x = x;
    v.z = z;
    v.style = 12.0f;
    v.shade = v.colour = 200.0f;
    v.colour2 = 31.0f;
    v.pattern = 17.0f;
    v.centreX = centreX;
    v.centreZ = centreZ;
    v.levelOrRadius = level;

    return v;
}

scene::GroundVertex meshCorner(float x, float y, float z)
{
    scene::GroundVertex v;

    v.x = x;
    v.y = y;
    v.z = z;
    v.kind = static_cast<float>(scene::GroundKind::MeshNear);
    v.nx = 0.6f;
    v.ny = 0.64f;
    v.nz = -0.48f;
    v.shade = 97.0f;
    v.centreX = 28000.0f;
    v.centreY = 412.0f;
    v.centreZ = -31000.0f;
    v.levelOrRadius = 2310.0f;

    return v;
}
} // namespace

TEST_CASE("packed corners: the ground at sea level of every level together, in a third of the bytes")
{
    std::vector<scene::GroundVertex> corners{flatCorner(-32768.0f, 32768.0f, 0.0f, 0.0f, 0.0f),
                                             flatCorner(-28672.0f, 30001.0f, -28672.0f, 28672.0f, 2.0f),
                                             flatCorner(-31234.75f, 29000.25f, -30720.0f, 30720.0f, 4.0f)};

    corners[0].kind = static_cast<float>(scene::GroundKind::FilledPolygon);

    scene::GroundVertex dot = corners[2];

    dot.kind = static_cast<float>(scene::GroundKind::Point);
    dot.cornerX = -1.0f;
    dot.cornerY = 1.0f;
    dot.size = 3.0f;
    corners.push_back(dot);

    const modern::PackedLayout layout = checkPacked(corners);

    CHECK(layout.tiled);
    CHECK(layout.stride == 28);
}

TEST_CASE("packed corners: the meshes, inside the region and over its edge")
{
    CHECK(checkPacked({meshCorner(27000.0f, 512.0f, -30000.0f), meshCorner(28100.0f, -3.0f, -32000.0f)}).tiled ==
          false);
    CHECK(checkPacked({meshCorner(27000.0f, 512.0f, -30000.0f), meshCorner(28100.0f, 0.0f, -33000.0f)}).tiled);
}

TEST_CASE("packed corners: a contested face's layer stays exact, what fits nowhere stays a float")
{
    scene::GroundVertex layered = meshCorner(27000.0f, 512.0f, -30000.0f);

    layered.cornerX = 5.0f / 2048.0f;

    scene::GroundVertex wide = layered;

    wide.centreX = 33000.0f;
    CHECK(checkPacked({layered}).vectors[4].count == 1);
    CHECK(checkPacked({layered, wide}).vectors[3].type == Type::Float);

    scene::GroundVertex between = meshCorner(27000.4f, 512.3f, -30000.1f);

    CHECK(checkPacked({between}).vectors[0].type == Type::Float);
}
