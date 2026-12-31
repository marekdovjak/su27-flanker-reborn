#include "scene/RadarScreen.h"

#include "core/X86.h"
#include "scene/HudDraw.h"
#include "scene/TextFormat.h"
#include "sim/Aircraft.h"
#include "sim/GroundObjects.h"
#include "sim/Navigation.h"
#include "sim/SideContacts.h"
#include "sim/Weapon.h"
#include "sim/World.h"

namespace reborn::scene
{

namespace
{
using core::fixed::cosine;
using core::fixed::mulShift14Wide;
using core::fixed::sine;
using core::fixed::TrigTables;
using core::fixed::Vector3i;
using core::x86::add;
using core::x86::mul;
using core::x86::neg;
using core::x86::sar;
using core::x86::shl;
using core::x86::sub;
using hud::divide;
using hud::mulDivInt;
using hud::remainder;

// What the map shows, by the master mode (the original's bits).
enum MapPart : uint32_t
{
    kMapRoute = 0x1,     // the route's waypoints
    kMapAirfields = 0x2, // the airfields and the approach
    kMapEmitters = 0x4,  // the radar warning's emitters
    kMapContacts = 0x8,  // the screen's contacts
    kMapTarget = 0x20,   // the locked target's name and data
};

// The engine colours the frame draws with (the original's).
constexpr uint8_t kPlainColour = 0x44;
constexpr uint8_t kPictureColour = 0x45;
constexpr uint8_t kPatchColour = 0x43;
constexpr uint8_t kGridColour = 0x4C;

// The two camera pictures' half widths, the TV's distance and the shift of a distance (the original's).
constexpr int32_t kTvHalfWidth = 100;
constexpr int32_t kScopeHalfWidth = 400;
constexpr int32_t kTvDistance = 0xC80;
constexpr int32_t kTvDistanceShift = 7;

constexpr int32_t kZoomLeast = 3;
constexpr int32_t kZoomMost = 8;
constexpr int32_t kZoomLeastNav = 4;
// The map's scale: this many world units >> 9 across the box, doubled by each step of the zoom.
constexpr int32_t kScaleStep = 0x3E;
// The own aircraft's row with the map centred ahead of it.
constexpr int16_t kOwnRow = 0x21;

int16_t short16(int32_t value)
{
    return static_cast<int16_t>(value);
}

// MulFrac14: (a * b) >> 14, the product in 32 bits.
int32_t mulFrac14(int32_t a, int32_t b)
{
    return sar(mul(a, b), 14);
}

// DivFrac14: (a << 14) / b, in 32 bits.
int32_t divFrac14(int32_t a, int32_t b)
{
    return divide(shl(a, 14), b);
}

} // namespace

void RadarScreenMap::toScreen(int16_t* out, const Vector3i& at) const
{
    const int16_t dx = short16(sar(sub(at.x, centreX), 9));
    const int16_t dz = short16(sar(sub(at.z, centreZ), 9));
    out[0] = short16(add(short16(mulFrac14(xFromZ, dz)), short16(mulFrac14(xFromX, dx))));
    out[1] = short16(add(short16(mulFrac14(yFromZ, dz)), short16(mulFrac14(yFromX, dx))));
}

RadarScreenMap setupMap(const RadarScreenInputs& in, int32_t zoom, bool ahead, const TrigTables& trig)
{
    RadarScreenMap m;
    const int16_t angle = short16(in.heading & 0xFFC0);
    const int16_t cos = short16(cosine(trig, angle));
    const int16_t sin = short16(neg(sine(trig, angle)));
    const int16_t scale = short16(shl(kScaleStep, zoom & 0x1F));
    m.xFromX = short16(neg(mulDivInt(sin, 2 * kRadarScreenHalfX, scale)));
    m.xFromZ = short16(mulDivInt(cos, 2 * kRadarScreenHalfX, scale));
    m.yFromX = short16(neg(mulDivInt(cos, 2 * kRadarScreenHalfY, scale)));
    m.yFromZ = short16(neg(mulDivInt(sin, 2 * kRadarScreenHalfY, scale)));
    m.centreX = in.position.x;
    m.centreZ = in.position.z;
    if (ahead)
    {
        // The reach in 32 bits (the original's `(int)scale << 7`): the scale is a short, the shift is not.
        const int32_t reach = shl(int32_t{scale}, 7);
        m.centreX = add(m.centreX, mulShift14Wide(reach, cos));
        m.centreZ = add(m.centreZ, mulShift14Wide(reach, sin));
    }
    return m;
}

namespace
{
class ScreenDraw
{
public:
    ScreenDraw(OverlayList& list, const OverlayData& data, const RadarScreenInputs& in, RadarScreenState& state,
               const TrigTables& trig)
        : list_(list), data_(data), t_(data.instruments), in_(in), state_(state), trig_(trig)
    {
    }

    void draw();

private:
    std::span<uint8_t> glyphOf(size_t index) const
    {
        return data_.screenGlyph(index);
    }
    void symbol(size_t index, int32_t x, int32_t y)
    {
        const std::span<uint8_t> bytes = glyphOf(index);
        if (!bytes.empty())
        {
            list_.symbol(bytes, x, y);
        }
    }
    void text(const data::OverlayText& format, int32_t x, int32_t y, std::span<const FormatArg> args)
    {
        char buffer[OverlayItem::kMaxText];
        const size_t n = formatText(buffer, format.view(), args);
        list_.text(x, y, buffer, static_cast<int32_t>(n));
    }
    // The four lines of a square, in the original's order and directions (Draw2D::drawRectOutline).
    void rectOutline(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
    {
        list_.line(x1, y1, x2, y1);
        list_.line(x1, y1, x1, y2);
        list_.line(x2, y2, x1, y2);
        list_.line(x2, y2, x2, y1);
    }
    void frame(uint32_t flags);
    // The camera's corners for a half width (the original's setCameraCorners): across +-half, up by the rectangle's
    // aspect and the screen's, at the distance.
    void cameraCorners(int32_t half, int32_t distance);
    // The camera placed and its scene asked for: the background in the picture's colour, then the marker the
    // renderers draw its world at.
    void cameraPicture(const core::fixed::Vector3i& at, const core::fixed::Vector3s& forward,
                       const core::fixed::Vector3s& up, uint32_t look, const core::fixed::Vector3s& keptUp,
                       const core::fixed::Vector3i& centre, int32_t shift, bool scope);
    void contact(int32_t marks, int32_t x, int32_t y, int32_t heading);
    void drawMap(uint32_t parts, uint32_t frameFlags, bool ahead);
    void drawScope();
    void drawTv();

    OverlayList& list_;
    const OverlayData& data_;
    const data::InstrumentTables& t_;
    const RadarScreenInputs& in_;
    RadarScreenState& state_;
    const TrigTables& trig_;
    // The screen's contacts as this picture draws them: the locked target's place is written into its entry before
    // the contacts are drawn, as the original writes it into its own array.
    sim::RadarScreenContacts contacts_{};
};

// RadarScreen::drawFrame: the background, the patch, the grid, then in the screen's colour the scale, the number, the
// marker, the square, the edge marks and the middle's marker.
void ScreenDraw::frame(uint32_t flags)
{
    list_.setBitmapMode(0);
    list_.setFillMode(0);
    if ((flags & kFrameBackground) != 0)
    {
        list_.setColour((flags & kFramePicture) != 0 ? kPictureColour : kPlainColour);
        list_.rectangle(-kRadarScreenHalfX, -kRadarScreenHalfY, kRadarScreenHalfX, kRadarScreenHalfY);
    }
    if ((flags & kFrameSectorPatch) != 0)
    {
        list_.setColour(kPatchColour);
        const OverlayCorner patch[5] = {{0, kRadarScreenHalfY},
                                        {-kRadarScreenHalfX, 0x20},
                                        {-kRadarScreenHalfX, kRadarScreenHalfY},
                                        {kRadarScreenHalfX, kRadarScreenHalfY},
                                        {kRadarScreenHalfX, 0x20}};
        list_.polygon(patch);
    }
    if ((flags & kFrameGrid) != 0)
    {
        list_.setColour(kGridColour);
        list_.line(-kRadarScreenHalfX, -0x21, kRadarScreenHalfX, -0x21);
        list_.line(-kRadarScreenHalfX, 0, kRadarScreenHalfX, 0);
        list_.line(-kRadarScreenHalfX, 0x21, kRadarScreenHalfX, 0x21);
        list_.line(-0x22, -kRadarScreenHalfY, -0x22, kRadarScreenHalfY);
        list_.line(0, -kRadarScreenHalfY, 0, kRadarScreenHalfY);
        list_.line(0x22, -kRadarScreenHalfY, 0x22, kRadarScreenHalfY);
    }
    list_.setColour(t_.radarScreenColour);
    if ((flags & kFrameScale) != 0)
    {
        char buffer[OverlayItem::kMaxText];
        const FormatArg args[] = {shl(int32_t{1}, in_.zoom & 0x1F)};
        const int32_t n = static_cast<int32_t>(formatText(buffer, t_.radarScaleFormat.view(), args));
        list_.text(sub(int32_t{0x33}, mul(n, 4)), 0x34, buffer, n);
    }
    if ((flags & kFrameNumber) != 0)
    {
        char buffer[OverlayItem::kMaxText];
        const FormatArg args[] = {state_.number};
        const int32_t n = static_cast<int32_t>(formatText(buffer, t_.radarCornerNumberFormat.view(), args));
        list_.text(sub(int32_t{-0x33}, mul(n, 4)), 0x34, buffer, n);
    }
    if ((flags & kFrameMarker) != 0)
    {
        symbol(9, mulFrac14(state_.markerX, kRadarScreenHalfX), mulFrac14(state_.markerY, kRadarScreenHalfY));
    }
    if ((flags & kFrameSquare) != 0)
    {
        rectOutline(-0x14, -0x14, 0x14, 0x14);
    }
    if ((flags & kFrameEdgeMarks) != 0)
    {
        const int32_t x = mulFrac14(state_.markerX, 0x3D);
        const int32_t y = mulFrac14(state_.markerY, 0x3B);
        symbol(0xB, x, -0x3F);
        symbol(0xA, -0x41, y);
    }
    if ((flags & kFrameCentre) != 0)
    {
        symbol(9, 0, 0);
    }
}

void ScreenDraw::cameraCorners(int32_t half, int32_t distance)
{
    int32_t up = mulDivInt(half, kRadarScreenCameraHeight, kRadarScreenCameraWidth);
    up = mulDivInt(up, data_.screenAspect[1], data_.screenAspect[0]);
    RadarScreenCamera& camera = state_.camera;
    camera.cornerLeft = short16(neg(half));
    camera.cornerTop = short16(neg(up));
    camera.cornerRight = short16(half);
    camera.cornerBottom = short16(up);
    camera.cornerDistance = short16(distance < 1 ? -1 : distance);
}

void ScreenDraw::cameraPicture(const Vector3i& at, const core::fixed::Vector3s& forward,
                               const core::fixed::Vector3s& up, uint32_t look, const core::fixed::Vector3s& keptUp,
                               const Vector3i& centre, int32_t shift, bool scope)
{
    RadarScreenCamera& camera = state_.camera;
    camera.pose.axes = core::fixed::lookAlong(forward, up, look, keptUp);
    camera.pose.position = at;
    camera.distanceShift = short16(shift);
    camera.centre = centre;
    camera.scope = scope;
    camera.drawn = true;
    // The camera's own background, then its world: a renderer draws it at the marker, inside the clip in force.
    frame(kFramePicture);
    list_.scene();
}

// RadarScreen::drawContact: the glyph by the marks' low three bits; with a heading a line from 4 pixels out along it
// (turned by the player's heading) to 4 more.
void ScreenDraw::contact(int32_t marks, int32_t x, int32_t y, int32_t heading)
{
    symbol(static_cast<size_t>((marks & sim::kContactGlyphMask) + 1), x, y);
    if ((marks & sim::kContactHeading) == 0)
    {
        return;
    }
    const int16_t angle = short16(sub(heading, in_.heading));
    const int32_t dx = sar(neg(sine(trig_, angle)), 12);
    const int32_t dy = sar(neg(cosine(trig_, angle)), 12);
    const int32_t fromX = add(x, dx);
    const int32_t fromY = add(y, dy);
    list_.line(fromX, fromY, add(dx, fromX), add(dy, fromY));
}

void ScreenDraw::drawMap(uint32_t parts, uint32_t frameFlags, bool ahead)
{
    const RadarScreenMap map = setupMap(in_, in_.zoom, ahead, trig_);
    frame(frameFlags);
    list_.setColour(t_.radarScreenColour);
    symbol(0, 0, ahead ? kOwnRow : int16_t{0});
    int16_t point[2] = {0, 0};
    if ((parts & kMapRoute) != 0)
    {
        std::array<int16_t, 2 * data::Mission::kMaxWaypoints> points{};
        const int32_t count = in_.waypointCount < static_cast<int32_t>(data::Mission::kMaxWaypoints)
                                  ? in_.waypointCount
                                  : static_cast<int32_t>(data::Mission::kMaxWaypoints);
        for (int32_t i = 0; i < count; ++i)
        {
            map.toScreen(&points[2 * static_cast<size_t>(i)], in_.waypoints[static_cast<size_t>(i)].position);
        }
        // One polyline of the waypoints, which the software driver draws as count - 1 lines.
        list_.setColour(t_.radarRouteColour);
        for (int32_t i = 0; i + 1 < count; ++i)
        {
            const size_t at = 2 * static_cast<size_t>(i);
            list_.line(points[at], points[at + 1], points[at + 2], points[at + 3]);
        }
        list_.setColour(t_.radarScreenColour);
        for (int32_t i = 0; i < count; ++i)
        {
            const int16_t kind = in_.waypoints[static_cast<size_t>(i)].kind;
            if (kind == 1 || kind == 2)
            {
                continue;
            }
            const size_t at = 2 * static_cast<size_t>(i);
            symbol(static_cast<size_t>(i) + 0x10, points[at], points[at + 1]);
            if (kind < 3 || kind > 8)
            {
                symbol(0xE, points[at], points[at + 1]);
            }
            else
            {
                // The original moves the point up in its own array, so the current waypoint's mark and line below
                // use the moved row too.
                points[at + 1] = short16(sub(points[at + 1], 2));
                symbol(0xF, points[at], points[at + 1]);
            }
        }
        if (in_.waypoint >= 0 && in_.waypoint < count)
        {
            const size_t at = 2 * static_cast<size_t>(in_.waypoint);
            symbol(0xC, points[at], points[at + 1]);
            list_.line(0, kOwnRow, points[at], points[at + 1]);
        }
    }
    if ((parts & kMapAirfields) != 0)
    {
        for (const RadarScreenAirfield& airfield : in_.airfields)
        {
            // The runway: a thick line 2 x 7 pixels along its heading through its place, the height by the screen's
            // aspect.
            map.toScreen(point, airfield.position);
            const int16_t angle = short16(sub(neg(int32_t{airfield.heading}), in_.heading));
            const int32_t across = mulFrac14(sine(trig_, angle), 7);
            int32_t down = mulFrac14(cosine(trig_, angle), 7);
            down = mulDivInt(down, data_.screenAspect[0], data_.screenAspect[1]);
            // In the screen's 16-bit coordinates, as the original.
            const int16_t across16 = static_cast<int16_t>(across);
            const int16_t down16 = static_cast<int16_t>(down);
            list_.thickLine(sub(point[0], across16), sub(point[1], down16), add(point[0], across16), add(point[1], down16),
                            3);
        }
        if (in_.approachShown)
        {
            map.toScreen(point, in_.approachAirfield);
            symbol(0xC, point[0], point[1]);
            if (in_.navMode == sim::Navigation::kReturn)
            {
                int16_t before[2] = {0, 0};
                map.toScreen(before, in_.approachEntry);
                list_.line(point[0], point[1], before[0], before[1]);
                list_.line(0, kOwnRow, before[0], before[1]);
            }
            else
            {
                list_.line(0, kOwnRow, point[0], point[1]);
            }
        }
    }
    if ((parts & kMapEmitters) != 0)
    {
        for (int32_t i = 0; i < in_.emitterCount && static_cast<size_t>(i) < in_.emitters.size(); ++i)
        {
            map.toScreen(point, in_.emitters[static_cast<size_t>(i)]);
            symbol(0xD, point[0], point[1]);
        }
    }
    if ((parts & kMapTarget) != 0 && in_.target.held)
    {
        // The target's place into its entry of the screen's contacts, as the original writes it there.
        const size_t locked = static_cast<size_t>(contacts_.current) < contacts_.entries.size()
                                  ? static_cast<size_t>(contacts_.current)
                                  : 0u;
        contacts_.entries[locked].position = in_.target.position;
        if ((contacts_.entries[locked].marks & sim::kContactOwnSide) != 0)
        {
            const std::string_view letter = t_.radarOwnSideText.view();
            list_.text(-0x38, 0x34, std::span<const char>(letter.data(), letter.size()), 1);
        }
        if (!in_.launchBlink)
        {
            const std::span<const char> name(in_.target.name.data(), in_.target.nameLength);
            const int32_t n = int32_t{in_.target.nameLength};
            list_.text(mul(n, -4), 0x34, name, n);
            const int32_t x = -0x3D;
            int32_t y = -0x3E;
            const FormatArg altitude[] = {divide(in_.target.position.y, 0xC80)};
            text(t_.radarAltitudeFormat, x, y, altitude);
            y = add(y, 10);
            const FormatArg speed[] = {divide(mul(in_.target.speed, 9), 0x32)};
            text(t_.radarSpeedFormat, x, y, speed);
            y = add(y, 10);
            const int16_t tenths = short16(divide(in_.target.distance, 0xC80));
            const FormatArg distance[] = {divide(tenths, 10), remainder(tenths, 10)};
            text(t_.radarDistanceFormat, x, y, distance);
            y = add(y, 10);
            const FormatArg closing[] = {divide(neg(mul(in_.target.closingSpeed, 9)), 0x32)};
            text(t_.radarClosingSpeedFormat, x, y, closing);
        }
    }
    if ((parts & kMapContacts) != 0)
    {
        for (int32_t i = 0; i < contacts_.count && static_cast<size_t>(i) < contacts_.entries.size(); ++i)
        {
            const sim::RadarScreenContact& entry = contacts_.entries[static_cast<size_t>(i)];
            map.toScreen(point, entry.position);
            contact(entry.marks, point[0], point[1], entry.heading);
        }
        if ((parts & kMapTarget) == 0 && in_.contactCount > 0 && (in_.radarSearching || in_.eosSearching))
        {
            const size_t at = static_cast<size_t>(in_.currentContact) < contacts_.entries.size()
                                  ? static_cast<size_t>(in_.currentContact)
                                  : 0u;
            map.toScreen(point, contacts_.entries[at].position);
            symbol(0xC, point[0], point[1]);
        }
    }
}

// RadarScreen::drawScope: the ground point's distance as the frame's number and its place on the scope as the marker;
// beyond the scope's half width the marker goes to that edge and the picture is dropped. The original's slip, kept:
// beyond the top or the bottom the marker goes to the opposite edge of the quotient inside.
void ScreenDraw::drawScope()
{
    const size_t step = static_cast<size_t>(in_.groundStep) < data::kGroundSteps ? static_cast<size_t>(in_.groundStep)
                                                                                : data::kGroundSteps - 1;
    uint32_t flags = t_.scopeFrameFlags[step];
    const int32_t across = in_.pointAzimuth;
    const int32_t up = in_.pointElevation;
    // A quarter of the point's distance: the camera's height above it, and >> 13 the frame's number.
    const int32_t quarter = sar(core::fixed::approxLength3(sub(in_.point.x, in_.position.x),
                                                          sub(in_.point.y, in_.position.y),
                                                          sub(in_.point.z, in_.position.z)),
                               2);
    state_.number = sar(quarter, 0xD);
    if (!in_.pointSeen)
    {
        flags |= kFramePlain;
    }
    if (neg(in_.scopeHalfX) > across)
    {
        flags |= kFramePlain;
        state_.markerX = static_cast<int16_t>(0xC000);
    }
    else if (in_.scopeHalfX < across)
    {
        flags |= kFramePlain;
        state_.markerX = 0x4000;
    }
    else
    {
        state_.markerX = divFrac14(across, in_.scopeHalfX);
    }
    if (neg(in_.scopeHalfY) > up)
    {
        flags |= kFramePlain;
        state_.markerY = static_cast<int16_t>(0xC000);
    }
    else if (in_.scopeHalfY < up)
    {
        flags |= kFramePlain;
        state_.markerY = 0x4000;
    }
    else
    {
        state_.markerY = neg(divFrac14(up, in_.scopeHalfY));
    }
    if ((flags & kFramePlain) == 0)
    {
        // Above the ground point at a quarter of its distance, looking down with the player's nose reversed as its up
        // (the original's slip, kept: the camera's y is that quarter, the point's own y only its terrain's centre).
        cameraCorners(kScopeHalfWidth, t_.scopeDistances[step]);
        const core::fixed::Vector3s nose{short16(neg(in_.noseUp.x)), short16(neg(in_.noseUp.y)),
                                         short16(neg(in_.noseUp.z))};
        cameraPicture(Vector3i{in_.point.x, quarter, in_.point.z}, core::fixed::Vector3s{0, -0x4000, 0}, nose, 0xFF,
                      nose, in_.point, add(sub(int32_t{3}, in_.groundStep), 5), true);
    }
    frame(flags);
}

// RadarScreen::drawTv (the aim modes 3 and 10): the look's marker, then the frame; the camera's picture is drawn
// before it when the picture is on.
void ScreenDraw::drawTv()
{
    if (in_.aimMode == sim::FireControl::kAimGuidedBomb)
    {
        state_.markerX = divFrac14(in_.azimuth, 0x2AA);
        state_.markerY = neg(divFrac14(in_.elevation, 0x555));
    }
    else
    {
        state_.markerX = divFrac14(in_.azimuth, 0x38E);
        state_.markerY = neg(divFrac14(in_.elevation, 0x38E));
    }
    uint32_t flags = kFramePlain | kFrameEdgeMarks | kFrameCentre;
    if (in_.tvPicture)
    {
        flags = in_.groundTargetHeld ? (kFrameSquare | kFrameEdgeMarks) : (kFrameEdgeMarks | kFrameCentre);
        // At the player, looking along the fire control's direction (not normalised: the original's look flags 6),
        // its terrain centred on the aim point.
        cameraCorners(kTvHalfWidth, kTvDistance);
        cameraPicture(in_.position, in_.direction, core::fixed::Vector3s{0, -0x4000, 0}, 6, state_.camera.pose.axes.axis[1],
                      in_.aimPoint, kTvDistanceShift, false);
    }
    frame(flags);
}

void ScreenDraw::draw()
{
    contacts_ = in_.contacts;
    state_.camera.drawn = false;
    bool ahead = true;
    uint32_t parts = kMapEmitters;
    uint32_t frameFlags = kFramePlain | kFrameGrid | kFrameScale;
    if (in_.failed)
    {
        frame(kFramePlain);
        return;
    }
    switch (in_.masterMode)
    {
    case sim::kMasterNavigation:
        parts |= in_.navMode == sim::Navigation::kRoute ? (kMapRoute | kMapAirfields) : kMapAirfields;
        break;
    case sim::kMasterCloseCombat:
    case sim::kMasterBoresight:
    case sim::kMasterHelmet:
        ahead = false;
        [[fallthrough]];
    case sim::kMasterLongRange:
        parts |= kMapContacts;
        if (in_.radarOn || in_.eosOn)
        {
            ahead = true;
            parts |= kMapTarget;
        }
        else if (in_.masterMode == sim::kMasterLongRange)
        {
            state_.markerX = divFrac14(in_.cursorX, 0x555);
            state_.markerY = divFrac14(in_.cursorY, -0x9C7);
            frameFlags |= kFrameEdgeMarks;
        }
        break;
    case sim::kMasterGround:
        if (in_.radarSearching)
        {
            drawScope();
            return;
        }
        if (in_.aimMode == sim::FireControl::kAimTvMissile || in_.aimMode == sim::FireControl::kAimGuidedBomb)
        {
            drawTv();
            return;
        }
        parts |= kMapRoute;
        break;
    default:
        break;
    }
    drawMap(parts, frameFlags, ahead);
}

// The target's name as the screen writes it: an aircraft by its type's name, anything else by its own (a weapon's or a
// ground unit's; a still object and the player's aircraft have none).
std::string_view targetName(const sim::World& world, const data::OverlayTables& t, const sim::SimObject& object)
{
    if ((object.flags & sim::kObjectAircraft) != 0)
    {
        const size_t type = static_cast<const sim::Aircraft&>(object).typeIndex;
        if (type < world.game.tables.aircraftTypes.size())
        {
            const std::array<char, 8>& name = world.game.tables.aircraftTypes[type].name;
            size_t n = 0;
            while (n < name.size() && name[n] != 0)
            {
                ++n;
            }
            return std::string_view(name.data(), n);
        }
        return t.blankName.view();
    }
    if (const sim::Weapon* const weapon = object.weapon())
    {
        return weapon->type(world).nameText();
    }
    if (const sim::GroundObject* const ground = object.groundObject())
    {
        const auto& types = world.game.groundUnits.types;
        return !ground->isUnit()             ? t.blankName.view()
               : ground->type < types.size() ? types[ground->type].nameText()
                                             : t.blankName.view();
    }
    return t.blankName.view();
}
} // namespace

int32_t clampedRadarZoom(int32_t zoom, int32_t masterMode)
{
    if (zoom < kZoomLeast)
    {
        zoom = kZoomLeast;
    }
    else if (zoom >= kZoomMost)
    {
        zoom = kZoomMost;
    }
    if (masterMode == sim::kMasterNavigation && zoom <= kZoomLeastNav)
    {
        zoom = kZoomLeastNav;
    }
    return zoom;
}

void clampRadarZoom(sim::World& world)
{
    world.keys.radarZoom = static_cast<int16_t>(clampedRadarZoom(world.keys.radarZoom, world.keys.masterMode));
}

RadarScreenInputs radarScreenInputs(const sim::World& world, const OverlayData& data)
{
    using sim::FireControl;
    const sim::PlayerAircraft& p = world.player;
    const FireControl& f = p.fireControl;
    const sim::Navigation& n = p.navigation;
    RadarScreenInputs in;
    in.failed = (p.failures & sim::kFailRadarScreen) != 0;
    // Held in the mode's range for the drawing, as the screen's drawing holds the keys' own (clampRadarZoom, at the
    // pictures that show the screen in the frame): a wide window shows the screen beside the frame too.
    in.zoom = clampedRadarZoom(world.keys.radarZoom, world.keys.masterMode);
    in.masterMode = world.keys.masterMode;
    in.navMode = n.mode;
    in.heading = p.heading;
    in.position = p.pose.position;
    in.radarOn = (f.flags & FireControl::kRadarOn) != 0;
    in.eosOn = (f.flags & FireControl::kEosOn) != 0;
    in.radarSearching = (f.flags & FireControl::kRadarSearching) != 0;
    in.eosSearching = (f.flags & FireControl::kEosSearching) != 0;
    in.aimMode = f.aimMode;
    in.groundStep = f.groundStep;
    in.cursorX = f.cursorX;
    in.cursorY = f.cursorY;
    in.azimuth = f.azimuth;
    in.elevation = f.elevation;
    in.pointSeen = f.pointSeen != 0;
    in.point = f.point;
    in.pointAzimuth = f.pointAzimuth;
    in.pointElevation = f.pointElevation;
    in.scopeHalfX = world.game.weapons.radar.groundHalfWidth;
    in.scopeHalfY = world.game.weapons.radar.groundHalfHeight;
    in.direction = f.direction;
    in.aimPoint = f.aimPoint;
    in.noseUp = p.pose.axes.axis[0];
    in.tvPicture = f.lineOfSight != 0;
    in.groundTargetHeld = f.groundTarget.get() != nullptr;
    in.contactCount = f.contactCount;
    in.currentContact = f.currentContact;
    in.launchBlink = (p.hudSymbols & sim::kHudSymbolNoRange) != 0;
    if (const sim::SimObject* const target = f.target.get(); target != nullptr)
    {
        in.target.held = true;
        in.target.position = target->pose.position;
        in.target.speed = target->speed;
        in.target.distance = f.distance;
        in.target.closingSpeed = f.closingSpeed;
        const std::string_view name = targetName(world, data.tables, *target);
        in.target.nameLength = static_cast<uint8_t>(name.size() < in.target.name.size() ? name.size()
                                                                                       : in.target.name.size());
        for (size_t i = 0; i < in.target.nameLength; ++i)
        {
            in.target.name[i] = name[i];
        }
    }
    // The route as the player's aircraft holds it.
    if (p.route != nullptr)
    {
        const int32_t count = p.waypointCount < static_cast<int16_t>(data::Mission::kMaxWaypoints)
                                  ? p.waypointCount
                                  : static_cast<int32_t>(data::Mission::kMaxWaypoints);
        for (int32_t i = 0; i < count; ++i)
        {
            in.waypoints[static_cast<size_t>(i)].position = p.route[i].position;
            in.waypoints[static_cast<size_t>(i)].kind = p.route[i].kind;
        }
        in.waypointCount = count;
        in.waypoint = p.waypoint;
    }
    for (size_t i = 0; i < RadarScreenInputs::kAirfields && i < data::kAirfieldSlots; ++i)
    {
        in.airfields[i].position = world.airfields.slot(i).position;
        in.airfields[i].heading = world.airfields.slot(i).heading;
    }
    in.approachShown = world.keys.masterMode == sim::kMasterNavigation &&
                       (n.mode == sim::Navigation::kReturn || n.mode == sim::Navigation::kLanding);
    if (in.approachShown)
    {
        const size_t slot = static_cast<size_t>(n.approachSlot) < data::kAirfieldSlots
                                ? static_cast<size_t>(n.approachSlot)
                                : 0u;
        in.approachAirfield = world.airfields.slot(slot).position;
        in.approachEntry = n.approach.entry;
    }
    if ((p.failures & sim::kFailRadarWarning) == 0)
    {
        for (int32_t i = 0; i < p.radarWarning.radarCount && static_cast<size_t>(i) < in.emitters.size(); ++i)
        {
            const sim::SimObject* const emitter = world.objects.find(p.radarWarning.radar[static_cast<size_t>(i)]);
            if (emitter != nullptr)
            {
                in.emitters[static_cast<size_t>(in.emitterCount)] = emitter->pose.position;
                ++in.emitterCount;
            }
        }
    }
    in.contacts = world.radarScreenContacts;
    return in;
}

void drawRadarScreen(OverlayList& list, const OverlayData& data, const RadarScreenInputs& in, RadarScreenState& state,
                     const TrigTables& trig)
{
    ScreenDraw(list, data, in, state, trig).draw();
}

ViewCamera radarScreenView(const RadarScreenCamera& screen)
{
    ViewCamera view;
    view.pose = screen.pose;
    view.rect.set(screen.left, screen.top, kRadarScreenCameraWidth, kRadarScreenCameraHeight);
    view.corners = {screen.cornerLeft, screen.cornerTop, screen.cornerRight, screen.cornerBottom,
                    screen.cornerDistance};
    return view;
}

} // namespace reborn::scene
