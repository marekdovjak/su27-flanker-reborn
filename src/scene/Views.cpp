#include "scene/Views.h"

#include "core/X86.h"
#include "sim/EjectionSeat.h"
#include "sim/Ground.h"
#include "sim/GuidedBody.h"
#include "sim/Sensors.h"
#include "sim/World.h"

namespace reborn::scene
{

namespace x86 = core::x86;
namespace fixed = core::fixed;
using fixed::Vector3i;
using fixed::Vector3s;

namespace
{
// The view modifiers that are not the Shifts (choose the previous object, turn faster).
constexpr uint16_t kModNotShift = 0x3C;

// Object flags the views look at.
constexpr uint32_t kFlagFirstAircraft = 0x10; // the first aircraft the views take when the player is gone
constexpr uint32_t kFlagShip = 0x200;

// The ejection seat's kind, and how long a dead object is looked at.
constexpr uint32_t kKindSeat = sim::EjectionSeat::kKindSeat;
constexpr uint16_t kGuidedByLead = 0x10; // of a weapon type's guidance
constexpr int32_t kGoneSteps = 0x120;
constexpr int32_t kGoneStepsMissile = 0x30;

// The cockpit view's corners' distance and half width.
constexpr int16_t kCockpitCornerAcross = 10000;
constexpr int32_t kCockpitCornerDistance = 0x43A8;
// The status line's top: the outside views' view rectangle ends above it.
constexpr int16_t kStatusLineTop = 0x1CD;

// The world's drawing of an object (the original's SimObject_draw): the camera's distance shift, and the kinds drawn
// nearer than kNearKinds are a dot or a glyph beyond half their distance, a model within it.
constexpr int32_t kDrawDistanceShift = 5;
constexpr int32_t kDrawDistanceMost = 0x7FFF;
constexpr int32_t kNearKinds = 20000;

} // namespace

// The camera's scale of the view's corners (Camera_prepare): the larger span's axis 1.0, the other's in proportion, the
// depth's by the corners' distance; false when it faults (the original draws no world then).
bool cameraScale(const ViewCorners& corners, Vector3s& scale)
{
    const auto magnitude = [](int32_t v) { return v < 0 ? -v : v; };
    const auto larger = [](int32_t a, int32_t b) { return a > b ? a : b; };
    const int32_t acrossX = larger(magnitude(corners.left), magnitude(corners.right));
    const int32_t acrossY = larger(magnitude(corners.top), magnitude(corners.bottom));
    int32_t smaller = 0;

    if (acrossY > acrossX)
    {
        scale.x = 0x4000;
        smaller = x86::shl(acrossX, 14);
        scale.y = static_cast<int16_t>(x86::idiv(int64_t{smaller}, acrossY).quotient);
    }
    else
    {
        scale.y = 0x4000;
        smaller = x86::shl(acrossY, 14);

        const auto q = x86::idiv(int64_t{smaller}, acrossX);

        if (q.faulted())
        {
            return false;
        }

        scale.x = static_cast<int16_t>(q.quotient);
    }

    const int32_t distance = corners.distance > 0 ? int32_t{corners.distance} : -1;
    const auto depth = x86::idiv(int64_t{smaller}, distance);

    if (depth.faulted())
    {
        return false;
    }

    scale.z = static_cast<int16_t>(depth.quotient);

    return true;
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

    return 0;
}

namespace
{
// A ship's camera place: a key's step and its limit (1.14), the distance up to which the eye is kept out of the box.
constexpr int16_t kShipPlaceStep = 0x3FF;
constexpr int16_t kShipPlaceMost = 0x2000;
constexpr int16_t kShipNear = 0x40;

// a * b / c as the original's MulDivInt: a 32-bit product, divided signed.
int32_t mulDivInt(int32_t a, int32_t b, int32_t c)
{
    const x86::Division<int32_t> q = x86::idiv(int64_t{x86::mul(a, b)}, c);

    return q.quotient;
}

// |v| of a 16-bit value as the original takes it: the 32-bit magnitude read back as 16 bits.
int16_t abs16(int16_t v)
{
    return static_cast<int16_t>(v < 0 ? -static_cast<int32_t>(v) : static_cast<int32_t>(v));
}

bool alive(const sim::SimObject* object)
{
    return object != nullptr && (object->flags & sim::kObjectAlive) != 0;
}

bool fits(const sim::SimObject& object, int32_t must, int32_t mustNot)
{
    return (object.flags & static_cast<uint32_t>(must)) == static_cast<uint32_t>(must) &&
           (object.flags & static_cast<uint32_t>(mustNot)) == 0;
}

int16_t kindRadius(const sim::World& world, uint32_t kind)
{
    // The original indexes the kinds by the whole kind here (not its low 9 bits); the table ends at its kinds.
    return kind < world.game.kinds.size() ? world.game.kinds[kind].radius : int16_t{0};
}
} // namespace

void ViewRect::set(int16_t newLeft, int16_t newTop, int16_t newWidth, int16_t newHeight)
{
    left = newLeft;
    top = newTop;
    width = newWidth;
    height = newHeight;
    right = x86::sub(x86::add(newLeft, newWidth), int16_t{1});
    bottom = x86::sub(x86::add(newTop, newHeight), int16_t{1});
}

ViewCorners cockpitCorners(const ViewRect& rect, int16_t aspectNumerator, int16_t aspectDenominator)
{
    const int32_t width = rect.width;
    int32_t height = mulDivInt(kCockpitCornerAcross, int32_t{rect.height}, width);

    height = mulDivInt(height, aspectNumerator, aspectDenominator);

    ViewCorners corners;

    corners.left = static_cast<int16_t>(-kCockpitCornerAcross);
    corners.top = static_cast<int16_t>(x86::neg(height));
    corners.right = kCockpitCornerAcross;
    corners.bottom = static_cast<int16_t>(height);
    corners.distance = static_cast<int16_t>(kCockpitCornerDistance);

    return corners;
}

// ---- The views' list ----

void Views::followPlayer(sim::World& world)
{
    if (followedPlayer || !world.playerPlaced)
    {
        return;
    }

    followedPlayer = true;
    f1 = ViewKind::Cockpit;
    wanted = ViewKind::Cockpit;
    subject.set(&world.player);

    // A view that follows an object looks at the player too (the original's: not the cockpit, not Outside; the
    // tower's reference is set and never read).
    if (current != ViewKind::Outside)
    {
        if (OutsideViewState* const state = objectView(current))
        {
            state->object.set(&world.player);
        }
    }
}

bool Views::playerGone(sim::World& world)
{
    f1 = ViewKind::Outside;

    if (wanted == ViewKind::Cockpit)
    {
        wanted = ViewKind::Outside;
    }

    for (sim::SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        if ((object->flags & kFlagFirstAircraft) != 0)
        {
            subject.set(object);
            return true;
        }
    }

    return false;
}

bool Views::switches() const
{
    return current != wanted;
}

void Views::switchToWanted(sim::World& world)
{
    leave(world, current);
    current = wanted;
    gLoad = 0;
    eyeHeight = 0;
    enter(world, wanted);
}

void Views::enter(sim::World& world, ViewKind view)
{
    if (camera.corners.distance == 0)
    {
        // A view chosen before the player's flight came: no cockpit has set the camera's rectangle and corners yet.
        setWholeScreen(camera, world.game.views);
        camera.rect.bottom = kStatusLineTop;
    }

    switch (view)
    {
    case ViewKind::Cockpit:
        cockpitEnter(world);
        break;
    case ViewKind::Tower:
        towerEnter(world);
        break;
    case ViewKind::Outside:
    case ViewKind::Ground:
    case ViewKind::OutsidePlus:
    case ViewKind::Chase:
    case ViewKind::ChasePlus:
    case ViewKind::Ship:
        objectEnter(world, view);
        break;
    case ViewKind::Map:
        mapEnter(world);
        break;
    case ViewKind::Clock:
        clockEnter(world);
        break;
    case ViewKind::None:
        break;
    }
}

void Views::leave(sim::World& world, ViewKind view)
{
    if (view == ViewKind::Cockpit)
    {
        cockpit.state = static_cast<uint8_t>(cockpit.state & ~kCockpitChooseItems);
        camera.rect.bottom = kStatusLineTop;
    }
    else if (objectView(view) != nullptr)
    {
        weaponsOf.set(nullptr);
        weaponReleasedNow.set(nullptr);
    }
    else if (view == ViewKind::Map)
    {
        mapLeave(world);
    }
    else if (view == ViewKind::Clock)
    {
        clockLeave(world);
    }
}

OutsideViewState* Views::objectView(ViewKind view)
{
    switch (view)
    {
    case ViewKind::Outside:
        return &outside;
    case ViewKind::Ground:
        return &ground;
    case ViewKind::OutsidePlus:
        return &outsidePlus;
    case ViewKind::Chase:
        return &chase;
    case ViewKind::ChasePlus:
        return &chasePlus;
    case ViewKind::Ship:
        return &ship;
    case ViewKind::None:
    case ViewKind::Cockpit:
    case ViewKind::Tower:
    case ViewKind::Map:
    case ViewKind::Clock:
        break;
    }

    return nullptr;
}

void Views::weaponReleased(sim::World&, const sim::SimObject& shooter, sim::SimObject& weapon)
{
    if (weaponsOf.get() == &shooter)
    {
        weaponReleasedNow.set(&weapon);
    }
}

void Views::seatMade(sim::World& world, const sim::SimObject& from, sim::SimObject& seat)
{
    // The player's own seat, or the parachute of a seat the views went on with.
    if (&from != &world.player && !(&from == subject.get() && from.kind == kKindSeat))
    {
        return;
    }

    subject.set(&seat);

    // Every view of the original's table up to F9's empty slot: F1's (the cockpit, or the outside view once the player
    // is gone), F2 to F8.
    for (const ViewKind view : {f1, ViewKind::Outside, ViewKind::Tower, ViewKind::Ground, ViewKind::OutsidePlus,
                                ViewKind::Chase, ViewKind::ChasePlus, ViewKind::Ship})
    {
        command(world, view, kCommandLetGo);
    }
}

void Views::flightOver(sim::World& world)
{
    leave(world, current);
    gLoad = 0;
    eyeHeight = 0;
    wanted = ViewKind::Outside;
    current = ViewKind::Outside;
    outsideCommand(world, current, kCommandSubject);
}

void Views::command(sim::World& world, ViewKind view, uint8_t key)
{
    switch (view)
    {
    case ViewKind::Cockpit:
        cockpitCommand(world, key);
        break;
    case ViewKind::Tower:
        towerCommand(key);
        break;
    case ViewKind::Outside:
    case ViewKind::Ground:
    case ViewKind::OutsidePlus:
    case ViewKind::Ship:
        outsideCommand(world, view, key);
        break;
    case ViewKind::Chase:
    case ViewKind::ChasePlus:
        chaseCommand(world, view, key);
        break;
    case ViewKind::Map:
        mapCommand(map, key, world.keys.modifiers);
        break;
    case ViewKind::Clock:
    case ViewKind::None:
        break;
    }
}

void Views::next(sim::World& world, ViewKind view)
{
    if (view == ViewKind::Tower)
    {
        towerNext(world);
    }
    else if (view == ViewKind::Map)
    {
        mapNext(world);
    }
    else if (objectView(view) != nullptr)
    {
        objectNext(world, view);
    }
}

void Views::viewKey(sim::World& world, uint8_t key)
{
    followPlayer(world);

    // In a played FM10 track the wanted view is left for the picture.
    const auto switchIfWanted = [&]()
    {
        if (world.version != data::MissionVersion::FM10 && switches())
        {
            switchToWanted(world);
        }
    };

    ViewKind chosen = ViewKind::None;

    switch (key)
    {
    case sim::kKeyF1:
        chosen = f1;
        break;
    case sim::kKeyF2:
        chosen = ViewKind::Outside;
        break;
    case sim::kKeyF3:
        chosen = ViewKind::Tower;
        break;
    case sim::kKeyF4:
        chosen = ViewKind::Ground;
        break;
    case sim::kKeyF5:
        chosen = ViewKind::OutsidePlus;
        break;
    case sim::kKeyF6:
        chosen = ViewKind::Chase;
        break;
    case sim::kKeyF7:
        chosen = ViewKind::ChasePlus;
        break;
    case sim::kKeyF8:
        chosen = ViewKind::Ship;
        break;
    case sim::kKeyF10:
        chosen = ViewKind::Map;
        break;
    case sim::kKeyF11:
        chosen = ViewKind::Clock;
        break;
    default:
        break;
    }

    if (chosen != ViewKind::None)
    {
        switchIfWanted();
        wanted = chosen;

        if (wanted == current)
        {
            next(world, current);
        }
        else
        {
            switchIfWanted();
        }

        return;
    }

    if (key == sim::kKeyNum0 || key == (sim::kKeyNum0 | sim::kKeyReleased))
    {
        peek(world, key);
        return;
    }

    switchIfWanted();
    viewCommand(world, key);
}

void Views::viewCommand(sim::World& world, uint8_t key)
{
    command(world, current, key);
}

void Views::peek(sim::World& world, uint8_t key)
{
    if (key == sim::kKeyNum0)
    {
        if (peekReady && f1 == ViewKind::Cockpit)
        {
            // Pressed: the cockpit at once, looking down, the look and the cockpit's state kept.
            peekReady = false;
            peekLookX = cockpit.lookX;
            peekLookY = cockpit.lookY;
            peekState = cockpit.state;
            viewBeforePeek = wanted;
            wanted = ViewKind::Cockpit;
            frame(world);
            command(world, current, sim::kKeyNum0);
        }

        return;
    }

    if (!peekReady)
    {
        // Let go: the view before, with its look when that was the cockpit.
        peekReady = true;
        wanted = viewBeforePeek;

        if (viewBeforePeek == ViewKind::Cockpit)
        {
            cockpit.lookX = peekLookX;
            cockpit.lookY = peekLookY;
            cockpit.state = peekState;
        }

        // The outside view keeps its target across the switch.
        sim::ObjectHold kept;

        kept.set(viewBeforePeek == ViewKind::Outside ? outsideTarget.get() : nullptr);
        frame(world);
        viewCommand(world, kCommandEnter);

        if (kept.get() != nullptr)
        {
            outsideTarget.set(kept.get());
        }

        kept.set(nullptr);
    }
}

bool Views::frame(sim::World& world)
{
    followPlayer(world);
    drawn = false;
    worldDrawn = false;
    camera.subject = CameraSubject{};
    camera.outside = OutsidePlacement{};

    // A dead subject still counts when there is no other aircraft.
    if (!alive(subject.get()) && !playerGone(world) && subject.get() == nullptr)
    {
        return false;
    }

    if (switches())
    {
        switchToWanted(world);
    }

    switch (current)
    {
    case ViewKind::Cockpit:
        cockpitDraw(world);
        break;
    case ViewKind::Tower:
        towerDraw();
        break;
    case ViewKind::Outside:
    case ViewKind::Ground:
    case ViewKind::OutsidePlus:
    case ViewKind::Ship:
        outsideDraw(world, current);
        break;
    case ViewKind::Chase:
    case ViewKind::ChasePlus:
        chaseDraw(world, current);
        break;
    case ViewKind::Map:
        mapDraw(world);
        break;
    case ViewKind::Clock:
        // Its own picture (its face, the time); no camera of the world.
        drawn = true;
        break;
    case ViewKind::None:
        break;
    }

    if (current != ViewKind::Map && current != ViewKind::Clock)
    {
        worldDrawn = drawn;
    }

    if (worldDrawn)
    {
        moveDrawnSwitches(world);
    }

    int16_t& shaking = world.player.shake.pictures;

    cockpitLower = (shaking & 1) != 0;

    if (shaking != 0)
    {
        shaking = static_cast<int16_t>(shaking - 1);
    }

    return drawn;
}

// ---- The cockpit view (F1) ----

void setWholeScreen(ViewCamera& camera, const data::ViewTables& tables)
{
    const std::array<int16_t, 4>& rect = tables.cockpitViewRect;

    camera.rect.set(rect[0], rect[1], rect[2], rect[3]);
    camera.corners = cockpitCorners(camera.rect, tables.screenAspect[0], tables.screenAspect[1]);
}

void Views::cockpitEnter(sim::World& world)
{
    cockpit.state = static_cast<uint8_t>(cockpit.state | kCockpitChooseItems);
    setWholeScreen(camera, world.game.views);
    cockpitCommand(world, kCommandEnter);
}

void Views::cockpitCommand(sim::World& world, uint8_t key)
{
    if (!cockpitLookKey(cockpit, key))
    {
        return;
    }

    if (key == sim::kKeyNumStar)
    {
        padlockKey(world);
    }
    else if (key == kCommandLetGo || key == sim::kKeyNumSlash)
    {
        padlock.target.set(nullptr);
    }

    const CockpitLookOut out = applyCockpitPan(cockpit, camera.rect, world.game.views,
                                               (world.player.cockpit & sim::kCockpitEjected) != 0, kHudCentreY);

    if (out.fireControl)
    {
        world.input.lookAzimuth = out.lookAzimuth;
        world.input.lookElevation = out.lookElevation;
    }
}

bool cockpitLookKey(CockpitViewState& cockpit, uint8_t key)
{
    int16_t& x = cockpit.lookX;
    int16_t& y = cockpit.lookY;
    const auto dropPadlock = [&cockpit]()
    { cockpit.state = static_cast<uint8_t>(cockpit.state & ~kCockpitPadlockAny); };

    switch (key)
    {
    case kCommandEnter:
        break;

    case kCommandLetGo:
        dropPadlock();
        break;

    case sim::kKeyNumStar:
        // The padlock's choice is the views'; the pan is set again after it.
        break;

    case sim::kKeyNum7:
        x = x86::sub(x, int16_t{0x140});
        y = x86::add(y, int16_t{0xA0});
        break;

    case sim::kKeyNum8:
        if ((cockpit.state & kCockpitPadlockAny) == 0)
        {
            y = x86::add(y, int16_t{0xA0});
        }
        else
        {
            dropPadlock();
            x = 0;
            y = 0xA0;
        }

        break;

    case sim::kKeyNum9:
        x = x86::add(x, int16_t{0x140});
        y = x86::add(y, int16_t{0xA0});
        break;

    case sim::kKeyNum4:
        x = x86::sub(x, int16_t{0x140});
        break;

    case sim::kKeyNum5:
        dropPadlock();
        x = 0;
        y = 0;
        break;

    case sim::kKeyNum6:
        x = x86::add(x, int16_t{0x140});
        break;

    case sim::kKeyNum1:
        x = x86::sub(x, int16_t{0x140});
        y = x86::sub(y, int16_t{0xA0});
        break;

    case sim::kKeyNum2:
        if ((cockpit.state & kCockpitPadlockAny) == 0)
        {
            y = x86::sub(y, int16_t{0xA0});
        }
        else
        {
            dropPadlock();
            x = 0;
            y = -0xA0;
        }

        break;

    case sim::kKeyNum3:
        x = x86::add(x, int16_t{0x140});
        y = x86::sub(y, int16_t{0xA0});
        break;

    case sim::kKeyNum0:
        dropPadlock();
        x = 0;
        y = -0x190;
        break;

    case sim::kKeyNumPeriod:
        dropPadlock();
        x = 0;
        y = -0xF0;
        break;

    case sim::kKeyNumSlash:
        dropPadlock();
        break;

    default:
        return false;
    }

    return true;
}

CockpitLookOut applyCockpitPan(CockpitViewState& cockpit, ViewRect& rect, const data::ViewTables& tables, bool ejected,
                               int16_t hudY)
{
    int16_t& x = cockpit.lookX;
    int16_t& y = cockpit.lookY;
    int32_t bottom = 1000;

    cockpit.state =
        static_cast<uint8_t>((cockpit.state & ~(kCockpitChooseItems | kCockpitChooseItems2)) | kCockpitChooseItems);

    if (x < -0x500)
    {
        x = -0x500;
    }
    else if (x > 0x4FF)
    {
        x = 0x500;
    }

    if (y < -0xF0)
    {
        y = -0xF0;
    }
    else if (y > 0x30B)
    {
        y = 0x30C;
    }

    if ((cockpit.state & kCockpitPadlockAny) != 0)
    {
        y = static_cast<int16_t>(y & ~1);
        x = static_cast<int16_t>(x & ~3);

        // The floor, straight between its table's points.
        const std::array<int16_t, 2 * data::kPadlockFloorPoints>& floor = tables.padlockFloor;
        const int32_t across = abs16(x);
        size_t at = 0;

        while (at + 4 < floor.size() && floor[at + 2] < across)
        {
            at += 2;
        }

        const int32_t lowest =
            mulDivInt(across - floor[at], floor[at + 3] - floor[at + 1], floor[at + 2] - floor[at]) + floor[at + 1];

        if (y < lowest)
        {
            y = static_cast<int16_t>(lowest);
        }
    }
    else
    {
        x = static_cast<int16_t>(x / 0x140);
        bottom = tables.cockpitBottoms[static_cast<size_t>(abs16(x))];
        x = static_cast<int16_t>(x * 0x140);

        if (y < 0)
        {
            if (y <= -0xA0)
            {
                y = -0xF0;
            }
            else if (x != 0)
            {
                y = 0;
            }
            else if (y == -0x50)
            {
                y = -0x59;
            }
            else
            {
                y = 0;
            }
        }
        else
        {
            y = static_cast<int16_t>(y / 0xA0 * 0xA0);
        }
    }

    if (abs16(x) >= 0x3C0 && y <= -0xDC)
    {
        y = -0xDC;
    }

    cockpit.pictureX = static_cast<int16_t>(-x);
    cockpit.pictureY = y;
    bottom += y;

    if (bottom > 0x1E0 || ejected)
    {
        bottom = 0x1E0;
    }

    if ((cockpit.state & kCockpitChooseItems) != 0)
    {
        rect.bottom = static_cast<int16_t>(bottom - 1);
    }

    const int32_t up = y - (0xF0 - hudY);

    cockpit.lookHeading = static_cast<int16_t>(mulDivInt(x, 0x1555, 0x500));
    cockpit.lookPitch = static_cast<int16_t>(mulDivInt(up, 0xE8F, 0x30C));

    CockpitLookOut out;

    if ((cockpit.state & kCockpitPadlockAny) == 0)
    {
        // The fire control's look (the simulation reads it).
        out.fireControl = true;
        out.lookAzimuth = cockpit.lookHeading;
        out.lookElevation = cockpit.lookPitch;

        if (y <= 0x74)
        {
            if (abs16(x) <= 0x140)
            {
                out.lookAzimuth = 0;
                out.lookElevation = 0;
            }
        }
        else if (y <= 0xE8)
        {
            out.lookElevation = static_cast<int16_t>(out.lookElevation + 0xCC);
        }
    }

    cockpit.state = static_cast<uint8_t>(cockpit.state & ~kCockpitLookAway);

    int32_t across = mulDivInt(abs16(x), 100, 0x8B);
    int32_t upDown = abs16(y);

    if (across > upDown)
    {
        upDown >>= 1;
    }
    else
    {
        across >>= 1;
    }

    if (across + upDown > 0x130 && y > -0xF0)
    {
        cockpit.state = static_cast<uint8_t>(cockpit.state | kCockpitLookAway);
    }

    return out;
}

void Views::cockpitDraw(sim::World& world)
{
    const sim::SimObject* const shown = subject.get();

    if (shown == nullptr)
    {
        return;
    }

    if ((cockpit.state & kCockpitPadlockAny) != 0 || padlock.target.get() != nullptr)
    {
        padlockPicture(world, *shown);
    }

    const fixed::Pose& d = shown->drawn;
    fixed::Pose& pose = camera.pose;

    pose.axes.axis[0] = d.axes.axis[2];
    pose.axes.axis[1] = {x86::neg(d.axes.axis[1].x), x86::neg(d.axes.axis[1].y), x86::neg(d.axes.axis[1].z)};
    pose.axes.axis[2] = d.axes.axis[0];
    pose.position = d.position;

    const sim::PlayerAircraft& player = world.player;
    const bool ejected = (player.cockpit & sim::kCockpitEjected) != 0;

    if (!ejected)
    {
        const std::array<int16_t, 3>& eye = world.game.views.pilotEye;
        const Vector3s offset = fixed::toOuter(player.drawn.axes, Vector3s{eye[0], eye[1], eye[2]});

        pose.position = {x86::add(pose.position.x, int32_t{offset.x}), x86::add(pose.position.y, int32_t{offset.y}),
                         x86::add(pose.position.z, int32_t{offset.z})};
    }

    const fixed::TrigTables trig = world.game.trigTables();

    // The same turns on the subject's own axes give the look in them (the renderer's smooth motion).
    CameraSubject& relative = camera.subject;

    relative.id = shown->id;
    relative.turnsWithIt = true;
    relative.look.axis = {Vector3s{0, 0, 0x4000}, Vector3s{0, -0x4000, 0}, Vector3s{0x4000, 0, 0}};
    relative.offset = Vector3i{0, 0, 0};

    if (!ejected)
    {
        const std::array<int16_t, 3>& eye = world.game.views.pilotEye;

        relative.offset = Vector3i{eye[0], eye[1], eye[2]};
    }

    if (cockpit.lookHeading != 0)
    {
        fixed::turnHeading(trig, pose.axes, cockpit.lookHeading);
        fixed::turnHeading(trig, relative.look, cockpit.lookHeading);
    }

    if (cockpit.lookPitch != 0)
    {
        fixed::turnRoll(trig, pose.axes, cockpit.lookPitch);
        fixed::turnRoll(trig, relative.look, cockpit.lookPitch);
    }

    if (!ejected)
    {
        gLoad = player.accel.y == 0 ? int16_t{1} : player.accel.y;
    }
    else
    {
        gLoad = 2;
    }

    eyeHeight = player.drawn.position.y;
    drawn = true;
}

// ---- The views that follow an object ----

void Views::objectEnter(sim::World& world, ViewKind view)
{
    OutsideViewState& state = *objectView(view);

    goneClock = 0;
    outsideTarget.set(nullptr);

    // The object picked on the map (F10) first, when it is alive and fits (the original looks for the id 0 without one:
    // no object has it).
    sim::SimObject* const picked =
        world.objects.find((map.flags & kMapPicked) != 0 ? static_cast<uint16_t>(map.pickedId) : uint16_t{0});

    if (alive(picked) && fits(*picked, static_cast<int16_t>(state.mustHave & ~OutsideViewState::kFollowWeapons),
                              static_cast<int16_t>(state.mustNot)))
    {
        state.object.set(picked);
    }

    if (!alive(state.object.get()))
    {
        objectNext(world, view);
    }
    else
    {
        command(world, view, kCommandEnter);
    }

    if (state.followsWeapons())
    {
        weaponsOf.set(state.object.get());
    }
}

void Views::objectNext(sim::World& world, ViewKind view)
{
    OutsideViewState& state = *objectView(view);

    goneClock = 0;

    sim::SimObject* first = world.objects.first();

    if (first == nullptr)
    {
        return;
    }

    const int32_t must = static_cast<int16_t>(state.mustHave & ~OutsideViewState::kFollowWeapons);
    const int32_t mustNot = static_cast<int16_t>(state.mustNot);

    if (state.followsWeapons())
    {
        // A weapon looked at to its end: back to the aircraft that released it, as far as before.
        weaponReleasedNow.set(nullptr);

        sim::SimObject* const from = weaponsOf.get();
        const sim::SimObject* const watched = state.object.get();

        if (watched != nullptr && !alive(watched) && from != watched && alive(from))
        {
            state.object.set(from);
            state.distance = distanceBefore;
            command(world, view, kCommandEnter);

            return;
        }

        weaponsOf.set(nullptr);
    }

    sim::SimObject* object = state.object.get();

    if (!alive(object))
    {
        object = subject.get();

        if (!alive(object))
        {
            object = first;
        }

        while (object != nullptr && !alive(object))
        {
            object = object->next();
        }

        state.object.set(object);

        if (object == nullptr)
        {
            return;
        }

        if (fits(*object, must, mustNot))
        {
            command(world, view, kCommandEnter);
            return;
        }
    }

    const uint16_t mods = world.keys.modifiers;
    sim::SimObject* found = nullptr;

    for (sim::SimObject* candidate = object->next(); candidate != object;)
    {
        if (candidate == nullptr)
        {
            candidate = first;
            continue;
        }

        if (alive(candidate) && fits(*candidate, must, mustNot))
        {
            const bool side = (mods & sim::kModShift) == 0 ||
                              ((mods & sim::kModRightShift) != 0 && candidate->side == world.playerSide) ||
                              ((mods & sim::kModLeftShift) != 0 && candidate->side != world.playerSide);

            if (side)
            {
                found = candidate;

                if ((mods & kModNotShift) == 0)
                {
                    break;
                }
            }
        }

        candidate = candidate->next();
    }

    if (found != nullptr)
    {
        state.object.set(found);
    }

    if (state.followsWeapons())
    {
        weaponsOf.set(state.object.get());
    }

    command(world, view, kCommandEnter);
}

void Views::objectFollowWeapon(sim::World& world, ViewKind view)
{
    OutsideViewState& state = *objectView(view);

    if (world.watchIncoming && state.followsWeapons() && state.object.get() == &world.player)
    {
        for (sim::SimObject* object = world.objects.first(); object != nullptr; object = object->next())
        {
            const sim::Weapon* const flying = alive(object) ? object->weapon() : nullptr;
            const sim::GuidedBody* const guided = flying != nullptr ? flying->guidedBody() : nullptr;

            if (guided != nullptr && guided->target.get() == &world.player && object->side != world.playerSide)
            {
                weaponReleasedNow.set(object);
                break;
            }
        }
    }

    sim::SimObject* const weapon = weaponReleasedNow.get();

    if (!state.followsWeapons() || weapon == nullptr)
    {
        return;
    }

    if (alive(weapon))
    {
        state.object.set(weapon);
        distanceBefore = state.distance;

        // As far away as from the aircraft, in the weapon's own radius.
        const int16_t radius = kindRadius(world, weapon->kind & 0x1FFu);

        state.distance = static_cast<int16_t>(x86::idiv(int64_t{outsideDistance}, int32_t{radius}).quotient);
        command(world, view, kCommandWeapon);
    }

    weaponReleasedNow.set(nullptr);
}

// ---- The outside views (F2, F5) ----

void Views::outsideCommand(sim::World& world, ViewKind view, uint8_t key)
{
    OutsideViewState& state = *objectView(view);
    const uint16_t mods = world.keys.modifiers;
    const bool faster = (mods & kOutsideFasterModifiers) != 0;

    // A ship's camera place moves only while the object is a ship.
    const bool onShip = state.object.get() != nullptr && (state.object.get()->flags & kFlagShip) != 0;

    const auto movePlace = [onShip](int16_t& part, int16_t by)
    {
        if (onShip && (by > 0 ? part < kShipPlaceMost : part > -kShipPlaceMost))
        {
            part = static_cast<int16_t>(part + by);
        }
    };

    switch (key)
    {
    case kCommandEnter:
    case kCommandWeapon:
        outsideTarget.set(nullptr);
        break;

    case kCommandLetGo:
        state.object.set(nullptr);
        return;

    case kCommandSubject:
        state.object.set(subject.get());
        goneClock = 0;
        break;

    case sim::kKeyNumStar:
        state.distance = static_cast<int16_t>(x86::sar(x86::mul(int32_t{state.distance}, kOutsideNearer), 14));
        break;

    case sim::kKeyF9:
        nextOutsideTarget(world, state.object.get());
        break;

    case sim::kKeyNumLock:
        state.object.set(nullptr);
        break;

    case sim::kKeyNum8:
        state.pitch = x86::add(state.pitch, faster ? kOutsideRaiseStepFaster : kOutsideRaiseStep);

        if (state.pitch > 0x1000)
        {
            state.pitch = 0x1000;
        }

        break;

    case sim::kKeyNum4:
        state.heading = x86::add(state.heading, faster ? kOutsideTurnStepFaster : kOutsideTurnStep);
        break;

    case sim::kKeyNum6:
        state.heading = x86::sub(state.heading, faster ? kOutsideTurnStepFaster : kOutsideTurnStep);
        break;

    case sim::kKeyNum2:
        state.pitch = x86::sub(state.pitch, faster ? kOutsideRaiseStepFaster : kOutsideRaiseStep);

        if (state.pitch < -0x1000)
        {
            state.pitch = -0x1000;
        }

        break;

    case sim::kKeyNum7:
        movePlace(shipPlace.along, kShipPlaceStep);
        break;

    case sim::kKeyNum1:
        movePlace(shipPlace.along, -kShipPlaceStep);
        break;

    case sim::kKeyNum9:
        movePlace(shipPlace.up, kShipPlaceStep);
        break;

    case sim::kKeyNum3:
        movePlace(shipPlace.up, -kShipPlaceStep);
        break;

    case sim::kKeyNum5:
        if (onShip)
        {
            shipPlace = ShipPlace{};
        }

        break;

    case sim::kKeyNumSlash:
        state.distance = static_cast<int16_t>(x86::sar(x86::mul(int32_t{state.distance}, kOutsideFarther), 14));
        break;

    default:
        return;
    }

    const sim::SimObject* watched = state.object.get();

    if (!alive(watched))
    {
        if (goneClock == 0 ||
            static_cast<int16_t>(static_cast<int16_t>(goneClock) - static_cast<int16_t>(world.clock)) <= 0)
        {
            objectNext(world, view);
            return;
        }

        state.distance = 0x200;
    }

    if (watched == nullptr)
    {
        return;
    }

    outsidePlace(world, state, *watched);
}

OutsideGeometry placeOutside(const fixed::TrigTables& trig, OutsideViewState& outside, OutsideLook& look,
                             int16_t radius, int16_t least)
{
    OutsideGeometry g;

    if (outside.distance <= least)
    {
        outside.distance = least;
    }

    // The look's heading and pitch in whole units of the original's angles; its pitch cut so the sum stays within the
    // original's limits (look none: 0, the original's angles).
    const double pitchLow = -4096.0 - outside.pitch;
    const double pitchHigh = 4096.0 - outside.pitch;

    look.heading = wrapAngle(look.heading);
    look.pitch = look.pitch < pitchLow ? pitchLow : look.pitch > pitchHigh ? pitchHigh : look.pitch;

    const auto whole = [](double v) { return static_cast<int32_t>(v < 0.0 ? v - 0.5 : v + 0.5); };
    const int32_t lookHeading = whole(look.heading);
    const int32_t lookPitch = whole(look.pitch);
    const int32_t headingAngle = static_cast<int16_t>(outside.heading + lookHeading + 4);
    const int32_t pitchAngle = static_cast<int16_t>(outside.pitch + lookPitch + 10);
    const int32_t cosHeading = static_cast<int16_t>(fixed::cosine(trig, headingAngle));
    const int32_t sinHeading = static_cast<int16_t>(fixed::sine(trig, headingAngle));

    g.direction.y = x86::neg(static_cast<int16_t>(fixed::sine(trig, pitchAngle)));

    const int32_t cosPitch = x86::neg(static_cast<int16_t>(fixed::cosine(trig, pitchAngle)));

    g.direction.x = static_cast<int16_t>(x86::sar(x86::mul(cosHeading, cosPitch), 14));
    g.direction.z = static_cast<int16_t>(x86::sar(x86::mul(sinHeading, cosPitch), 14));

    int32_t distance = x86::mul(int32_t{outside.distance}, int32_t{radius});

    if (distance > kOutsideMostDistance)
    {
        outside.distance = static_cast<int16_t>(x86::idiv(int64_t{kOutsideMostDistance}, int32_t{radius}).quotient);
        distance = kOutsideMostDistance;
    }

    const int32_t base = distance;
    int32_t nearest = x86::mul(int32_t{least}, int32_t{radius});
    const int32_t farthest = base > kOutsideMostDistance ? base : kOutsideMostDistance;

    nearest = nearest > base ? base : nearest;

    if (look.zoom != 1.0)
    {
        // The look's zoom within the least and the most (none without a distance).
        if (base <= 0)
        {
            look.zoom = 1.0;
        }
        else
        {
            const double low = static_cast<double>(nearest) / base;
            const double high = static_cast<double>(farthest) / base;

            look.zoom = look.zoom < low ? low : look.zoom > high ? high : look.zoom;

            const int32_t zoomed = whole(static_cast<double>(base) * look.zoom);

            distance = zoomed < nearest ? nearest : zoomed > farthest ? farthest : zoomed;
        }
    }

    g.distance = distance;
    g.offset = {fixed::mulShift14Wide(distance, g.direction.x), fixed::mulShift14Wide(distance, g.direction.y),
                fixed::mulShift14Wide(distance, g.direction.z)};
    g.placement.heading = headingAngle;
    g.placement.pitch = pitchAngle;
    g.placement.lookHeading = lookHeading;
    g.placement.lookPitch = lookPitch;
    g.placement.lookZoom = look.zoom;
    g.placement.distance = distance;
    g.placement.baseDistance = base;
    g.placement.nearest = nearest;
    g.placement.farthest = farthest;

    return g;
}

void Views::outsidePlace(sim::World& world, OutsideViewState& state, const sim::SimObject& watched)
{
    const int16_t least = (watched.flags & kFlagShip) != 0              ? int16_t{0x12}
                          : (watched.flags & sim::kObjectOnGround) != 0 ? int16_t{0x80}
                                                                        : int16_t{0x20};
    const int16_t radius = kindRadius(world, watched.kind);

    for (;;)
    {
        const OutsideGeometry g = placeOutside(world.game.trigTables(), state, outsideLook, radius, least);

        outsideDirection = g.direction;
        outsideDistance = g.distance;
        outsideOffset = g.offset;
        outsidePlacement = g.placement;

        if ((watched.flags & kFlagShip) == 0)
        {
            break;
        }

        // A ship: the camera at its place along, up and across the ship, raised with the distance; while near, moved
        // out until the eye is outside the ship's box (a step of the distance at a time).
        const data::ObjectKind* const kind =
            watched.kind < world.game.kinds.size() ? &world.game.kinds[watched.kind] : nullptr;
        const int32_t halfLength = kind != nullptr ? kind->halfLength : 0;
        const int32_t halfHeight = kind != nullptr ? kind->halfHeight : 0;
        const int32_t halfWidth = kind != nullptr ? kind->halfWidth : 0;

        outsideShift.x = static_cast<int16_t>(x86::sar(x86::mul(halfLength, int32_t{shipPlace.along}), 14));
        outsideShift.y = static_cast<int16_t>(x86::add(
            static_cast<int32_t>(static_cast<int16_t>(x86::sar(x86::mul(halfHeight, int32_t{shipPlace.up}), 14))),
            x86::mul(int32_t{state.distance} / 6, int32_t{radius})));
        outsideShift.z = static_cast<int16_t>(x86::sar(x86::mul(halfWidth, int32_t{shipPlace.across}), 14));

        if (state.distance > kShipNear)
        {
            return;
        }

        const Vector3s back{static_cast<int16_t>(x86::neg(outsideOffset.x)),
                            static_cast<int16_t>(x86::neg(outsideOffset.y)),
                            static_cast<int16_t>(x86::neg(outsideOffset.z))};
        const Vector3s local = fixed::toInner(watched.drawn.axes, back);
        const int16_t alongShip = abs16(static_cast<int16_t>(local.x + outsideShift.x));
        const int16_t upShip = abs16(static_cast<int16_t>(local.y + outsideShift.y));
        const int16_t acrossShip = abs16(static_cast<int16_t>(local.z + outsideShift.z));

        if (int32_t{static_cast<int16_t>(halfLength) >> 4} + static_cast<int16_t>(halfLength) <= alongShip ||
            x86::mul(int32_t{static_cast<int16_t>(halfHeight)}, 3) <= upShip ||
            static_cast<int16_t>(static_cast<int16_t>(halfLength) / 2) <= acrossShip)
        {
            return;
        }

        state.distance = static_cast<int16_t>(state.distance + 1);
    }

    if ((watched.flags & sim::kObjectOnGround) != 0)
    {
        const int16_t above = static_cast<int16_t>(state.distance / 6 - 8);

        outsideShift = {0, above < 0 ? int16_t{0} : static_cast<int16_t>(radius * above), 0};
    }
}

void Views::nextOutsideTarget(sim::World& world, const sim::SimObject* watched)
{
    // The next target aircraft after the last one in the list, round once, within 10 km of the object (with a Shift:
    // the right one the object's side, the left one the other's).
    const uint16_t mods = world.keys.modifiers;
    sim::SimObject* const target = outsideTarget.get();
    sim::SimObject* candidate = target != nullptr ? target->next() : world.objects.first();
    int32_t round = 0;

    do
    {
        if (candidate != nullptr)
        {
            for (; candidate != nullptr; candidate = candidate->next())
            {
                if (watched == nullptr || (candidate->flags & sim::kObjectAircraft) == 0 ||
                    (candidate->flags & sim::kObjectTarget) == 0 || candidate == watched)
                {
                    continue;
                }

                const Vector3i away = fixed::sub(candidate->drawn.position, watched->drawn.position);
                const bool side = (mods & sim::kModShift) == 0 ||
                                  ((mods & sim::kModRightShift) != 0 && watched->side == candidate->side) ||
                                  ((mods & sim::kModLeftShift) != 0 && watched->side != candidate->side);

                if (fixed::approxLength3(away.x, away.y, away.z) < kTargetNearest && side)
                {
                    outsideTarget.set(candidate);
                    break;
                }
            }

            if (candidate != nullptr)
            {
                round = 2;
                continue;
            }
        }

        if (round == 0)
        {
            candidate = world.objects.first();
        }

        ++round;
    } while (round < 2);
}

bool Views::aimAtOutsideTarget(const sim::SimObject& watched)
{
    const sim::SimObject* const target = outsideTarget.get();
    Vector3s along{};

    if (!alive(target) || sim::directionTo(along, target->drawn.position, watched.drawn.position) > kTargetFarthest)
    {
        outsideTarget.set(nullptr);
        return false;
    }

    // From behind the object, a little to its side.
    Vector3s aside = fixed::cross14(watched.drawn.axes.axis[0], along);

    fixed::normalize(aside);
    along = {static_cast<int16_t>(along.x + (aside.x >> 2)), static_cast<int16_t>(along.y + (aside.y >> 2)),
             static_cast<int16_t>(along.z + (aside.z >> 2))};
    fixed::normalize(along);
    outsideDirection = along;
    outsideOffset = {fixed::mulShift14Wide(outsideDistance, along.x), fixed::mulShift14Wide(outsideDistance, along.y),
                     fixed::mulShift14Wide(outsideDistance, along.z)};

    return true;
}

int32_t Views::outsideFloor(const Vector3i& eye)
{
    if (outsideLook.none() || lookGround == nullptr)
    {
        return kOutsideLowest;
    }

    const sim::GroundHeight under = lookGround->height(eye.z, eye.x);
    const int32_t above = under.fault == x86::DivisionFault::None ? x86::add(under.height, kLookAboveGround) : 0;

    return above > kOutsideLowest ? above : kOutsideLowest;
}

void Views::outsideDraw(sim::World& world, ViewKind view)
{
    OutsideViewState& state = *objectView(view);
    const sim::SimObject* watched = state.object.get();

    if (!alive(watched))
    {
        // A dead object is looked at kGoneSteps more (a missile guided by lead kGoneStepsMissile), from farther away;
        // one looked at long enough gives the next.
        bool stillLooking = false;

        if (watched != nullptr)
        {
            if (goneClock == 0)
            {
                int32_t steps = kGoneSteps;

                if (const sim::Weapon* weapon = watched->weapon(); weapon != nullptr && weapon->guidedBody() != nullptr)
                {
                    steps = (weapon->type(world).guidance & kGuidedByLead) != 0 ? kGoneStepsMissile : steps;
                }

                goneClock = x86::add(steps, static_cast<int32_t>(world.clock));
                outsideCommand(world, view, kCommandEnter);
                stillLooking = true;
            }
            else if (static_cast<int16_t>(static_cast<int16_t>(goneClock) - static_cast<int16_t>(world.clock)) > 0)
            {
                stillLooking = true;
            }
        }

        if (!stillLooking)
        {
            objectNext(world, view);

            if (state.object.get() == nullptr)
            {
                return;
            }

            objectFollowWeapon(world, view);
        }

        // (While a dead object's end is looked at no release takes the view: it waits for the aircraft again.)
    }
    else
    {
        objectFollowWeapon(world, view);
    }

    watched = state.object.get();

    // The look changed since the camera was placed: placed again with it (the look none and unchanged: as placed).
    {
        OutsideLook given = outsideLook;

        given.heading = wrapAngle(given.heading);

        const auto whole = [](double v) { return static_cast<int32_t>(v < 0.0 ? v - 0.5 : v + 0.5); };

        if (whole(given.heading) != outsidePlacement.lookHeading || whole(given.pitch) != outsidePlacement.lookPitch ||
            given.zoom != outsidePlacement.lookZoom)
        {
            outsidePlace(world, state, *watched);
        }
    }

    Vector3i eye{};
    int32_t floor = kOutsideLowest;
    bool atTarget = false;
    Vector3s shifted{}; // the shift in this picture's eye (the object's axes)

    for (;;)
    {
        watched = state.object.get();
        atTarget = aimAtOutsideTarget(*watched);

        const fixed::Pose& d = watched->drawn;

        eye = {x86::sub(d.position.x, outsideOffset.x), x86::sub(d.position.y, outsideOffset.y),
               x86::sub(d.position.z, outsideOffset.z)};
        shifted = Vector3s{};

        if ((watched->flags & (kFlagShip | sim::kObjectOnGround)) != 0)
        {
            shifted = outsideShift;

            const Vector3s shift = fixed::toOuter(d.axes, outsideShift);

            eye = {x86::add(eye.x, int32_t{shift.x}), x86::add(eye.y, int32_t{shift.y}),
                   x86::add(eye.z, int32_t{shift.z})};
        }

        if (atTarget)
        {
            // Looking at a target the eye is kept at the lowest (the look over it is not followed).
            floor = kOutsideLowest;
            eye.y = eye.y < kOutsideLowest ? kOutsideLowest : eye.y;

            break;
        }

        // The original's pitch with the look's: the original's alone when the look is none.
        floor = outsideFloor(eye);

        const int32_t pitch = static_cast<int16_t>(state.pitch + outsidePlacement.lookPitch);

        if (eye.y >= floor || pitch >= kOutsidePitchMost)
        {
            break;
        }

        if (eye.y < kOutsideLowest && outsidePlacement.lookPitch >= 0)
        {
            // Below the original's lowest: raised as the original raises it (its pitch, the numpad's 8).
            outsideCommand(world, view, sim::kKeyNum8);

            if (state.object.get() == nullptr)
            {
                return;
            }
        }
        else
        {
            // The look took it there (its pitch below the original's, or below the ground under it): the look's
            // pitch raised (to the original's when it was below it and the eye is below the original's lowest).
            const int32_t raised = outsidePlacement.lookPitch + kOutsideRaise;

            outsideLook.pitch = static_cast<double>(eye.y < kOutsideLowest && raised > 0 ? 0 : raised);
            outsidePlace(world, state, *watched);
        }
    }

    eyeHeight = eye.y;
    camera.outside = outsidePlacement;
    camera.outside.placed = !atTarget;
    camera.outside.floor = floor;
    camera.outside.shift = {static_cast<double>(shifted.x), static_cast<double>(shifted.y),
                            static_cast<double>(shifted.z)};
    camera.pose.axes = fixed::lookAlong(outsideDirection, Vector3s{0, -0x4000, 0}, 0xFF, camera.pose.axes.axis[1]);
    camera.pose.position = eye;

    // The camera relative to the object watched: its offset and axes in the world's.
    const fixed::Pose& watchedPose = watched->drawn;

    camera.subject =
        CameraSubject{watched->id, false,
                      Vector3i{x86::sub(eye.x, watchedPose.position.x), x86::sub(eye.y, watchedPose.position.y),
                               x86::sub(eye.z, watchedPose.position.z)},
                      camera.pose.axes};
    drawn = true;
}

void Views::moveDrawnSwitches(sim::World& world) const
{
    // The cockpit view hides its subject's own aircraft.
    scene::moveDrawnSwitches(world, camera.pose, camera.corners,
                             current == ViewKind::Cockpit ? subject.id() : uint16_t{0});
}

void moveDrawnSwitches(sim::World& world, const fixed::Pose& pose, const ViewCorners& corners, uint16_t hidden)
{
    // The camera as the world's drawing prepares it: its scale by the corners, the world into camera space by its
    // inverted pose (WorldDraw's Camera).
    Vector3s scale;

    if (!cameraScale(corners, scale))
    {
        return;
    }

    const fixed::Pose toCamera = fixed::invertRigid(pose);
    const std::array<int16_t, 7>& travel = world.game.tables.switchTravel;

    for (sim::SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        // Every aircraft but the player's, whose switches its own step moves on.
        sim::Aircraft* const aircraft = object == &world.player ? nullptr : sim::asAircraft(object);

        if (aircraft == nullptr || object->id == hidden)
        {
            continue;
        }

        const uint32_t kind = object->kind & 0x1FF;

        if (kind >= world.game.kinds.size() || !world.game.kinds[kind].hasShape)
        {
            continue;
        }

        const data::ObjectKind& type = world.game.kinds[kind];
        const Vector3i& at = object->drawn.position;
        const int32_t length = fixed::approxLength3(x86::sub(pose.position.x, at.x), x86::sub(pose.position.y, at.y),
                                                    x86::sub(pose.position.z, at.z));
        const int32_t shifted = x86::sar(length, kDrawDistanceShift);
        const int32_t distance = shifted > kDrawDistanceMost ? kDrawDistanceMost : shifted;

        if (type.drawDistance < distance)
        {
            continue;
        }

        Vector3i inCamera = fixed::toOuter(toCamera, at);

        inCamera = {fixed::mulShift14Wide(inCamera.x, scale.x), fixed::mulShift14Wide(inCamera.y, scale.y),
                    fixed::mulShift14Wide(inCamera.z, scale.z)};

        if (sphereInView(inCamera.x, inCamera.y, inCamera.z, x86::shl(int32_t{type.radius}, 5), scale.z) < 0)
        {
            continue;
        }

        if (type.drawDistance < kNearKinds && x86::sar(int32_t{type.drawDistance}, 1) < distance)
        {
            continue; // a dot or a glyph: no model, no state
        }

        aircraft->switches.advance(world.clock, travel);
    }
}

} // namespace reborn::scene
