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

void PlayerControls::start(bool inAir, bool flies, int height)
{
    flies_ = flies;
    height_ = height;

    scene::TouchArea area;

    area.width = TouchLayer::kWidth;
    area.height = height;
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

void PlayerControls::press(uint16_t place, bool pressed)
{
    keys_.add({pressed ? scene::TouchAction::Kind::Press : scene::TouchAction::Kind::Release, place});
}

void PlayerControls::tap(uint16_t place)
{
    keys_.add({scene::TouchAction::Kind::Tap, place});
}

void PlayerControls::moveFinger(uint64_t finger, double x, double y)
{
    if (controls_.move(finger, x, y))
    {
        return;
    }

    const scene::TouchGestures::Gesture gesture = free_.move(finger, x, y);

    // Only the cameras round an object: the map's and the clock's fingers do nothing.
    if (turns_ && gesture.drag)
    {
        look_.drag(gesture.dx / height_, gesture.dy / height_);
    }

    if (turns_ && gesture.pinch)
    {
        look_.pinch(gesture.ratio);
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

    if (scene::CameraKeysHeld::cameraKey(key.place))
    {
        if (!key.pressed)
        {
            cameraKeys_.released(key.place);
        }
        else if (!cameraKeys_.held(key.place))
        {
            cameraKeys_.pressed(key.place);
        }
        else if (evenKeys_ && turns_)
        {
            return; // the keyboard's repeat: the frames give it again
        }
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
    const double y = input.y - (screenHeight() - height_) / 2; // a lower picture lies in the screen's middle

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
            free_.up(id); // its letting go was never told

            if (!controls_.down(id, x, y))
            {
                free_.down(id, x, y);
            }
        }

        break;

    case Input::Kind::FingerMove:
        if (known)
        {
            moveFinger(id, x, y);
        }

        break;

    case Input::Kind::FingerUp:
        if (known)
        {
            moveFinger(id, x, y); // where it was let go is its last move
            down_[static_cast<size_t>(input.finger)] = false;
            controls_.up(id);
            free_.up(id);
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
        free_.clear();
        cameraKeys_.clear();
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
}

// The keys that name a view by what is shown: only the frame knows it.
void PlayerControls::chooseView(scene::ViewKind shown)
{
    switch (phone_.wish())
    {
    case ViewWish::Outside:
        // (None: before the first picture, and a flight begins in the cockpit.)
        tap(shown == scene::ViewKind::Cockpit || shown == scene::ViewKind::None ? sim::kKeyF2 : sim::kKeyF1);
        break;
    case ViewWish::Map:
        tap(shown == scene::ViewKind::Map ? sim::kKeyF1 : sim::kKeyF10);
        break;
    case ViewWish::None:
        break;
    }
}

void PlayerControls::frame(sim::FlightRun& run, scene::ViewKind view, bool placed, const scene::OverlayList* overlay,
                           uint32_t ms)
{
    const sim::World& world = run.world();
    const sim::PlayerAircraft& player = world.player;

    turns_ = placed;
    chooseView(view);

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

    const auto give = [&](uint16_t place, bool pressed)
    {
        std::array<uint8_t, 2> codes{};
        const size_t made = pressed ? window_.pressed(place, codes) : window_.released(place, codes);

        for (size_t k = 0; k < made; ++k)
        {
            run.windowKey(codes[k]);
        }

        keysGiven_ += pressed ? 1 : 0;
    };

    bool viewChosen = false; // a held key given again with it would reach the other view

    for (size_t i = 0; i < count; ++i)
    {
        const uint16_t place = given[i].place;
        const bool ofView = (place >= sim::kKeyF1 && place <= sim::kKeyF10) || place == sim::kKeyF11;

        viewChosen = viewChosen || (given[i].pressed && ofView);
    }

    heldUs_ += uint64_t{ms} * 1000;

    std::array<scene::CameraKeysHeld::Again, scene::CameraKeysHeld::kKeys> again{};
    const size_t held = cameraKeys_.frame(heldUs_, evenKeys_ && turns_ && !viewChosen, again);

    for (size_t i = 0; i < held; ++i)
    {
        for (uint32_t n = 0; n < again[i].times; ++n)
        {
            give(again[i].place, true);
        }
    }

    for (size_t i = 0; i < count; ++i)
    {
        give(given[i].place, given[i].pressed);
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
