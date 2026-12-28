#include "PlayerControls.h"

#include "TouchLayer.h"

#include "app/VirtualJoystick.h"
#include "data/Mission.h"
#include "scene/Hud.h"
#include "scene/Overlay.h"
#include "sim/Engines.h"
#include "sim/FlightGroup.h"
#include "sim/World.h"

namespace reborn::player
{

namespace
{
// An outside view's camera turns by a numpad's step so many pixels of the finger's way.
constexpr double kTurnStep = 40.0;
} // namespace

bool startsInAir(std::span<const uint8_t> file)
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

void PlayerControls::start(bool inAir, bool flies)
{
    flies_ = flies;
    scene::TouchArea area;
    area.width = TouchLayer::kWidth;
    area.height = TouchLayer::kHeight;
    area.pocket = true;
    controls_.setArea(area);
    controls_.stick().startThrottle(inAir);
}

void PlayerControls::setUp(sim::FlightSetup& setup) const
{
    setup.windowJoystick = app::virtualJoystick();
    setup.windowJoystickStart = app::virtualReading(controls_.stick(), nullptr, {});
    setup.joystickUse = sim::JoystickUse::On;
}

PlayerControls::Free* PlayerControls::freeFinger(int32_t finger)
{
    for (Free& f : free_)
    {
        if (f.used && f.finger == finger)
        {
            return &f;
        }
    }
    return nullptr;
}

void PlayerControls::press(uint16_t place, bool pressed)
{
    keys_.add({pressed ? scene::TouchAction::Kind::Press : scene::TouchAction::Kind::Release, place});
}

void PlayerControls::tap(uint16_t place)
{
    keys_.add({scene::TouchAction::Kind::Tap, place});
}

void PlayerControls::turnView(Free& free, double x, double y)
{
    // Only the cameras round an object: the map's and the clock's fingers do nothing.
    if (view_ == scene::ViewKind::Cockpit || view_ == scene::ViewKind::Map || view_ == scene::ViewKind::Clock)
    {
        return;
    }
    for (; x - free.x >= kTurnStep; free.x += kTurnStep)
    {
        tap(sim::kKeyNum4);
    }
    for (; free.x - x >= kTurnStep; free.x -= kTurnStep)
    {
        tap(sim::kKeyNum6);
    }
    for (; y - free.y >= kTurnStep; free.y += kTurnStep)
    {
        tap(sim::kKeyNum8);
    }
    for (; free.y - y >= kTurnStep; free.y -= kTurnStep)
    {
        tap(sim::kKeyNum2);
    }
}

void PlayerControls::moveFinger(int32_t finger, double x, double y)
{
    if (!controls_.move(static_cast<uint64_t>(finger), x, y))
    {
        if (Free* free = freeFinger(finger))
        {
            turnView(*free, x, y);
        }
    }
}

void PlayerControls::takeActions()
{
    std::array<scene::TouchAction, scene::TouchControls::kActions> actions{};
    const size_t count = controls_.take(actions);
    for (size_t i = 0; i < count; ++i)
    {
        keys_.add(actions[i]);
    }
}

void PlayerControls::key(const GameKey& key)
{
    if (key.pressed)
    {
        ++keysPressed_;
        // The keyboard flies: the controls go away, but not from under a finger that holds one.
        bool any = false;
        for (const bool down : down_)
        {
            any = any || down;
        }
        if (!any)
        {
            controls_.hide();
        }
    }
    if (flies_ && app::virtualJoystickKey(controls_.stick(), key.place, key.pressed, key.ctrl))
    {
        return;
    }
    if (key.ctrl && key.pressed)
    {
        press(sim::kKeyCtrl, true);
    }
    press(key.place, key.pressed);
    if (key.ctrl && !key.pressed)
    {
        press(sim::kKeyCtrl, false);
    }
}

void PlayerControls::take(const Input& input)
{
    std::array<GameKey, PlayerKeys::kMost> given{};
    size_t count = 0;
    const bool known = input.finger >= 0 && static_cast<size_t>(input.finger) < down_.size();
    const uint64_t id = static_cast<uint64_t>(input.finger);
    const double x = input.x;
    const double y = input.y;
    switch (input.kind)
    {
    case Input::Kind::FingerDown:
        if (known)
        {
            down_[static_cast<size_t>(input.finger)] = true;
            ++fingers_;
            uint32_t now = 0;
            for (const bool down : down_)
            {
                now += down ? 1u : 0u;
            }
            atOnce_ = now > atOnce_ ? now : atOnce_;
            Free* free = freeFinger(input.finger);
            if (free != nullptr)
            {
                free->used = false; // its letting go was never told
            }
            if (!controls_.down(id, x, y))
            {
                free_[static_cast<size_t>(input.finger)] = {true, input.finger, x, y};
            }
        }
        break;
    case Input::Kind::FingerMove:
        if (known)
        {
            moveFinger(input.finger, x, y);
        }
        break;
    case Input::Kind::FingerUp:
        if (known)
        {
            moveFinger(input.finger, x, y); // where it was let go is its last move
            down_[static_cast<size_t>(input.finger)] = false;
            controls_.up(id);
            if (Free* free = freeFinger(input.finger))
            {
                free->used = false;
            }
        }
        break;
    case Input::Kind::KeyDown:
        count = phone_.down(input.scan, input.modifiers, given);
        break;
    case Input::Kind::KeyCharacter:
        count = phone_.character(input.scan, input.code, input.modifiers, input.repeated, given);
        break;
    case Input::Kind::KeyUp:
        count = phone_.up(input.scan, given);
        break;
    case Input::Kind::Lost:
        // The window left, or the screen turned: every finger and key let go.
        down_ = {};
        free_ = {};
        phone_.clear();
        controls_.clear();
        keys_.clear();
        break;
    case Input::Kind::Leave: // the flight's end is not the controls'
        break;
    }
    takeActions();
    for (size_t i = 0; i < count; ++i)
    {
        key(given[i]);
    }
    switch (phone_.wish())
    {
    case ViewWish::Outside:
        tap(view_ == scene::ViewKind::Cockpit ? sim::kKeyF2 : sim::kKeyF1);
        break;
    case ViewWish::Map:
        tap(view_ == scene::ViewKind::Map ? sim::kKeyF1 : sim::kKeyF10);
        break;
    case ViewWish::None:
        break;
    }
}

void PlayerControls::frame(sim::FlightRun& run, scene::ViewKind view, const scene::OverlayList* overlay, uint32_t ms)
{
    const sim::World& world = run.world();
    const sim::PlayerAircraft& player = world.player;
    view_ = view;
    scene::TouchFlight flight;
    flight.view = view;
    flight.flies = flies_;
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
    controls_.advance(static_cast<double>(ms) * 1000.0);
    takeActions();

    std::array<scene::TouchKeys::Given, scene::TouchKeys::kPending> given{};
    const size_t count = keys_.take(world.clock, world.frameClock.speed == 0, given);
    for (size_t i = 0; i < count; ++i)
    {
        std::array<uint8_t, 2> codes{};
        const size_t made =
            given[i].pressed ? window_.pressed(given[i].place, codes) : window_.released(given[i].place, codes);
        for (size_t k = 0; k < made; ++k)
        {
            run.windowKey(codes[k]);
        }
        keysGiven_ += given[i].pressed ? 1 : 0;
    }
    if (flies_)
    {
        run.windowJoystick(app::virtualReading(controls_.stick(), nullptr, {}));
    }
}

std::span<const scene::TouchShape> PlayerControls::shapes()
{
    const size_t count = controls_.shapes(shapes_);
    return std::span<const scene::TouchShape>(shapes_).first(count);
}

} // namespace reborn::player
