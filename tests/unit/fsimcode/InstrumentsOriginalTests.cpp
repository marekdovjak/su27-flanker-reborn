// scene's instruments of the cockpit against the original's own drawing, run from the player's FSIM.LBB (Windows x86,
// with the game folder given to CMake as REBORN_GAME_DIR; without it the case says so and passes): the original's items
// made by its own start, random states of the aircraft, the navigation and the lamps written into both, which items
// show and every call of the driver they make caught and compared one by one with the overlay's list
// (.claude/docs/scene.md "Tests"). The mirrors are left out (not built). The radar screen is left out here: its looks
// read the world (the route, the airfields, the emitters, the locked target, the sides' reported contacts) and its two
// camera pictures draw a scene, which this harness has no world for; its map's own arithmetic is compared with the
// original's in RadarScreenOriginalTests.cpp and its every item by the reference frames (verification.md). It is the
// original's item kRadarScreenItem, the first of the second list, so a padlock leaves it out, as it leaves out the
// panel's items.
#define _CRT_SECURE_NO_WARNINGS // sprintf, the original's own
#include "data/Palette.h"
#include "data/Symbol.h"
#include "scene/Instruments.h"
#include "scene/Overlay.h"
#include "scene/OverlayData.h"
#include "scene/Scene.h"
#include "sim/GameData.h"
#include "sim/HeadlessFlight.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace reborn;
using reborn::test::OriginalImage;

namespace
{
// The routines and globals of SCE 1.5's FSIM.LBB.
constexpr uint32_t kFirstStart = 0x462028; // the table of the start's routines: those that make the instruments
constexpr uint32_t kLastStart = 0x4620B8;
constexpr uint32_t kRadarScreenStart = 0x462048;
constexpr uint32_t kReadoutsStart = 0x4620C8;
constexpr uint32_t kClimbNeedleStart = 0x4620EC;
constexpr uint32_t kTurnNeedleStart = 0x4620F0;
constexpr uint32_t kItems = 0x4631F0;     // the cockpit's items: addresses, in two parts each ended by a 0
constexpr uint32_t kFirstItem = 6;        // the readouts; then the compass
constexpr uint32_t kRadarScreenItem = 12; // the second list's first item: the radar screen
constexpr uint32_t kFirstPanelItem = 13;  // the panel's items after it
constexpr uint32_t kThickLine = 0x45B776;
constexpr uint32_t kRectangle = 0x45B85B;
constexpr uint32_t kNarrowClip = 0x45BABC;
constexpr uint32_t kPictureCall = 0x47E324;
constexpr uint32_t kCompassGlyph = 0x480BB8;
constexpr uint32_t kReadoutsGlyph = 0x484D9C;
constexpr uint32_t kHsiFile = 0x482408;
constexpr uint32_t kAttitudeTape = 0x4813D0 + 0x1C;
constexpr uint32_t kCentre = 0x47E2A2;
constexpr uint32_t kClip = 0x47E2A6;
constexpr uint32_t kColour = 0x47E2AE;
constexpr uint32_t kColour2 = 0x47E2AF;
constexpr uint32_t kBitmapMode = 0x47E2B0;
constexpr uint32_t kFillMode = 0x47E2B2;
constexpr uint32_t kSwLine = 0x47E314;
constexpr uint32_t kFont8x8 = 0x47E354;
constexpr uint32_t kDriver = 0x482D68;
constexpr uint32_t kSprintfImport = 0x51C498;
constexpr uint32_t kNavMode = 0x481D28;
constexpr uint32_t kMasterMode = 0x481D2C;
constexpr uint32_t kStatusLamps = 0x481D34;
constexpr uint32_t kWarningLamps = 0x481D38;
constexpr uint32_t kSwitchLamps = 0x481D10;
constexpr uint32_t kRadarWarningLamps = 0x481CC8;
constexpr uint32_t kCockpitFlags = 0x463820;
constexpr uint32_t kNavigation = 0x482090;
constexpr uint32_t kControls = 0x481B58;
constexpr uint32_t kLeastLoad = 0x463818;
constexpr uint32_t kMostLoad = 0x46381C;
constexpr uint32_t kLeadingEdge = 0x463824;
constexpr uint32_t kDecoys = 0x463850;
constexpr uint32_t kFlightData = 0x463C50;
constexpr uint32_t kContactHeight = 0x463B84;
constexpr uint32_t kPlayer = 0x481D50;
constexpr uint32_t kFireControl = 0x481B80;
constexpr uint32_t kCockpitState = 0x4631B4;

class Folder final : public sim::GameFiles
{
public:
    std::span<const uint8_t> file(std::string_view name) override
    {
        const auto found = files_.find(std::string(name));

        if (found != files_.end())
        {
            return found->second;
        }

        std::vector<uint8_t> bytes;
        std::FILE* file = nullptr;

        if (fopen_s(&file, (reborn::test::gameFolder() + "/" + std::string(name)).c_str(), "rb") == 0 &&
            file != nullptr)
        {
            uint8_t buffer[65536];
            size_t got = 0;

            while ((got = std::fread(buffer, 1, sizeof buffer, file)) > 0)
            {
                bytes.insert(bytes.end(), buffer, buffer + got);
            }

            std::fclose(file);
        }

        return files_.emplace(std::string(name), std::move(bytes)).first->second;
    }

private:
    std::map<std::string, std::vector<uint8_t>> files_;
};

class Host final : public sim::FlightHost
{
public:
    void log(std::string_view) override {}
    std::span<uint8_t> memory(size_t size) override
    {
        blocks_.push_back(std::make_unique<uint8_t[]>(size));
        return {blocks_.back().get(), size};
    }

private:
    std::vector<std::unique_ptr<uint8_t[]>> blocks_;
};

class Random
{
public:
    uint32_t next()
    {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;

        return state_;
    }

    int32_t range(int32_t from, int32_t to) // inclusive
    {
        return from + static_cast<int32_t>(next() % static_cast<uint32_t>(to - from + 1));
    }

    int16_t range16(int32_t from, int32_t to)
    {
        return static_cast<int16_t>(range(from, to));
    }

    bool chance(uint32_t percent)
    {
        return next() % 100 < percent;
    }

    // Mostly within the range a flight meets, now and then any 16 bits.
    int16_t value16(int32_t from, int32_t to)
    {
        return chance(4) ? static_cast<int16_t>(next()) : range16(from, to);
    }

private:
    uint32_t state_ = 0x494E5354u;
};

// A drawing call as both sides make it.
struct Call
{
    scene::OverlayKind kind = scene::OverlayKind::Line;
    std::array<int32_t, 4> place{};
    uint8_t colour = 0;
    uint8_t colour2 = 0; // a polygon's, in the fill mode that reads it
    uint8_t mode = 0;    // a polygon's fill mode, a symbol's or a text's bitmap mode
    int16_t centreX = 0;
    int16_t centreY = 0;
    scene::OverlayClip clip{};
    std::string what; // a text's characters and font; a glyph's size and bytes
};

std::string describe(const Call& c)
{
    static constexpr const char* kNames[] = {"line", "rectangle", "symbol", "text", "picture"};
    std::string s = kNames[static_cast<size_t>(c.kind)];

    for (const int32_t v : {c.place[0], c.place[1], c.place[2], c.place[3], int32_t{c.colour}, int32_t{c.colour2},
                            int32_t{c.mode}, int32_t{c.centreX}, int32_t{c.centreY}, int32_t{c.clip.x1},
                            int32_t{c.clip.y1}, int32_t{c.clip.x2}, int32_t{c.clip.y2}})
    {
        s += " " + std::to_string(v);
    }

    return s + " \"" + c.what + "\"";
}

uint32_t addressOf(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

// A glyph by its bytes: its size and a hash.
std::string glyphName(std::span<const uint8_t> bytes)
{
    data::Symbol symbol;

    if (symbol.open(bytes) != data::SymbolError::None)
    {
        return "?";
    }

    uint32_t hash = 2166136261u;

    for (const uint8_t byte : bytes.first(symbol.size()))
    {
        hash = (hash ^ byte) * 16777619u;
    }

    return std::to_string(symbol.head().width) + "x" + std::to_string(symbol.rows()) + " " + std::to_string(hash);
}

struct Original
{
    OriginalImage image;
    Folder folder;
    Host host;
    sim::GameData game;
    scene::CockpitPictures pictures;
    scene::OverlayData data;
    std::vector<uint8_t> compass; // the original's own copies
    std::vector<uint8_t> readouts;
    std::vector<uint8_t> hsi;
    std::vector<uint8_t> tape;
    std::string error;
    std::vector<Call> calls;

    template <typename T>
    void put(uint32_t place, T value)
    {
        std::memcpy(image.bytesAt(place), &value, sizeof value);
    }

    template <typename T>
    T get(uint32_t place)
    {
        T value{};

        std::memcpy(&value, image.bytesAt(place), sizeof value);

        return value;
    }

    void lead(uint32_t place, const void* to)
    {
        uint8_t* code = image.bytesAt(place);
        const uint32_t distance = addressOf(to) - (addressOf(code) + 5);

        code[0] = 0xE9;
        std::memcpy(code + 1, &distance, 4);
    }

    // An address of this process as the file names it.
    uint32_t named(uint32_t address)
    {
        return address - addressOf(image.bytesAt(kItems)) + kItems;
    }

    // A method of the item `index` of the cockpit's table: 0 whether it shows, 1 its drawing.
    reborn::test::OriginalResult callItem(uint32_t index, uint32_t method)
    {
        const uint32_t item = get<uint32_t>(kItems + 4 * index);
        const uint32_t methods = get<uint32_t>(named(item));

        return image.callThis(named(get<uint32_t>(named(methods) + 4 * method)), item);
    }
};

Original& original();

Call& record(scene::OverlayKind kind)
{
    Original& o = original();
    Call c;

    c.kind = kind;
    c.colour = o.get<uint8_t>(kColour);
    c.mode = o.get<uint8_t>(kBitmapMode);
    c.centreX = o.get<int16_t>(kCentre);
    c.centreY = o.get<int16_t>(kCentre + 2);
    c.clip = {o.get<int16_t>(kClip), o.get<int16_t>(kClip + 2), o.get<int16_t>(kClip + 4), o.get<int16_t>(kClip + 6)};
    o.calls.push_back(c);

    return o.calls.back();
}

void __cdecl hookLine(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    Call& c = record(scene::OverlayKind::Line);

    c.place = {x1, y1, x2, y2};
    c.mode = 0;
}

void __cdecl hookRectangle(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    Call& c = record(scene::OverlayKind::Polygon);

    c.place = {static_cast<int16_t>(x1), static_cast<int16_t>(y1), static_cast<int16_t>(x2), static_cast<int16_t>(y2)};
    c.mode = original().get<uint8_t>(kFillMode);
    c.colour2 = c.mode == 3 ? original().get<uint8_t>(kColour2) : uint8_t{0};
}

void __cdecl hookSymbol(const uint8_t* symbol, int32_t x, int32_t y)
{
    Call& c = record(scene::OverlayKind::Symbol);

    c.place = {x, y, 0, 0};

    // Its bytes to the end of the copy that holds it, or enough of the image's own.
    std::span<const uint8_t> bytes(symbol, 20);

    for (const std::vector<uint8_t>* file : {&original().compass, &original().readouts, &original().hsi})
    {
        if (symbol >= file->data() && symbol < file->data() + file->size())
        {
            bytes = std::span<const uint8_t>(symbol, file->data() + file->size());
        }
    }

    c.what = glyphName(bytes);
}

void __cdecl hookPicture(const uint8_t* picture, int32_t x, int32_t y)
{
    Call& c = record(scene::OverlayKind::Picture);

    c.place = {x, y, 0, 0};
    c.colour = 0;
    c.mode = 0;
    c.what = picture == original().tape.data() ? "tape" : "?";
}

uint32_t gFont = 0;

void __cdecl hookFont(uint32_t font)
{
    gFont = font;
}

void __cdecl hookText(int32_t x, int32_t y, const char* text, int32_t count)
{
    Call& c = record(scene::OverlayKind::Text);

    c.place = {x, y, 0, 0};
    c.what = std::string(text, static_cast<size_t>(count)) + (gFont == original().get<uint32_t>(kFont8x8) ? "" : "?");
}

void __cdecl hookNothing() {}

Original& original()
{
    static Original* loaded = nullptr;

    if (loaded != nullptr)
    {
        return *loaded;
    }

    Original* o = loaded = new Original;

    if (reborn::test::gameFolder().empty())
    {
        o->error = "no game folder (REBORN_GAME_DIR)";
        return *o;
    }

    if (!o->image.load(reborn::test::gameFolder() + "/FSIM.LBB"))
    {
        o->error = o->image.error();
        return *o;
    }

    std::vector<uint8_t> scratch(2 * 0x10000);
    const sim::GameDataResult game = sim::loadGameData(o->folder, o->game, scratch);

    if (game.error != sim::GameDataError::None)
    {
        o->error = "the game's data: " + std::string(game.file);
        return *o;
    }

    const scene::OverlayDataError error = o->data.load(o->folder, o->game, o->host, o->pictures);

    if (error != scene::OverlayDataError::None)
    {
        o->error = std::string(scene::overlayDataErrorText(error)) + ": " + std::string(o->data.file());
        return *o;
    }

    // The driver: the calls caught, its own thick line and clip kept.
    for (uint32_t slot = 0; slot < 24; ++slot)
    {
        o->put(kDriver + 4 * slot, addressOf(reinterpret_cast<const void*>(&hookNothing)));
    }

    o->put(kDriver + 4 * 1, addressOf(reinterpret_cast<const void*>(&hookLine)));
    o->put(kSwLine, addressOf(reinterpret_cast<const void*>(&hookLine)));
    o->put(kDriver + 4 * 6, addressOf(o->image.bytesAt(kThickLine)));
    o->put(kDriver + 4 * 12, addressOf(reinterpret_cast<const void*>(&hookSymbol)));
    o->put(kDriver + 4 * 13, addressOf(o->image.bytesAt(kNarrowClip)));
    o->put(kDriver + 4 * 14, addressOf(reinterpret_cast<const void*>(&hookFont)));
    o->put(kDriver + 4 * 18, addressOf(reinterpret_cast<const void*>(&hookText)));
    o->put(kPictureCall, addressOf(reinterpret_cast<const void*>(&hookPicture)));
    o->lead(kRectangle, reinterpret_cast<const void*>(&hookRectangle));

    using Sprintf = int(__cdecl*)(char*, const char*, ...);
    const Sprintf crt = &std::sprintf;

    o->put(kSprintfImport, addressOf(reinterpret_cast<const void*>(crt)));
    o->put(kFont8x8, uint32_t{0x1000});

    // The items made by the original's own start (a routine that also asks to be undone at the end may fault then).
    for (uint32_t place = kFirstStart; place <= kLastStart; place += 4)
    {
        if (place != kRadarScreenStart)
        {
            o->image.callStack(o->named(o->get<uint32_t>(place)), nullptr, 0);
        }
    }

    for (const uint32_t place : {kReadoutsStart, kClimbNeedleStart, kTurnNeedleStart})
    {
        o->image.callStack(o->named(o->get<uint32_t>(place)), nullptr, 0);
    }

    const auto copy = [](std::span<const uint8_t> bytes) { return std::vector<uint8_t>(bytes.begin(), bytes.end()); };

    o->compass = copy(o->data.compassGlyph);
    o->readouts = copy(o->data.readoutsGlyph);
    o->hsi = copy(o->data.hsiBytes);
    o->tape = copy(o->pictures.bytes(o->data.attitudeTape));
    o->put(kCompassGlyph, addressOf(o->compass.data()));
    o->put(kReadoutsGlyph, addressOf(o->readouts.data()));
    o->put(kHsiFile, addressOf(o->hsi.data()));
    o->put(kAttitudeTape, addressOf(o->tape.data()));

    return *o;
}

// A random state, written into the original as its instruments read it and returned as ours do.
scene::InstrumentInputs randomInputs(Original& o, Random& random)
{
    scene::InstrumentInputs in;

    in.alpha = random.value16(-1000, 2000);
    in.load = random.value16(-600, 1400);
    in.leastLoad = random.value16(-600, 200);
    in.mostLoad = random.value16(0, 1400);
    in.indicatedSpeed = random.value16(0, 1000);
    in.speed = random.range(0, 900);
    in.mach = random.value16(0, 0x2800);
    in.heightAboveGround = random.chance(50) ? random.range(-20, 1100) : random.range(0, 20000);
    in.contactHeight = random.range(0, 200);
    in.smoothedAltitude = random.range(-100, 23000);
    in.height = random.range(-1000, 700000);
    in.climb = random.value16(-600, 600);
    in.slip = random.chance(70) ? random.range(-0x280, 0x280) : random.range(-0x2000, 0x2000);
    in.heading = random.range(0, 0x3FFF);
    in.bank = random.range(-0x2000, 0x2000);
    in.pitch = random.range(-0x1000, 0x1000);
    in.rpm = {random.range(0, 5000), random.range(0, 5000)};
    in.temperature = {random.range(0, 1300), random.range(0, 1300)};
    in.fuel = random.range(0, 12000 * 1024);
    in.leadingEdge = random.range(-10, 0x240);
    in.decoys = random.range(0, 64);
    in.masterMode = random.chance(50) ? 0 : random.range(1, 5);
    in.navMode = random.range(0, 3);
    in.landingPhase = random.range(0, 3);
    in.courseError = random.value16(-0x200, 0x200);
    in.directorPitch = random.value16(-0x1000, 0x1000);
    in.targetBank = random.value16(-0x1000, 0x1000);
    in.wantedAltitude = in.height + random.range(-0x2000, 0x2000);
    in.heldAltitude = in.height + random.range(-0x2000, 0x2000);
    in.altitudeHeld = random.chance(30);
    in.legCourse = random.range(0, 0x3FFF);
    in.wantedCourse = random.range(0, 0x3FFF);
    in.distance = random.range(0, 40000000);
    in.localizer = random.value16(-600, 600);
    in.glidePath = random.value16(-600, 600);
    in.switchLamps = random.next();
    in.warningLamps = random.next();
    in.radarWarningLamps = random.next();
    in.selectedStations = random.next() & 0xFFFF;
    in.readyStations = random.next() & 0xFFFF;
    in.cockpitFlags = random.next() & 0xFFFF;

    // The flight path's step in the aircraft's axes, the rates about the path's up.
    core::fixed::Axes axes{};

    for (core::fixed::Vector3s& axis : axes.axis)
    {
        axis = {random.range16(-0x4000, 0x4000), random.range16(-0x4000, 0x4000), random.range16(-0x4000, 0x4000)};
    }

    const core::fixed::Vector3s step{random.range16(-1200, 1200), random.range16(-1200, 1200),
                                     random.range16(-1200, 1200)};

    in.drift = scene::driftAngle(axes, step, o.game.trigTables());

    const core::fixed::Vector3s rates{random.range16(-0x100, 0x100), random.range16(-0x100, 0x100),
                                      random.range16(-0x100, 0x100)};
    const core::fixed::Vector3s up{random.range16(-0x4000, 0x4000), random.range16(-0x4000, 0x4000),
                                   random.range16(-0x4000, 0x4000)};

    in.turnRate = static_cast<int16_t>(core::fixed::dot14(rates, up));

    const auto player = [&o](uint32_t at, auto value) { o.put(kPlayer + at, value); };
    const auto cut = [](int32_t value) { return static_cast<int16_t>(value); };

    player(0xEB, cut(in.alpha));
    player(0x2F4 + 2, cut(in.load));
    o.put(kLeastLoad, in.leastLoad);
    o.put(kMostLoad, in.mostLoad);
    player(0xEF, cut(in.indicatedSpeed));
    player(0x91, in.speed);
    player(0xF1, cut(in.mach));
    player(0x1BA, in.heightAboveGround);
    o.put(kContactHeight, in.contactHeight);
    player(0x1C2, in.smoothedAltitude);

    static_assert(sizeof(core::fixed::Axes) == 18);

    player(0x13, axes);
    player(0x13 + 18 + 4, in.height);
    player(0x95 + 2, cut(in.climb));
    player(0xF3, rates);
    player(0x2D6 + 6, up);
    player(0x33A, in.slip);
    player(0x8D, in.heading);
    player(0x1B2, in.bank);
    player(0x1B6, in.pitch);
    player(0x1FE, step);
    o.put(kFlightData + 0x34, in.rpm);
    o.put(kFlightData + 0x3C, in.temperature);
    o.put(kFlightData + 0x30, in.fuel);
    o.put(kLeadingEdge, in.leadingEdge);
    o.put(kDecoys + 0xC, in.decoys);
    o.put(kMasterMode, in.masterMode);
    o.put(kNavMode, in.navMode);
    o.put(kNavigation + 0x00, cut(in.legCourse));
    o.put(kNavigation + 0x0C, static_cast<uint8_t>(in.landingPhase));
    o.put(kNavigation + 0x0F, cut(in.directorPitch));
    o.put(kNavigation + 0x15, cut(in.wantedCourse));
    o.put(kNavigation + 0x17, in.wantedAltitude);
    o.put(kNavigation + 0x1F, in.distance);
    o.put(kNavigation + 0x23, cut(in.courseError));
    o.put(kNavigation + 0x27, cut(in.localizer));
    o.put(kNavigation + 0x29, cut(in.glidePath));
    o.put(kControls + 0x0A, cut(in.targetBank));
    o.put(kControls + 0x20, in.heldAltitude);
    o.put(kStatusLamps, (random.next() & ~0x100u) | (in.altitudeHeld ? 0x100u : 0u));
    o.put(kSwitchLamps, in.switchLamps);
    o.put(kWarningLamps, in.warningLamps);
    o.put(kRadarWarningLamps, in.radarWarningLamps);
    o.put(kFireControl + 0xD0, static_cast<uint16_t>(in.readyStations));
    o.put(kFireControl + 0xD2, static_cast<uint16_t>(in.selectedStations));
    o.put(kCockpitFlags, static_cast<uint16_t>(in.cockpitFlags));

    return in;
}

// Our list's items as calls.
std::vector<Call> ourCalls(const scene::OverlayList& list)
{
    std::vector<Call> calls;

    for (size_t i = 0; i < list.count(); ++i)
    {
        const scene::OverlayItem& item = list.item(i);
        const scene::OverlayState& s = item.state;
        Call c;

        c.kind = item.kind;
        c.place = {item.x1, item.y1, 0, 0};
        c.colour = static_cast<uint8_t>(s.colour - data::kGameColourBase);
        c.centreX = s.centreX;
        c.centreY = s.centreY;
        c.clip = s.clip;

        switch (item.kind)
        {
        case scene::OverlayKind::Line:
            c.place = {item.x1, item.y1, item.x2, item.y2};
            break;

        case scene::OverlayKind::Polygon:
            c.place = {item.corners[0].x, item.corners[0].y, item.corners[2].x, item.corners[2].y};
            c.mode = s.fill;
            c.colour2 = s.fill == 3 ? static_cast<uint8_t>(s.colour2 - data::kGameColourBase) : uint8_t{0};
            break;

        case scene::OverlayKind::Symbol:
            c.mode = s.bitmapMode;
            c.what = glyphName(item.symbol);
            break;

        case scene::OverlayKind::Text:
            c.mode = s.bitmapMode;
            c.what = std::string(item.text.data(), static_cast<size_t>(item.count)) +
                     (s.font == scene::OverlayFont::Font8x8 ? "" : "?");
            break;

        case scene::OverlayKind::Picture:
            c.colour = 0;
            c.what = "tape";
            break;
        }

        calls.push_back(c);
    }

    return calls;
}
} // namespace

TEST_CASE("instruments original: which show and every drawing call, random states, pans and padlocks")
{
    if (!original().error.empty())
    {
        MESSAGE("skipped: " << original().error);
        return;
    }

    Original& o = original();
    const std::span<const uint8_t> tape = o.pictures.bytes(o.data.attitudeTape);
    const auto list = std::make_unique<scene::OverlayList>();
    Random random;
    scene::InstrumentState kept;
    std::array<size_t, scene::kInstruments> drawn{};
    size_t calls = 0;
    size_t differences = 0;
    size_t faults = 0;
    std::string first;

    const auto differ = [&](int state, const std::string& what)
    {
        if (++differences == 1)
        {
            first = "state " + std::to_string(state) + ": " + what;
        }
    };

    for (int i = 0; i < 60000; ++i)
    {
        // The pan (the usual one with the panel in view every other time), the padlock, the look away.
        const bool usual = random.chance(50);
        const int16_t centreX = usual ? int16_t{0} : random.range16(-0x500, 0x500);
        const int16_t centreY = usual ? int16_t{-0xF0} : random.range16(-0x1E0, 0x30C);
        const bool padlock = random.chance(20);
        const bool lookAway = random.chance(30);

        o.put(kCockpitState, static_cast<uint8_t>((padlock ? 1 : 0) | (lookAway ? 8 : 0)));

        // Two pictures after the items are chosen: the second clears the first's counters.
        for (int picture = 0; picture < 2; ++picture)
        {
            const scene::InstrumentInputs in = randomInputs(o, random);

            list->begin(scene::OverlayState{});
            list->setCentre(centreX, centreY);

            const scene::OverlayClip clip = list->state().clip;

            o.put(kCentre, centreX);
            o.put(kCentre + 2, centreY);
            o.put(kClip, std::array<int16_t, 4>{clip.x1, clip.y1, clip.x2, clip.y2});
            o.put(kBitmapMode, uint8_t{0});
            o.put(kFillMode, uint8_t{0});
            gFont = 0;
            o.calls.clear();

            if (picture == 0)
            {
                scene::chooseInstruments(list->state(), padlock, kept);
            }

            // The radar screen (the first panel item) is left out of both sides, as the head says.
            kept.shown[static_cast<size_t>(scene::Instrument::RadarScreen)] = false;

            for (size_t n = 0; n < scene::kInstruments; ++n)
            {
                if (n == static_cast<size_t>(scene::Instrument::RadarScreen))
                {
                    continue;
                }

                const uint32_t index =
                    n < 2 ? kFirstItem + static_cast<uint32_t>(n) : kFirstPanelItem + static_cast<uint32_t>(n) - 3;

                if (picture == 0)
                {
                    const bool shows = (n < 2 || !padlock) && o.callItem(index, 0).eax != 0;

                    if (shows != kept.shown[n])
                    {
                        differ(i, "item " + std::to_string(n) + (shows ? " shows" : " does not show"));
                    }
                }

                if (kept.shown[n])
                {
                    ++drawn[n];
                    faults += o.callItem(index, 1).exception != 0 ? 1 : 0;
                }
            }

            scene::drawInstruments(*list, o.data, tape, in, lookAway, o.game.trigTables(), scene::SlipBalls::Move,
                                   kept);

            const std::vector<Call> ours = ourCalls(*list);

            calls += o.calls.size();

            for (size_t c = 0; c < ours.size() || c < o.calls.size(); ++c)
            {
                const std::string a = c < o.calls.size() ? describe(o.calls[c]) : "nothing";
                const std::string b = c < ours.size() ? describe(ours[c]) : "nothing";

                if (a != b)
                {
                    differ(i, "call " + std::to_string(c) + ": original " + a + ", ours " + b);
                    break;
                }
            }

            if (list->dropped() != 0)
            {
                differ(i, "the list is full");
            }
        }
    }

    std::string counts;

    for (size_t n = 0; n < drawn.size(); ++n)
    {
        counts += " " + std::to_string(drawn[n]);

        if (n != static_cast<size_t>(scene::Instrument::RadarScreen))
        {
            CHECK(drawn[n] > 1000);
        }
    }

    MESSAGE(calls, " calls of the driver compared; each instrument drawn:", counts, "; ", differences, " differ, ",
            faults, " faults in the original");
    CHECK(faults == 0);
    CHECK_MESSAGE(differences == 0, first);
}
