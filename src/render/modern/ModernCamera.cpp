#include "render/modern/ModernCamera.h"

#include <bit>

namespace reborn::render::modern
{

namespace
{
constexpr float kOne = 16384.0f; // the poses' 1.14

int32_t magnitude(int32_t v)
{
    return v < 0 ? -v : v;
}
} // namespace

float squareRoot(float value)
{
    if (!(value > 0.0f))
    {
        return 0.0f;
    }

    // A first guess from the exponent's half, then Newton's steps (each doubles the correct digits).
    float root = std::bit_cast<float>((std::bit_cast<uint32_t>(value) >> 1) + 0x1FC00000u);

    for (int i = 0; i < 4; ++i)
    {
        root = 0.5f * (root + value / root);
    }

    return root;
}

float tangentOfDegrees(float degrees)
{
    if (degrees < 0.0f)
    {
        degrees = 0.0f;
    }

    if (degrees > 89.0f)
    {
        degrees = 89.0f;
    }

    // The series of the sine and the cosine in double, to x^21: their error far below a float's at 89 degrees.
    const double x = static_cast<double>(degrees) * 3.14159265358979323846 / 180.0;
    const double x2 = x * x;
    double sine = 0.0;
    double cosine = 0.0;
    double sineTerm = x;
    double cosineTerm = 1.0;

    for (int n = 0; n < 11; ++n)
    {
        sine += sineTerm;
        cosine += cosineTerm;
        sineTerm *= -x2 / static_cast<double>((2 * n + 2) * (2 * n + 3));
        cosineTerm *= -x2 / static_cast<double>((2 * n + 1) * (2 * n + 2));
    }

    return static_cast<float>(sine / cosine);
}

bool ModernCamera::place(const scene::ViewCamera& view, const CameraTarget& target)
{
    const scene::ViewRect& rect = view.rect;
    const scene::ViewCorners& corners = view.corners;

    if (target.width <= 0 || target.height <= 0 || rect.width <= 0 || rect.height <= 0 || corners.distance <= 0)
    {
        return false;
    }

    const int32_t acrossX =
        magnitude(corners.left) > magnitude(corners.right) ? magnitude(corners.left) : magnitude(corners.right);
    const int32_t acrossY =
        magnitude(corners.top) > magnitude(corners.bottom) ? magnitude(corners.top) : magnitude(corners.bottom);

    if (acrossX == 0 || acrossY == 0 || corners.right == 0 || corners.bottom == 0)
    {
        return false;
    }

    // The original's view on the screen (the classic camera's prepare): its centre from the corners, its half sizes.
    const int32_t spanX = corners.left - corners.right == 0 ? 1 : corners.left - corners.right;
    const int32_t spanY = corners.top - corners.bottom == 0 ? 1 : corners.top - corners.bottom;

    originX = rect.left + static_cast<int32_t>(int64_t{rect.width} * corners.left / spanX);
    originY = rect.top + static_cast<int32_t>(int64_t{rect.height} * corners.top / spanY);
    halfWidth = (rect.width >> 1) + 1;
    halfHeight = (rect.height >> 1) + 1;
    cornerTangentX = static_cast<float>(corners.right) / static_cast<float>(corners.distance);
    cornerTangentY = static_cast<float>(corners.bottom) / static_cast<float>(corners.distance);

    // The target: the view's height over the target's, the view's middle across in the target's middle; a pixel's
    // centre (i + 0.5) where the original's pixel i is.
    width = target.width;
    height = target.height;
    scale = static_cast<float>(target.height) / static_cast<float>(rect.height);
    centreX = static_cast<float>(target.width) * 0.5f +
              (static_cast<float>(originX) + 0.5f - (static_cast<float>(rect.left) + rect.width * 0.5f)) * scale;
    centreY = (static_cast<float>(originY) + 0.5f - static_cast<float>(rect.top)) * scale;

    // The original's projection: the half size over the corner's tangent (its scale.x / scale.z is distance / acrossX).
    const float originalX = static_cast<float>(halfWidth) * corners.distance / static_cast<float>(acrossX);
    const float originalY = static_cast<float>(halfHeight) * corners.distance / static_cast<float>(acrossY);

    pixelsX = originalX * scale;
    pixelsY = originalY * scale;

    if (target.fieldOfView != kFieldOfViewOriginal)
    {
        // The vertical angle over the target's height, the pixels' shape the original's.
        const float half = tangentOfDegrees(static_cast<float>(target.fieldOfView) * 0.5f);

        pixelsY = static_cast<float>(target.height) * 0.5f / half;
        pixelsX = pixelsY * originalX / originalY;
        centreX = static_cast<float>(target.width) * 0.5f;
        centreY = static_cast<float>(target.height) * 0.5f;
    }

    centreX += target.axis;

    position = view.pose.position;
    fraction = Vec3{};

    for (size_t i = 0; i < 3; ++i)
    {
        const core::fixed::Vector3s& a = view.pose.axes.axis[i];
        Vec3 axis{a.x / kOne, a.y / kOne, a.z / kOne};
        const float length = squareRoot(dot(axis, axis));

        if (!(length > 0.0f))
        {
            return false;
        }

        axes[i] = Vec3{axis.x / length, axis.y / length, axis.z / length};
    }

    return true;
}

void ModernCamera::refine(const scene::smooth::SmoothPose& pose)
{
    // The integers nearest, the rest apart (doubles hold the integers exactly).
    const auto nearest = [](double v) { return static_cast<int32_t>(v < 0.0 ? v - 0.5 : v + 0.5); };

    position = core::fixed::Vector3i{nearest(pose.position.x), nearest(pose.position.y), nearest(pose.position.z)};
    fraction = Vec3{static_cast<float>(pose.position.x - position.x), static_cast<float>(pose.position.y - position.y),
                    static_cast<float>(pose.position.z - position.z)};

    for (size_t i = 0; i < 3; ++i)
    {
        const scene::smooth::Vec3d& a = pose.axes[i];
        const double l = scene::smooth::length(a);

        if (l > 0.0)
        {
            axes[i] = Vec3{static_cast<float>(a.x / l), static_cast<float>(a.y / l), static_cast<float>(a.z / l)};
        }
    }
}

Vec3 ModernCamera::relative(const core::fixed::Vector3i& point) const
{
    return Vec3{static_cast<float>(int64_t{point.x} - position.x) - fraction.x,
                static_cast<float>(int64_t{point.y} - position.y) - fraction.y,
                static_cast<float>(int64_t{point.z} - position.z) - fraction.z};
}

Vec3 ModernCamera::relativeSmoothed(const scene::smooth::Vec3d& point) const
{
    return Vec3{static_cast<float>(point.x - position.x - fraction.x),
                static_cast<float>(point.y - position.y - fraction.y),
                static_cast<float>(point.z - position.z - fraction.z)};
}

Vec3 ModernCamera::toCamera(const Vec3& relative) const
{
    return Vec3{dot(axes[0], relative), dot(axes[1], relative), dot(axes[2], relative)};
}

bool ModernCamera::project(const Vec3& camera, float& x, float& y) const
{
    if (!(camera.z > 0.0f))
    {
        return false;
    }

    x = centreX + pixelsX * camera.x / camera.z;
    y = centreY + pixelsY * camera.y / camera.z;

    return true;
}

void ModernCamera::matrix(float nearPlane, float farPlane, std::array<float, 16>& out) const
{
    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);

    // The projection's rows over the camera's (x, y, z, 1): the target's x and y (y down) to GL's, the depth.
    const std::array<std::array<float, 4>, 4> p = {{
        {2.0f * pixelsX / w, 0.0f, 2.0f * centreX / w - 1.0f, 0.0f},
        {0.0f, -2.0f * pixelsY / h, 1.0f - 2.0f * centreY / h, 0.0f},
        {0.0f, 0.0f, (farPlane + nearPlane) / (farPlane - nearPlane),
         -2.0f * farPlane * nearPlane / (farPlane - nearPlane)},
        {0.0f, 0.0f, 1.0f, 0.0f},
    }};

    // Times the rotation into the camera's axes (its rows the axes).
    for (size_t row = 0; row < 4; ++row)
    {
        for (size_t column = 0; column < 3; ++column)
        {
            const float sum = p[row][0] * (column == 0   ? axes[0].x
                                           : column == 1 ? axes[0].y
                                                         : axes[0].z) +
                              p[row][1] * (column == 0   ? axes[1].x
                                           : column == 1 ? axes[1].y
                                                         : axes[1].z) +
                              p[row][2] * (column == 0   ? axes[2].x
                                           : column == 1 ? axes[2].y
                                                         : axes[2].z);

            out[column * 4 + row] = sum;
        }

        out[12 + row] = p[row][3];
    }
}

float depthRatio(int32_t depthBits)
{
    if (depthBits < 12)
    {
        depthBits = 12;
    }

    if (depthBits > 32)
    {
        depthBits = 32;
    }

    return static_cast<float>(uint64_t{1} << static_cast<uint32_t>(depthBits)) / 1024.0f;
}

size_t depthPasses(float nearPlane, float farPlane, int32_t depthBits, std::span<DepthPass> out)
{
    if (!(nearPlane > 0.0f) || !(farPlane > nearPlane) || out.empty())
    {
        return 0;
    }

    const float ratio = depthRatio(depthBits);

    // The boundaries from the near end: near, near * ratio, ... up to far.
    size_t count = 1;

    for (float at = nearPlane * ratio; at < farPlane && count < out.size(); at *= ratio)
    {
        ++count;
    }

    float to = farPlane;

    for (size_t i = 0; i < count; ++i)
    {
        // The pass i from the far end: from near * ratio^(count - 1 - i) to the one above it (the nearest to near).
        float from = nearPlane;

        for (size_t k = 0; k + 1 + i < count; ++k)
        {
            from *= ratio;
        }

        out[i] = DepthPass{i + 1 == count ? nearPlane : from, to};
        to = from;
    }

    return count;
}

} // namespace reborn::render::modern
