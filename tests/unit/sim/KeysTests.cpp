// sim's keys without the game: the key handler's effects (the modifiers, the game's commands, the cockpit's keys, the
// aircraft's commands), the pilot's controls each step (the keyboard's, the trims, the buttons), the switches' moves,
// a track's records played at their clock and its end, the frame's end; every platform (.claude/docs/sim.md "Tests").
#include "data/TrackSteps.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <array>
#include <cstdint>
#include <initializer_list>
#include <new>
#include <span>

using namespace reborn;
using namespace reborn::sim;

namespace
{
GameData& emptyGame()
{
    static GameData& game = *new GameData(); // (large: on the heap)

    return game;
}

// A world of nothing whose player is placed (on the ground, alive) unless asked otherwise.
World& freshWorld(bool placed = true)
{
    static World* world = nullptr;

    if (world != nullptr)
    {
        world->~World();
        world = new (world) World(emptyGame());
    }
    else
    {
        world = new World(emptyGame());
    }

    world->version = data::MissionVersion::FM10;
    world->clock = 1000;
    world->playerPlaced = placed;
    world->player.health = 1;
    world->player.regime = PlayerAircraft::kRegimeGround;

    return *world;
}

constexpr uint8_t up(uint8_t key)
{
    return static_cast<uint8_t>(key | kKeyReleased);
}

void press(World& world, uint8_t key)
{
    world.handleKey(key);
}

void tap(World& world, uint8_t key)
{
    world.handleKey(key);
    world.handleKey(up(key));
}

constexpr std::array<int16_t, 7> kTravel{64, 32, 16, 8, 4, 2, 1};
} // namespace

TEST_CASE("keys: Escape and Ctrl+Q end the flight; Escape only while the player may command")
{
    World& world = freshWorld();

    press(world, kKeyEscape);
    CHECK(world.flightEnd == kFlightQuit);

    World& unplaced = freshWorld(false);

    press(unplaced, kKeyEscape);
    CHECK(unplaced.flightEnd == kFlightOn);
    press(unplaced, kKeyAlt);
    CHECK(unplaced.keys.modifiers == kModCtrl);
    press(unplaced, kKeyQ);
    CHECK(unplaced.flightEnd == kFlightQuit);
    CHECK(unplaced.keys.modifiers == 0);

    World& dead = freshWorld();

    dead.player.health = 0;
    press(dead, kKeyEscape);
    CHECK(dead.flightEnd == kFlightOn);
}

TEST_CASE("keys: the modifiers; the trim keys dropped when none is held; the right Shift swallows a release")
{
    World& world = freshWorld();

    press(world, kKeyCtrl);
    press(world, kKeyLeftShift);
    CHECK(world.keys.modifiers == (kModCtrl | kModLeftShift));
    press(world, kKeySemicolon);
    press(world, kKeyZ);
    CHECK(world.input.heldTrims == (kTrimPitchPlus | kTrimRudderPlus));
    press(world, up(kKeyCtrl));
    CHECK(world.input.heldTrims == (kTrimPitchPlus | kTrimRudderPlus)); // the left Shift is still held
    press(world, up(kKeyLeftShift));
    CHECK(world.keys.modifiers == 0);
    press(world, kKeyExtended6A);
    press(world, up(kKeyExtended75)); // either of the two lets the bit go: no modifier left, the trim keys dropped
    CHECK(world.input.heldTrims == 0);

    press(world, kKeyRightShift);
    press(world, up(kKeyRightShift));
    CHECK(world.keys.modifiers == kModSwallow);
    press(world, kKeySpace);
    press(world, up(kKeySpace)); // swallowed: the fire button stays held
    CHECK(world.input.buttons == kButtonFire);
    CHECK(world.keys.modifiers == 0);
    press(world, up(kKeySpace));
    CHECK(world.input.buttons == 0);
}

TEST_CASE("keys: the master modes, the buttons, the radar's zoom and the ground radar's step")
{
    World& world = freshWorld();

    press(world, kKey1 + 3);
    CHECK(world.keys.masterMode == kMasterGround);
    CHECK(world.input.buttons == kButtonMasterMode);
    tap(world, kKeyTab);
    press(world, kKey0);
    press(world, kKeyGrave);
    press(world, kKeyComma);
    press(world, kKeySlash);
    CHECK(world.input.buttons ==
          (kButtonMasterMode | kButtonNext | kButtonContact | kButtonCursorLeft | kButtonCursorRight));
    press(world, kKeyApostrophe);
    CHECK(world.input.buttons == (kButtonMasterMode | kButtonNext | kButtonContact));
    press(world, up(kKeyCapsLock));
    CHECK(world.input.buttons == (kButtonMasterMode | kButtonContact));

    press(world, kKeyMinus);
    press(world, kKeyMinus);
    CHECK(world.keys.radarZoom == 2);

    FireControl& fireControl = world.player.fireControl;

    fireControl.flags = FireControl::kRadarSearching;
    fireControl.cursorX = 77;
    press(world, kKeyMinus);
    press(world, kKeyMinus);
    press(world, kKeyMinus);
    CHECK(fireControl.groundStep == 2); // held to 0..2
    CHECK(fireControl.cursorX == 0);    // at the step 2 of the ground mode
    CHECK(world.keys.radarZoom == 2);
    press(world, kKeyEquals);
    press(world, kKeyEquals);
    press(world, kKeyEquals);
    CHECK(fireControl.groundStep == 0);
}

TEST_CASE("keys: S stops the clock or goes back to the normal speed; Ctrl+A accelerates it")
{
    World& world = freshWorld();

    world.frameClock.speed = 1;
    world.handleKey(kKeyS);
    CHECK(world.frameClock.speed == 0);
    world.handleKey(kKeyS);
    CHECK(world.frameClock.speed == 1);
    world.handleKey(kKeyCtrl);
    world.handleKey(kKeyA);
    world.handleKey(kKeyA);
    CHECK(world.frameClock.speed == 4);
    world.handleKey(kKeyS); // with Ctrl: the sound, not the pause
    CHECK(world.frameClock.speed == 4);
    world.handleKey(static_cast<uint8_t>(kKeyCtrl | kKeyReleased));
    world.handleKey(kKeyS); // any speed but 1: back to the normal speed
    CHECK(world.frameClock.speed == 1);
}

TEST_CASE("keys: the throttle's detents")
{
    World& world = freshWorld();
    const int16_t ups[] = {0x333, 0xDE8, 0xEA6, 0x1000, 0x1000};

    for (const int16_t expected : ups)
    {
        press(world, kKeyPageUp);
        CHECK(world.input.throttle == expected);
    }

    const int16_t downs[] = {0xEA6, 0xDE8, 0x333, 0, 0};

    for (const int16_t expected : downs)
    {
        press(world, kKeyPageDown);
        CHECK(world.input.throttle == expected);
    }

    world.input.throttle = 0x900;
    press(world, kKeyPageUp);
    CHECK(world.input.throttle == 0xDE8);
    world.input.throttle = 0x900;
    press(world, kKeyPageDown);
    CHECK(world.input.throttle == 0x333);
}

TEST_CASE("controls: the stick keys' growing pitch step, the roll and rudder around the trims, the throttle keys")
{
    World& world = freshWorld();
    PlayerInput& input = world.input;

    CHECK(input.pitchStep == 4); // before the first reading
    input.updateTrims();
    CHECK(input.pitchStep == 8);
    press(world, kKeyDown);

    const int16_t pitches[] = {-8, -17, -28, -42, -60};
    const int16_t steps[] = {9, 11, 14, 18, 23};

    for (size_t i = 0; i < 5; ++i)
    {
        input.updateTrims();
        CHECK(input.pitch == pitches[i]);
        CHECK(input.pitchStep == steps[i]);
    }

    for (int i = 0; i < 40; ++i)
    {
        input.updateTrims();
    }

    CHECK(input.pitch == -0x1000);
    CHECK(input.pitchStep == 0xFA);
    press(world, up(kKeyDown));
    input.updateTrims();
    CHECK(input.pitch == -0x1000); // the pitch stays where the keys left it
    CHECK(input.pitchStep == 8);

    input.trimRoll = 0x100;
    input.roll = 0x100;
    press(world, kKeyLeft);
    input.updateTrims();
    CHECK(input.roll == 0x180);
    press(world, up(kKeyLeft));
    input.updateTrims();
    CHECK(input.roll == 0x100); // back onto the trim at once
    input.roll = 0x1200;
    input.trimRoll = 0;
    input.updateTrims();
    CHECK(input.roll == 0x200); // beyond 0x1000 from the trim: by 0x1000

    press(world, kKeyX);
    input.updateTrims();
    input.updateTrims();
    CHECK(input.rudder == -0x100);
    press(world, up(kKeyX));
    input.updateTrims();
    CHECK(input.rudder == 0);

    press(world, kKeyNumPlus);
    input.updateTrims();
    CHECK(input.throttle == 0x20);
    press(world, up(kKeyNumPlus));
    press(world, kKeyNumMinus);
    input.updateTrims();
    input.updateTrims();
    CHECK(input.throttle == 0);
}

TEST_CASE("controls: the trim keys with Ctrl, held to 0x800; Ctrl+T and Ctrl+C clear the trims")
{
    World& world = freshWorld();
    PlayerInput& input = world.input;

    press(world, kKeyCtrl);
    press(world, kKeyComma);
    press(world, kKeyPeriod);
    input.updateTrims();
    CHECK(input.trimRoll == 0x10);
    CHECK(input.trimPitch == -0x10);

    for (int i = 0; i < 200; ++i)
    {
        input.updateTrims();
    }

    CHECK(input.trimRoll == 0x800);
    CHECK(input.trimPitch == -0x800);
    press(world, up(kKeyComma));
    press(world, kKeyT);
    CHECK(input.trimRoll == 0);
    CHECK(input.trimPitch == 0);
    input.trimRudder = 5;
    press(world, kKeyC);
    CHECK(input.trimRudder == 0);

    // Without Ctrl the same keys are the radar's cursor.
    press(world, up(kKeyCtrl));
    CHECK(input.heldTrims == 0);
    press(world, kKeyPeriod);
    CHECK(input.buttons == kButtonCursorDown);
}

TEST_CASE("controls: the buttons that changed copied into the keys pressed since the last step")
{
    World& world = freshWorld();
    PlayerInput& input = world.input;

    press(world, kKeySpace);
    input.updateTrims();
    CHECK(input.keys == kButtonFire);
    input.keys = 0; // a reader handled it
    input.updateTrims();
    CHECK(input.keys == 0); // not again while it is held
    press(world, up(kKeySpace));
    input.updateTrims();
    CHECK(input.keys == 0);
}

TEST_CASE("switches: the parts' travel by the clock's ticks, a reset when the clock goes back or too far")
{
    Switches switches;

    switches.reset(Switches::kGear, 100, kTravel);
    CHECK(switches.travel[0] == 64);
    switches.toggle(Switches::kFlaps, 110, kTravel); // nothing moving: only the clock taken
    CHECK(switches.on == (Switches::kGear | Switches::kFlaps));
    CHECK(switches.moving == (Switches::kFlaps | Switches::kChanged));
    CHECK(switches.clock == 110);
    switches.advance(110, kTravel);
    CHECK(switches.travel[1] == 0);
    switches.advance(130, kTravel);
    CHECK(switches.travel[1] == 20);
    switches.advance(150, kTravel);
    CHECK(switches.travel[1] == 32); // at its whole travel it stops
    CHECK(switches.moving == Switches::kChanged);
    CHECK(switches.clock == 150);

    switches.toggle(Switches::kGear | Switches::kWheelBrakes, 150, kTravel);
    CHECK(switches.on == (Switches::kFlaps | Switches::kWheelBrakes));
    switches.advance(200, kTravel);
    CHECK(switches.travel[0] == 14);
    switches.advance(300, kTravel); // more than 0x50 ticks: every part where it goes, the wheel brakes dropped
    CHECK(switches.on == Switches::kFlaps);
    CHECK(switches.moving == 0);
    CHECK(switches.travel[0] == 0);
    CHECK(switches.travel[1] == 32);
    CHECK(switches.clock == 300);

    switches.set(Switches::kAirbrake, 300, kTravel);
    switches.clear(Switches::kFlaps, 300, kTravel);
    CHECK(switches.on == Switches::kAirbrake);
    CHECK(switches.moving == (Switches::kAirbrake | Switches::kFlaps | Switches::kChanged));
    switches.advance(290, kTravel); // the clock gone back: a reset
    CHECK(switches.moving == 0);
    CHECK(switches.travel[2] == 16);
    CHECK(switches.travel[1] == 0);

    switches.set(Switches::kRefuel, 290, kTravel); // no travel: no part moving
    CHECK(switches.moving == 0);
    CHECK((switches.on & Switches::kRefuel) != 0);
}

TEST_CASE("commands: the flaps, the air brake and the wheel brakes; Shift and Ctrl only one way; the hydraulics")
{
    World& world = freshWorld();
    PlayerAircraft& player = world.player;

    press(world, kKeyF);
    CHECK(player.switches.on == Switches::kFlaps);
    CHECK(player.switches.moving == (Switches::kFlaps | Switches::kChanged));
    CHECK(player.switches.clock == 1000);
    press(world, kKeyLeftShift);
    press(world, kKeyF); // with a Shift only while the flaps are up
    CHECK(player.switches.on == Switches::kFlaps);
    press(world, up(kKeyLeftShift));
    press(world, kKeyCtrl);
    press(world, kKeyB); // with Ctrl only while the air brake is out
    CHECK((player.switches.on & Switches::kAirbrake) == 0);
    press(world, kKeyF);
    CHECK((player.switches.on & Switches::kFlaps) == 0);
    press(world, up(kKeyCtrl));

    press(world, kKeyW);
    CHECK((player.switches.on & Switches::kWheelBrakes) != 0);
    CHECK(player.wheelBrake == 0x800);
    press(world, up(kKeyW));
    CHECK((player.switches.on & Switches::kWheelBrakes) == 0);
    CHECK(player.wheelBrake == 0);
    press(world, kKeyL);
    CHECK((player.switches.on & Switches::kRefuel) != 0);
    press(world, up(kKeyL));
    CHECK((player.switches.on & Switches::kRefuel) == 0);

    player.failures = kFailHydraulics;
    press(world, kKeyB);
    CHECK((player.switches.on & Switches::kAirbrake) == 0);
}

TEST_CASE("commands: the autopilot's two holds, each released by its key, neither while the other runs")
{
    World& world = freshWorld();
    PlayerAircraft& player = world.player;

    press(world, kKeyH);
    CHECK(player.lamps == kLampAltitudeHold);
    CHECK(player.autopilot.active == Autopilot::kEngage);
    press(world, kKeyA);
    CHECK(player.lamps == kLampAltitudeHold);
    press(world, kKeyH);
    CHECK(player.lamps == 0);
    CHECK(player.autopilot.active == Autopilot::kRelease);
    press(world, kKeyA);
    CHECK(player.lamps == kLampAuto);
    CHECK(player.autopilot.active == Autopilot::kEngage);
    press(world, kKeyH);
    CHECK(player.lamps == kLampAuto);
}

TEST_CASE("commands: the gear only in the air, down only slow enough; the drag chute once on the ground")
{
    World& world = freshWorld();
    PlayerAircraft& player = world.player;

    player.switches.on = Switches::kGear;
    press(world, kKeyG);
    CHECK(player.switches.on == Switches::kGear); // on the wheels nothing

    player.regime = PlayerAircraft::kRegimeFlight;
    press(world, kKeyG);
    CHECK(player.switches.on == 0);
    player.qScaled = 0x708;
    press(world, kKeyG);
    CHECK(player.switches.on == 0); // too fast to lower it
    player.qScaled = 0x707;
    world.keys.masterMode = kMasterLongRange;
    press(world, kKeyG);
    CHECK(player.switches.on == Switches::kGear);
    CHECK((player.cockpit & kCockpitReload) != 0);
    CHECK(world.keys.masterMode == kMasterNavigation);

    player.regime = PlayerAircraft::kRegimeGround;
    player.speed = 0x32;
    press(world, kKeyP);
    CHECK((player.switches.on & Switches::kChute) == 0); // not rolling fast enough
    player.speed = 0x33;
    press(world, kKeyP);
    CHECK((player.switches.on & Switches::kChute) != 0);
    press(world, kKeyP);
    CHECK((player.switches.on & Switches::kChute) != 0); // once
}

TEST_CASE("commands: ejected, the controls cleared but the throttle, no command any more")
{
    World& world = freshWorld();
    PlayerInput& input = world.input;

    input.pitch = 100;
    input.throttle = 0x800;
    input.trimRoll = 7;
    press(world, kKeyCtrl);
    press(world, kKeyE);
    CHECK((world.player.cockpit & kCockpitEjected) != 0);
    CHECK(world.flightEnd == kFlightEjected);
    CHECK(input.pitch == 0);
    CHECK(input.trimRoll == 0);
    CHECK(input.throttle == 0x800);
    press(world, up(kKeyCtrl));
    press(world, kKeyEscape); // the player may not command any more
    CHECK(world.flightEnd == kFlightEjected);
    world.player.command(world, kKeyF);
    CHECK(world.player.switches.on == 0);
}

TEST_CASE("frame: its end keeps the quit and a track's end, clears any other code")
{
    World& world = freshWorld();

    world.flightEnd = kFlightCrashed;
    CHECK_FALSE(world.endFrame());
    CHECK(world.flightEnd == kFlightOn);
    world.flightEnd = kFlightMissionDone;
    CHECK_FALSE(world.endFrame());
    world.flightEnd = kFlightQuit;
    CHECK(world.endFrame());
    world.flightEnd = kFlightTrackEnded;
    CHECK(world.endFrame());
}

TEST_CASE("track: the records at their clock, their keys and controls, the flight ended at the last one")
{
    // Step bytes 1; a record of the controls (pitch 5, throttle 9, the look azimuth 3) and the key F; 0 steps; a record
    // of the key Escape let go; 2 steps; the last record, the key H; nothing after it.
    const uint8_t bytes[] = {1, 0xE1, 0x21, 0x64, 5, 0, 9, 0, 3, 0, 0, 0x61, up(kKeyEscape), 2, 0x61, 0x23};
    data::TrackSteps steps;

    REQUIRE(steps.open(bytes, 0) == data::TrackError::None);

    World& world = freshWorld();

    world.track.begin(steps, world.clock);
    CHECK(world.track.playing());
    world.input.trimPitch = 0x40;

    REQUIRE(world.step()); // step 0: no record
    CHECK(world.input.pitch == 0);
    CHECK(world.input.pitchStep == 4); // a track played reads no keyboard
    CHECK(world.input.trimPitch == 0x40);
    REQUIRE(world.step()); // step 1: two records
    CHECK(world.track.recordsRead() == 2);
    CHECK(world.player.switches.on == Switches::kFlaps);
    CHECK(world.player.switches.clock == 1001);
    CHECK(world.input.pitch == 5);
    CHECK(world.input.throttle == 9);
    CHECK(world.input.lookAzimuth == 3);
    world.input.pitch = 77; // the track's controls every step
    REQUIRE(world.step());
    CHECK(world.input.pitch == 5);
    CHECK_FALSE(world.step()); // step 3: the last record, its key handled, the step not run
    CHECK(world.player.lamps == kLampAltitudeHold);
    CHECK(world.flightEnd == kFlightTrackEnded);
    CHECK(world.clock == 1003u);
    CHECK_FALSE(world.track.playing());
}

TEST_CASE("track written: the keys read before a step but the time's own, the controls at its start, played back")
{
    // A sink of the track's bytes.
    class Bytes final : public data::TraceSink
    {
    public:
        bool write(std::span<const uint8_t> bytes) override
        {
            for (const uint8_t b : bytes)
            {
                data[size++] = b;
            }

            return true;
        }

        std::array<uint8_t, 256> data{};
        size_t size = 0;
    };

    static Bytes bytes;

    bytes.size = 0;

    data::TrackStepWriter writer;

    writer.begin(bytes);

    World& world = freshWorld();

    world.recorder = &writer;

    const auto give = [&world](std::initializer_list<uint8_t> keys)
    {
        for (const uint8_t key : keys)
        {
            world.keyQueue.push(key);
        }

        world.readKeys();
    };

    // Before step 0: S alone (the pause: not written, its let go written), F (the flaps).
    give({kKeyS, up(kKeyS), kKeyF, up(kKeyF)});
    REQUIRE(world.step());

    // Before step 1: Ctrl with A (the time accelerated: not written, its let go written), T (not written), S (the
    // sound key: written), then Page Up (the throttle's detent).
    give({kKeyCtrl, kKeyA, kKeyT, up(kKeyA), kKeyS, up(kKeyS), up(kKeyCtrl), kKeyPageUp, up(kKeyPageUp)});
    REQUIRE(world.step());
    REQUIRE(world.step());
    CHECK(world.input.throttle == 0x333);
    CHECK(world.player.switches.on == Switches::kFlaps);
    CHECK(writer.recordsWritten() == 2);
    CHECK(writer.stepsEnded() == 3);

    data::TrackSteps steps;

    REQUIRE(steps.open(std::span<const uint8_t>(bytes.data.data(), bytes.size), 0) == data::TrackError::None);

    data::TrackCursor cursor = steps.records();
    data::TrackRecord record;

    REQUIRE(cursor.next(record));
    CHECK(record.step == 0);
    REQUIRE(record.keyCount == 3);
    CHECK(record.keys[0] == up(kKeyS));
    CHECK(record.keys[1] == kKeyF);
    CHECK(record.keys[2] == up(kKeyF));
    CHECK(record.controlsMask == 0);
    REQUIRE(cursor.next(record));
    CHECK(record.step == 1);

    const std::array<uint8_t, 7> written{kKeyCtrl,     up(kKeyA),  kKeyS,         up(kKeyS),
                                         up(kKeyCtrl), kKeyPageUp, up(kKeyPageUp)};

    REQUIRE(record.keyCount == written.size());

    for (size_t i = 0; i < written.size(); ++i)
    {
        CHECK(record.keys[i] == written[i]);
    }

    CHECK(record.controlsMask == 0x20);
    CHECK(record.controls[5] == 0x333);
    CHECK_FALSE(cursor.next(record));

    // Played: the flaps at step 0, the throttle from step 1; the track ends in step 1, its last record's.
    World& played = freshWorld();

    played.track.begin(steps, played.clock);
    REQUIRE(played.step());
    CHECK(played.player.switches.on == Switches::kFlaps);
    CHECK(played.input.throttle == 0);
    CHECK_FALSE(played.step());
    CHECK(played.input.throttle == 0x333); // Page Up's own; the record's controls not given: the step does not run
    CHECK(played.flightEnd == kFlightTrackEnded);
}

TEST_CASE("track: a record of the controls without its written bits ends it after its keys")
{
    const uint8_t bytes[] = {0, 0x81, kKeyEscape, 0x04, 1, 0, 0, 0x61, 0x21};
    data::TrackSteps steps;

    REQUIRE(steps.open(bytes, 0) == data::TrackError::None);

    World& world = freshWorld();

    world.track.begin(steps, world.clock);
    CHECK_FALSE(world.step());
    CHECK(world.flightEnd == kFlightTrackEnded); // the Escape's quit, then the track's end
    CHECK(world.input.pitch == 0);
    CHECK(world.clock == 1000u);
}

TEST_CASE("window keys: the codes of the keys' places, the extended keys, the system's keys")
{
    WindowKeys keys;
    std::array<uint8_t, 2> codes{};
    const auto pressed = [&](uint16_t place) { return keys.pressed(place, codes) == 1 ? codes[0] : uint8_t{0}; };
    const auto released = [&](uint16_t place) { return keys.released(place, codes) == 1 ? codes[0] : uint8_t{0}; };
    constexpr uint16_t e = WindowKeys::kExtended;

    CHECK(pressed(0x1E) == kKeyA);
    CHECK(released(0x1E) == (kKeyA | kKeyReleased));
    CHECK(pressed(0x1E) == kKeyA); // the keyboard's repeat: pressed again
    CHECK(pressed(e | 0x48) == kKeyUp);
    CHECK(released(e | 0x48) == (kKeyUp | kKeyReleased));
    CHECK(pressed(e | 0x47) == kKeyHome);
    CHECK(pressed(e | 0x53) == kKeyDelete);
    CHECK(pressed(0x48) == kKeyNum8);        // the numpad's 8 is not the arrow
    CHECK(pressed(e | 0x1D) == kKeyAlt);     // the right Ctrl: the code of Alt
    CHECK(pressed(e | 0x45) == kKeyNumLock); // NumLock, as Pause
    CHECK(pressed(0x45) == kKeyNumLock);
    CHECK(pressed(e | 0x35) == kKeyNumSlash);
    CHECK(pressed(e | 0x1C) == kKeyF2); // the numpad's Enter: F2's code (bit 5 set)
    CHECK(pressed(0x1D) == kKeyCtrl);
    CHECK(pressed(0x44) == kKeyF10);
    CHECK(keys.released(0x44, codes) == 0); // F10 let go is the system's

    // The Alts and every key while one is held are the system's.
    CHECK(keys.pressed(0x38, codes) == 0);
    CHECK(keys.pressed(0x30, codes) == 0);
    CHECK(keys.released(0x30, codes) == 0);
    CHECK(keys.pressed(e | 0x38, codes) == 0);
    CHECK(keys.released(0x38, codes) == 0);
    CHECK(keys.pressed(0x30, codes) == 0); // the right Alt still held
    CHECK(keys.released(e | 0x38, codes) == 0);
    CHECK(pressed(0x30) == kKeyB);
}

TEST_CASE("window keys: the Shifts let go each, or both with the last")
{
    WindowKeys keys;
    std::array<uint8_t, 2> codes{};

    REQUIRE(keys.pressed(0x2A, codes) == 1);
    CHECK(codes[0] == kKeyLeftShift);
    REQUIRE(keys.pressed(0x36, codes) == 1);
    CHECK(codes[0] == kKeyRightShift);
    REQUIRE(keys.released(0x36, codes) == 1); // the left one still held: only its own
    CHECK(codes[0] == (kKeyRightShift | kKeyReleased));
    REQUIRE(keys.pressed(0x36, codes) == 1);
    REQUIRE(keys.released(0x2A, codes) == 1);
    CHECK(codes[0] == (kKeyLeftShift | kKeyReleased));
    REQUIRE(keys.released(0x36, codes) == 1);
    CHECK(codes[0] == (kKeyRightShift | kKeyReleased));
    CHECK(keys.released(0x36, codes) == 0); // nothing queued any more

    // A Shift pressed while an Alt is held is not queued; let go after the Alt, the other's let go is the last's.
    REQUIRE(keys.pressed(0x2A, codes) == 1);
    CHECK(keys.pressed(0x38, codes) == 0);
    CHECK(keys.pressed(0x36, codes) == 0);
    CHECK(keys.released(0x38, codes) == 0);
    CHECK(keys.released(0x2A, codes) == 1); // the right one held: the left one's own
    CHECK(codes[0] == (kKeyLeftShift | kKeyReleased));
    CHECK(keys.released(0x36, codes) == 0); // never queued
}

TEST_CASE("window keys: a script's key given as the window's comes back as its code")
{
    for (uint32_t code = 1; code < 0x80; ++code)
    {
        if ((code >= 0x5A && code < kKeyHome) || code > kKeyNumSlash || code == kKeyExtended6A ||
            code == kKeyExtended75)
        {
            continue; // codes no key's place gives
        }

        WindowKeys keys;
        std::array<uint8_t, 2> codes{};
        const uint8_t key = static_cast<uint8_t>(code);
        const size_t count = keys.pressed(windowScanCode(key), codes); // Alt's code as the right Ctrl

        CHECK((count == 1 && codes[0] == key));
    }
}

namespace
{
// The requests written since `from`, their sounds in order (kSoundKey for the sound key).
std::array<uint8_t, 8> requestsSince(const World& world, uint32_t from, size_t& count)
{
    std::array<uint8_t, 8> sounds{};

    count = 0;

    for (uint32_t i = from; i < world.sounds.written() && count < sounds.size(); ++i)
    {
        sounds[count++] = world.sounds.at(i).sound;
    }

    return sounds;
}
} // namespace

TEST_CASE("sound requests: Ctrl+S and the commands' sounds in their order; S alone pauses and asks nothing")
{
    World& world = freshWorld();
    PlayerAircraft& player = world.player;
    const uint32_t start = world.sounds.written();

    tap(world, kKeyS); // the pause, not the sound
    CHECK(world.sounds.written() == start);
    press(world, kKeyCtrl);
    tap(world, kKeyS);
    press(world, up(kKeyCtrl));
    press(world, kKeyF);
    press(world, kKeyB);
    player.speed = 0x33;
    press(world, kKeyP);
    player.regime = PlayerAircraft::kRegimeFlight;
    player.qScaled = 0x100;
    press(world, kKeyG); // down
    press(world, kKeyG); // up
    player.failures = kFailHydraulics;
    press(world, kKeyG); // down: no hydraulics needed
    press(world, kKeyG); // up: not without them
    press(world, kKeyF);

    size_t count = 0;
    const std::array<uint8_t, 8> sounds = requestsSince(world, start, count);

    REQUIRE(count == 7);
    CHECK(sounds[0] == SoundRequests::kSoundKey);
    CHECK(sounds[1] == kSoundFlaps);
    CHECK(sounds[2] == kSoundAirbrake);
    CHECK(sounds[3] == kSoundChute);
    CHECK(sounds[4] == kSoundGear);
    CHECK(sounds[5] == kSoundGear);
    CHECK(sounds[6] == kSoundGear);
    CHECK(world.sounds.at(start + 1).shift == 0);
}

TEST_CASE("sound requests: the latest 64 kept, the count of all written")
{
    SoundRequests requests;

    for (uint32_t i = 0; i < 100; ++i)
    {
        requests.queue(static_cast<uint8_t>(i % 17), static_cast<uint8_t>(i % 3));
    }

    CHECK(requests.written() == 100);
    CHECK(requests.at(99).sound == 99 % 17);
    CHECK(requests.at(99).shift == 99 % 3);
    CHECK(requests.at(36).sound == 36 % 17);
}

TEST_CASE("warnings: set with their steps, counted down, the master's kept, M clears them all")
{
    Warnings warnings;

    warnings.set(Warnings::kCaution, 2);
    warnings.set(Warnings::kLaunch, 3);
    warnings.set(Warnings::kMaster, Warnings::kMasterSteps);
    CHECK(warnings.bits == 0x16);
    warnings.set(0, 5); // no warning 0
    warnings.set(5, 5); // nor 5
    CHECK(warnings.bits == 0x16);
    warnings.countDown();
    CHECK(warnings.bits == 0x16);
    warnings.countDown();
    CHECK(warnings.bits == 0x12); // the caution's two steps run out
    warnings.countDown();
    CHECK(warnings.bits == 0x02); // the launch's three

    for (int i = 0; i < 100; ++i)
    {
        warnings.countDown();
    }

    CHECK(warnings.bits == 0x02); // the master stays
    warnings.set(Warnings::kLocked, 0x30);
    CHECK(warnings.steps[1] == 0x30);

    World& world = freshWorld();

    world.player.warnings.set(Warnings::kCaution, 0x10);
    world.player.warnings.set(Warnings::kMaster, 1);
    press(world, kKeyM);
    CHECK(world.player.warnings.bits == 0);
    CHECK(world.player.warnings.steps[0] == 0);
}
