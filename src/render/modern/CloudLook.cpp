#include "render/modern/CloudLook.h"

namespace reborn::render::modern
{

namespace
{
constexpr float kRaised = 0.12f; // of its height over its place: its rim is thin, its top would seem lower

float lesser(float a, float b)
{
    return a < b ? a : b;
}

// Whether a place lies within the outline: a line from it to the right meets the sides an odd number of times.
bool within(std::span<const Vec3> outline, float x, float z)
{
    bool inside = false;

    for (size_t i = 0, k = outline.size() - 1; i < outline.size(); k = i++)
    {
        const Vec3& a = outline[i];
        const Vec3& b = outline[k];

        if ((a.z > z) != (b.z > z) && x < a.x + (b.x - a.x) * (z - a.z) / (b.z - a.z))
        {
            inside = !inside;
        }
    }

    return inside;
}
} // namespace

void fillCloud(CloudShape& shape, std::span<const Vec3> outline)
{
    const size_t bulges = shape.count;

    if (bulges == 0)
    {
        return;
    }

    float sum = 0.0f;

    for (size_t i = 0; i < bulges; ++i)
    {
        sum += shape.pieces[i].radius;
    }

    shape.middle = sum / static_cast<float>(bulges);

    if (outline.size() >= 3 && shape.middle > 0.0f)
    {
        Vec3 least = outline[0];
        Vec3 most = outline[0];

        for (const Vec3& v : outline)
        {
            least = {v.x < least.x ? v.x : least.x, 0.0f, v.z < least.z ? v.z : least.z};
            most = {v.x > most.x ? v.x : most.x, 0.0f, v.z > most.z ? v.z : most.z};
        }

        // A grid of places, every second row half a step on: those no piece covers yet get one.
        constexpr float kStep = 1.0f; // in mean radii
        constexpr float kCovered = 0.6f;
        const float step = kStep * shape.middle;
        bool odd = false;

        for (float z = least.z + 0.5f * step; z < most.z && shape.count < CloudShape::kMostPieces;
             z += step, odd = !odd)
        {
            for (float x = least.x + (odd ? 1.0f : 0.5f) * step; x < most.x && shape.count < CloudShape::kMostPieces;
                 x += step)
            {
                bool covered = !within(outline, x, z);

                for (size_t i = 0; i < shape.count && !covered; ++i)
                {
                    const CloudPiece& p = shape.pieces[i];
                    const float dx = p.x - x;
                    const float dz = p.z - z;
                    const float near = kCovered * p.radius;

                    covered = dx * dx + dz * dz < near * near;
                }

                if (!covered)
                {
                    // Low, so that the bulges on the rim stand out over it, and denser than they are: the cloud's
                    // middle lets the least through.
                    shape.pieces[shape.count++] = {x, 0.0f, z, 1.2f * shape.middle, 0.55f * shape.middle, 1.3f};
                }
            }
        }
    }
}

void addCloud(SoftSmoke& smoke, const ModernCamera& camera, const CloudShape& shape, const CloudPlace& place,
              Smoke look)
{
    // Seen through: one piece hides so much, the several over one another in the cloud's middle most of what is behind.
    const float dense = look == Smoke::Strong ? 0.55f : 0.42f;

    // A small one of fewer pieces, each wider and denser: every second goes, then every second of the rest, each
    // thinning out as the cloud grows smaller, so that nothing jumps.
    const float away = squareRoot(dot(place.at, place.at));
    const float pixels = away > 0.0f ? shape.middle * camera.pixelsY / away : 1.0e6f;

    const auto shareOf = [pixels](float gone, float whole)
    {
        return pixels <= gone ? 0.0f : pixels >= whole ? 1.0f : (pixels - gone) / (whole - gone);
    };

    const float second = shareOf(9.0f, 14.0f);
    const float fourth = shareOf(4.5f, 7.0f);
    const float fewer = (1.0f - second) + (1.0f - fourth); // 0: all of them, 2: every fourth
    const float let = 1.0f - dense;
    const float denser = 1.0f - let * (1.0f - 0.25f * fewer) * (1.0f - 0.1f * fewer);
    CloudPuff puff;

    puff.top = place.top;
    puff.under = place.under;
    puff.sun = place.sun;
    puff.base = place.at.y;
    puff.strong = look == Smoke::Strong;

    for (size_t i = 0; i < shape.count; ++i)
    {
        const float stays = i % 2 == 1 ? second : i % 4 == 2 ? fourth : 1.0f;

        if (stays <= 0.0f)
        {
            continue;
        }

        const CloudPiece& p = shape.pieces[i];

        puff.share = place.share * lesser(denser * p.dense, 0.95f) * stays;
        puff.wide = p.radius * (1.05f + 0.3f * fewer);
        puff.high = p.high;
        puff.at = {place.at.x + p.x, place.at.y + p.y + kRaised * p.high, place.at.z + p.z};
        puff.seed = place.seed + static_cast<uint32_t>(i) * 7u;
        smoke.cloud(puff);
    }
}

} // namespace reborn::render::modern
