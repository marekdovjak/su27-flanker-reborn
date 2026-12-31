#include "render/modern/SmokeLook.h"

#include "render/modern/TileNoise.h"

#include <bit>

namespace reborn::render::modern
{

namespace
{
constexpr float kNearestSmoke = 8.0f; // world units before the eye: nothing nearer is drawn
constexpr float kAtEye = 16.0f;       // the haze's depth
constexpr float kLeastNearer = 0.25f; // of its distance, the nearest a puff is moved to the eye
constexpr float kLeastShare = 1.0f / 512.0f;
// A puff's corners past its radius: the billows eat into the body from its rim.
constexpr float kPuffSpread = 1.3f;
constexpr float kRibbonSpread = 1.35f;
constexpr float kPuffTile = 0.155f; // half a puff's side in the tile
constexpr float kRibbonTile = 0.09f;
constexpr float kPatchLayers = 6.0f / 2048.0f; // a patch pulled towards the eye, a share of its distance
// The eye in a puff: from so many radii before its middle to so many the puff gives way to the haze.
constexpr float kHazeFrom = 1.3f;
constexpr float kHazeWhole = 0.55f;

Vec3 plus(const Vec3& a, const Vec3& b, float k)
{
    return {a.x + k * b.x, a.y + k * b.y, a.z + k * b.z};
}

float held(float v)
{
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

float between(float a, float b, float part)
{
    return a + (b - a) * part;
}

std::array<uint8_t, 4> bytesOf(const SmokeColour& c)
{
    const auto byte = [](float v) { return static_cast<uint8_t>(held(v) * 255.0f + 0.5f); };

    return {byte(c.r), byte(c.g), byte(c.b), byte(c.glow)};
}

// A place in the tile for a seed.
struct TilePlace
{
    float x = 0.0f;
    float y = 0.0f;
};

TilePlace tilePlace(uint32_t seed)
{
    uint32_t h = seed * 0x9E3779B1u;

    h ^= h >> 15;
    h *= 0x85EBCA77u;
    h ^= h >> 13;

    return {static_cast<float>(h & 0xFFFF) / 65536.0f, static_cast<float>(h >> 16) / 65536.0f};
}

float wholePart(float v)
{
    const float whole = static_cast<float>(static_cast<int32_t>(v));

    return whole > v ? whole - 1.0f : whole;
}
} // namespace

SmokeColour mixed(const SmokeColour& a, const SmokeColour& b, float share)
{
    return {between(a.r, b.r, share), between(a.g, b.g, share), between(a.b, b.b, share),
            between(a.glow, b.glow, share)};
}

void SoftSmoke::begin(const ModernCamera& camera, Smoke look)
{
    camera_ = &camera;
    look_ = look;
    count_ = 0;
    leftOut_ = 0;
}

bool SoftSmoke::room()
{
    if (count_ < kMaxPieces)
    {
        return true;
    }

    ++leftOut_;

    return false;
}

void SoftSmoke::add(const std::array<SmokeVertex, 4>& corners, float depth)
{
    for (size_t i = 0; i < corners.size(); ++i)
    {
        vertices_[4 * count_ + i] = corners[i];
    }

    keys_[count_] = std::bit_cast<uint32_t>(depth > 0.0f ? depth : 0.0f);
    order_[count_] = static_cast<uint16_t>(count_);
    ++count_;
}

void SoftSmoke::haze(float share, const std::array<uint8_t, 4>& colour, uint32_t seed, float drift, float above)
{
    if (!room())
    {
        return;
    }

    // The body's middle over the whole view and a little past it.
    constexpr float kOver = 1.25f;
    const ModernCamera& camera = *camera_;
    const TilePlace tile = tilePlace(seed);
    const std::array<float, 2> x{camera.tangentX(0.0f), camera.tangentX(static_cast<float>(camera.width))};
    const std::array<float, 2> y{camera.tangentY(0.0f), camera.tangentY(static_cast<float>(camera.height))};
    std::array<SmokeVertex, 4> corners;

    for (size_t i = 0; i < corners.size(); ++i)
    {
        const float cx = x[i == 1 || i == 2 ? 1 : 0] * kAtEye * kOver;
        const float cy = y[i > 1 ? 1 : 0] * kAtEye * kOver;
        SmokeVertex& v = corners[i];

        v.at = plus(plus(Vec3{kAtEye * camera.axes[2].x, kAtEye * camera.axes[2].y, kAtEye * camera.axes[2].z},
                         camera.axes[0], cx),
                    camera.axes[1], cy);
        v.tileX = tile.x + cx / kAtEye * 0.2f;
        v.tileY = tile.y + cy / kAtEye * 0.2f + drift;
        v.share = share;
        v.above = above;
        v.colour = colour;
    }

    add(corners, kAtEye);
}

void SoftSmoke::cloud(const CloudPuff& p)
{
    if (camera_ == nullptr || !(p.high > 0.0f) || !(p.wide > 0.0f) || !(p.share > kLeastShare))
    {
        return;
    }

    const ModernCamera& camera = *camera_;
    const float far = squareRoot(dot(p.at, p.at));
    const Vec3 to = far > 0.0f ? Vec3{p.at.x / far, p.at.y / far, p.at.z / far} : Vec3{0.0f, 0.0f, 1.0f};
    const float inEye = held((kHazeFrom - far / p.high) / (kHazeFrom - kHazeWhole));
    const float mark = p.strong ? kDeepCloudAbove : kCloudAbove;

    // The shade at a height over the flat side: the dark one on it and for an eye right under the cloud, the light one
    // a little higher and for an eye over it; lighter where the sun is.
    const float level = 1.0f - (to.y < 0.0f ? -to.y : to.y);
    const float over = to.y < 0.0f ? -to.y : 0.0f;

    // As high as an egg of its width and height looks from there: from right above or below as high as wide.
    const float upright = to.x * to.x + to.z * to.z;
    const float high = squareRoot(upright * p.high * p.high + to.y * to.y * p.wide * p.wide);

    const auto shadeAt = [&](float y, float toSun)
    {
        constexpr float kLightAt = 0.6f; // of its height
        const float h = (y - p.base) / (kLightAt * p.high) * level + over;
        const SmokeColour c = mixed(p.under, p.top, p.strong ? 1.8f * h - 0.6f : h);
        const float light = 1.0f + (p.strong ? 0.1f : 0.05f) * toSun;

        return bytesOf({c.r * light, c.g * light, c.b * light, 0.0f});
    };

    if (inEye > 0.0f)
    {
        haze(p.share * inEye, shadeAt(p.base + 0.4f * p.high, 0.0f), p.seed, 0.0f, mark + 1.0f);
    }

    const float share = p.share * (1.0f - inEye);

    if (!(share > kLeastShare))
    {
        return;
    }

    // Upright in the world, facing the eye: the way right level, so that a turn of the view turns no billow.
    Vec3 right{to.z, 0.0f, -to.x};
    const float across = squareRoot(dot(right, right));

    right = across > 1.0e-3f ? Vec3{right.x / across, 0.0f, right.z / across} : Vec3{1.0f, 0.0f, 0.0f};

    Vec3 up{to.y * right.z - to.z * right.y, to.z * right.x - to.x * right.z, to.x * right.y - to.y * right.x};

    if (up.y < 0.0f)
    {
        up = {-up.x, -up.y, -up.z};
    }

    const TilePlace tile = tilePlace(p.seed);
    const std::array<float, 4> tangents{camera.tangentX(static_cast<float>(camera.width)), camera.tangentX(0.0f),
                                        camera.tangentY(static_cast<float>(camera.height)), camera.tangentY(0.0f)};
    std::array<SmokeVertex, 4> corners;
    std::array<size_t, 5> outside{}; // the corners past each of the view's sides, and behind the eye

    for (size_t i = 0; i < corners.size(); ++i)
    {
        const float x = i == 1 || i == 2 ? 1.0f : -1.0f;
        const float y = i > 1 ? 1.0f : -1.0f;
        SmokeVertex& v = corners[i];

        v.at = plus(plus(p.at, right, x * p.wide * kPuffSpread), up, -y * high * kPuffSpread);
        v.roundX = x;
        v.roundY = y;
        v.tileX = tile.x + x * kPuffTile;
        v.tileY = tile.y + y * kPuffTile;
        v.share = share;
        v.above = mark + 0.7f + (v.at.y - p.base) / (0.35f * p.high);
        v.colour = shadeAt(v.at.y, 0.7f * (x * dot(right, p.sun) - y * dot(up, p.sun)));

        const Vec3 seen = camera.toCamera(v.at);

        outside[0] += seen.x > tangents[0] * seen.z ? 1 : 0;
        outside[1] += seen.x < tangents[1] * seen.z ? 1 : 0;
        outside[2] += seen.y > tangents[2] * seen.z ? 1 : 0;
        outside[3] += seen.y < tangents[3] * seen.z ? 1 : 0;
        outside[4] += seen.z < kNearestSmoke ? 1 : 0;
    }

    for (const size_t many : outside)
    {
        if (many == corners.size())
        {
            return;
        }
    }

    if (room())
    {
        add(corners, far);
    }
}

void SoftSmoke::puff(const SmokePuff& given)
{
    SmokePuff p = given;

    if (camera_ == nullptr || !(p.radius > 0.0f) || !(p.share > kLeastShare))
    {
        return;
    }

    if (p.ground > kNoSmokeGround && p.at.y < p.ground)
    {
        // What a burst sends down comes up from the ground: the half under it over it.
        p.at.y = 2.0f * p.ground - p.at.y;
    }

    const ModernCamera& camera = *camera_;
    const Vec3& right = camera.axes[0];
    const Vec3& down = camera.axes[1];
    const TilePlace tile = tilePlace(p.seed);
    const float away = squareRoot(dot(p.at, p.at)) / p.radius;

    // (A flame is no cloud the eye could be in.)
    const float within = p.flame ? 0.0f : held((kHazeFrom - away) / (kHazeFrom - kHazeWhole));
    const std::array<uint8_t, 4> colour = bytesOf(p.colour);

    if (within > 0.0f)
    {
        haze(p.share * within, colour, p.seed, p.drift, p.halo ? kHaloAbove : 1.0f);
    }

    const float share = p.share * (1.0f - within);
    const Vec3 c = camera.toCamera(p.at);
    const float side = p.radius * (p.flame ? 1.0f : kPuffSpread);

    if (!(share > kLeastShare) || !(c.z > kNearestSmoke) || !room())
    {
        return;
    }

    // Its square in the view.
    const float right2 = c.z * camera.tangentX(static_cast<float>(camera.width));
    const float left2 = c.z * camera.tangentX(0.0f);
    const float low2 = c.z * camera.tangentY(static_cast<float>(camera.height));
    const float high2 = c.z * camera.tangentY(0.0f);

    if (c.x - side > right2 || c.x + side < left2 || c.y - side > low2 || c.y + side < high2)
    {
        return;
    }

    float nearer = 1.0f - p.nearer * p.radius / c.z;

    nearer = nearer < kLeastNearer ? kLeastNearer : nearer;

    std::array<SmokeVertex, 4> corners;

    for (size_t i = 0; i < corners.size(); ++i)
    {
        const float x = i == 1 || i == 2 ? 1.0f : -1.0f;
        const float y = i > 1 ? 1.0f : -1.0f;
        const Vec3 whole = plus(plus(p.at, right, x * side), down, y * side);
        SmokeVertex& v = corners[i];

        v.at = {whole.x * nearer, whole.y * nearer, whole.z * nearer};
        v.roundX = x;
        v.roundY = y;
        v.tileX = tile.x + x * kPuffTile;
        v.tileY = tile.y + y * kPuffTile + p.drift;
        v.share = share;

        // Whole a little over the ground, gone a little under it.
        v.above = p.halo                      ? kHaloAbove
                  : p.flame                   ? kFlameAbove
                  : p.ground > kNoSmokeGround ? 0.7f + (whole.y - p.ground) / (0.5f * p.radius)
                                              : 1.0f;
        v.colour = colour;
    }

    // Over what it is drawn nearer than: the fire shows through the smoke around it. (The order goes by the straight
    // way from the eye for every kind of piece: by the depth along the view a trail behind a cloud would come after it
    // at the view's sides, and a turn of the view would change the order.)
    add(corners, away * p.radius * nearer);
}

void SoftSmoke::patch(const SmokePuff& p, const Vec3& sideU, const Vec3& sideV)
{
    if (camera_ == nullptr || !(p.share > kLeastShare))
    {
        return;
    }

    const Vec3 c = camera_->toCamera(p.at);

    if (!(c.z + p.radius > kNearestSmoke) || !room())
    {
        return;
    }

    const TilePlace tile = tilePlace(p.seed);
    constexpr float kNearer = 1.0f - kPatchLayers;
    std::array<SmokeVertex, 4> corners;

    for (size_t i = 0; i < corners.size(); ++i)
    {
        const float u = i == 1 || i == 2 ? 1.0f : -1.0f;
        const float w = i > 1 ? 1.0f : -1.0f;
        const Vec3 at = plus(plus(p.at, sideU, u * kPuffSpread), sideV, w * kPuffSpread);
        SmokeVertex& v = corners[i];

        v.at = {at.x * kNearer, at.y * kNearer, at.z * kNearer};
        v.roundX = u;
        v.roundY = w;
        v.tileX = tile.x + u * 0.25f;
        v.tileY = tile.y + w * 0.25f + p.drift;
        v.share = p.share;
        v.colour = bytesOf(p.colour);
    }

    // Under what stands on it.
    add(corners, squareRoot(dot(p.at, p.at)) + p.radius);
}

void SoftSmoke::ribbon(const SmokeRibbonPlace& a, const SmokeRibbonPlace& b, const SmokeColour& colour, uint32_t seed)
{
    if (camera_ == nullptr || !(a.share + b.share > kLeastShare))
    {
        return;
    }

    const ModernCamera& camera = *camera_;
    const float depthA = dot(camera.axes[2], a.at);
    const float depthB = dot(camera.axes[2], b.at);

    if ((depthA < kNearestSmoke && depthB < kNearestSmoke) || !room())
    {
        return;
    }

    const TilePlace tile = tilePlace(seed);

    // The whole tiles taken off both ends: the numbers stay small.
    const float whole = wholePart(a.along);
    const std::array<uint8_t, 4> bytes = bytesOf(colour);

    const auto corner = [&](const SmokeRibbonPlace& place, float sign)
    {
        SmokeVertex v;

        v.at = plus(place.at, place.across, sign * place.half * kRibbonSpread);

        float x = dot(camera.axes[0], place.across);
        float y = dot(camera.axes[1], place.across);
        const float length = squareRoot(x * x + y * y);

        x = length > 0.0f ? x / length : 1.0f;
        y = length > 0.0f ? y / length : 0.0f;
        v.roundX = sign * x;
        v.roundY = sign * y;
        v.tileX = tile.x + sign * kRibbonTile;
        v.tileY = tile.y + place.along - whole;
        v.share = place.share;
        v.colour = bytes;

        return v;
    };

    add({corner(a, 1.0f), corner(a, -1.0f), corner(b, -1.0f), corner(b, 1.0f)},
        0.5f * (squareRoot(dot(a.at, a.at)) + squareRoot(dot(b.at, b.at))));
}

void SoftSmoke::sort()
{
    // By the bits of the depths, 11 at a time, the least first; the order of equal ones stays.
    constexpr uint32_t kBits = 11;
    constexpr uint32_t kSlots = 1u << kBits;

    for (uint32_t pass = 0; pass < 3; ++pass)
    {
        std::array<uint16_t, kSlots> first{};
        const auto slotOf = [&](uint16_t piece) { return (~keys_[piece] >> (pass * kBits)) & (kSlots - 1); };

        for (size_t i = 0; i < count_; ++i)
        {
            ++first[slotOf(order_[i])];
        }

        uint16_t sum = 0;

        for (uint16_t& slot : first)
        {
            const uint16_t many = slot;

            slot = sum;
            sum = static_cast<uint16_t>(sum + many);
        }

        for (size_t i = 0; i < count_; ++i)
        {
            other_[first[slotOf(order_[i])]++] = order_[i];
        }

        for (size_t i = 0; i < count_; ++i)
        {
            order_[i] = other_[i];
        }
    }
}

void SoftSmoke::addBetween(float part)
{
    // Its smoke is of one cloud: every puff's shade near all the others' mean (the original's white and black faces
    // side by side stand for one grey).
    SmokeColour mean;
    float smoke = 0.0f;

    for (size_t n = 0; n < ages.nowCount; ++n)
    {
        const SmokePuff& p = ages.now[n];
        const float much = p.share * (1.0f - p.colour.glow);

        mean.r += much * p.colour.r;
        mean.g += much * p.colour.g;
        mean.b += much * p.colour.b;
        smoke += much;
    }

    if (smoke > 0.0f)
    {
        mean = {mean.r / smoke, mean.g / smoke, mean.b / smoke, 0.0f};
    }

    constexpr float kOneCloud = 0.65f;
    size_t i = 0;
    size_t k = 0;

    while (i < ages.nowCount || k < ages.nextCount)
    {
        const bool now = i < ages.nowCount && (k >= ages.nextCount || ages.now[i].path <= ages.next[k].path);
        const bool next = k < ages.nextCount && (i >= ages.nowCount || ages.next[k].path <= ages.now[i].path);
        SmokePuff p = now ? ages.now[i] : ages.next[k];

        if (now && next)
        {
            const SmokePuff& then = ages.next[k];

            p.at = {between(p.at.x, then.at.x, part), between(p.at.y, then.at.y, part),
                    between(p.at.z, then.at.z, part)};
            p.radius = between(p.radius, then.radius, part);
            p.share = between(p.share, then.share, part);
            p.drift = between(p.drift, then.drift, part);
            p.colour = mixed(p.colour, then.colour, part);
        }
        else
        {
            p.share *= now ? 1.0f - part : part;
        }

        if (smoke > 0.0f)
        {
            p.colour = mixed(p.colour, {mean.r, mean.g, mean.b, p.colour.glow}, kOneCloud * (1.0f - p.colour.glow));
        }

        puff(p);
        i += now ? 1 : 0;
        k += next ? 1 : 0;
    }
}

SmokeLight smokeLight(const ModernCamera& camera, const Vec3& sun, bool day, Smoke look)
{
    SmokeLight light;

    light.sun = {dot(camera.axes[0], sun), dot(camera.axes[1], sun), -dot(camera.axes[2], sun)};

    const bool strong = look == Smoke::Strong;

    if (day)
    {
        light.dark = strong ? 0.5f : 0.7f;
        light.lit = strong ? 0.95f : 0.58f;
        light.least = 0.08f;
    }
    else
    {
        light.dark = 0.9f;
        light.lit = 0.2f;
        light.least = 0.02f;
    }

    return light;
}

void makeBillowsTile(std::span<uint8_t> rgba, std::span<float> work)
{
    constexpr size_t side = kBillowsTile;

    if (rgba.size() < 4 * side * side || work.size() < side * side)
    {
        return;
    }

    float least = 1.0e9f;
    float most = -1.0e9f;

    for (size_t y = 0; y < side; ++y)
    {
        for (size_t x = 0; x < side; ++x)
        {
            float h = 0.0f;
            float share = 0.5f;
            int32_t cells = 7;

            for (uint32_t octave = 0; octave < 4; ++octave, share *= 0.42f, cells *= 2)
            {
                const float u = static_cast<float>(x) / side * static_cast<float>(cells);
                const float v = static_cast<float>(y) / side * static_cast<float>(cells);

                // Folded about the middle: round tops with creases between them.
                const float n = smoothNoise(u, v, cells, 31 + octave) * 2.0f - 1.0f;

                h += share * (n < 0.0f ? -n : n);
            }

            work[y * side + x] = h;
            least = h < least ? h : least;
            most = h > most ? h : most;
        }
    }

    const float scale = most > least ? 1.0f / (most - least) : 1.0f;
    const auto byteOf = [](float v) { return static_cast<uint8_t>(held(v) * 255.0f + 0.5f); };
    const auto at = [&](size_t x, size_t y) { return (work[(y % side) * side + (x % side)] - least) * scale; };

    for (size_t y = 0; y < side; ++y)
    {
        for (size_t x = 0; x < side; ++x)
        {
            uint8_t* out = &rgba[4 * (y * side + x)];

            out[0] = byteOf(0.5f - 4.0f * (at(x + 1, y) - at(x + side - 1, y)));
            out[1] = byteOf(0.5f - 4.0f * (at(x, y + 1) - at(x, y + side - 1)));
            out[2] =
                byteOf(smoothNoise(static_cast<float>(x) / side * 32.0f, static_cast<float>(y) / side * 32.0f, 32, 91));

            // Most of the tile lies low: the root brings its middle up.
            out[3] = byteOf(squareRoot(at(x, y)));
        }
    }
}

} // namespace reborn::render::modern
