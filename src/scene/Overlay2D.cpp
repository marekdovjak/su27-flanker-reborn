#include "scene/Overlay2D.h"

#include "core/X86.h"
#include "scene/Scene.h"
#include "scene/TextFormat.h"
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
    // The cockpit's items at the cockpit picture's offset (a shake would move them a pixel down: none yet).
    list.setCentre(views.cockpit.pictureX, views.cockpit.pictureY);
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
    if ((views.cockpit.state & (kCockpitChooseItems | kCockpitChooseItems2)) != 0)
    {
        // The pictures that show are drawn as they are chosen; then the HUD's box; the instruments M6e.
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
        views.cockpit.state = static_cast<uint8_t>(views.cockpit.state & ~(kCockpitChooseItems | kCockpitChooseItems2));
    }
    for (size_t i = 0; i < kCockpitPictureCount; ++i)
    {
        if (shown.pictures[i])
        {
            list.picture(pictures.bytes(data.cockpitPicture[i]), 0, 0);
        }
    }
    list.setPart(OverlayPart::None);
    if (shown.hud)
    {
        drawHud(list, data, hudInputs(world), world.game.trigTables());
        list.hud().subjectId = views.subjectId;
    }
    list.setCentre(0, 0);
}
} // namespace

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
    in.radarSearching = (world.player.fireControl.flags & sim::FireControl::kRadarSearching) != 0;
    return in;
}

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
        // The player's aircraft is named by its callsign: none set (the references' runs show none); another
        // aircraft by its type's name (an aircraft's own name: none set); any other object: planned.
        std::string_view name = t.noName.view();
        if (looked != &world.player && (looked->flags & sim::kObjectAircraft) != 0)
        {
            const size_t type = static_cast<const sim::Aircraft*>(looked)->typeIndex;
            if (type < world.game.tables.aircraftTypes.size())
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

void buildOverlay(OverlayList& list, const OverlayState& start, const OverlayData& data,
                  const CockpitPictures& pictures, Views& views, CockpitShown& shown, const sim::World& world)
{
    list.begin(start);
    // The font the drawing left set: the original's is kept from picture to picture, and each of its pictures ends
    // with the 8 x 8 (the status line and the HUD set it back last), which the HUD's route data are written in.
    list.setFont(OverlayFont::Font8x8, data.font8x8);
    if (!data.loaded || !views.drawn)
    {
        return;
    }
    switch (views.current)
    {
    case ViewKind::Cockpit:
        cockpit(list, data, pictures, views, shown, world);
        break;
    case ViewKind::Outside:
        drawStatusLine(list, data, views.current, world, world.objects.find(views.outside.objectId),
                       world.game.trigTables());
        break;
    case ViewKind::None:
        break;
    }
}

} // namespace reborn::scene
