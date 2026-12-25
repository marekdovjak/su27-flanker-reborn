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

constexpr TouchControl kMenuItems[] = {TouchControl::EndFlight, TouchControl::Picture, TouchControl::Sound,
                                       TouchControl::Time,      TouchControl::Jammer,  TouchControl::Eject};
constexpr TouchControl kSystemsLeft[] = {TouchControl::Gear, TouchControl::Flaps, TouchControl::AirBrake,
                                         TouchControl::WheelBrakes};
constexpr TouchControl kSystemsRight[] = {TouchControl::Radar, TouchControl::Eos, TouchControl::Target,
                                          TouchControl::Autopilot};
constexpr TouchControl kSystemsPhone[] = {TouchControl::Gear,        TouchControl::Flaps,    TouchControl::AirBrake,
                                          TouchControl::WheelBrakes, TouchControl::Radar,    TouchControl::Eos,
                                          TouchControl::Target,      TouchControl::Autopilot};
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

bool TouchLayout::inStickPart(double x, double y) const
{
    return x >= area_.width * 0.55 && y >= area_.height * (phone_ ? 0.42 : 0.5);
}

void TouchLayout::set(const TouchArea& area)
{
    area_ = area;
    boxes_ = {};
    if (area.width <= 0.0 || area.height <= 0.0)
    {
        return;
    }
    const double scale = area.scale > 0.0 ? area.scale : 1.0;
    const double wide = (area.width - area.left - area.right) / scale;
    const double high = area.height / scale;
    const double shorter = area.width < area.height ? area.width / scale : high;
    phone_ = shorter < kPhoneBelow;
    double smaller = atMost(phone_ ? high / kPhoneHigh : high / kTabletHigh, 1.0);
    smaller = atMost(smaller, wide / (phone_ ? kPhoneWide : kTabletWide));
    unit_ = scale * atLeast(smaller, 0.1);
    const double across = area.width / unit_;
    const double down = area.height / unit_;
    if (phone_)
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
    const double bottom = high - atLeast(area_.bottom / unit_ - 20.0, 0.0);
    const double middle = (left + right) / 2.0;

    // The top row: 52 high.
    const auto topRow = [&](TouchControl control, double x, double across)
    { place(control, x + across / 2.0, top + 26.0, across / 2.0, 26.0, 12.0); };
    topRow(TouchControl::Menu, left, 60.0);
    for (size_t i = 0; i < 6; ++i)
    {
        topRow(kMasterModes[i], middle - 305.0 + static_cast<double>(i) * 102.0, 96.0);
    }
    topRow(TouchControl::Pause, right - 56.0, 56.0);
    topRow(TouchControl::View, right - 160.0, 96.0);

    // The left hand.
    place(TouchControl::Throttle, left + 36.0, bottom - 290.0, 32.0, 200.0, 16.0);
    place(TouchControl::Fire, left + 165.0, bottom - 260.0, 56.0, 56.0, 56.0);
    place(TouchControl::Gun, left + 140.0, bottom - 380.0, 38.0, 38.0, 38.0);
    place(TouchControl::Weapon, left + 242.0, bottom - 368.0, 38.0, 38.0, 38.0);
    place(TouchControl::Rudder, left + 220.0, bottom - 108.0, 120.0, 22.0, 22.0);

    // The right hand.
    place(TouchControl::Stick, right - 150.0, bottom - 200.0, 125.0, 125.0, 125.0);
    place(TouchControl::Lock, right - 40.0, bottom - 390.0, 38.0, 38.0, 38.0);
    place(TouchControl::Decoys, right - 136.0, bottom - 408.0, 38.0, 38.0, 38.0);

    // The systems under the top row at the right.
    const double block = top + 72.0;
    constexpr double kWide = 104.0;
    column(kSystemsLeft, 4, right - 2.0 * kWide - 6.0, block, kWide, 40.0, 46.0);
    column(kSystemsRight, 4, right - kWide, block, kWide, 40.0, 46.0);
    place(TouchControl::HideSystems, right - kWide - 3.0, block + 4.0 * 46.0 + 16.0, kWide + 3.0, 16.0, 8.0);
    place(TouchControl::Systems, right - kWide / 2.0, block + 20.0, kWide / 2.0, 20.0, 8.0);

    // The lists that open.
    column(kMenuItems, 6, left, block, 170.0, 46.0, 52.0);
    constexpr double kViewWide = 130.0;
    column(kViewsLeft, 5, right - 2.0 * kViewWide - 6.0, block, kViewWide, 46.0, 52.0);
    column(kViewsRight, 5, right - kViewWide, block, kViewWide, 46.0, 52.0);
}

void TouchLayout::handheld(double wide, double high)
{
    const double left = atLeast(area_.left / unit_, 14.0);
    const double right = wide - atLeast(area_.right / unit_, 14.0);
    const double top = area_.top / unit_ + 12.0;
    const double bottom = high - atLeast(area_.bottom / unit_ - 21.0, 0.0);
    const double middle = (left + right) / 2.0;

    const auto topRow = [&](TouchControl control, double x, double across)
    { place(control, x + across / 2.0, top + 20.0, across / 2.0, 20.0, 10.0); };
    topRow(TouchControl::Menu, left, 44.0);
    topRow(TouchControl::Modes, middle - 76.0, 152.0);
    topRow(TouchControl::View, right - 130.0, 78.0);
    topRow(TouchControl::Pause, right - 44.0, 44.0);

    place(TouchControl::Throttle, left + 23.0, bottom - 163.0, 23.0, 110.0, 12.0);
    place(TouchControl::Fire, left + 108.0, bottom - 155.0, 38.0, 38.0, 38.0);
    place(TouchControl::Gun, left + 82.0, bottom - 241.0, 25.0, 25.0, 25.0);
    place(TouchControl::Weapon, left + 146.0, bottom - 233.0, 25.0, 25.0, 25.0);
    place(TouchControl::Rudder, left + 146.0, bottom - 67.0, 80.0, 16.0, 16.0);

    place(TouchControl::Stick, right - 94.0, bottom - 123.0, 84.0, 84.0, 84.0);
    place(TouchControl::Lock, right - 25.0, bottom - 241.0, 25.0, 25.0, 25.0);
    place(TouchControl::Decoys, right - 90.0, bottom - 251.0, 25.0, 25.0, 25.0);

    const double list = top + 46.0;
    constexpr double kWide = 118.0;
    column(kMenuItems, 6, left, list, kWide, 34.0, 38.0);
    column(kSystemsPhone, 8, left + kWide + 4.0, list, kWide, 34.0, 38.0);
    column(kMasterModes, 6, middle - 76.0, list, 152.0, 34.0, 38.0);
    column(kViewsLeft, 5, right - 2.0 * kWide - 4.0, list, kWide, 34.0, 38.0);
    column(kViewsRight, 5, right - kWide, list, kWide, 34.0, 38.0);
}

} // namespace reborn::scene
