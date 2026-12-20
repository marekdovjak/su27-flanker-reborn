#include "render/classic/Camera.h"

#include <array>

namespace reborn::render::classic
{

namespace x86 = core::x86;
namespace fixed = core::fixed;
using x86::DivisionFault;

namespace
{

constexpr int16_t kOne = 0x4000;
constexpr int32_t kTerrainCorners = 0x400; // DrawTerrainPolygon's buffer of corners on its stack

int16_t lowWord(int32_t value)
{
    return static_cast<int16_t>(value);
}

int16_t mulShift14Short(int32_t a, int32_t b)
{
    return lowWord(x86::sar(x86::mul(a, b), 14));
}

// One row of a short product through the applied pose's column c (the components of the three axes): 2 or 3 terms
// summed in 32 bits.
int32_t sum2(const Pose& m, int16_t Vector3s::*c, const Vertex2& v)
{
    return x86::add(x86::mul(int32_t{m.axes.axis[0].*c}, int32_t{v.x}), x86::mul(int32_t{m.axes.axis[1].*c}, int32_t{v.y}));
}

int32_t sum3(const Pose& m, int16_t Vector3s::*c, const Vector3s& v)
{
    return x86::add(x86::add(x86::mul(int32_t{m.axes.axis[0].*c}, int32_t{v.x}),
                             x86::mul(int32_t{m.axes.axis[1].*c}, int32_t{v.y})),
                    x86::mul(int32_t{m.axes.axis[2].*c}, int32_t{v.z}));
}

// A corner's coordinates through the applied pose: the sum >> 14, the position's low 16 bits added.
ClipCorner corner(const Pose& m, int32_t sx, int32_t sy, int32_t sz)
{
    return {x86::add(lowWord(x86::sar(sx, 14)), lowWord(m.position.x)),
            x86::add(lowWord(x86::sar(sy, 14)), lowWord(m.position.y)),
            x86::add(lowWord(x86::sar(sz, 14)), lowWord(m.position.z)), 0};
}

// The vertex functions' outcode: z <= 1 near, x and y against +-z (16-bit compares).
uint16_t outcode(const ClipCorner& c)
{
    uint16_t code = 0;
    if (!(c.z > 1))
    {
        code |= kOutNear;
    }
    if (!(c.z > c.x))
    {
        code |= kOutXPlus;
    }
    if (!(c.z > c.y))
    {
        code |= kOutYPlus;
    }
    const int16_t minusZ = x86::neg(c.z);
    if (!(minusZ < c.x))
    {
        code |= kOutXMinus;
    }
    if (!(minusZ < c.y))
    {
        code |= kOutYMinus;
    }
    return code;
}

// Every corner's outcode into the result: its low byte the OR, its high byte the AND.
void account(uint16_t& result, uint16_t code)
{
    result = static_cast<uint16_t>(result | code);
    result = static_cast<uint16_t>(result & ((code << 8) | 0xFF));
}

// A projected coordinate: the 32-bit sum (the position added whole) divided by z as a 16-bit idiv of dx:ax.
x86::Division<int16_t> project(int32_t sum, int32_t position, int16_t z)
{
    return x86::idiv(x86::add(sum, position), z);
}

} // namespace

// ---- the vertex functions ----

uint16_t cornersThrough(const Pose& applied, std::span<ClipCorner> out, std::span<const Vertex2> vertices)
{
    uint16_t result = 0xFF00;
    const size_t count = vertices.size() < out.size() ? vertices.size() : out.size();
    for (size_t i = 0; i < count; ++i)
    {
        const Vertex2& v = vertices[i];
        ClipCorner c = corner(applied, sum2(applied, &Vector3s::x, v), sum2(applied, &Vector3s::y, v),
                              sum2(applied, &Vector3s::z, v));
        c.code = outcode(c);
        out[i] = c;
        account(result, c.code);
    }
    return result;
}

uint16_t cornersThrough(const Pose& applied, std::span<ClipCorner> out, std::span<const Vector3s> vertices)
{
    uint16_t result = 0xFF00;
    const size_t count = vertices.size() < out.size() ? vertices.size() : out.size();
    for (size_t i = 0; i < count; ++i)
    {
        const Vector3s& v = vertices[i];
        ClipCorner c = corner(applied, sum3(applied, &Vector3s::x, v), sum3(applied, &Vector3s::y, v),
                              sum3(applied, &Vector3s::z, v));
        c.code = outcode(c);
        out[i] = c;
        account(result, c.code);
    }
    return result;
}

DivisionFault pointsThrough(const Pose& applied, std::span<ScreenPoint> out, std::span<const Vertex2> vertices)
{
    const size_t count = vertices.size() < out.size() ? vertices.size() : out.size();
    for (size_t i = 0; i < count; ++i)
    {
        const Vertex2& v = vertices[i];
        const int16_t z = x86::add(lowWord(x86::sar(sum2(applied, &Vector3s::z, v), 14)), lowWord(applied.position.z));
        const auto x = project(sum2(applied, &Vector3s::x, v), applied.position.x, z);
        if (x.faulted())
        {
            return x.fault;
        }
        const auto y = project(sum2(applied, &Vector3s::y, v), applied.position.y, z);
        if (y.faulted())
        {
            return y.fault;
        }
        out[i] = {x.quotient, y.quotient};
    }
    return DivisionFault::None;
}

DivisionFault pointsThrough(const Pose& applied, std::span<ScreenPoint> out, std::span<const Vector3s> vertices)
{
    const size_t count = vertices.size() < out.size() ? vertices.size() : out.size();
    for (size_t i = 0; i < count; ++i)
    {
        const Vector3s& v = vertices[i];
        const int16_t z = x86::add(lowWord(x86::sar(sum3(applied, &Vector3s::z, v), 14)), lowWord(applied.position.z));
        const auto x = project(sum3(applied, &Vector3s::x, v), applied.position.x, z);
        if (x.faulted())
        {
            return x.fault;
        }
        const auto y = project(sum3(applied, &Vector3s::y, v), applied.position.y, z);
        if (y.faulted())
        {
            return y.fault;
        }
        out[i] = {x.quotient, y.quotient};
    }
    return DivisionFault::None;
}

int32_t sphereInView(int32_t x, int32_t y, int32_t z, int32_t radius, int32_t scale)
{
    const int32_t scaled = fixed::mulShift14Wide(radius, scale);
    if (!(x86::add(z, scaled) > 0))
    {
        return -1;
    }
    const int32_t reach = x86::add(x86::mul(radius, int32_t{3}), z);
    const int32_t minusReach = x86::neg(reach);
    if (!(reach > y) || !(y > minusReach) || !(reach > x) || !(x > minusReach))
    {
        return -1;
    }
    return x86::add(x86::add(x86::sar(scaled, 2), scaled), int32_t{1}) < z ? 0 : 0x1F;
}

// ---- the transform ----

void Transform::link(Camera& owner)
{
    camera = &owner;
    saved = owner.current;
    owner.current = this;
}

void Transform::unlink()
{
    if (camera != nullptr)
    {
        camera->current = saved;
        camera = nullptr;
    }
}

void Transform::begin(Camera& owner, const Pose& modelPose, uint8_t newShift)
{
    link(owner);
    pose = modelPose;
    prepare(newShift);
}

void Transform::beginFromCurrent(Camera& owner)
{
    pose = owner.current->pose;
    clip = owner.current->clip;
    link(owner);
}

void Transform::prepare(uint8_t newShift)
{
    shift = newShift;
    unit = newShift;
    projected = false;
    const Vector3i position = {x86::sar(pose.position.x, newShift), x86::sar(pose.position.y, newShift),
                               x86::sar(pose.position.z, newShift)};
    const int32_t bits = fixed::bitLength(position);
    Vector3s away{};
    if (bits > 14)
    {
        const int32_t extra = bits - 14;
        extraShift = static_cast<uint8_t>(extra);
        away = {lowWord(x86::sar(x86::neg(position.x), extra)), lowWord(x86::sar(x86::neg(position.y), extra)),
                lowWord(x86::sar(x86::neg(position.z), extra))};
    }
    else
    {
        extraShift = 0;
        away = {x86::neg(lowWord(position.x)), x86::neg(lowWord(position.y)), x86::neg(lowWord(position.z))};
    }
    eye = fixed::toInner(pose.axes, away);

    const Vector3s& s = camera->scale;
    for (size_t k = 0; k < 3; ++k)
    {
        scaled.axes.axis[k] = {mulShift14Short(pose.axes.axis[k].x, s.x), mulShift14Short(pose.axes.axis[k].y, s.y),
                               mulShift14Short(pose.axes.axis[k].z, s.z)};
    }
    scaled.position = {fixed::mulShift14Wide(position.x, s.x), fixed::mulShift14Wide(position.y, s.y),
                       fixed::mulShift14Wide(position.z, s.z)};
    const int32_t scaledBits = fixed::bitLength(scaled.position);
    if (scaledBits > 14)
    {
        const int32_t extra = scaledBits - 14;
        for (auto& axis : scaled.axes.axis)
        {
            axis = {x86::sar(axis.x, extra), x86::sar(axis.y, extra), x86::sar(axis.z, extra)};
        }
        unit = x86::add(unit, static_cast<uint8_t>(extra));
        scaled.position = {x86::sar(scaled.position.x, extra), x86::sar(scaled.position.y, extra),
                           x86::sar(scaled.position.z, extra)};
    }
    applied = scaled;
}

void Transform::projectToPixels()
{
    projected = true;
    const int32_t halfWidth = camera->halfWidth;
    const int32_t halfHeight = camera->halfHeight;
    for (size_t k = 0; k < 3; ++k)
    {
        applied.axes.axis[k] = {mulShift14Short(scaled.axes.axis[k].x, halfWidth),
                                mulShift14Short(scaled.axes.axis[k].y, halfHeight), scaled.axes.axis[k].z};
    }
    applied.position = {x86::mul(scaled.position.x, halfWidth), x86::mul(scaled.position.y, halfHeight),
                        scaled.position.z};
}

uint16_t Transform::corners(std::span<ClipCorner> out, std::span<const Vertex2> vertices) const
{
    return cornersThrough(applied, out, vertices);
}

uint16_t Transform::corners(std::span<ClipCorner> out, std::span<const Vector3s> vertices) const
{
    return cornersThrough(applied, out, vertices);
}

DivisionFault Transform::points(std::span<ScreenPoint> out, std::span<const Vertex2> vertices) const
{
    return pointsThrough(applied, out, vertices);
}

DivisionFault Transform::points(std::span<ScreenPoint> out, std::span<const Vector3s> vertices) const
{
    return pointsThrough(applied, out, vertices);
}

ClipResult Transform::terrainPolygon(std::span<ScreenPoint> out, std::span<const Vertex2> vertices, bool closed) const
{
    if (projected)
    {
        if (out.size() < vertices.size())
        {
            return {0, ClipStatus::OutputFull, DivisionFault::None};
        }
        const DivisionFault fault = points(out, vertices);
        if (fault != DivisionFault::None)
        {
            return {0, ClipStatus::DivisionFault, fault};
        }
        return {static_cast<int16_t>(vertices.size()), ClipStatus::Done, DivisionFault::None};
    }
    if (vertices.size() > static_cast<size_t>(kTerrainCorners))
    {
        return {0, ClipStatus::InputTooLong, DivisionFault::None};
    }
    if (camera == nullptr)
    {
        return {0, ClipStatus::ReadPastEnd, DivisionFault::None};
    }
    std::array<ClipCorner, kTerrainCorners> buffer{};
    const std::span<ClipCorner> made(buffer.data(), vertices.size());
    if ((corners(made, vertices) & 0xFF00) != 0)
    {
        return {0, ClipStatus::Done, DivisionFault::None};
    }
    return clipAndProject(camera->halfWidth, camera->halfHeight, out, made, closed);
}

ClipResult Transform::polygonFromVertices(std::span<ScreenPoint> out, std::span<const ClipCorner> clipCorners,
                                          std::span<const ScreenPoint> projectedPoints,
                                          std::span<const uint16_t> indices, bool closed) const
{
    if (indices.size() <= 1)
    {
        return {0, ClipStatus::Done, DivisionFault::None};
    }
    if (projected)
    {
        if (out.size() < indices.size())
        {
            return {0, ClipStatus::OutputFull, DivisionFault::None};
        }
        for (size_t i = 0; i < indices.size(); ++i)
        {
            if (indices[i] >= projectedPoints.size())
            {
                return {0, ClipStatus::ReadPastEnd, DivisionFault::None};
            }
            out[i] = projectedPoints[indices[i]];
        }
        return {static_cast<int16_t>(indices.size()), ClipStatus::Done, DivisionFault::None};
    }
    if (camera == nullptr)
    {
        return {0, ClipStatus::ReadPastEnd, DivisionFault::None};
    }
    return clipIndexed(camera->halfWidth, camera->halfHeight, out, clipCorners, indices, closed);
}

int32_t Transform::distanceTo(const Vector3s& point) const
{
    Vector3s p = point;
    if (extraShift != 0)
    {
        p = {x86::sar(p.x, extraShift), x86::sar(p.y, extraShift), x86::sar(p.z, extraShift)};
    }
    int32_t length = fixed::approxLength3(int32_t{eye.x} - p.x, int32_t{eye.y} - p.y, int32_t{eye.z} - p.z);
    int16_t count = x86::add(static_cast<int16_t>(shift), static_cast<int16_t>(extraShift));
    count = x86::sub(count, camera != nullptr ? camera->distanceShift : int16_t{5});
    if (count > 0)
    {
        length = x86::shl(length, count & 0xFF);
        return length > 0x7FFF ? 0x7FFF : length;
    }
    if (count < 0)
    {
        return x86::sar(length, static_cast<uint8_t>(-count));
    }
    return length;
}

int32_t Transform::facing(const Vector3s& point, const Vector3s& normal) const
{
    Vector3s p = point;
    if (extraShift != 0)
    {
        p = {x86::sar(p.x, extraShift), x86::sar(p.y, extraShift), x86::sar(p.z, extraShift)};
    }
    const Vector3s toEye = {x86::sub(eye.x, p.x), x86::sub(eye.y, p.y), x86::sub(eye.z, p.z)};
    return fixed::dot14(toEye, normal);
}

// ---- the screen view and the camera ----

void ScreenView::set(int16_t newLeft, int16_t newTop, int16_t newWidth, int16_t newHeight)
{
    left = newLeft;
    originX = newLeft;
    right = x86::sub(x86::add(newLeft, newWidth), int16_t{1});
    top = newTop;
    originY = newTop;
    bottom = x86::sub(x86::add(newTop, newHeight), int16_t{1});
    width = newWidth;
    height = newHeight;
}

Camera::Camera(int16_t targetWidth, int16_t targetHeight, int16_t aspectX, int16_t aspectY)
{
    view.set(0, 0, targetWidth, targetHeight);
    own.camera = nullptr;
    distanceShift = 5;
    (void)init(aspectX, aspectY);
}

DivisionFault Camera::init(int16_t aspectX, int16_t aspectY)
{
    corners.distance = kOne;
    const auto tall = x86::idiv(int64_t{x86::mul(int32_t{view.height}, int32_t{aspectX})}, int32_t{aspectY});
    if (tall.faulted())
    {
        return tall.fault;
    }
    const int32_t wide = view.width;
    const int32_t larger = tall.quotient > wide ? tall.quotient : wide;
    flags = 0;
    unknown16 = 0;
    const auto right = x86::idiv(int64_t{x86::shl(wide, 14)}, larger);
    if (right.faulted())
    {
        return right.fault;
    }
    corners.right = lowWord(right.quotient);
    corners.left = x86::neg(corners.right);
    const auto bottom = x86::idiv(int64_t{x86::shl(tall.quotient, 14)}, larger);
    corners.bottom = lowWord(bottom.quotient);
    corners.top = x86::neg(corners.bottom);
    own.pose = {fixed::identityAxes(), {0, 0, 0}};
    pose = {fixed::identityAxes(), {0, 0, 0}};
    return prepare();
}

DivisionFault Camera::prepare()
{
    const auto magnitude = [](int32_t v) { return v < 0 ? -v : v; };
    const int32_t left = corners.left;
    const int32_t right = corners.right;
    const int32_t top = corners.top;
    const int32_t bottom = corners.bottom;
    const int32_t acrossX = magnitude(left) > magnitude(right) ? magnitude(left) : magnitude(right);
    const int32_t acrossY = magnitude(top) > magnitude(bottom) ? magnitude(top) : magnitude(bottom);

    int32_t spanX = left - right;
    if (spanX == 0)
    {
        spanX = 1;
    }
    view.originX =
        x86::add(view.left, lowWord(x86::idiv(int64_t{x86::mul(int32_t{view.width}, left)}, spanX).quotient));
    int32_t spanY = top - bottom;
    if (spanY == 0)
    {
        spanY = 1;
    }
    view.originY =
        x86::add(view.top, lowWord(x86::idiv(int64_t{x86::mul(int32_t{view.height}, top)}, spanY).quotient));
    halfWidth = x86::add(x86::sar(view.width, 1), int16_t{1});
    halfHeight = x86::add(x86::sar(view.height, 1), int16_t{1});

    int32_t smaller = 0;
    if (acrossY > acrossX)
    {
        scale.x = kOne;
        smaller = x86::shl(acrossX, 14);
        const auto q = x86::idiv(int64_t{smaller}, acrossY);
        scale.y = lowWord(q.quotient);
    }
    else
    {
        scale.y = kOne;
        smaller = x86::shl(acrossY, 14);
        const auto q = x86::idiv(int64_t{smaller}, acrossX);
        if (q.faulted())
        {
            return q.fault;
        }
        scale.x = lowWord(q.quotient);
    }
    const auto depth = x86::idiv(int64_t{smaller}, int32_t{corners.distance});
    if (depth.faulted())
    {
        return depth.fault;
    }
    scale.z = lowWord(depth.quotient);

    const fixed::InvertedPose inverse = fixed::invert(pose);
    if (inverse.fault != DivisionFault::None)
    {
        return inverse.fault;
    }
    own.pose = inverse.pose;
    current = &own;
    return DivisionFault::None;
}

DivisionFault Camera::setCorners(int16_t left, int16_t top, int16_t right, int16_t bottom, int32_t distance)
{
    corners.left = left;
    corners.top = top;
    corners.right = right;
    corners.bottom = bottom;
    corners.distance = distance > 0 ? lowWord(distance) : int16_t{-1};
    return prepare();
}

DivisionFault Camera::setViewRect(int16_t left, int16_t top, int16_t width, int16_t height)
{
    view.set(left, top, width, height);
    return prepare();
}

void Camera::setPose(const Vector3i& position, const Vector3s& axis2, const Vector3s& axis1, const Vector3s& axis0)
{
    pose.axes.axis[0] = axis0;
    pose.axes.axis[1] = axis1;
    pose.axes.axis[2] = axis2;
    pose.position = position;
    own.pose = fixed::invertRigid(pose);
}

void Camera::lookAlong(const Vector3i& position, const Vector3s& forward, const Vector3s& up, uint32_t lookFlags)
{
    Vector3s& axis2 = pose.axes.axis[2];
    Vector3s& axis1 = pose.axes.axis[1];
    axis2 = forward;
    if ((lookFlags & 1) != 0)
    {
        (void)fixed::normalize(axis2);
    }
    if ((lookFlags & 2) != 0)
    {
        axis1 = up;
        (void)fixed::normalize(axis1);
        const int32_t along = lowWord(fixed::dot14(axis2, axis1));
        axis1.x = x86::sub(axis1.x, mulShift14Short(axis2.x, along));
        axis1.y = x86::sub(axis1.y, mulShift14Short(axis2.y, along));
        axis1.z = x86::sub(axis1.z, mulShift14Short(axis2.z, along));
        (void)fixed::normalize(axis1);
    }
    pose.axes.axis[0] = fixed::cross14(axis1, axis2);
    pose.position = position;
    own.pose = fixed::invertRigid(pose);
}

int32_t Camera::distanceTo(const Vector3i& point) const
{
    const int32_t length = fixed::approxLength3(x86::sub(pose.position.x, point.x), x86::sub(pose.position.y, point.y),
                                                x86::sub(pose.position.z, point.z));
    const int32_t shifted = x86::sar(length, distanceShift & 0xFF);
    return shifted > 0x7FFF ? 0x7FFF : shifted;
}

fixed::Quotient Camera::sphereVisible(const Vector3s& centre, int32_t radius) const
{
    const int32_t z = centre.z;
    if (!(x86::add(z, radius) > 0))
    {
        return {-1, DivisionFault::None};
    }
    const int32_t depth = x86::mul(int32_t{scale.z}, z);
    const int32_t reach = x86::add(x86::sar(radius, 1), radius);
    const auto alongY = x86::idiv(int64_t{depth}, int32_t{scale.y});
    if (alongY.faulted())
    {
        return {0, alongY.fault};
    }
    const int32_t limitY = x86::add(alongY.quotient, reach);
    if (!(centre.y < limitY) || !(x86::neg(limitY) < centre.y))
    {
        return {-1, DivisionFault::None};
    }
    const auto alongX = x86::idiv(int64_t{depth}, int32_t{scale.x});
    if (alongX.faulted())
    {
        return {0, alongX.fault};
    }
    const int32_t limitX = x86::add(alongX.quotient, reach);
    if (!(centre.x < limitX) || !(x86::neg(limitX) < centre.x))
    {
        return {-1, DivisionFault::None};
    }
    const int32_t near = x86::add(x86::sub(reach, x86::sar(radius, 2)), int32_t{1});
    return {near < z ? 0 : 0x1F, DivisionFault::None};
}

int32_t Camera::sphereInView(Vector3s& out, const Vector3s& centre, int32_t radius) const
{
    const Transform& t = *current;
    if (t.extraShift != 0)
    {
        radius = x86::sar(radius, t.extraShift);
    }
    const Pose& m = t.scaled;
    out = {x86::add(lowWord(x86::sar(sum3(m, &Vector3s::x, centre), 14)), lowWord(m.position.x)),
           x86::add(lowWord(x86::sar(sum3(m, &Vector3s::y, centre), 14)), lowWord(m.position.y)),
           x86::add(lowWord(x86::sar(sum3(m, &Vector3s::z, centre), 14)), lowWord(m.position.z))};
    const int32_t z = out.z;
    const int32_t scaled = x86::sar(x86::mul(int32_t{scale.z}, radius), 14);
    const int32_t reach = x86::add(z, radius);
    if (!(x86::add(z, reach) > 0))
    {
        return -1;
    }
    const int32_t minusReach = x86::neg(reach);
    if (!(reach > out.y) || !(out.y > minusReach) || !(reach > out.x) || !(out.x > minusReach))
    {
        return -1;
    }
    return x86::add(x86::add(x86::sar(scaled, 2), scaled), int32_t{1}) < z ? 0 : 0x1F;
}

void Camera::beginScene(Transform& root)
{
    sunDirCamera = fixed::toOuter(own.pose.axes, sunDir);
    if ((flags & 1) != 0)
    {
        Pose shear = {fixed::identityAxes(), {0, 0, 0}};
        const int32_t up = sunDir.y > 0x251E ? int32_t{sunDir.y} : 0x251E;
        shear.axes.axis[1] = {lowWord(x86::neg(x86::idiv(int64_t{x86::shl(int32_t{sunDir.x}, 14)}, up).quotient)), 0,
                              lowWord(x86::neg(x86::idiv(int64_t{x86::shl(int32_t{sunDir.z}, 14)}, up).quotient))};
        flattened = fixed::compose(own.pose, fixed::compose(shear, pose));
    }
    root.begin(*this, own.pose, 0);
}

void Camera::endScene(Transform& root)
{
    root.unlink();
}

} // namespace reborn::render::classic
