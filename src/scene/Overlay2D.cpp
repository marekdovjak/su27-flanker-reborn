#include "scene/Overlay2D.h"

#include "core/X86.h"
#include "scene/Instruments.h"
#include "scene/RadarScreen.h"
#include "scene/Scene.h"
#include "scene/TextFormat.h"
#include "sim/GroundObjects.h"
#include "sim/World.h"

namespace reborn::scene
{

namespace
{
using core::x86::add;
using core::x86::idiv;
using core::x86::mul;
using core::x86::sar;

// The status line's places (the original's code): the rule above it, its bar, its text.
constexpr int16_t kStatusLineRight = 0x27F;
constexpr int16_t kStatusBarTop = 0x1CF;
constexpr int16_t kStatusBarBottom = 0x1E0;
constexpr int16_t kStatusTextX = 10;
constexpr uint8_t kBlack = 0;
constexpr uint8_t kGrey = 7;
// The radio's boxes (the original's code): each one's width, its frame's bottom row, its text's row and the room its
// text is centred in.
constexpr int32_t kRadioBoxWidth = 0xD5;
constexpr int32_t kRadioBoxBottom = 0x12;
constexpr int32_t kRadioTextY = 1;
constexpr uint32_t kRadioTextRoom = 0xD4;
// A gun's kind (a weapon type's whole kind).
constexpr uint32_t kGunKind = 0x100;

// A cockpit picture meets the clip around the view centre (the original's test, the sums in 16 bits).
bool pictureInView(const data::Picture& picture, int16_t centreX, int16_t centreY, const OverlayClip& clip)
{
    const int16_t left = add(static_cast<int16_t>(-picture.hotX()), centreX);
    const int16_t top = add(static_cast<int16_t>(-picture.hotY()), centreY);

    return !(clip.x2 < left || clip.y2 < top || int32_t{picture.width()} + left <= clip.x1 ||
             int32_t{picture.height()} + top <= clip.y1);
}

void cockpit(OverlayList& list, const OverlayData& data, const CockpitPictures& pictures, Views& views,
             CockpitShown& shown, const sim::World& world)
{
    if ((world.player.cockpit & sim::kCockpitEjected) != 0)
    {
        return;
    }

    // The cockpit's items at the cockpit picture's offset, by a shake every other picture a pixel lower.
    const int16_t lower = views.cockpitLower ? int16_t{1} : int16_t{0};

    list.setCentre(views.cockpit.pictureX, add(views.cockpit.pictureY, lower));
    list.cockpitLight = pictures.light();
    list.setPart(OverlayPart::Cockpit);

    const OverlayState& state = list.state();

    // All five recorded for the modern renderer's wide windows (the sides beside the panel).
    CockpitRecord& record = list.cockpit();

    record.drawn = true;
    record.start = static_cast<uint16_t>(list.count());
    record.state = state;

    for (size_t i = 0; i < kCockpitPictureCount; ++i)
    {
        record.pictures[i] = pictures.bytes(data.cockpitPicture[i]);
    }

    if (shown.chosenNow)
    {
        // The pictures that show are drawn as they are chosen; then the HUD's box and the instruments'.
        for (size_t i = 0; i < kCockpitPictureCount; ++i)
        {
            const size_t index = data.cockpitPicture[i];

            shown.pictures[i] = pictureInView(pictures.picture(index), state.centreX, state.centreY, state.clip);

            if (shown.pictures[i])
            {
                list.picture(pictures.bytes(index), 0, 0);
            }
        }

        shown.hud = hudInView(state.centreX, state.centreY, state.clip);

        // The mirrors stay as the ask chose them (and synced their cameras then).
        chooseInstruments(state, (views.cockpit.state & kCockpitPadlockAny) != 0, shown.instruments);
        shown.chosenNow = false;
    }

    for (size_t i = 0; i < kCockpitPictureCount; ++i)
    {
        if (shown.pictures[i])
        {
            list.picture(pictures.bytes(data.cockpitPicture[i]), 0, 0);
        }
    }

    list.setPart(OverlayPart::None);

    const HudInputs inputs = hudInputs(world);

    if (shown.hud)
    {
        drawHud(list, data, inputs, world.game.trigTables());
        list.hud().subjectId = views.subject.id();
    }

    const InstrumentInputs instruments = instrumentInputs(world, data);
    const bool lookAway = (views.cockpit.state & kCockpitLookAway) != 0;
    const std::span<const uint8_t> tape = pictures.bytes(data.attitudeTape);

    for (; shown.slipPicturesBeside != 0; --shown.slipPicturesBeside)
    {
        InstrumentState& kept = shown.instruments;

        if (kept.shown[static_cast<size_t>(Instrument::Climb)])
        {
            kept.climbSlip = nextClimbSlip(kept.climbSlip, instruments.slip);
        }

        if (kept.shown[static_cast<size_t>(Instrument::Attitude)])
        {
            kept.attitudeSlip = nextAttitudeSlip(kept.attitudeSlip, instruments.slip);
        }

        shown.sideClimbSlip = nextClimbSlip(shown.sideClimbSlip, instruments.slip);
        shown.sideAttitudeSlip = nextAttitudeSlip(shown.sideAttitudeSlip, instruments.slip);
    }

    shown.sideClimbSlip = nextClimbSlip(shown.sideClimbSlip, instruments.slip);
    shown.sideAttitudeSlip = nextAttitudeSlip(shown.sideAttitudeSlip, instruments.slip);
    record.instrumentsStart = static_cast<uint16_t>(list.count());
    record.instrumentsState = state;
    record.inputs = instruments;
    record.attitudeTape = tape;
    record.padlock = (views.cockpit.state & kCockpitPadlockAny) != 0;
    record.lookAway = lookAway;
    record.trig.emplace(world.game.trigTables());
    drawInstruments(list, data, tape, instruments, lookAway, world.game.trigTables(), SlipBalls::Move,
                    shown.instruments);
    record.instruments = shown.instruments;
    record.instruments.climbSlip = shown.sideClimbSlip;
    record.instruments.attitudeSlip = shown.sideAttitudeSlip;
    record.instrumentsEnd = static_cast<uint16_t>(list.count());
    drawHelmetSight(list, data, inputs);
    list.setCentre(0, 0);
}

// The drawing state the cockpit's items are chosen in: the cockpit picture's offset as the view centre (the shake a
// pixel lower), the whole frame as the clip (what the 3D world leaves the cockpit view).
OverlayState cockpitItemState(const Views& views)
{
    OverlayState state;

    state.centreX = views.cockpit.pictureX;
    state.centreY = add(views.cockpit.pictureY, views.cockpitLower ? int16_t{1} : int16_t{0});

    return state;
}
} // namespace

bool chooseCockpitItems(Views& views, CockpitShown& shown, const sim::World& world)
{
    if ((world.player.cockpit & sim::kCockpitEjected) != 0 ||
        (views.cockpit.state & (kCockpitChooseItems | kCockpitChooseItems2)) == 0)
    {
        return false;
    }

    const OverlayState state = cockpitItemState(views);

    shown.hud = hudInView(state.centreX, state.centreY, state.clip);
    chooseInstruments(state, (views.cockpit.state & kCockpitPadlockAny) != 0, shown.instruments);
    chooseMirrors(state, world, shown.instruments);

    // The radar screen's camera takes its rectangle here, as the original takes it when the item says it is visible,
    // so a shake between two choices leaves it a row behind the screen's own items (scene.md "The radar screen").
    shown.instruments.screen.camera.left = add(add(state.centreX, kRadarScreenX), -kRadarScreenHalfX);
    shown.instruments.screen.camera.top = add(add(state.centreY, kRadarScreenY), -kRadarScreenHalfY);
    views.cockpit.state = static_cast<uint8_t>(views.cockpit.state & ~(kCockpitChooseItems | kCockpitChooseItems2));
    shown.chosenNow = true;

    return true;
}

void screenContactsPicture(const Views& views, const CockpitShown& shown, bool chosen, sim::World& world)
{
    const bool among = shown.instruments.shown[static_cast<size_t>(Instrument::RadarScreen)];

    world.radarScreenContacts.picture(world, chosen && among, radarScreenShown(views, shown, world));
}

bool radarScreenShown(const Views& views, const CockpitShown& shown, const sim::World& world)
{
    return views.current == ViewKind::Cockpit && (world.player.cockpit & sim::kCockpitEjected) == 0 &&
           shown.instruments.shown[static_cast<size_t>(Instrument::RadarScreen)];
}

HudFireControl hudFireControl(const sim::World& world)
{
    using sim::FireControl;
    static_assert(static_cast<size_t>(HudFireControl::kMaxContacts) == FireControl::kMaxContacts);
    const sim::PlayerAircraft& p = world.player;
    const FireControl& f = p.fireControl;
    const auto flag = [&f](uint16_t bit) { return (f.flags & bit) != 0; };
    HudFireControl out;

    out.radarOn = flag(FireControl::kRadarOn);
    out.eosOn = flag(FireControl::kEosOn);
    out.radarSearching = flag(FireControl::kRadarSearching);
    out.eosSearching = flag(FireControl::kEosSearching);
    out.gunMode = flag(FireControl::kGunMode);
    out.ripple = flag(FireControl::kRipple);
    out.lockKey = (world.input.keys & sim::kButtonLock) != 0;
    out.canFire = f.canFire != 0;
    out.contactCount = f.contactCount;
    out.currentContact = f.currentContact;

    for (size_t i = 0; i < f.contacts.size(); ++i)
    {
        out.contacts[i] = {f.contacts[i].blipX, f.contacts[i].blipY};
    }

    out.distance = f.distance;
    out.minRange = f.minRange;
    out.maxRange = f.maxRange;
    out.aspect = f.aspect;
    out.direction = {f.azimuth, f.elevation};
    out.zone = {f.zoneAzimuth, f.zoneElevation};
    out.mark = {f.markAzimuth, f.markElevation};
    out.gunMark = {f.aimMarkX, f.aimMarkY};
    out.point = {f.pointAzimuth, f.pointElevation};
    out.look = {world.input.lookAzimuth, world.input.lookElevation};
    out.seekerAim = f.aimMode == FireControl::kAimSeeker;
    out.flightTime = static_cast<int16_t>(f.flightTime);
    out.rounds = f.rounds;
    out.readyStations = f.readyStations;
    out.selectedStations = f.selectedStations;
    out.station = p.stations.selectedStation;

    const int32_t weapon = p.stations.selectedWeapon;
    const auto& types = world.game.weapons.types;

    if (weapon >= 0 && static_cast<size_t>(weapon) < types.size())
    {
        const data::WeaponType& type = types[static_cast<size_t>(weapon)];

        out.gun = type.kind == kGunKind;

        const std::string_view label = type.labelText();

        out.labelLength = static_cast<uint8_t>(label.size() < out.label.size() ? label.size() : out.label.size());

        for (size_t i = 0; i < out.labelLength; ++i)
        {
            out.label[i] = label[i];
        }
    }

    if (const sim::SimObject* target = f.target.get())
    {
        out.targetSpeed = target->speed;
        out.targetHeight = target->pose.position.y;
    }

    return out;
}

HudInputs hudInputs(const sim::World& world)
{
    const sim::PlayerAircraft& p = world.player;
    HudInputs in;

    in.speed = p.speed;
    in.onWheels = p.regime == sim::PlayerAircraft::kRegimeGround;
    in.airDensity = p.airDensity;
    in.heightAboveGround = p.heightAboveGround;
    in.contactHeight = world.game.tables.gearContact.contactHeight;
    in.smoothedAltitude = p.smoothedAltitude;
    in.heading = p.heading;
    in.bank = p.bank;
    in.pitch = p.pitch;
    in.sinkRate = p.fmStep.y;
    in.failures = p.failures;
    in.cockpitFlags = p.cockpit;
    in.simClock = world.clock;
    in.masterMode = world.keys.masterMode;

    const sim::Navigation& n = p.navigation;

    in.navMode = n.mode;
    in.hudSymbols = p.hudSymbols;
    in.directorBank = n.directorBank;
    in.directorPitch = n.directorPitch;
    in.wantedSpeed = n.wantedSpeed;
    in.wantedAltitude = n.wantedAltitudeM;
    in.waypointDistance = n.distance;
    in.landingPhase = n.landingPhase;
    in.localizer = n.localizer;
    in.glidePath = n.glidePath;
    in.liftAccel = p.accel.y;
    in.sideAccel = p.accel.z;
    in.flightUpY = p.fmPose.axes.axis[1].y;
    in.pathUpZ = p.path.axis[1].z;
    in.fire = hudFireControl(world);

    return in;
}

namespace
{
// An object's name as the original's objects give it (the status line's and the map's label's).
std::string_view objectName(const data::OverlayTables& t, const sim::World& world, const sim::SimObject& object)
{
    const sim::SimObject* const looked = &object;

    // An aircraft with a name is named by it: a player's callsign in a network game. Without one the player's aircraft
    // has none (the references' runs show none), another its type's name; a weapon by its name; a ground unit by its
    // type's name, a still ground object by the objects' own name.
    std::string_view name = t.noName.view();

    if (const sim::Weapon* weapon = looked->weapon())
    {
        name = weapon->type(world).nameText();
    }
    else if (const sim::GroundObject* ground = looked->groundObject())
    {
        const auto& types = world.game.groundUnits.types;

        name = !ground->isUnit()             ? t.blankName.view()
               : ground->type < types.size() ? types[ground->type].nameText()
                                             : t.blankName.view();
    }
    else if ((looked->flags & sim::kObjectAircraft) != 0)
    {
        const sim::Aircraft& aircraft = static_cast<const sim::Aircraft&>(*looked);
        const size_t type = aircraft.typeIndex;

        if (!aircraft.nameText().empty())
        {
            name = aircraft.nameText();
        }
        else if (looked != &world.player && type < world.game.tables.aircraftTypes.size())
        {
            const std::array<char, 8>& typeName = world.game.tables.aircraftTypes[type].name;
            size_t n = 0;

            while (n < typeName.size() && typeName[n] != 0)
            {
                ++n;
            }

            name = std::string_view(typeName.data(), n);
        }
    }

    return name;
}
} // namespace

void drawStatusLine(OverlayList& list, const OverlayData& data, ViewKind view, const sim::World& world,
                    const sim::SimObject* looked, const core::fixed::TrigTables& trig)
{
    const data::OverlayTables& t = data.tables;

    list.setPart(OverlayPart::StatusLine);
    list.setBitmapMode(0);
    list.setColour(kBlack);
    list.line(0, kStatusLineRule, kStatusLineRight, kStatusLineRule);
    list.setColour(kGrey);
    list.setFillMode(0);
    list.rectangle(0, kStatusBarTop, kStatusLineRight, kStatusBarBottom);
    list.setColour(kBlack);
    list.setFont(OverlayFont::Status, data.statusFont);

    // The time of day from the steps' clock (1/16 s).
    int32_t clock = static_cast<int32_t>(static_cast<uint32_t>(world.frameClock.steps) >> 4);
    const int32_t seconds = clock % 60;

    clock /= 60;

    const int32_t minutes = clock % 60;

    clock /= 60;

    const int32_t hours = clock % 24;

    const size_t index = static_cast<size_t>(view) >= 1 ? static_cast<size_t>(view) - 1 : 0;
    const std::string_view viewName = index < t.viewNames.size() ? t.viewNames[index].view() : std::string_view();
    char line[OverlayItem::kMaxText];
    size_t length = 0;

    if (looked == nullptr || (looked->flags & sim::kObjectAlive) == 0)
    {
        const FormatArg args[] = {viewName, t.noName.view(), t.noSide.view(), 0, 0, 0, 0, hours, minutes, seconds};

        length = formatText(line, t.statusLineFormat.view(), args);
    }
    else
    {
        const std::string_view name = objectName(t, world, *looked);
        const std::string_view side = looked == &world.player            ? t.sideTexts[0].view()
                                      : looked->side == world.playerSide ? t.sideTexts[1].view()
                                                                         : t.sideTexts[2].view();
        const int32_t heading =
            looked->speed == 0
                ? core::fixed::arctangent(trig, core::x86::neg(int32_t{looked->pose.axes.axis[0].z}),
                                          looked->pose.axes.axis[0].x) &
                      0x3FFF
                : core::fixed::arctangent(trig, core::x86::neg(int32_t{looked->velocity.z}), looked->velocity.x) &
                      0x3FFF;
        const int32_t degrees = core::fixed::mulDivShort(core::x86::neg(heading) & 0x3FFF, 0x2D, 0x800).value;
        const int32_t speed = (mul(looked->speed, 9) & 0xFFFF) / 50 * 10;
        const int32_t altitude =
            mul(idiv(static_cast<int64_t>(looked->pose.position.y), int32_t{0x140}).quotient, int32_t{10});
        const FormatArg args[] = {
            viewName, name,    side,   speed, degrees, altitude, sar(int32_t{looked->velocity.y}, 1),
            hours,    minutes, seconds};

        length = formatText(line, t.statusLineFormat.view(), args);
    }

    list.text(kStatusTextX, kStatusBarTop, line, static_cast<int32_t>(length));
    list.setFont(OverlayFont::Font8x8, data.font8x8);
    list.setPart(OverlayPart::None);
}

namespace
{
constexpr uint8_t kWhite = 15;
using Places = std::array<std::array<int16_t, 2>, 8>;
// The clock's digits (the day's two, then hh mm ss) on the map, in its corner's face, and on the clock's face.
constexpr Places kMapClockPlaces{{{0x25E, 0x1A8},
                                  {0x26B, 0x1A8},
                                  {0x222, 0x1C4},
                                  {0x22F, 0x1C4},
                                  {0x240, 0x1C4},
                                  {0x24D, 0x1C4},
                                  {0x25E, 0x1C4},
                                  {0x26B, 0x1C4}}};
constexpr Places kClockPlaces{{{0x155, 0xDC},
                               {0x162, 0xDC},
                               {0x119, 0xF8},
                               {0x126, 0xF8},
                               {0x137, 0xF8},
                               {0x144, 0xF8},
                               {0x155, 0xF8},
                               {0x162, 0xF8}}};
// The picked object's label: where it goes beside its mark, its lines' spacing.
constexpr int32_t kLabelRightmost = 600;
constexpr int32_t kLabelLowest = 0x50;
constexpr int32_t kLabelAside = 0x14;
constexpr int32_t kLabelLeftGap = 0x1C;
constexpr int32_t kLabelAbove = 0x32;
constexpr int32_t kLabelBelow = 10;
constexpr int32_t kLabelLine = 10;

void drawClockDigits(OverlayList& list, const OverlayData& data, uint32_t steps, const Places& places)
{
    list.setColour(kWhite);

    const ClockDigits digits = clockDigits(steps);

    for (size_t i = 0; i < places.size(); ++i)
    {
        if (digits.digits[i] < data.bigDigits.size())
        {
            list.symbol(data.bigDigits[digits.digits[i]], places[i][0], places[i][1]);
        }
    }
}

// The picked object's label: its name, its side, its heading; a guided body's and an aircraft's speed, altitude and
// climb (the original's sprintf formats, the widest line's characters its width).
void drawMapLabel(OverlayList& list, const OverlayData& data, const Views& views, const sim::World& world)
{
    const MapViewState& map = views.map;
    const sim::SimObject* const object = world.objects.find(static_cast<uint16_t>(map.pickedId));

    if ((map.flags & kMapPickedOnScreen) == 0 || object == nullptr)
    {
        return;
    }

    const data::OverlayTables& t = data.tables;
    const data::MapTables& m = world.game.map;
    const core::fixed::TrigTables trig = world.game.trigTables();
    const int32_t heading =
        (object->speed == 0
             ? core::fixed::arctangent(trig, core::x86::neg(int32_t{object->pose.axes.axis[0].z}),
                                       object->pose.axes.axis[0].x)
             : core::fixed::arctangent(trig, core::x86::neg(int32_t{object->velocity.z}), object->velocity.x)) &
        0x3FFF;
    const std::string_view side = object == &world.player            ? t.sideTexts[0].view()
                                  : object->side == world.playerSide ? t.sideTexts[1].view()
                                                                     : t.sideTexts[2].view();
    const bool moving = object->isMissile() || (object->flags & sim::kObjectAircraft) != 0;
    constexpr size_t kLines = 6;
    std::array<std::array<char, OverlayItem::kMaxText>, kLines> lines{};
    std::array<size_t, kLines> lengths{};

    const auto format = [&](size_t line, const data::OverlayText& text, FormatArg arg)
    {
        const FormatArg args[] = {arg};

        lengths[line] = formatText(lines[line], text.view(), args);
    };

    format(0, m.labelName, objectName(t, world, *object));
    format(1, m.labelSide, side);
    format(2, m.labelHeading, core::fixed::mulDivShort(core::x86::neg(heading) & 0x3FFF, 0x2D, 0x800).value);

    if (moving)
    {
        format(3, m.labelSpeed, (mul(object->speed, 9) & 0xFFFF) / 50 * 10);
        format(4, m.labelAltitude,
               mul(idiv(static_cast<int64_t>(object->pose.position.y), int32_t{0x140}).quotient, 10));
        format(5, m.labelClimb, sar(int32_t{object->velocity.y}, 1));
    }

    int32_t width = 0;

    for (const size_t length : lengths)
    {
        width = static_cast<int32_t>(length) > width ? static_cast<int32_t>(length) : width;
    }

    list.setColour(object->side < map.sideColours.size() ? map.sideColours[object->side] : uint8_t{0});
    list.setBitmapMode(0);
    list.setFont(OverlayFont::Font8x8, data.font8x8);

    const int32_t px = map.pickedX;
    const int32_t py = map.pickedY;
    const bool right = !(kLabelRightmost - width * 8 < px);
    const bool above = py > kLabelLowest;
    const int32_t x = right ? px + kLabelAside : px - kLabelLeftGap - width * 8;
    const int32_t y = above ? py - kLabelAbove : py + kLabelBelow;

    list.line(px, py, right ? x : px - kLabelAside, y);
    list.line(x, y, width * 8 + x + 8, y);

    const size_t shown = moving ? kLines : 3;

    for (size_t i = 0; i < shown; ++i)
    {
        list.text(x, y - kLabelLine + static_cast<int32_t>(i) * (kLabelLine + 2), lines[i],
                  static_cast<int32_t>(lengths[i]));
    }
}

// The wingmen's radio (the original's ViewFrame, after the view's drawing): while it shows anything and the cockpit
// shows its messages (M), three boxes side by side at the top; in a place that shows a call a black frame, a grey
// box inside it and the call's text in black, centred, in the status font.
void drawRadio(OverlayList& list, const OverlayData& data, const sim::World& world)
{
    const sim::WingmenRadio& radio = world.radio;

    if ((world.player.cockpit & sim::kCockpitMessages) == 0 || radio.timer == 0)
    {
        return;
    }

    list.setBitmapMode(0);
    list.setFont(OverlayFont::Status, data.statusFont);

    int32_t left = 0;
    int32_t right = kRadioBoxWidth;

    for (size_t place = 0; place < sim::WingmenRadio::kPlaces; ++place)
    {
        const int32_t call = radio.shown(place);

        if (call >= 0 && static_cast<size_t>(call) < data.tables.radioTexts.size())
        {
            list.setColour(kBlack);
            list.line(left, kRadioBoxBottom, right, kRadioBoxBottom);
            list.line(right, kRadioBoxBottom, right, 0);
            list.line(right, 0, left, 0);
            list.line(left, 0, left, kRadioBoxBottom);
            list.setColour(kGrey);
            list.setFillMode(0);
            list.rectangle(left + 1, -1, right - 1, kRadioBoxBottom - 1);
            list.setColour(kBlack);

            const std::string_view text = data.tables.radioTexts[static_cast<size_t>(call)].view();

            // Centred in the box as the original reckons it (unsigned: a text wider than the box starts far right).
            const uint32_t indent = (kRadioTextRoom - 8u * static_cast<uint32_t>(text.size())) >> 1;

            list.text(static_cast<int32_t>(indent + static_cast<uint32_t>(left)), kRadioTextY,
                      std::span<const char>(text.data(), text.size()), static_cast<int32_t>(text.size()));
        }

        left = right;
        right += kRadioBoxWidth;
    }

    list.setFont(OverlayFont::Font8x8, data.font8x8);
}

void drawMap(OverlayList& list, const OverlayData& data, const Views& views, const sim::World& world)
{
    const MapPicture& picture = views.mapPicture;

    for (size_t i = 0; i < picture.markCount; ++i)
    {
        const MapMark& mark = picture.marks[i];

        list.setColour(mark.colour);
        list.symbol(mark.glyph == MapGlyph::Aircraft ? data.mapAircraftSymbols[mark.index]
                                                     : data.mapSymbols[mark.index],
                    mark.x, mark.y);
    }

    list.setColour(kWhite);
    list.symbol(data.mapSymbols[data::kMapSymbolCursor], views.cursorX, views.cursorY);
    drawMapLabel(list, data, views, world);
    drawClockDigits(list, data, world.frameClock.steps, kMapClockPlaces);
}
} // namespace

void buildOverlay(OverlayList& list, const OverlayState& start, const OverlayData& data,
                  const CockpitPictures& pictures, Views& views, CockpitShown& shown, const sim::World& world)
{
    list.begin(start);

    // The font the drawing left set: the original's is kept from picture to picture, and each of its pictures ends
    // with the 8 x 8 (the status line and the HUD set it back last), which the HUD's route data are written in.
    list.setFont(OverlayFont::Font8x8, data.font8x8);

    if (!data.loaded || !views.drawn)
    {
        shown.slipPicturesBeside = 0;
        return;
    }

    // The view's own items, then the radio, then the outside views' status line.
    switch (views.current)
    {
    case ViewKind::Cockpit:
        cockpit(list, data, pictures, views, shown, world);
        break;
    case ViewKind::Map:
        drawMap(list, data, views, world);
        break;
    case ViewKind::Clock:
        drawClockDigits(list, data, world.frameClock.steps, kClockPlaces);
        break;
    default:
        break;
    }

    shown.slipPicturesBeside = 0; // the cockpit's balls took them, no other view moves them
    drawRadio(list, data, world);

    const sim::SimObject* looked = nullptr;

    switch (views.current)
    {
    case ViewKind::Tower:
        // The tower's line names the subject it looks at.
        looked = views.subject.get();
        break;
    case ViewKind::Outside:
        looked = views.outside.object.get();
        break;
    case ViewKind::Ground:
        looked = views.ground.object.get();
        break;
    case ViewKind::OutsidePlus:
        looked = views.outsidePlus.object.get();
        break;
    case ViewKind::Chase:
        looked = views.chase.object.get();
        break;
    case ViewKind::ChasePlus:
        looked = views.chasePlus.object.get();
        break;
    case ViewKind::Ship:
        looked = views.ship.object.get();
        break;
    case ViewKind::Cockpit:
    case ViewKind::Map:
    case ViewKind::Clock:
    case ViewKind::None:
        return;
    }

    drawStatusLine(list, data, views.current, world, looked, world.game.trigTables());
}

} // namespace reborn::scene
