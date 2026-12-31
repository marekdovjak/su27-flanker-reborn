#include "render/modern/FlameLook.h"

namespace reborn::render::modern
{

namespace
{
constexpr uint16_t kColourIndex = 0x0F;
constexpr uint16_t kColourOwn = 0x10;
constexpr uint16_t kColourBrightness = 0xF00;
constexpr uint16_t kRed = 4;
constexpr uint16_t kYellow = 14;
constexpr uint16_t kWhite = 15;

float held(float v)
{
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

float larger(float a, float b)
{
    return a > b ? a : b;
}

// How deep a layer is that lets 1 - share of the light through, and the share a deep one covers: ln and exp of the
// small numbers here.
float depthOf(float share)
{
    const float y = share / (2.0f - share);

    return 2.0f * y * (1.0f + y * y * (1.0f / 3.0f + y * y * 0.2f));
}

float shareOf(float depth)
{
    const float half = 0.5f * depth;

    return 1.0f - (1.0f - half) / (1.0f + half);
}

// A colour word of fire: an index of the picture's first sixteen colours as it is, white, yellow or red.
bool fireColour(uint16_t word, bool& bright)
{
    const uint16_t index = word & kColourIndex;
    const bool own = (word & kColourOwn) != 0 || (word & kColourBrightness) == 0;

    bright = index == kYellow || index == kWhite;

    return own && (bright || index == kRed);
}

float radiusAt(const FlameLayer& layer, float x)
{
    const float along = held((layer.from - x) / (layer.from - layer.to)) * static_cast<float>(FlameLayer::kPlaces - 1);
    const size_t i = static_cast<size_t>(along);
    const size_t next = i + 1 < FlameLayer::kPlaces ? i + 1 : i;
    const float part = along - static_cast<float>(i);

    return layer.radius[i] + part * (layer.radius[next] - layer.radius[i]);
}
} // namespace

FlameShape flameShape(const data::ModelShape& shape, int32_t faces, std::span<const float, data::kFillPatterns> shares,
                      bool part)
{
    constexpr int32_t kLeastFaces = 4;
    constexpr float kLonger = 1.5f;   // than its widest, at least
    constexpr float kForward = 0.15f; // of its length it may stand before its origin
    const FlameShape none;
    FlameShape out;
    const int16_t shift = shape.head().shift;
    const float size = shift > 0 && shift < 16 ? static_cast<float>(1u << shift) : 1.0f;
    const int32_t many = faces < shape.faceCount() ? faces : shape.faceCount();
    std::array<float, FlameShape::kMaxLayers> weight{};
    bool bright = false;
    int32_t own = 0;

    // First each layer's ends and density, then its radius at each place between them.
    for (int32_t pass = 0; pass < 2; ++pass)
    {
        for (int32_t i = 0; i < many; ++i)
        {
            const data::ModelFace face = shape.face(i);

            if (face.kind() >= data::ModelFaceKind::PartModel)
            {
                continue;
            }

            if (face.kind() != data::ModelFaceKind::Patterned)
            {
                return none;
            }

            const data::ModelPatternedRecord record = face.patterned();
            bool light = false;

            if (record.secondColour != data::kModelColourNone || !fireColour(record.colour, light))
            {
                return none;
            }

            bright = bright || light;
            own += pass == 0 ? 1 : 0;

            size_t n = 0;

            while (n < out.count && out.layers[n].colour != record.colour)
            {
                ++n;
            }

            if (n == FlameShape::kMaxLayers)
            {
                return none;
            }

            FlameLayer& layer = out.layers[n];
            const int32_t corners = face.cornerCount();

            const auto corner = [&](int32_t k)
            {
                const data::ModelVertexRecord v = shape.vertex(face.corner(k < corners ? k : 0));

                return Vec3{v.x * size, v.y * size, v.z * size};
            };

            if (pass == 0)
            {
                float least = corner(0).x;
                float most = least;

                for (int32_t k = 1; k < corners; ++k)
                {
                    const float x = corner(k).x;

                    least = x < least ? x : least;
                    most = x > most ? x : most;
                }

                if (n == out.count)
                {
                    layer.colour = record.colour;
                    layer.from = most;
                    layer.to = least;
                    ++out.count;
                }

                layer.from = larger(layer.from, most);
                layer.to = least < layer.to ? least : layer.to;

                // By how long the face is: a disc across the flame says nothing.
                const size_t pattern = static_cast<size_t>(record.pattern);

                layer.dense += (most - least) * (pattern < shares.size() ? shares[pattern] : 1.0f);
                weight[n] += most - least;

                continue;
            }

            const float step = (layer.from - layer.to) / static_cast<float>(FlameLayer::kPlaces - 1);

            for (int32_t k = 0; k < corners; ++k)
            {
                const Vec3 a = corner(k);
                const Vec3 b = corner(k + 1);

                for (size_t p = 0; p < FlameLayer::kPlaces; ++p)
                {
                    const float x = layer.from - static_cast<float>(p) * step;
                    const float t = a.x == b.x ? (x == a.x ? 0.0f : -1.0f) : (x - a.x) / (b.x - a.x);

                    if (t >= -0.001f && t <= 1.001f)
                    {
                        const float y = a.y + t * (b.y - a.y);
                        const float z = a.z + t * (b.z - a.z);

                        layer.radius[p] = larger(layer.radius[p], squareRoot(y * y + z * z));
                    }
                }
            }
        }
    }

    float from = -1.0e9f;
    float to = 1.0e9f;
    float widest = 0.0f;

    for (size_t n = 0; n < out.count; ++n)
    {
        FlameLayer& layer = out.layers[n];

        if (weight[n] <= 0.0f)
        {
            return none;
        }

        layer.dense /= weight[n];

        for (const float r : layer.radius)
        {
            layer.widest = larger(layer.widest, r);
        }

        from = larger(from, layer.from);
        to = layer.to < to ? layer.to : to;
        widest = larger(widest, layer.widest);
    }

    const float length = from - to;
    const bool flame = bright && own >= (part ? 1 : kLeastFaces) && widest > 0.0f && -to > kLonger * widest &&
                       from <= kForward * length;

    return flame ? out : none;
}

void addFlame(SoftSmoke& smoke, const ModernCamera& camera, const FlameShape& flame, const FlamePlace& place,
              Smoke look)
{
    constexpr float kSoftEdge = 1.4f;      // a piece's rim over the faces' radius: about as wide where half as dense
    constexpr float kThinnest = 0.3f;      // of the widest, the least radius (a tip)
    constexpr float kApart = 8.0f / 15.0f; // of a radius, how far apart the pieces lie
    constexpr float kMostPieces = 64.0f;   // of a layer
    constexpr float kMiddle = 1.35f;       // the middle's depth over the faces', which are as dense at the edge
    constexpr float kPieceDepth = 15.0f / 16.0f; // the depth of a row of pieces, against one's
    const float lengthwise = squareRoot(dot(place.axes[0], place.axes[0]));
    const float across =
        0.5f * (squareRoot(dot(place.axes[1], place.axes[1])) + squareRoot(dot(place.axes[2], place.axes[2])));

    if (!(lengthwise > 0.0f) || !(across > 0.0f) || !(place.share > 0.0f))
    {
        return;
    }

    const auto at = [&](float x)
    {
        return Vec3{place.origin.x + x * place.axes[0].x, place.origin.y + x * place.axes[0].y,
                    place.origin.z + x * place.axes[0].z};
    };

    const float pixel = camera.tangentX(1.0f) - camera.tangentX(0.0f);
    float longest = 0.0f;

    for (size_t n = 0; n < flame.count; ++n)
    {
        const FlameLayer& layer = flame.layers[n];
        const Vec3 middle = at(0.5f * (layer.from + layer.to));
        const float length = (layer.from - layer.to) * lengthwise;
        const float widest = kSoftEdge * layer.widest * across;
        const float depth = camera.toCamera(middle).z;

        // No piece finer than the pixels, nor so fine that the layer would take more of them than it may.
        const float finest = larger(1.2f * pixel * (depth > 0.0f ? depth : 0.0f), length / (kApart * kMostPieces));
        const auto pieceRadius = [&](float x)
        { return larger(larger(kSoftEdge * across * radiusAt(layer, x), kThinnest * widest), finest); };

        // Where it tapers finer than that it thins out instead.
        const auto whole = [&](float x) { return held(kSoftEdge * across * radiusAt(layer, x) / pieceRadius(x)); };

        // Seen along it the pieces lie over one another, at most all of them: made as dense as from the side,
        // whichever way it is seen.
        const float far = squareRoot(dot(middle, middle));
        const float along = far > 0.0f ? dot(middle, place.axes[0]) / (far * lengthwise) : 0.0f;
        float all = 0.0f;

        for (float x = layer.from; x > layer.to; x -= kApart * pieceRadius(x) / lengthwise)
        {
            all += whole(x);
        }

        const float seen = larger(squareRoot(held(1.0f - along * along)), all > 2.0f ? 2.0f / all : 1.0f);

        // Both sides of the shell, one over the other.
        const float deep = 2.0f * depthOf(layer.dense) * kMiddle * (look == Smoke::Strong ? 1.35f : 1.0f);
        uint32_t number = 0;

        for (float x = layer.from; x > layer.to;)
        {
            SmokePuff piece;

            piece.at = at(x);
            piece.radius = pieceRadius(x);

            // The yellow redder towards its end, as a flame cools.
            constexpr float kCools = 0.3f;
            const float gone = x < 0.0f ? x / layer.to : 0.0f;

            piece.colour = place.colours[n];
            piece.colour.g *= 1.0f - kCools * gone * gone * held(piece.colour.r - piece.colour.b);
            piece.flame = true;
            piece.share = place.share * shareOf(deep * kPieceDepth * kApart * seen) * whole(x);
            piece.seed = place.seed + static_cast<uint32_t>(n) * 0x51EDu + number++;
            piece.drift = place.moment;
            smoke.puff(piece);
            x -= kApart * piece.radius / lengthwise;
        }

        longest = layer.to < longest ? layer.to : longest;
    }

    if (look == Smoke::Strong)
    {
        // The light in the air around it.
        SmokePuff halo;

        halo.at = at(0.3f * longest);
        halo.radius = -0.42f * longest * lengthwise;
        halo.share = 0.07f * place.share;
        halo.colour = {1.0f, 0.62f, 0.28f, 1.0f};
        halo.halo = true;
        halo.seed = place.seed;
        smoke.puff(halo);
    }
}

} // namespace reborn::render::modern
