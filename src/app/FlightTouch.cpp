#include "app/FlightTouch.h"

#include "data/Mission.h"
#include "scene/Hud.h"
#include "sim/Engines.h"
#include "sim/FlightGroup.h"
#include "sim/Keys.h"

#include <charconv>
#include <utility>

namespace reborn::app
{

namespace
{
constexpr uint64_t kMouseFinger = ~uint64_t{0};
constexpr uint64_t kScriptFinger = uint64_t{1} << 40;
constexpr uint16_t kExtended = sim::WindowKeys::kExtended;

bool readNumber(std::string_view text, int32_t& out)
{
    const char* const end = text.data() + text.size();
    const auto [at, wrong] = std::from_chars(text.data(), end, out);
    return !text.empty() && wrong == std::errc() && at == end && out > -100000 && out < 100000;
}

// The keyboard's keys that fly, by their places.
bool touchKeyOf(uint16_t place, scene::TouchKey& key)
{
    switch (place)
    {
    case kExtended | 0x48:
        key = scene::TouchKey::StickUp;
        return true;
    case kExtended | 0x50:
        key = scene::TouchKey::StickDown;
        return true;
    case kExtended | 0x4B:
        key = scene::TouchKey::StickLeft;
        return true;
    case kExtended | 0x4D:
        key = scene::TouchKey::StickRight;
        return true;
    case sim::kKeyZ:
        key = scene::TouchKey::RudderLeft;
        return true;
    case sim::kKeyX:
        key = scene::TouchKey::RudderRight;
        return true;
    case sim::kKeyNumPlus:
        key = scene::TouchKey::ThrottleUp;
        return true;
    case sim::kKeyNumMinus:
        key = scene::TouchKey::ThrottleDown;
        return true;
    default:
        return false;
    }
}
} // namespace

bool readTouchEntry(std::string_view values, TouchEntry& entry)
{
    int32_t held = static_cast<int32_t>(entry.held);
    if (const size_t plus = values.find('+'); plus != std::string_view::npos)
    {
        if (!readNumber(values.substr(plus + 1), held) || held < 1)
        {
            return false;
        }
        values = values.substr(0, plus);
    }
    entry.held = held;
    const size_t slash = values.find('/');
    const std::string_view name = values.substr(0, slash);
    entry.control = scene::touchControlNamed(name.data(), name.size());
    if (slash == std::string_view::npos)
    {
        return entry.control != scene::TouchControl::None;
    }
    const std::string_view by = values.substr(slash + 1);
    const size_t second = by.find('/');
    return entry.control != scene::TouchControl::None && second != std::string_view::npos &&
           readNumber(by.substr(0, second), entry.dx) && readNumber(by.substr(second + 1), entry.dy);
}

bool touchWanted(const Options& options, const data::ProgramSettings& settings, bool scripted)
{
    if (options.frames == 0 || settings.touch == data::TouchSetting::Off)
    {
        return false;
    }
    if (options.touch == "on")
    {
        return true;
    }
    return !scripted && !options.hiddenWindow && options.video.empty() &&
           (settings.touch == data::TouchSetting::On || platform::touchDevice());
}

bool playerStartsInAir(std::span<const uint8_t> file)
{
    // As the player's aircraft is placed (sim.md "The player's aircraft"): lower than this it stands on the ground.
    constexpr int32_t kOnGroundBelow = 0x140;
    data::Mission mission;
    if (mission.open(file, data::MissionStart::Fly) != data::MissionError::None)
    {
        return true;
    }
    data::MissionRecordCursor records = mission.records();
    for (data::MissionRecord record; records.next(record);)
    {
        if (!record.is(data::MissionRecordType::FlightGroup))
        {
            continue;
        }
        const data::MissionFlightGroup group = record.flightGroup();
        if (group.group.pilots[0] != sim::FlightGroup::kPilotPlayer || group.group.waypoints == 0)
        {
            continue;
        }
        const size_t from = group.startWaypoint > 1 ? group.startWaypoint - size_t{1} : size_t{0};
        const data::WaypointRecord start = group.waypoint(from < group.group.waypoints ? from : 0);
        return start.kind != sim::kWaypointTakeOff && start.y >= kOnGroundBelow;
    }
    return true;
}

void FlightTouch::start(bool flies, bool inAir, bool hidden, std::vector<TouchEntry> script)
{
    on_ = true;
    flies_ = flies;
    hidden_ = hidden;
    controls_.startThrottle(inAir);
    shapes_.resize(scene::TouchControls::kMostShapes);
    for (const TouchEntry& entry : script)
    {
        Moving moving;
        moving.entry = entry;
        moving.finger = kScriptFinger + script_.size();
        script_.push_back(moving);
    }
}

sim::JoystickDevice FlightTouch::device()
{
    sim::JoystickDevice all;
    all.present = true;
    all.throttle = true;
    all.rudder = true;
    return all;
}

sim::JoystickReading FlightTouch::reading(const sim::JoystickReading* real, const sim::JoystickDevice& realHas) const
{
    const scene::TouchReading touch = controls_.reading();
    sim::JoystickReading r;
    r.x = touch.x;
    r.y = touch.y;
    r.rudder = touch.rudder;
    r.throttle = touch.throttle;
    if (real != nullptr && realHas.present)
    {
        r.x = real->x;
        r.y = real->y;
        r.buttons = real->buttons;
        r.rudder = realHas.rudder ? real->rudder : r.rudder;
        r.throttle = realHas.throttle ? real->throttle : r.throttle;
    }
    return r;
}

void FlightTouch::joystickAt(const sim::JoystickReading& real)
{
    if (!joystickSeen_)
    {
        joystickSeen_ = true;
        joystickLast_ = real;
        return;
    }
    // A hand's move, not the device's tremble.
    constexpr int32_t kMoved = data::kJoystickReadingMost / 16;
    const auto moved = [](int16_t a, int16_t b) { return a - b > kMoved || b - a > kMoved; };
    if (moved(real.x, joystickLast_.x) || moved(real.y, joystickLast_.y) || moved(real.rudder, joystickLast_.rudder) ||
        moved(real.throttle, joystickLast_.throttle) || (real.buttons & ~joystickLast_.buttons) != 0)
    {
        joystickLast_ = real;
        controls_.hide();
    }
    joystickLast_.buttons = real.buttons;
}

bool FlightTouch::makePainter(const render::gl::Functions& gl)
{
    std::array<char, 1024> log{};
    if (!painter_.create(gl, log.data(), log.size()))
    {
        platform::log((std::string("The touch controls cannot be drawn: ") + log.data()).c_str());
        return false;
    }
    return true;
}

void FlightTouch::destroyPainter()
{
    painter_.destroy();
}

bool FlightTouch::down(uint64_t finger, double x, double y)
{
    const bool taken = controls_.down(finger, x, y);
    touches_ += taken ? 1 : 0;
    return taken;
}

bool FlightTouch::pointer(const platform::Event& e)
{
    if (!on_)
    {
        return false;
    }
    bool taken = false;
    switch (e.type)
    {
    case platform::EventType::FingerDown:
        taken = down(e.finger, e.x, e.y);
        break;
    case platform::EventType::FingerMotion:
        taken = controls_.move(e.finger, e.x, e.y);
        break;
    case platform::EventType::FingerUp:
        taken = controls_.up(e.finger);
        break;
    // The mouse's left button is one more finger.
    case platform::EventType::MouseDown:
        taken = e.button == platform::MouseButton::Left && down(kMouseFinger, e.x, e.y);
        break;
    case platform::EventType::MouseMotion:
        taken = controls_.move(kMouseFinger, e.x, e.y);
        break;
    case platform::EventType::MouseUp:
        taken = e.button == platform::MouseButton::Left && controls_.up(kMouseFinger);
        break;
    default:
        break;
    }
    takeActions();
    return taken;
}

void FlightTouch::takeActions()
{
    std::array<scene::TouchAction, scene::TouchControls::kActions> actions{};
    const size_t count = controls_.take(actions);
    for (size_t i = 0; i < count; ++i)
    {
        if (actions[i].kind == scene::TouchAction::Kind::NextPicture)
        {
            ++switches_;
        }
        else
        {
            keys_.add(actions[i]);
        }
    }
}

bool FlightTouch::key(uint16_t place, bool pressed, bool ctrl)
{
    if (!on_)
    {
        return false;
    }
    if (pressed)
    {
        controls_.hide();
        takeActions();
    }
    scene::TouchKey axis{};
    if (!flies_)
    {
        return false;
    }
    if (touchKeyOf(place, axis))
    {
        // With Ctrl they are the trims. A key let go goes on to the game too, whatever it was when it was pressed.
        if (!pressed || !ctrl)
        {
            controls_.key(axis, pressed);
        }
        return pressed && !ctrl;
    }
    if (pressed && (place == (kExtended | 0x49) || place == (kExtended | 0x51)))
    {
        controls_.throttleDetent(place == (kExtended | 0x49));
        return true;
    }
    return false;
}

void FlightTouch::windowLeft()
{
    if (on_)
    {
        controls_.clear();
        takeActions();
    }
}

void FlightTouch::refresh(const platform::Window& window, const sim::World& world, scene::ViewKind view,
                          const scene::OverlayList* overlay, double us)
{
    int32_t width = 0;
    int32_t height = 0;
    window.pixelSize(width, height);
    const platform::WindowEdges edges = hidden_ ? platform::WindowEdges{} : window.safeEdges();
    scene::TouchArea area;
    area.width = width;
    area.height = height;
    area.scale = hidden_ ? 1.0 : static_cast<double>(window.displayScale());
    area.left = static_cast<double>(edges.left);
    area.top = static_cast<double>(edges.top);
    area.right = static_cast<double>(edges.right);
    area.bottom = static_cast<double>(edges.bottom);
    controls_.setArea(area);

    const sim::PlayerAircraft& player = world.player;
    scene::TouchFlight flight;
    flight.flies = flies_;
    flight.view = view;
    if (view == scene::ViewKind::Cockpit && overlay != nullptr && overlay->hud().drawn)
    {
        // The head turned by a step moves the HUD by far more than the cockpit's shake.
        constexpr int32_t kShake = 8;
        const int32_t aside = int32_t{overlay->hud().centreX} - scene::kHudCentreX;
        const int32_t down = int32_t{overlay->hud().centreY} - scene::kHudCentreY;
        flight.hudAhead = aside >= -kShake && aside <= kShake && down >= -kShake && down <= kShake;
    }
    flight.masterMode = world.keys.masterMode;
    flight.speed = world.frameClock.speed;
    flight.gear = (player.switches.on & sim::Switches::kGear) != 0;
    flight.flaps = (player.switches.on & sim::Switches::kFlaps) != 0;
    flight.airBrake = (player.switches.on & sim::Switches::kAirbrake) != 0;
    flight.wheelBrakes = (player.switches.on & sim::Switches::kWheelBrakes) != 0;
    flight.autopilot = (player.lamps & sim::kLampAutopilots) != 0;
    flight.radar = (player.fireControl.flags & sim::FireControl::kRadarSearching) != 0;
    flight.eos = (player.fireControl.flags & sim::FireControl::kEosSearching) != 0;
    flight.gun = (player.fireControl.flags & sim::FireControl::kGunMode) != 0;
    flight.jammer = (player.ecm & sim::kEcmKey) != 0;
    controls_.setFlight(flight);
    controls_.advance(us);
    takeActions();
}

void FlightTouch::script(int64_t picture)
{
    const double unit = controls_.layout().unit();
    for (Moving& m : script_)
    {
        if (m.done || m.entry.picture > picture)
        {
            continue;
        }
        if (!m.down)
        {
            if (!controls_.middle(m.entry.control, m.x, m.y) || !down(m.finger, m.x, m.y))
            {
                platform::log(("--mouse: the control of touch@" + std::to_string(m.entry.picture) +
                               " is not shown: no finger put there")
                                  .c_str());
                m.done = true;
                continue;
            }
            m.down = true;
        }
        else if (!m.moved && (m.entry.dx != 0 || m.entry.dy != 0))
        {
            controls_.move(m.finger, m.x + m.entry.dx * unit, m.y + m.entry.dy * unit);
            m.moved = true;
        }
        if (picture >= m.entry.picture + m.entry.held)
        {
            controls_.up(m.finger);
            m.done = true;
        }
    }
    takeActions();
}

void FlightTouch::giveKeys(const sim::World& world, const std::function<void(uint16_t, bool)>& give)
{
    std::array<scene::TouchKeys::Given, scene::TouchKeys::kPending> given{};
    const size_t count = keys_.take(world.clock, world.frameClock.speed == 0, given);
    for (size_t i = 0; i < count; ++i)
    {
        give(given[i].place, given[i].pressed);
        keysGiven_ += given[i].pressed ? 1 : 0;
    }
}

uint32_t FlightTouch::pictureSwitches()
{
    return std::exchange(switches_, 0);
}

void FlightTouch::draw(int32_t width, int32_t height)
{
    if (on_ && painter_.made())
    {
        const size_t count = controls_.shapes(shapes_);
        painter_.draw(std::span<const scene::TouchShape>(shapes_).first(count), width, height);
    }
}

std::string FlightTouch::summary() const
{
    return "The touch controls: " + std::to_string(touches_) + " fingers taken, " + std::to_string(keysGiven_) +
           " keys given";
}

} // namespace reborn::app
