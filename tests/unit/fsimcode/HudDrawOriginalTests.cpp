// scene's whole HUD and helmet's sight against the original's own drawing, run from the player's FSIM.LBB (Windows
// x86, with the game folder given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): random states of
// the aircraft, the navigation and the fire control in every master mode written into both, the driver's calls the
// original makes caught in its table and compared one by one with the overlay's list: the kind, the place, the colour,
// the font, the clip and the centre, the glyph, the characters (.claude/docs/scene.md "Tests").
#define _CRT_SECURE_NO_WARNINGS // sprintf, the original's own
#include "data/HudLayout.h"
#include "data/Palette.h"
#include "scene/Hud.h"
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
constexpr uint32_t kHudDraw = 0x40C95E;         // thiscall
constexpr uint32_t kDrawCockpitView = 0x425534; // thiscall
constexpr uint32_t kDrawScene = 0x4504D7;       // the 3D world: nothing here
constexpr uint32_t kHeadingLabel = 0x40C901;
constexpr uint32_t kThickLine = 0x45B776;
constexpr uint32_t kNarrowClip = 0x45BABC;
constexpr uint32_t kHud = 0x481498; // the HUD's item: its place at +4, its fonts at +0x10, +0x14
constexpr uint32_t kHudData = 0x47E92C;
constexpr uint32_t kRingData = 0x481818;
constexpr uint32_t kHelmetData = 0x48232C;
constexpr uint32_t kCentre = 0x47E2A2;
constexpr uint32_t kClip = 0x47E2A6;
constexpr uint32_t kColour = 0x47E2AE;
constexpr uint32_t kBitmapMode = 0x47E2B0;
constexpr uint32_t kSwLine = 0x47E314;
constexpr uint32_t kFont8x16 = 0x47E350;
constexpr uint32_t kFont8x8 = 0x47E354;
constexpr uint32_t kDriver = 0x482D68;
constexpr uint32_t kSprintfImport = 0x51C498;
constexpr uint32_t kClock = 0x462B70;
constexpr uint32_t kKeys = 0x462A30;
constexpr uint32_t kNavMode = 0x481D28;
constexpr uint32_t kMasterMode = 0x481D2C;
constexpr uint32_t kHudSymbols = 0x481D30;
constexpr uint32_t kNavigation = 0x482090;
constexpr uint32_t kFailures = 0x4820E0;
constexpr uint32_t kCockpitFlags = 0x463820;
constexpr uint32_t kContactHeight = 0x463B84;
constexpr uint32_t kPlayer = 0x481D50;
constexpr uint32_t kFireControl = 0x481B80;
constexpr uint32_t kCockpitView = 0x51AE94;
constexpr uint32_t kViewSubject = 0x51AE7C;
constexpr uint32_t kCockpitState = 0x4631B4;
constexpr uint32_t kPictureOffset = 0x463190;
constexpr uint32_t kPadlockTarget = 0x481420;
constexpr uint32_t kShownItems = 0x481648;
constexpr uint32_t kCockpitShake = 0x465964;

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
    uint32_t state_ = 0x48554431u;
};

// A drawing call as both sides make it.
struct Call
{
    scene::OverlayKind kind = scene::OverlayKind::Line;
    int32_t x1 = 0;
    int32_t y1 = 0;
    int32_t x2 = 0;
    int32_t y2 = 0;
    uint8_t colour = 0;
    uint8_t bitmapMode = 0;
    int16_t centreX = 0;
    int16_t centreY = 0;
    scene::OverlayClip clip{};
    int font = 0;     // a text's: 1 the 8 x 8, 2 the 8 x 16
    std::string what; // a text's characters; a glyph's file and its place there
};

std::string describe(const Call& c)
{
    std::string s = c.kind == scene::OverlayKind::Line     ? "line"
                    : c.kind == scene::OverlayKind::Symbol ? "symbol"
                                                           : "text";

    for (const int32_t v :
         {c.x1, c.y1, c.x2, c.y2, int32_t{c.colour}, int32_t{c.bitmapMode}, int32_t{c.centreX}, int32_t{c.centreY},
          int32_t{c.clip.x1}, int32_t{c.clip.y1}, int32_t{c.clip.x2}, int32_t{c.clip.y2}, int32_t{c.font}})
    {
        s += " " + std::to_string(v);
    }

    return s + " \"" + c.what + "\"";
}

uint32_t addressOf(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

// A glyph's name: the file whose bytes hold it and the place in it.
std::string glyphName(const uint8_t* p, std::span<const uint8_t> hud, std::span<const uint8_t> rings,
                      std::span<const uint8_t> helmet)
{
    const std::pair<const char*, std::span<const uint8_t>> files[] = {
        {"hud+", hud}, {"ring+", rings}, {"helmet+", helmet}};

    for (const auto& [name, bytes] : files)
    {
        if (p >= bytes.data() && p < bytes.data() + bytes.size())
        {
            return name + std::to_string(p - bytes.data());
        }
    }

    return "?";
}

struct Original
{
    OriginalImage image;
    Folder folder;
    Host host;
    sim::GameData game;
    scene::CockpitPictures pictures;
    scene::OverlayData data;
    std::vector<uint8_t> hud; // the original's own copies
    std::vector<uint8_t> rings;
    std::vector<uint8_t> helmet;
    std::string error;
    std::vector<Call> calls;
    uint32_t font = 0;
    std::array<uint8_t, 0x200> target{}; // the locked target, the weapon chosen, the view's subject
    std::array<uint8_t, 0x40> weapon{};
    std::array<uint8_t, 0x200> subject{};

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
};

Original& original();

Call& record(scene::OverlayKind kind)
{
    Original& o = original();
    Call c;

    c.kind = kind;
    c.colour = o.get<uint8_t>(kColour);
    c.bitmapMode = o.get<uint8_t>(kBitmapMode);
    c.centreX = o.get<int16_t>(kCentre);
    c.centreY = o.get<int16_t>(kCentre + 2);
    c.clip = {o.get<int16_t>(kClip), o.get<int16_t>(kClip + 2), o.get<int16_t>(kClip + 4), o.get<int16_t>(kClip + 6)};
    o.calls.push_back(c);

    return o.calls.back();
}

void __cdecl hookLine(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    Call& c = record(scene::OverlayKind::Line);

    c.x1 = x1;
    c.y1 = y1;
    c.x2 = x2;
    c.y2 = y2;
}

void __cdecl hookSymbol(const uint8_t* symbol, int32_t x, int32_t y)
{
    Call& c = record(scene::OverlayKind::Symbol);

    c.x1 = x;
    c.y1 = y;
    c.what = glyphName(symbol, original().hud, original().rings, original().helmet);
}

void __cdecl hookFont(uint32_t font)
{
    original().font = font;
}

void __cdecl hookText(int32_t x, int32_t y, const char* text, int32_t count)
{
    Original& o = original();
    Call& c = record(scene::OverlayKind::Text);

    c.x1 = x;
    c.y1 = y;
    c.font = o.font == o.get<uint32_t>(kFont8x8) ? 1 : o.font == o.get<uint32_t>(kFont8x16) ? 2 : 0;
    c.what.assign(text, static_cast<size_t>(count));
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

    const auto copy = [](std::span<const uint8_t> bytes) { return std::vector<uint8_t>(bytes.begin(), bytes.end()); };

    o->hud = copy(o->data.hudBytes);
    o->rings = copy(o->data.ringBytes);
    o->helmet = copy(o->data.helmetGlyph);

    // The layout as the original's cockpit leaves it: the heading tape's label's routine in it.
    const uint32_t label = addressOf(o->image.bytesAt(kHeadingLabel));

    std::memcpy(o->hud.data() + offsetof(data::HudLayoutRecord, headingTapeLayout) +
                    offsetof(data::HudTapeRecord, labelFormat),
                &label, 4);
    o->put(kHudData, addressOf(o->hud.data()));
    o->put(kRingData, addressOf(o->rings.data()));
    o->put(kHelmetData, addressOf(o->helmet.data()));

    // The fonts: only told apart here.
    o->put(kFont8x8, uint32_t{0x1000});
    o->put(kFont8x16, uint32_t{0x2000});
    o->put(kHud + 0x10, uint32_t{0x1000});
    o->put(kHud + 0x14, uint32_t{0x2000});
    o->put(kHud + 4, scene::kHudCentreX);
    o->put(kHud + 6, scene::kHudCentreY);

    // The HUD's box, as the original's start makes it.
    o->put(kHud + 8, int16_t{scene::kHudBoxLeft});
    o->put(kHud + 10, int16_t{scene::kHudBoxTop});
    o->put(kHud + 12, int16_t{scene::kHudBoxRight});
    o->put(kHud + 14, int16_t{scene::kHudBoxBottom});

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

    using Sprintf = int(__cdecl*)(char*, const char*, ...);
    const Sprintf crt = &std::sprintf;

    o->put(kSprintfImport, addressOf(reinterpret_cast<const void*>(crt)));
    o->lead(kDrawScene, reinterpret_cast<const void*>(&hookNothing));

    return *o;
}

bool available()
{
    if (!original().error.empty())
    {
        MESSAGE("skipped: " << original().error);
        return false;
    }

    return true;
}

scene::HudAngles angles(Random& random, int32_t most)
{
    return {random.value16(-most, most), random.value16(-most, most)};
}

scene::HudInputs randomInputs(Random& random)
{
    scene::HudInputs in;

    in.speed = random.range(0, 900);
    in.onWheels = random.chance(20);
    in.airDensity = random.range(0x400, 0x5000);
    in.heightAboveGround = random.chance(50) ? random.range(-20, 700) : random.range(0, 20000);
    in.contactHeight = random.range(0, 200);
    in.smoothedAltitude = random.range(-100, 20000);
    in.heading = random.range(0, 0x3FFF);
    in.bank = random.range(-0x2000, 0x2000);
    in.pitch = random.range(-0x1000, 0x1000);
    in.sinkRate = random.value16(-0x400, 0x400);
    in.failures = random.chance(5) ? random.next() : random.next() & ~(scene::kHudFailure | scene::kHelmetFailure);
    in.cockpitFlags = static_cast<uint16_t>(random.next() & ~0x8000u);
    in.simClock = random.next();
    in.masterMode = random.range16(0, 5);
    in.navMode = random.range(0, 3);
    in.hudSymbols = random.next() & (random.chance(50) ? 0xFFFFu : ~uint32_t{scene::kHudLaunchBlink});
    in.directorBank = random.value16(-0x2000, 0x2000);
    in.directorPitch = random.value16(-0x2000, 0x2000);
    in.wantedSpeed = random.range16(0, 900);
    in.wantedAltitude = random.range16(0, 20000);
    in.waypointDistance = random.range(0, 20000000);
    in.landingPhase = random.range(0, 3);
    in.localizer = random.value16(-600, 600);
    in.glidePath = random.value16(-600, 600);
    in.liftAccel = random.value16(-0x200, 0x600);
    in.sideAccel = random.value16(-0x100, 0x100);
    in.flightUpY = random.range16(-0x4000, 0x4000);
    in.pathUpZ = random.range16(-0x4000, 0x4000);

    scene::HudFireControl& f = in.fire;

    f.radarOn = random.chance(30);
    f.eosOn = random.chance(25);
    f.radarSearching = random.chance(50);
    f.eosSearching = random.chance(50);
    f.gunMode = random.chance(35);
    f.ripple = random.chance(50);
    f.lockKey = random.chance(40);
    f.canFire = random.chance(50);
    f.contactCount = random.range16(0, scene::HudFireControl::kMaxContacts);
    f.currentContact = random.range16(-1, scene::HudFireControl::kMaxContacts);

    for (scene::HudContact& c : f.contacts)
    {
        c = {random.value16(-0x4000, 0x4000), random.value16(0, 0x5000)};
    }

    f.distance = random.chance(60) ? random.range(0, 0x18000) : random.range(0, 0x500000);
    f.minRange = random.value16(-10, 0x1000);
    f.maxRange = random.value16(-10, 0x5000);
    f.aspect = random.range16(0, 0x3FFF);
    f.direction = angles(random, 700);
    f.zone = angles(random, 0x4000);
    f.mark = angles(random, random.chance(50) ? 0x400 : 0x4000);
    f.gunMark = angles(random, 0x400);
    f.point = angles(random, 700);
    f.look = angles(random, 0x1555);
    f.seekerAim = random.chance(50);
    f.flightTime = random.value16(0, 0x300);
    f.rounds = random.range16(0, 300);
    f.readyStations = random.chance(40) ? uint16_t{0} : static_cast<uint16_t>(random.next());
    f.selectedStations = random.chance(20) ? uint16_t{0} : static_cast<uint16_t>(random.next());
    f.gun = random.chance(30);
    f.station = random.range16(0, 11);
    f.labelLength = static_cast<uint8_t>(random.range(0, 11));

    for (size_t i = 0; i < f.labelLength; ++i)
    {
        f.label[i] = static_cast<char>(random.range(0x20, 0x7E));
    }

    f.targetSpeed = random.range(0, 1000);
    f.targetHeight = random.range(-1000, 700000);

    return in;
}

void putInputs(Original& o, Random& random, const scene::HudInputs& in)
{
    const scene::HudFireControl& f = in.fire;
    const auto player = [&o](uint32_t at, auto value) { o.put(kPlayer + at, value); };

    player(0x91, in.speed);
    player(0x1D8, in.onWheels ? int32_t{0} : random.range(1, 6));
    player(0x304, in.airDensity);
    player(0x1BA, in.heightAboveGround);
    o.put(kContactHeight, in.contactHeight);
    player(0x1C2, in.smoothedAltitude);
    player(0x8D, in.heading);
    player(0x1B2, in.bank);
    player(0x1B6, in.pitch);
    player(0x1FE + 2, in.sinkRate);
    o.put(kFailures, in.failures);
    o.put(kCockpitFlags, in.cockpitFlags);
    o.put(kClock, in.simClock);
    o.put(kMasterMode, int32_t{in.masterMode});
    o.put(kNavMode, in.navMode);
    o.put(kHudSymbols, in.hudSymbols);
    o.put(kNavigation + 0x0C, static_cast<uint8_t>(in.landingPhase));
    o.put(kNavigation + 0x0D, static_cast<int16_t>(in.directorBank));
    o.put(kNavigation + 0x0F, static_cast<int16_t>(in.directorPitch));
    o.put(kNavigation + 0x11, static_cast<int16_t>(in.wantedSpeed));
    o.put(kNavigation + 0x13, in.wantedAltitude);
    o.put(kNavigation + 0x1F, in.waypointDistance);
    o.put(kNavigation + 0x27, static_cast<int16_t>(in.localizer));
    o.put(kNavigation + 0x29, static_cast<int16_t>(in.glidePath));
    player(0x2F4 + 2, in.liftAccel);
    player(0x2F4 + 4, in.sideAccel);
    player(0x21C + 6 + 2, in.flightUpY);
    player(0x23A + 6 + 4, in.pathUpZ);

    const auto fire = [&o](uint32_t at, auto value) { o.put(kFireControl + at, value); };

    fire(0x00, static_cast<uint16_t>((f.radarOn ? 0x4 : 0) | (f.gunMode ? 0x8 : 0) | (f.radarSearching ? 0x10 : 0) |
                                     (f.eosOn ? 0x20 : 0) | (f.eosSearching ? 0x40 : 0) | (f.ripple ? 0x80 : 0)));
    o.put(kKeys, static_cast<uint16_t>((random.next() & ~0x10u) | (f.lockKey ? 0x10u : 0u)));
    fire(0x02, f.contactCount);
    fire(0x04, f.currentContact);

    for (uint32_t i = 0; i < f.contacts.size(); ++i)
    {
        fire(0x0A + 8 * i, f.contacts[i].range);
        fire(0x0C + 8 * i, f.contacts[i].across);
    }

    fire(0x56, addressOf(o.target.data()));
    fire(0x68, f.distance);
    fire(0x6E, f.minRange);
    fire(0x70, f.maxRange);
    fire(0x72, f.aspect);

    const auto pair = [&fire](uint32_t at, const scene::HudAngles& a)
    {
        fire(at, a.azimuth);
        fire(at + 2, a.elevation);
    };

    pair(0x78, f.direction);
    pair(0x7C, f.zone);
    pair(0x80, f.mark);
    pair(0x84, f.look);
    pair(0x88, f.gunMark);
    fire(0x90, int32_t{f.flightTime});
    fire(0x94, static_cast<int16_t>(f.canFire ? 1 : 0));
    pair(0xB4, f.point);
    fire(0xCE, f.rounds);
    fire(0xD0, f.readyStations);
    fire(0xD2, f.selectedStations);
    fire(0xD5, static_cast<uint8_t>(f.seekerAim ? 2 : random.range(3, 11)));

    // The weapon chosen and the target.
    const uint32_t kind = f.gun ? 0x100u : 0x200u;

    std::memcpy(o.weapon.data() + 1, &kind, 4);
    std::memset(o.weapon.data() + 5, 0, 12);
    std::memcpy(o.weapon.data() + 5, f.label.data(), f.labelLength);
    player(0x11D + 2, addressOf(o.weapon.data()));
    player(0x11D + 6, f.station);
    std::memcpy(o.target.data() + 0x91, &f.targetSpeed, 4);
    std::memcpy(o.target.data() + 0x29, &f.targetHeight, 4);
}

// Our list's items as calls.
std::vector<Call> ourCalls(const Original& o, const scene::OverlayList& list)
{
    std::vector<Call> calls;

    for (size_t i = 0; i < list.count(); ++i)
    {
        const scene::OverlayItem& item = list.item(i);
        Call c;

        c.kind = item.kind;
        c.x1 = item.x1;
        c.y1 = item.y1;
        c.colour = static_cast<uint8_t>(item.state.colour - data::kGameColourBase);
        c.bitmapMode = item.state.bitmapMode;
        c.centreX = item.state.centreX;
        c.centreY = item.state.centreY;
        c.clip = item.state.clip;

        if (item.kind == scene::OverlayKind::Line)
        {
            c.x2 = item.x2;
            c.y2 = item.y2;
        }
        else if (item.kind == scene::OverlayKind::Symbol)
        {
            c.what = glyphName(item.symbol.data(), o.data.hudBytes, o.data.ringBytes, o.data.helmetGlyph);
        }
        else if (item.kind == scene::OverlayKind::Text)
        {
            c.font = item.state.font == scene::OverlayFont::Font8x8    ? 1
                     : item.state.font == scene::OverlayFont::Font8x16 ? 2
                                                                       : 0;
            c.what.assign(item.text.data(), static_cast<size_t>(item.count));
        }

        calls.push_back(c);
    }

    return calls;
}

// The first difference of two lists of calls; empty when they are the same.
std::string difference(const std::vector<Call>& theirs, const std::vector<Call>& ours)
{
    for (size_t i = 0; i < theirs.size() || i < ours.size(); ++i)
    {
        const std::string a = i < theirs.size() ? describe(theirs[i]) : "nothing";
        const std::string b = i < ours.size() ? describe(ours[i]) : "nothing";

        if (a != b)
        {
            return "call " + std::to_string(i) + ": original " + a + ", ours " + b;
        }
    }

    return {};
}

// The clip the picture has when the cockpit draws, and the cockpit picture's offset.
void begin(Original& o, scene::OverlayList& list, int16_t centreX, int16_t centreY)
{
    // The font stays as the picture before left it (the route's speed and altitude are written in it).
    scene::OverlayState start;

    start.font = o.font == o.get<uint32_t>(kFont8x8)    ? scene::OverlayFont::Font8x8
                 : o.font == o.get<uint32_t>(kFont8x16) ? scene::OverlayFont::Font8x16
                                                        : scene::OverlayFont::None;
    list.begin(start);
    list.setCentre(centreX, centreY);

    const scene::OverlayClip& clip = list.state().clip;

    o.put(kCentre, centreX);
    o.put(kCentre + 2, centreY);
    o.put(kClip, clip.x1);
    o.put(kClip + 2, clip.y1);
    o.put(kClip + 4, clip.x2);
    o.put(kClip + 6, clip.y2);
    o.put(kBitmapMode, uint8_t{0});
    o.calls.clear();
}
} // namespace

TEST_CASE("hud original: the whole HUD's drawing calls in every master mode, random states")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    const auto list = std::make_unique<scene::OverlayList>();
    Random random;
    std::array<size_t, 6> modes{};
    size_t calls = 0;
    size_t skipped = 0;
    size_t differences = 0;
    std::string first;

    for (int i = 0; i < 120000; ++i)
    {
        const scene::HudInputs in = randomInputs(random);

        putInputs(o, random, in);

        const int16_t centreX = random.chance(50) ? int16_t{0} : random.range16(-0x500, 0x500);
        const int16_t centreY = random.chance(50) ? int16_t{0} : random.range16(-0xF0, 0x30C);

        begin(o, *list, centreX, centreY);

        const reborn::test::OriginalResult result = o.image.callThis(kHudDraw, addressOf(o.image.bytesAt(kHud)));

        if (result.exception != 0)
        {
            ++skipped;
            continue;
        }

        scene::drawHud(*list, o.data, in, o.game.trigTables());
        ++modes[static_cast<size_t>(in.masterMode)];
        calls += o.calls.size();

        const std::string different = difference(o.calls, ourCalls(o, *list));

        if ((!different.empty() || list->dropped() != 0) && ++differences == 1)
        {
            first = "state " + std::to_string(i) + ", master mode " + std::to_string(in.masterMode) + ", " + different;
        }
    }

    MESSAGE(calls, " calls of the driver compared; states by the master mode: ", modes[0], " ", modes[1], " ", modes[2],
            " ", modes[3], " ", modes[4], " ", modes[5], "; ", differences, " differ, ", skipped,
            " skipped (a fault in the original)");
    CHECK(skipped == 0);
    CHECK_MESSAGE(differences == 0, first);
}

TEST_CASE("hud original: the helmet's sight as the cockpit view draws it, random states")
{
    if (!available())
    {
        return;
    }

    Original& o = original();
    const auto list = std::make_unique<scene::OverlayList>();
    Random random;

    // The view: a subject, no item of the cockpit shown, no padlock.
    o.put(kViewSubject, addressOf(o.subject.data()));
    o.put(kShownItems, uint32_t{0});
    o.put(kPadlockTarget, uint32_t{0});
    o.put(kCockpitState, uint8_t{0});
    o.put(kCockpitShake, uint16_t{0});

    size_t drawn = 0;
    size_t differences = 0;
    std::string first;

    for (int i = 0; i < 60000; ++i)
    {
        scene::HudInputs in = randomInputs(random);

        if (random.chance(80))
        {
            in.masterMode = scene::kHudModeHelmet;
        }

        putInputs(o, random, in);

        const int16_t offsetX = random.range16(-0x500, 0x500);
        const int16_t offsetY = random.range16(-0xF0, 0x30C);

        o.put(kPictureOffset, offsetX);
        o.put(kPictureOffset + 2, offsetY);
        begin(o, *list, 0, 0);

        const reborn::test::OriginalResult result =
            o.image.callThis(kDrawCockpitView, addressOf(o.image.bytesAt(kCockpitView)));

        list->setCentre(offsetX, offsetY);
        scene::drawHelmetSight(*list, o.data, in);
        drawn += o.calls.empty() ? 0 : 1;

        std::string different = difference(o.calls, ourCalls(o, *list));

        if (result.exception != 0)
        {
            different = "a fault in the original " + std::to_string(result.exception);
        }

        if (!different.empty() && ++differences == 1)
        {
            first = "state " + std::to_string(i) + ": " + different;
        }
    }

    MESSAGE(drawn, " states with the sight drawn, ", differences, " differ");
    CHECK(drawn > 10000);
    CHECK_MESSAGE(differences == 0, first);
}
