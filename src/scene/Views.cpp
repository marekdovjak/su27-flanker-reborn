#include "scene/Views.h"

#include "core/X86.h"
#include "sim/Ground.h"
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

// The cockpit view's corners' distance and half width.
constexpr int16_t kCockpitCornerAcross = 10000;
constexpr int32_t kCockpitCornerDistance = 0x43A8;
// The status line's top: the outside views' view rectangle ends above it.
constexpr int16_t kStatusLineTop = 0x1CD;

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
    subjectId = world.player.id;
}

bool Views::playerGone(sim::World& world)
{
    f1 = ViewKind::Outside;
    if (wanted == ViewKind::Cockpit)
    {
        wanted = ViewKind::Outside;
    }
    for (const sim::SimObject* object = world.objects.first(); object != nullptr; object = object->next())
    {
        if ((object->flags & kFlagFirstAircraft) != 0)
        {
            subjectId = object->id;
            return true;
        }
    }
    return false;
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
    switch (view)
    {
    case ViewKind::Cockpit:
        cockpitEnter(world);
        break;
    case ViewKind::Outside:
        outsideEnter(world);
        break;
    case ViewKind::None:
        break;
    }
}

void Views::leave(sim::World&, ViewKind view)
{
    if (view == ViewKind::Cockpit)
    {
        cockpit.state = static_cast<uint8_t>(cockpit.state & ~kCockpitChooseItems);
        camera.rect.bottom = kStatusLineTop;
    }
}

void Views::command(sim::World& world, ViewKind view, uint8_t key)
{
    switch (view)
    {
    case ViewKind::Cockpit:
        cockpitCommand(world, key);
        break;
    case ViewKind::Outside:
        outsideCommand(world, key);
        break;
    case ViewKind::None:
        break;
    }
}

void Views::next(sim::World& world, ViewKind view)
{
    if (view == ViewKind::Outside)
    {
        outsideNext(world);
    }
}

void Views::viewKey(sim::World& world, uint8_t key)
{
    followPlayer(world);
    // In a played FM10 track the wanted view is left for the picture.
    const auto switchIfWanted = [&]()
    {
        if (world.version != data::MissionVersion::FM10 && current != wanted)
        {
            switchToWanted(world);
        }
    };
    if (key == sim::kKeyF1 || key == sim::kKeyF2)
    {
        switchIfWanted();
        wanted = key == sim::kKeyF1 ? f1 : ViewKind::Outside;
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
    if (!sim::isViewKey(key, false))
    {
        // The other views (F3..F8, F10, F11): planned with them (M6e).
        return;
    }
    switchIfWanted();
    command(world, current, key);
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
        // (The outside view keeps its target across the switch: targets with the other aircraft, M6b.)
        frame(world);
        command(world, current, kCommandEnter);
    }
}

bool Views::frame(sim::World& world)
{
    followPlayer(world);
    drawn = false;
    camera.subject = CameraSubject{};
    camera.outside = OutsidePlacement{};
    if (!alive(world.objects.find(subjectId)) && !playerGone(world) && world.objects.find(subjectId) == nullptr)
    {
        return false;
    }
    if (current != wanted)
    {
        switchToWanted(world);
    }
    switch (current)
    {
    case ViewKind::Cockpit:
        cockpitDraw(world);
        break;
    case ViewKind::Outside:
        outsideDraw(world);
        break;
    case ViewKind::None:
        return false;
    }
    return drawn;
}

// ---- The cockpit view (F1) ----

void Views::cockpitEnter(sim::World& world)
{
    cockpit.state = static_cast<uint8_t>(cockpit.state | kCockpitChooseItems);
    const std::array<int16_t, 4>& rect = world.game.views.cockpitViewRect;
    camera.rect.set(rect[0], rect[1], rect[2], rect[3]);
    camera.corners = cockpitCorners(camera.rect, world.game.views.screenAspect[0], world.game.views.screenAspect[1]);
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
    const sim::SimObject* subject = world.objects.find(subjectId);
    if (subject == nullptr)
    {
        return;
    }
    if ((cockpit.state & kCockpitPadlockAny) != 0 || padlock.target.get() != nullptr)
    {
        padlockPicture(world, *subject);
    }
    const fixed::Pose& d = subject->drawn;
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
    relative.id = subject->id;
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

// ---- The outside view (F2) ----

void Views::outsideEnter(sim::World& world)
{
    goneClock = 0;
    // The object picked on the map (F10) first: planned with the map's view (M6e).
    if (!alive(world.objects.find(outside.objectId)))
    {
        outsideNext(world);
    }
    else
    {
        outsideCommand(world, kCommandEnter);
    }
}

void Views::outsideNext(sim::World& world)
{
    goneClock = 0;
    sim::SimObject* first = world.objects.first();
    if (first == nullptr)
    {
        return;
    }
    const int32_t must = static_cast<int16_t>(outside.mustHave & ~0x100);
    const int32_t mustNot = static_cast<int16_t>(outside.mustNot);
    sim::SimObject* object = world.objects.find(outside.objectId);
    if (!alive(object))
    {
        object = world.objects.find(subjectId);
        if (!alive(object))
        {
            object = first;
        }
        while (object != nullptr && !alive(object))
        {
            object = object->next();
        }
        outside.objectId = object != nullptr ? object->id : uint16_t{0};
        if (object == nullptr)
        {
            return;
        }
        if (fits(*object, must, mustNot))
        {
            outsideCommand(world, kCommandEnter);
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
        outside.objectId = found->id;
    }
    outsideCommand(world, kCommandEnter);
}

void Views::outsideCommand(sim::World& world, uint8_t key)
{
    const uint16_t mods = world.keys.modifiers;
    const bool faster = (mods & kModNotShift) != 0;
    switch (key)
    {
    case kCommandEnter:
    case kCommandWeapon:
        // No target (F9's: planned with the other aircraft, M6b).
        break;
    case kCommandLetGo:
        outside.objectId = 0;
        return;
    case kCommandSubject:
        outside.objectId = subjectId;
        goneClock = 0;
        break;
    case sim::kKeyNumStar:
        outside.distance = static_cast<int16_t>(x86::sar(x86::mul(int32_t{outside.distance}, int32_t{0x3333}), 14));
        break;
    case sim::kKeyF9:
        // The next aircraft within 10 km as the target: none can be yet (the AI aircraft, M6b).
        break;
    case sim::kKeyNumLock:
        outside.objectId = 0;
        break;
    case sim::kKeyNum8:
        outside.pitch = x86::add(outside.pitch, faster ? int16_t{0x111} : int16_t{0x44});
        if (outside.pitch > 0x1000)
        {
            outside.pitch = 0x1000;
        }
        break;
    case sim::kKeyNum4:
        outside.heading = x86::add(outside.heading, faster ? int16_t{0x200} : int16_t{0x80});
        break;
    case sim::kKeyNum6:
        outside.heading = x86::sub(outside.heading, faster ? int16_t{0x200} : int16_t{0x80});
        break;
    case sim::kKeyNum2:
        outside.pitch = x86::sub(outside.pitch, faster ? int16_t{0x111} : int16_t{0x44});
        if (outside.pitch < -0x1000)
        {
            outside.pitch = -0x1000;
        }
        break;
    case sim::kKeyNum7:
    case sim::kKeyNum9:
    case sim::kKeyNum5:
    case sim::kKeyNum1:
    case sim::kKeyNum3:
        // A ship's camera place: planned with the ships (M6a).
        break;
    case sim::kKeyNumSlash:
        outside.distance = static_cast<int16_t>(x86::sar(x86::mul(int32_t{outside.distance}, int32_t{0x5000}), 14));
        break;
    default:
        return;
    }
    const sim::SimObject* watched = world.objects.find(outside.objectId);
    if (!alive(watched))
    {
        if (goneClock == 0 ||
            static_cast<int16_t>(static_cast<int16_t>(goneClock) - static_cast<int16_t>(world.clock)) <= 0)
        {
            outsideNext(world);
            return;
        }
        outside.distance = 0x200;
    }
    if (watched == nullptr)
    {
        return;
    }
    outsidePlace(world, *watched);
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

void Views::outsidePlace(sim::World& world, const sim::SimObject& watched)
{
    const int16_t least = (watched.flags & kFlagShip) != 0              ? int16_t{0x12}
                          : (watched.flags & sim::kObjectOnGround) != 0 ? int16_t{0x80}
                                                                        : int16_t{0x20};
    const int16_t radius = kindRadius(world, watched.kind);
    const OutsideGeometry g = placeOutside(world.game.trigTables(), outside, outsideLook, radius, least);
    outsideDirection = g.direction;
    outsideDistance = g.distance;
    outsideOffset = g.offset;
    outsidePlacement = g.placement;
    if ((watched.flags & kFlagShip) == 0 && (watched.flags & sim::kObjectOnGround) != 0)
    {
        const int16_t above = static_cast<int16_t>(outside.distance / 6 - 8);
        outsideShift = {0, above < 0 ? int16_t{0} : static_cast<int16_t>(radius * above), 0};
    }
    // (A ship's camera place and its way out of the ship's box: planned with the ships, M6a.)
}

int32_t Views::outsideFloor(const Vector3i& eye)
{
    if (outsideLook.none() || lookGround == nullptr)
    {
        return kOutsideLowest;
    }
    const sim::GroundHeight ground = lookGround->height(eye.z, eye.x);
    const int32_t above = ground.fault == x86::DivisionFault::None ? x86::add(ground.height, kLookAboveGround) : 0;
    return above > kOutsideLowest ? above : kOutsideLowest;
}

void Views::outsideDraw(sim::World& world)
{
    const sim::SimObject* watched = world.objects.find(outside.objectId);
    if (!alive(watched))
    {
        // A dead object is looked at 0x120 steps more (a lead-guided missile 0x30: with the weapons, M6c), from
        // farther away; one gone from the list or looked at long enough gives the next.
        bool stillLooking = false;
        if (watched != nullptr)
        {
            if (goneClock == 0)
            {
                goneClock = x86::add(int32_t{0x120}, static_cast<int32_t>(world.clock));
                outsideCommand(world, kCommandEnter);
                stillLooking = true;
            }
            else if (static_cast<int16_t>(static_cast<int16_t>(goneClock) - static_cast<int16_t>(world.clock)) > 0)
            {
                stillLooking = true;
            }
        }
        if (!stillLooking)
        {
            outsideNext(world);
        }
        watched = world.objects.find(outside.objectId);
        if (watched == nullptr)
        {
            return;
        }
    }
    // (Its weapons followed: the F5 view's, M6e.)
    // The look changed since the camera was placed: placed again with it (the look none and unchanged: as placed).
    {
        OutsideLook given = outsideLook;
        given.heading = wrapAngle(given.heading);
        const auto whole = [](double v) { return static_cast<int32_t>(v < 0.0 ? v - 0.5 : v + 0.5); };
        if (whole(given.heading) != outsidePlacement.lookHeading || whole(given.pitch) != outsidePlacement.lookPitch ||
            given.zoom != outsidePlacement.lookZoom)
        {
            outsidePlace(world, *watched);
        }
    }
    Vector3i eye{};
    int32_t floor = kOutsideLowest;
    for (;;)
    {
        // (A target: none yet, M6b.)
        watched = world.objects.find(outside.objectId);
        const fixed::Pose& d = watched->drawn;
        eye = {x86::sub(d.position.x, outsideOffset.x), x86::sub(d.position.y, outsideOffset.y),
               x86::sub(d.position.z, outsideOffset.z)};
        if ((watched->flags & (kFlagShip | sim::kObjectOnGround)) != 0)
        {
            const Vector3s shift = fixed::toOuter(d.axes, outsideShift);
            eye = {x86::add(eye.x, int32_t{shift.x}), x86::add(eye.y, int32_t{shift.y}),
                   x86::add(eye.z, int32_t{shift.z})};
        }
        // The original's pitch with the look's: the original's alone when the look is none.
        floor = outsideFloor(eye);
        const int32_t pitch = static_cast<int16_t>(outside.pitch + outsidePlacement.lookPitch);
        if (eye.y >= floor || pitch >= kOutsidePitchMost)
        {
            break;
        }
        if (eye.y < kOutsideLowest && outsidePlacement.lookPitch >= 0)
        {
            // Below the original's lowest: raised as the original raises it (its pitch, the numpad's 8).
            outsideCommand(world, sim::kKeyNum8);
            if (world.objects.find(outside.objectId) == nullptr)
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
            outsidePlace(world, *watched);
        }
    }
    eyeHeight = eye.y;
    camera.outside = outsidePlacement;
    camera.outside.placed = true;
    camera.outside.floor = floor;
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

} // namespace reborn::scene
