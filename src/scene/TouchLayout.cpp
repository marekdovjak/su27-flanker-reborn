// Where the touch controls lie (.claude/docs/touch.md "The layout").
#include "scene/TouchControls.h"

namespace reborn::scene
{

namespace
{
// A window whose shorter side has fewer points is a phone's.
constexpr double kPhoneBelow = 600.0;
// The sizes the two layouts are drawn for; a smaller window gets smaller units.
constexpr double kTabletWide = 1080.0;
constexpr double kTabletHigh = 820.0;
constexpr double kPhoneWide = 760.0;
constexpr double kPhoneHigh = 390.0;
constexpr double kPocketWide = 640.0;
constexpr double kPocketHigh = 360.0;
// What the left side's column of each takes from the top's edge down, its gaps the least they may be: the top row, the
// systems, the throttle; and how much of the bottom's edge it may lie over.
constexpr double kTabletColumn = 758.0;
constexpr double kTabletOverBottom = 20.0;
constexpr double kPhoneColumn = 366.0;
constexpr double kPhoneOverBottom = 21.0;

constexpr TouchControl kMenuItems[] = {TouchControl::EndFlight, TouchControl::Picture, TouchControl::Graphics,
                                       TouchControl::Sound,     TouchControl::Time,    TouchControl::Jammer,
                                       TouchControl::Eject};
// The systems' columns, the lowest the nearest to the thumb.
constexpr TouchControl kSystemsLeft[] = {TouchControl::Autopilot, TouchControl::Radar, TouchControl::Flaps,
                                         TouchControl::Gear};
constexpr TouchControl kSystemsRight[] = {TouchControl::HideSystems, TouchControl::Eos, TouchControl::WheelBrakes,
                                          TouchControl::AirBrake};
constexpr TouchControl kSystemsPhone[] = {TouchControl::WheelBrakes, TouchControl::Autopilot, TouchControl::Radar,
                                          TouchControl::Eos};
// The small phone's menu: no other picture there, and its graphics are the start menu's alone.
constexpr TouchControl kMenuPocket[] = {TouchControl::EndFlight, TouchControl::Sound, TouchControl::Time,
                                        TouchControl::Jammer, TouchControl::Eject};
constexpr TouchControl kSystemsPocket[] = {TouchControl::Flaps, TouchControl::AirBrake, TouchControl::WheelBrakes};
constexpr TouchControl kSensorsPocket[] = {TouchControl::Autopilot, TouchControl::Radar, TouchControl::Eos};
constexpr TouchControl kMasterModes[] = {TouchControl::Navigation, TouchControl::LongRange, TouchControl::CloseCombat,
                                         TouchControl::Ground,     TouchControl::Boresight, TouchControl::Helmet};
constexpr TouchControl kViewsLeft[] = {TouchControl::ViewCockpit, TouchControl::ViewOutside, TouchControl::ViewTower,
                                       TouchControl::ViewGround, TouchControl::ViewShips};
constexpr TouchControl kViewsRight[] = {TouchControl::ViewChase, TouchControl::ViewWeapon,
                                        TouchControl::ViewChaseWeapon, TouchControl::ViewMap, TouchControl::ViewClock};

double atLeast(double v, double least)
{
    return v < least ? least : v;
}

double atMost(double v, double most)
{
    return v > most ? most : v;
}

// The HUD's middle and its glass's half sizes in the picture of 640 x 480 the cockpit is drawn for.
constexpr double kPictureWide = 640.0;
constexpr double kPictureHigh = 480.0;
constexpr double kGlassHalfWide = 128.0;
constexpr double kGlassHalfHigh = 112.0;
} // namespace

bool TouchBox::contains(double px, double py, double margin) const
{
    if (!made())
    {
        return false;
    }

    // The distance outside the box shrunk by its corners.
    const double r = corner + margin;
    double dx = (px < x ? x - px : px - x) - (halfWide - corner);
    double dy = (py < y ? y - py : py - y) - (halfHigh - corner);

    dx = dx < 0.0 ? 0.0 : dx;
    dy = dy < 0.0 ? 0.0 : dy;

    return dx * dx + dy * dy <= r * r;
}

void TouchLayout::place(TouchControl control, double x, double y, double halfWide, double halfHigh, double corner)
{
    boxes_[static_cast<size_t>(control)] = {x * unit_, y * unit_, halfWide * unit_, halfHigh * unit_, corner * unit_};
}

void TouchLayout::column(const TouchControl* controls, size_t count, double x, double top, double wide, double high,
                         double pitch)
{
    for (size_t i = 0; i < count; ++i)
    {
        place(controls[i], x + wide / 2.0, top + high / 2.0 + static_cast<double>(i) * pitch, wide / 2.0, high / 2.0,
              high / 5.0);
    }
}

bool TouchLayout::onStick(double x, double y) const
{
    return box(TouchControl::Stick).contains(x, y, kStickReach * unit_);
}

bool TouchLayout::onHud(double x, double y) const
{
    return hud_.contains(x, y, 0.0);
}

void TouchLayout::overHud(double wide, double high, double pitchAcross, double pitchDown)
{
    for (size_t i = 0; i < kModes; ++i)
    {
        const double column = static_cast<double>(i % 3) - 1.0;
        const double row = static_cast<double>(i / 3) - 0.5;

        modes_[i] = {hud_.x + column * pitchAcross * unit_, hud_.y + row * pitchDown * unit_, wide / 2.0 * unit_,
                     high / 2.0 * unit_, high / 5.0 * unit_};
    }
}

void TouchLayout::set(const TouchArea& area)
{
    area_ = area;
    boxes_ = {};
    modes_ = {};
    hud_ = {};

    if (area.width <= 0.0 || area.height <= 0.0)
    {
        return;
    }

    const double scale = area.scale > 0.0 ? area.scale : 1.0;
    const double wide = (area.width - area.left - area.right) / scale;
    const double high = area.height / scale;
    const double shorter = area.width < area.height ? area.width / scale : high;

    phone_ = area.pocket || shorter < kPhoneBelow;

    const double leastWide = area.pocket ? kPocketWide : phone_ ? kPhoneWide : kTabletWide;
    const double leastHigh = area.pocket ? kPocketHigh : phone_ ? kPhoneHigh : kTabletHigh;
    double smaller = atMost(high / leastHigh, 1.0);

    smaller = atMost(smaller, wide / leastWide);

    if (!area.pocket)
    {
        // The edges kept at the top and the bottom leave less for the column.
        const double column = phone_ ? kPhoneColumn : kTabletColumn;
        const double over = phone_ ? kPhoneOverBottom : kTabletOverBottom;

        smaller = atMost(smaller, (area.height - area.top) / scale / column);
        smaller = atMost(smaller, (area.height - area.top - area.bottom) / scale / (column - over));
    }

    unit_ = scale * atLeast(smaller, 0.1);

    // The cockpit's picture stands in the window's middle, as large as it fits.
    const double picture = atMost(area.width / kPictureWide, area.height / kPictureHigh);

    hud_ = {area.width / 2.0, area.height / 2.0 + (static_cast<double>(kHudCentreY) - kPictureHigh / 2.0) * picture,
            kGlassHalfWide * picture, kGlassHalfHigh * picture, 0.0};

    const double across = area.width / unit_;
    const double down = area.height / unit_;

    if (area.pocket)
    {
        pocket(across, down);
    }
    else if (phone_)
    {
        handheld(across, down);
    }
    else
    {
        tablet(across, down);
    }
}

void TouchLayout::tablet(double wide, double high)
{
    const double left = area_.left / unit_ + 20.0;
    const double right = wide - area_.right / unit_ - 20.0;
    const double top = area_.top / unit_ + 20.0;

    // The bottom's controls keep clear of its edge by more than the system's strip there.
    const double bottom = high - atLeast(area_.bottom / unit_ - kTabletOverBottom, 0.0);
    const double middle = (left + right) / 2.0;

    // The top row: 52 high.
    const auto topRow = [&](TouchControl control, double x, double across)
    { place(control, x + across / 2.0, top + 26.0, across / 2.0, 26.0, 12.0); };

    topRow(TouchControl::Menu, left, 60.0);

    for (size_t i = 0; i < kModes; ++i)
    {
        topRow(kMasterModes[i], middle - 305.0 + static_cast<double>(i) * 102.0, 96.0);
    }

    topRow(TouchControl::Pause, right - 56.0, 56.0);
    topRow(TouchControl::View, right - 160.0, 96.0);

    // The right hand has the stick alone: its thumb is never free while the aircraft is flown.
    place(TouchControl::Stick, right - 150.0, bottom - 200.0, 125.0, 125.0, 125.0);

    // The left hand: the throttle, the weapons about FIRE, the rudder.
    place(TouchControl::Throttle, left + 36.0, bottom - 290.0, 32.0, 200.0, 16.0);
    place(TouchControl::Fire, left + 165.0, bottom - 255.0, 56.0, 56.0, 56.0);
    place(TouchControl::Gun, left + 140.0, bottom - 375.0, 38.0, 38.0, 38.0);
    place(TouchControl::Weapon, left + 232.0, bottom - 360.0, 38.0, 38.0, 38.0);
    place(TouchControl::Decoys, left + 284.0, bottom - 225.0, 44.0, 44.0, 44.0);
    place(TouchControl::Lock, left + 320.0, bottom - 322.0, 38.0, 38.0, 38.0);
    place(TouchControl::Target, left + 314.0, bottom - 412.0, 38.0, 38.0, 38.0);
    place(TouchControl::Rudder, left + 220.0, bottom - 108.0, 120.0, 22.0, 22.0);

    // The systems over the throttle.
    constexpr double kWide = 104.0;
    constexpr double kPitch = 46.0;
    const double systems = bottom - 506.0 - 40.0 - 3.0 * kPitch;

    column(kSystemsLeft, 4, left, systems, kWide, 40.0, kPitch);
    column(kSystemsRight, 4, left + kWide + 6.0, systems, kWide, 40.0, kPitch);
    boxes_[static_cast<size_t>(TouchControl::Systems)] = box(TouchControl::HideSystems);

    // The lists that open.
    overHud(128.0, 64.0, 138.0, 74.0);

    const double block = top + 72.0;

    column(kMenuItems, 7, left, block, 170.0, 46.0, 52.0);

    constexpr double kViewWide = 130.0;

    column(kViewsLeft, 5, right - 2.0 * kViewWide - 6.0, block, kViewWide, 46.0, 52.0);
    column(kViewsRight, 5, right - kViewWide, block, kViewWide, 46.0, 52.0);
}

void TouchLayout::handheld(double wide, double high)
{
    const double left = atLeast(area_.left / unit_, 14.0);
    const double right = wide - atLeast(area_.right / unit_, 14.0);
    const double top = area_.top / unit_ + 12.0;
    const double bottom = high - atLeast(area_.bottom / unit_ - kPhoneOverBottom, 0.0);
    const double middle = (left + right) / 2.0;

    const auto topRow = [&](TouchControl control, double x, double across)
    { place(control, x + across / 2.0, top + 20.0, across / 2.0, 20.0, 10.0); };

    topRow(TouchControl::Menu, left, 44.0);
    topRow(TouchControl::Modes, middle - 76.0, 152.0);
    topRow(TouchControl::View, right - 130.0, 78.0);
    topRow(TouchControl::Pause, right - 44.0, 44.0);

    place(TouchControl::Stick, right - 94.0, bottom - 123.0, 84.0, 84.0, 84.0);

    place(TouchControl::Throttle, left + 23.0, bottom - 163.0, 23.0, 110.0, 12.0);
    place(TouchControl::Fire, left + 108.0, bottom - 155.0, 38.0, 38.0, 38.0);
    place(TouchControl::Gun, left + 80.0, bottom - 238.0, 25.0, 25.0, 25.0);
    place(TouchControl::Weapon, left + 138.0, bottom - 234.0, 25.0, 25.0, 25.0);
    place(TouchControl::Decoys, left + 180.0, bottom - 138.0, 29.0, 29.0, 29.0);
    place(TouchControl::Lock, left + 194.0, bottom - 206.0, 25.0, 25.0, 25.0);
    place(TouchControl::Target, left + 250.0, bottom - 188.0, 25.0, 25.0, 25.0);
    place(TouchControl::Rudder, left + 146.0, bottom - 67.0, 80.0, 16.0, 16.0);

    // What a take-off and a turn need, over the throttle; the other systems in the menu.
    constexpr TouchControl kRow[] = {TouchControl::Gear, TouchControl::Flaps, TouchControl::AirBrake};

    for (size_t i = 0; i < 3; ++i)
    {
        place(kRow[i], left + 32.0 + static_cast<double>(i) * 68.0, bottom - 295.0, 32.0, 17.0, 7.0);
    }

    overHud(104.0, 46.0, 110.0, 52.0);

    const double list = top + 46.0;
    constexpr double kWide = 118.0;

    column(kMenuItems, 7, left, list, kWide, 34.0, 38.0);
    column(kSystemsPhone, 4, left + kWide + 4.0, list, kWide, 34.0, 38.0);
    column(kViewsLeft, 5, right - 2.0 * kWide - 4.0, list, kWide, 34.0, 38.0);
    column(kViewsRight, 5, right - kWide, list, kWide, 34.0, 38.0);
}

// The 4:3 picture leaves a bar at each side: the throttle and what is reached at the edges lie in them, the weapons'
// buttons and the stick over the picture's lower corners (the cockpit's panel, not its HUD).
void TouchLayout::pocket(double wide, double high)
{
    constexpr double kEdge = 4.0;
    constexpr double kBar = 72.0; // a bar's buttons across: 80 less the edges
    const auto inBar = [&](TouchControl control, double x, double top, double down)
    { place(control, x + kBar / 2.0, top + down / 2.0, kBar / 2.0, down / 2.0, 9.0); };

    inBar(TouchControl::Menu, kEdge, 6.0, 42.0);
    inBar(TouchControl::Gear, kEdge, 54.0, 42.0);
    inBar(TouchControl::Gun, kEdge, 102.0, 42.0);
    place(TouchControl::Throttle, kEdge + kBar / 2.0, high - 105.0, kBar / 2.0 - 6.0, 101.0, 12.0);

    const double right = wide - kEdge;

    inBar(TouchControl::View, right - kBar, 6.0, 48.0);
    inBar(TouchControl::Pause, right - kBar, 60.0, 48.0);
    inBar(TouchControl::Modes, right - kBar, 114.0, 48.0);

    place(TouchControl::Stick, right - 80.0, high - 84.0, 80.0, 80.0, 80.0);

    place(TouchControl::Fire, 128.0, high - 128.0, 38.0, 38.0, 38.0);
    place(TouchControl::Weapon, 114.0, high - 200.0, 28.0, 28.0, 28.0);
    place(TouchControl::Decoys, 176.0, high - 202.0, 28.0, 28.0, 28.0);
    place(TouchControl::Lock, 198.0, high - 122.0, 28.0, 28.0, 28.0);
    place(TouchControl::Target, 258.0, high - 128.0, 28.0, 28.0, 28.0);
    place(TouchControl::Rudder, 170.0, high - 32.0, 84.0, 22.0, 22.0);

    // The lists beside the bars.
    overHud(100.0, 48.0, 106.0, 54.0);

    constexpr double kWide = 112.0;
    constexpr double kHigh = 46.0;
    constexpr double kPitch = 52.0;
    constexpr double kTop = 8.0;
    const double first = kEdge + kBar + 10.0;

    column(kMenuPocket, 5, first, kTop, kWide, kHigh, kPitch);
    column(kSystemsPocket, 3, first + kWide + 4.0, kTop, kWide, kHigh, kPitch);
    column(kSensorsPocket, 3, first + 2.0 * (kWide + 4.0), kTop, kWide, kHigh, kPitch);

    const double last = right - kBar - 10.0;

    column(kViewsLeft, 5, last - 2.0 * kWide - 4.0, kTop, kWide, kHigh, kPitch);
    column(kViewsRight, 5, last - kWide, kTop, kWide, kHigh, kPitch);
}

} // namespace reborn::scene
