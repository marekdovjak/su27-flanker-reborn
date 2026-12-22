// The map (F10) and the clock (F11): members of Views (.claude/docs/scene.md "The map and the clock").
#include "scene/Views.h"

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "core/X86.h"
#include "data/MapTables.h"
#include "data/Mission.h"
#include "sim/World.h"

namespace reborn::scene
{

namespace x86 = core::x86;
namespace fixed = core::fixed;
using fixed::Vector3i;
using fixed::Vector3s;

namespace
{
// The view modifiers that are not the Shifts (the map's larger steps, F10 again's fast time).
constexpr uint16_t kModNotShift = 0x3C;

// The camera's flag the map's drawing clears: the ground's polygons drawn unfilled (the time of day sets it again).
constexpr uint16_t kCameraGroundUnfilled = 0x4;

// The map's camera's limits (world units): x, z and the height.
constexpr int32_t kMapMostX = 7000000;
constexpr int32_t kMapLeastX = -4500000;
constexpr int32_t kMapMostZ = 10000000;
constexpr int32_t kMapLeastZ = -8500000;
constexpr int32_t kMapMostHeight = 6000000;
constexpr int32_t kMapLeastHeight = 0x41A;
// Above this height the map's world is drawn once and kept.
constexpr int32_t kMapKeptAbove = 200000;

// The map's rectangle and corners.
constexpr int16_t kMapWidth = 640;
constexpr int16_t kMapHeight = 480;
constexpr int16_t kMapCornerAcross = 0x4000;
constexpr int16_t kMapCornerUp = 0x3000;
constexpr int16_t kMapCornerDistance = 0x4000;
constexpr int32_t kMapCentreX = 0x140;
constexpr int32_t kMapCentreY = 0xF0;

// What a mark needs: not nearer than this below the camera; nothing in the clock's corner.
constexpr int32_t kMapNearest = 10000;
constexpr int32_t kClockCornerX = 0x212;
constexpr int32_t kClockCornerY = 0x194;
// A click picks an object whose mark is within this many pixels across and up; the nearest within this sum.
constexpr int16_t kClickReach = 10;
constexpr int16_t kClickNearest = 100;

// The object flags the marks look at.
constexpr uint32_t kFlagShip = 0x200;

// The ships' and the ground units' marks by their kinds (SHPLIB.LBB's kinds' numbers, the names its list gives).
constexpr uint32_t kKindKaterR = 0x22;    // KATER_R, a boat
constexpr uint32_t kKindKaterT = 0x23;    // KATER_T, a boat
constexpr uint32_t kKindKubRadar = 0x28;  // KUBRADAR, the Kub's radar
constexpr uint32_t kKindKubRocket = 0x29; // KUBROCET, the Kub's launcher
constexpr uint32_t kKindOsa = 0x36;       // OSA
constexpr uint32_t kKindShilka = 0x42;    // SHILKA
constexpr uint32_t kKindRls113 = 0x5E;    // RLS113, a radar station
constexpr uint32_t kKindRls55g = 0x5F;    // RLS55G, a radar station
constexpr uint32_t kKindKreser = 0x67;    // KRESER, a cruiser
constexpr uint32_t kKindTor = 0xAC;       // TOR
constexpr uint32_t kKindAkr = 0xAF;       // AKR, the carrier
constexpr uint32_t kKindTunguska = 0xB1;  // TUNGUSKA
constexpr uint32_t kKindKaterSm4 = 0xBC;  // KATERSM4, a boat
constexpr uint32_t kKindPullPu = 0xC7;    // PULL_PU, a launcher of the long-range system
constexpr uint32_t kKindPullRd = 0xC9;    // PULL_RD, its radar
constexpr uint32_t kKindBukLo = 0xD7;     // BUK_LO, the Buk's radar
constexpr uint32_t kKindBukPzu = 0xD8;    // BUK_PZU, the Buk's loader-launcher
constexpr uint32_t kKindBukSpu = 0xD9;    // BUK_SPU, the Buk's launcher with its radar
constexpr uint32_t kKindStrela = 0xDA;    // STRELA
constexpr uint32_t kKindTanker = 0xE1;    // TANKER
constexpr uint32_t kKindSlava = 0xF1;     // SLAVA
constexpr uint32_t kKindBpk = 0xF2;       // BPK
constexpr uint32_t kKindTralshik = 0xF3;  // TRALSHIK
constexpr uint32_t kKindSkr = 0xF4;       // SKR
constexpr uint32_t kKindKaterSm2 = 0xFA;  // KATERSM2, a boat
constexpr uint32_t kKindMpk = 0x108;      // MPK
constexpr uint32_t kKindSdk = 0x10E;      // SDK
constexpr uint32_t kKindSa16 = 0x110;     // SA16, a soldier's launcher
constexpr uint32_t kKindRd64n6e = 0x142;  // RD64N6E, a radar

// A ship's mark: the boats one, the larger ships the other, any other ship none.
int32_t shipSymbol(uint32_t kind)
{
    switch (kind)
    {
    case kKindKaterR:
    case kKindKaterT:
    case kKindKaterSm4:
    case kKindKaterSm2:
        return data::kMapSymbolBoat;
    case kKindKreser:
    case kKindAkr:
    case kKindTanker:
    case kKindSlava:
    case kKindBpk:
    case kKindTralshik:
    case kKindSkr:
    case kKindMpk:
    case kKindSdk:
        return data::kMapSymbolLargeShip;
    default:
        return -1;
    }
}

// A ground object's mark by its kind: the air defence's, any other none.
int32_t groundSymbol(uint32_t kind)
{
    switch (kind)
    {
    case kKindOsa:
    case kKindShilka:
    case kKindTor:
    case kKindTunguska:
    case kKindBukSpu:
    case kKindStrela:
        return data::kMapSymbolAirDefence;
    case kKindRls113:
    case kKindRls55g:
        return data::kMapSymbolRadar;
    case kKindKubRadar:
    case kKindPullRd:
    case kKindBukLo:
    case kKindRd64n6e:
        return data::kMapSymbolSamRadar;
    case kKindKubRocket:
    case kKindPullPu:
    case kKindBukPzu:
        return data::kMapSymbolLauncher;
    case kKindSa16:
        return data::kMapSymbolManpads;
    default:
        return -1;
    }
}

bool alive(const sim::SimObject* object)
{
    return object != nullptr && (object->flags & sim::kObjectAlive) != 0;
}

// a * b / c as the original's MulDivInt: a 32-bit product, divided signed.
int32_t mulDivInt(int32_t a, int32_t b, int32_t c)
{
    return x86::idiv(int64_t{x86::mul(a, b)}, c).quotient;
}

// The original's SphereInView (render-classic.md "The camera"): a sphere's centre in camera space against the view
// pyramid widened by 3 radii, -1 outside.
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

// |v| of a 32-bit difference read as 16 bits (the original's).
int16_t abs16(int32_t v)
{
    return static_cast<int16_t>(v < 0 ? x86::neg(v) : v);
}
} // namespace

void mapCommand(MapViewState& map, uint8_t key, uint16_t modifiers)
{
    const int32_t shift = (modifiers & kModNotShift) == 0 ? 5 : 3;
    Vector3i& p = map.position;
    const int32_t by = x86::sar(p.y, shift);
    switch (key)
    {
    case sim::kKeyNumStar:
        p.y = x86::sub(p.y, by);
        if (p.y < kMapLeastHeight + 1)
        {
            p.y = kMapLeastHeight;
        }
        break;
    case sim::kKeyNumSlash:
        p.y = x86::add(p.y, by);
        if (p.y > kMapMostHeight - 1)
        {
            p.y = kMapMostHeight;
        }
        break;
    case sim::kKeyNum8:
        p.x = x86::add(p.x, by);
        if (p.x > kMapMostX - 1)
        {
            p.x = kMapMostX;
        }
        break;
    case sim::kKeyNum2:
        p.x = x86::sub(p.x, by);
        if (p.x < kMapLeastX + 1)
        {
            p.x = kMapLeastX;
        }
        break;
    case sim::kKeyNum4:
        p.z = x86::sub(p.z, by);
        if (p.z < kMapLeastZ + 1)
        {
            p.z = kMapLeastZ;
        }
        break;
    case sim::kKeyNum6:
        p.z = x86::add(p.z, by);
        if (p.z > kMapMostZ - 1)
        {
            p.z = kMapMostZ;
        }
        break;
    case sim::kKeyNum5:
        p = MapViewState::kStart;
        break;
    default:
        break;
    }
    map.flags = static_cast<uint8_t>(map.flags | kMapRedraw);
}

ClockDigits clockDigits(uint32_t steps)
{
    const uint32_t seconds = steps >> 4;
    const uint32_t tensOfSeconds = seconds / 10;
    const uint32_t minutes = tensOfSeconds / 6;
    const uint32_t tensOfMinutes = minutes / 10;
    const uint32_t hours = tensOfMinutes / 6;
    const uint32_t hourOfDay = hours % 24;
    const uint32_t day = hours / 24 + 1;
    ClockDigits d;
    // The day's tens not limited (from the 100th day the original reads past its digits: none drawn here).
    d.digits = {static_cast<uint8_t>(day / 10 > 0xFF ? 0xFF : day / 10),
                static_cast<uint8_t>(day % 10),
                static_cast<uint8_t>(hourOfDay / 10),
                static_cast<uint8_t>(hourOfDay % 10),
                static_cast<uint8_t>(tensOfMinutes % 6),
                static_cast<uint8_t>(minutes % 10),
                static_cast<uint8_t>(tensOfSeconds % 6),
                static_cast<uint8_t>(seconds % 10)};
    return d;
}

void Views::mapClick(int32_t x, int32_t y)
{
    if ((map.flags & kMapShown) == 0)
    {
        return;
    }
    map.clickX = x;
    map.clickY = y;
    map.flags = static_cast<uint8_t>((map.flags | kMapClickPending) & ~kMapPicked);
}

void Views::mapEnter(sim::World& world)
{
    camera.rect.set(0, 0, kMapWidth, kMapHeight);
    camera.corners = {static_cast<int16_t>(-kMapCornerAcross), static_cast<int16_t>(-kMapCornerUp), kMapCornerAcross,
                      kMapCornerUp, kMapCornerDistance};
    world.timeOfDay.state.cameraFlags = static_cast<uint16_t>(world.timeOfDay.state.cameraFlags | sim::kCameraMapView);
    map.flags = static_cast<uint8_t>(map.flags | kMapShown | kMapRedraw);
    // The cursor in the middle (the original sets the system's).
    cursorX = kMapCentreX;
    cursorY = kMapCentreY;
    if ((world.head.options & data::kOptionMapShowsAll) != 0)
    {
        map.flags = static_cast<uint8_t>(map.flags | kMapShowAll);
    }
    else
    {
        map.flags = static_cast<uint8_t>(map.flags & ~kMapShowAll);
    }
}

void Views::mapLeave(sim::World& world)
{
    world.timeOfDay.state.cameraFlags = static_cast<uint16_t>(world.timeOfDay.state.cameraFlags & ~sim::kCameraMapView);
    map.flags = static_cast<uint8_t>(map.flags & ~kMapShown);
    // The sun brought up to date at once: a picture's end (the time of day's countdown, the palette).
    const bool changed = world.endPicture();
    if (pictureEnds != nullptr)
    {
        pictureEnds->pictureEnd(world, changed);
    }
}

void Views::mapNext(sim::World& world)
{
    // F10 again with a modifier but the Shifts: the fast time on or off (not in a network game: none here).
    if ((world.keys.modifiers & kModNotShift) == 0)
    {
        return;
    }
    world.frameClock.fastTime = !world.frameClock.fastTime;
}

void Views::clockEnter(sim::World& world)
{
    world.frameClock.fastTime = true;
    world.timeOfDay.state.cameraFlags = static_cast<uint16_t>(world.timeOfDay.state.cameraFlags | sim::kCameraMapView);
    clockEntered = true;
}

void Views::clockLeave(sim::World& world)
{
    world.frameClock.fastTime = false;
    world.timeOfDay.state.cameraFlags = static_cast<uint16_t>(world.timeOfDay.state.cameraFlags & ~sim::kCameraMapView);
}

void Views::mapDraw(sim::World& world)
{
    drawn = true;
    MapPicture& picture = mapPicture;
    picture.redrawn = false;
    picture.markCount = 0;
    picture.marksLeftOut = 0;
    if ((map.flags & kMapRedraw) != 0)
    {
        // The world from above, looking along the map's axis 0 (down) with -x up; kept while high.
        world.timeOfDay.state.cameraFlags =
            static_cast<uint16_t>(world.timeOfDay.state.cameraFlags & ~kCameraGroundUnfilled);
        camera.pose.axes =
            fixed::lookAlong(Vector3s{0, -0x4000, 0}, Vector3s{-0x4000, 0, 0}, 0xFF, camera.pose.axes.axis[1]);
        camera.pose.position = map.position;
        eyeHeight = map.position.y;
        worldDrawn = true;
        picture.redrawn = true;
        if (map.position.y > kMapKeptAbove)
        {
            map.flags = static_cast<uint8_t>(map.flags & ~kMapRedraw);
        }
    }
    map.flags = static_cast<uint8_t>(map.flags & ~kMapPickedOnScreen);
    const fixed::Pose own = fixed::invertRigid(camera.pose);

    if ((map.flags & kMapShowAll) != 0)
    {
        for (const sim::SimObject* object = world.objects.first(); object != nullptr; object = object->next())
        {
            mapObject(world, *object, own);
        }
    }
    else
    {
        // The enemies the player's side knows, then every object of its own side.
        const sim::PlayerAircraft& player = world.player;
        int32_t ownSide = world.playerSide;
        if (alive(&player))
        {
            ownSide = player.side;
            const sim::FireControl& fc = player.fireControl;
            const bool searching =
                (fc.flags & (sim::FireControl::kRadarSearching | sim::FireControl::kEosSearching)) != 0;
            const int32_t contacts = searching ? fc.contactCount : 0;
            if (contacts > 0)
            {
                for (int32_t i = 0; i < contacts && i < static_cast<int32_t>(fc.contacts.size()); ++i)
                {
                    const sim::SimObject* contact = fc.contacts[static_cast<size_t>(i)].object.get();
                    if (contact != nullptr && contact->side != ownSide)
                    {
                        mapObject(world, *contact, own);
                    }
                }
            }
            else if (const sim::SimObject* target = fc.target.get())
            {
                if (target->side != ownSide)
                {
                    mapObject(world, *target, own);
                }
            }
            const sim::RadarWarning& rwr = player.radarWarning;
            for (int32_t i = 0; i < rwr.radarCount && i < static_cast<int32_t>(rwr.radar.size()); ++i)
            {
                const sim::SimObject* contact = world.objects.find(rwr.radar[static_cast<size_t>(i)]);
                if (contact != nullptr && contact->side != ownSide)
                {
                    mapObject(world, *contact, own);
                }
            }
        }
        if (const sim::SideContacts* reported = world.contacts.peek(static_cast<uint8_t>(ownSide)))
        {
            int32_t left = reported->count;
            for (size_t e = 0; left > 0 && e < reported->entries.size(); ++e)
            {
                const sim::SideContact& entry = reported->entries[e];
                if (entry.id == 0)
                {
                    continue;
                }
                --left;
                const sim::SimObject* object = world.objects.find(entry.id);
                if (object != nullptr && object->side != ownSide)
                {
                    mapObject(world, *object, own);
                }
            }
        }
        for (const sim::SimObject* object = world.objects.first(); object != nullptr; object = object->next())
        {
            if (object->side == ownSide)
            {
                mapObject(world, *object, own);
            }
        }
    }
    map.flags = static_cast<uint8_t>(map.flags & ~kMapClickPending);
}

void Views::mapObject(const sim::World& world, const sim::SimObject& object, const fixed::Pose& own)
{
    if (!alive(&object))
    {
        return;
    }
    Vector3i at = fixed::toOuter(own, object.pose.position);
    if (at.z < kMapNearest)
    {
        return;
    }
    at.x = fixed::mulShift14Wide(at.x, kMapScaleX);
    at.y = fixed::mulShift14Wide(at.y, kMapScaleY);
    at.z = fixed::mulShift14Wide(at.z, kMapScaleZ);
    // The kind's radius by the whole kind (the original reads its table so; a kind beyond it has none here).
    const int32_t radius =
        object.kind < world.game.kinds.size() ? int32_t{world.game.kinds[object.kind].radius} : int32_t{0};
    if (sphereInView(at.x, at.y, at.z, x86::shl(radius, 5), kMapScaleZ) < 0)
    {
        return;
    }
    const int32_t depth = x86::sar(at.z, 5);
    const int32_t x = x86::add(mulDivInt(x86::sar(at.x, 5), kMapHalfWidth, depth), kMapCentreX);
    const int32_t y = x86::add(mulDivInt(x86::sar(at.y, 5), kMapHalfHeight, depth), kMapCentreY);
    if (x > kClockCornerX && y > kClockCornerY)
    {
        return;
    }
    const uint8_t colour = object.side < map.sideColours.size() ? map.sideColours[object.side] : uint8_t{0};
    const bool aircraft = (object.flags & sim::kObjectAircraft) != 0;
    const bool onGround = (object.flags & sim::kObjectOnGround) != 0;
    if ((map.flags & kMapClickPending) != 0 && (object.isMissile() || aircraft || onGround))
    {
        const int16_t dx = abs16(x86::sub(map.clickX, x));
        const int16_t dy = abs16(x86::sub(map.clickY, y));
        // The nearest is the original's local of each mark: every object within reach takes the pick over.
        if (dx < kClickReach && dy < kClickReach && static_cast<int16_t>(dy + dx) < kClickNearest)
        {
            map.pickedId = static_cast<int16_t>(object.id);
            map.flags = static_cast<uint8_t>(map.flags | kMapPicked);
        }
    }
    if ((map.flags & kMapPicked) != 0 && object.id == static_cast<uint16_t>(map.pickedId))
    {
        map.pickedX = x;
        map.pickedY = y;
        map.flags = static_cast<uint8_t>(map.flags | kMapPickedOnScreen);
    }
    MapMark mark;
    mark.x = x;
    mark.y = y;
    mark.colour = colour;
    mark.id = object.id;
    if (object.isMissile())
    {
        mark.glyph = MapGlyph::Symbol;
        mark.index = data::kMapSymbolGuidedBody;
    }
    else if (aircraft)
    {
        const int32_t heading =
            static_cast<int32_t>((static_cast<uint32_t>(fixed::arctangent(world.game.trigTables(), object.velocity.z,
                                                                          object.velocity.x)) +
                                  0x400u) &
                                 0x3800u) >>
            11;
        const auto& aircraftObject = static_cast<const sim::Aircraft&>(object);
        const auto& types = world.game.tables.aircraftTypes;
        const uint32_t typeClass =
            aircraftObject.typeIndex < types.size() ? types[aircraftObject.typeIndex].flags & 0xFu : 0u;
        // The table has the classes 1 to 6 (beyond them the original reads past it: none here).
        if (typeClass >= 1 && typeClass <= data::kMapAircraftClasses)
        {
            mark.glyph = MapGlyph::Aircraft;
            mark.index = static_cast<uint8_t>((typeClass - 1) * data::kMapHeadings + static_cast<uint32_t>(heading));
        }
    }
    else if ((object.flags & kFlagShip) != 0)
    {
        const int32_t symbol = shipSymbol(object.kind);
        if (symbol >= 0)
        {
            mark.glyph = MapGlyph::Symbol;
            mark.index = static_cast<uint8_t>(symbol);
        }
    }
    else if (onGround)
    {
        const int32_t symbol = groundSymbol(object.kind);
        if (symbol >= 0)
        {
            mark.glyph = MapGlyph::Symbol;
            mark.index = static_cast<uint8_t>(symbol);
        }
    }
    MapPicture& picture = mapPicture;
    if (mark.glyph == MapGlyph::None)
    {
        return;
    }
    if (picture.markCount == picture.marks.size())
    {
        ++picture.marksLeftOut;
        return;
    }
    picture.marks[picture.markCount++] = mark;
}

} // namespace reborn::scene
