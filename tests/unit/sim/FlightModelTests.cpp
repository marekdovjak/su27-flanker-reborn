// sim's flight model without the game, on values worked out by hand: the atmosphere's Mach number and density, the
// wind's bands, the engines' steps, the controls' limits and the autopilot's release; every platform
// (.claude/docs/flight-model.md "Tests"). The original's own routines are compared in tests/unit/fsimcode/.
#include "sim/Atmosphere.h"
#include "sim/Engines.h"
#include "sim/World.h"

#include "unit/Test.h"

#include <new>

using namespace reborn;
using namespace reborn::sim;

namespace
{
data::WeatherRecord standardAir()
{
    data::WeatherRecord air{};

    air.density = 0x4000;
    air.soundSpeed = 0x4000;
    air.fuelScale = 0x4000;
    air.thrustScale = 0x4000;

    return air;
}

GameData& emptyGame()
{
    static GameData& game = *new GameData(); // (large: on the heap)

    return game;
}

World& freshWorld()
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

    return *world;
}
} // namespace

TEST_CASE("flight model: the Mach number and the density by the altitude")
{
    const data::WeatherRecord air = standardAir();

    // At the ground the speed of sound is 680 units a step: 340 is Mach 0.5; the density 4095 of 4096.
    const AirData low = airAt(air, 1, 340);

    CHECK(low.mach == 0x800);
    CHECK(low.density == 4095);

    // From 11 km on the speed of sound is 565: there 565 is Mach 1; the density (14000 << 12) / 36000.
    const AirData high = airAt(air, 11000, 565);

    CHECK(high.mach == 0x1000);
    CHECK(high.density == 1592);
    CHECK(airAt(air, 20000, 565).mach == 0x1000);
}

TEST_CASE("flight model: the turbulence and the wind by the height's bands")
{
    data::WeatherRecord air = standardAir();

    air.turbulenceLow = 3;
    air.turbulenceMid = 5;
    air.turbulenceHigh = 7;
    air.windHighX = 40;
    air.windHighZ = -20;

    const Wind top = windAt(air, 0x50000);

    CHECK(top.turbulence == 0);
    CHECK(top.wind.x == 40);
    CHECK(top.wind.z == -20);
    CHECK(windAt(air, 0x41000).turbulence == 7);
    CHECK(windAt(air, 0x20000).turbulence == 0);
    CHECK(windAt(air, 0x12000).turbulence == 5);
    CHECK(windAt(air, 0x400).turbulence == 3);
    CHECK(windAt(air, 0x1000).turbulence == 0);
}

TEST_CASE("flight model: an engine runs up from rest, burns out, restarts")
{
    data::FlightModelTables tables{};

    tables.deadEngineDrag = 0x3D;

    Engines engines;

    engines.start(tables);
    engines.reset();
    engines.fuel = 0x400000;

    uint32_t lamps = 0;
    Engines::Inputs idle;

    idle.throttle = 83;
    idle.approachDistance = 0;

    // From rest at idle: a 32nd of the way to the idle rpm, the temperature from it.
    engines.step(0, idle, lamps);
    CHECK(engines.rpm[0] == 84);
    CHECK(engines.temperature[0] == -334);
    CHECK(engines.thrust[0] == 0);
    CHECK(engines.drag[0] == 0x3D); // no thrust: the engine's drag
    CHECK(engines.state[0] == EngineState::Running);

    // Burning: 2 degrees a step; at 900 it burns out, its drag doubled, its afterburner's lamp off.
    engines.state[1] = EngineState::Burning;
    engines.temperature[1] = 898;
    engines.rpm[1] = 0x1000;
    lamps = kLampAfterburnerRight | kLampAfterburnerLeft;
    engines.step(1, idle, lamps);
    CHECK(engines.state[1] == EngineState::Stopped);
    CHECK(engines.burnt[1] == 1);
    CHECK(engines.thrust[1] == 0);
    CHECK(engines.drag[1] == 2 * 0x3D);
    CHECK(lamps == kLampAfterburnerLeft);

    // Stopped and still: it restarts with fuel unless burnt out.
    engines.spinning = {0, 0};
    engines.state[0] = EngineState::Stopped;
    engines.step(0, idle, lamps);
    CHECK(engines.state[0] == EngineState::Running);
    engines.step(1, idle, lamps);
    CHECK(engines.state[1] == EngineState::Stopped);
}

TEST_CASE("flight model: the controls' limits, the autopilot's release")
{
    World& world = freshWorld();
    PlayerAircraft& player = world.player;

    player.autopilot.reset();

    PlayerInput input;

    input.pitch = 0x900;
    input.roll = -0x1100;
    input.rudder = 0x1300;
    input.throttle = 0x1000;
    player.controls.update(player, input, world.game.trigTables());
    CHECK(player.controls.pitch == 0x800);
    CHECK(input.pitch == 0x800); // the pilot's own pitch held too
    CHECK(player.controls.roll == -0x1000);
    CHECK(player.controls.rudder == 0x11F8);
    CHECK(player.controls.throttle == 0x1000);

    // An engine failed: military power at most.
    player.failures = kFailLeftEngine;
    player.controls.update(player, input, world.game.trigTables());
    CHECK(player.controls.throttle == 0xDE8);
    player.failures = 0;

    // Released: the roll and rudder trims at once, the pitch trim 3 a step back to 0, then off below 0x30.
    player.autopilot.active = Autopilot::kRelease;
    player.autopilot.trimPitch = 0x100;
    player.autopilot.trimRoll = 0x200;
    player.controls.update(player, input, world.game.trigTables());
    CHECK(player.autopilot.trimPitch == 0xFD);
    CHECK(player.autopilot.trimRoll == 0);
    CHECK(player.autopilot.active == Autopilot::kRelease);
    player.autopilot.trimPitch = -0x2F;
    player.controls.update(player, input, world.game.trigTables());
    CHECK(player.autopilot.trimPitch == 0);
    CHECK(player.autopilot.active == 0);
}

TEST_CASE("flight model: the limits by the Mach number, from the drag row's, corrected from their own")
{
    GameData& game = *new GameData(); // (large: on the heap)
    data::FlightModelTables& t = game.tables.flight;

    t.emptyMass = 16000 << 12;

    // The Mach number falls between the drag's second row and the limits' first and second.
    t.dragRows[0].mach = 0;
    t.dragRows[1].mach = 0x400;
    t.limitRows[0] = {0, 100, 0x1000, 1000, 0x2000};

    for (size_t i = 2; i < t.dragRows.size(); ++i)
    {
        t.dragRows[i].mach = 0x40000000;
    }

    for (size_t i = 1; i < t.limitRows.size(); ++i)
    {
        t.limitRows[i].mach = 0x40000000;
    }

    for (const bool corrected : {false, true})
    {
        CAPTURE(corrected);

        World& world = *new World(game);

        world.atmosphere = standardAir();
        world.corrections = {corrected ? static_cast<uint32_t>(data::Correction::AlphaLimit) : 0u};

        PlayerAircraft& player = world.player;

        player.health = 0; // (no regime's step: the tables' part alone)
        player.mass = 16000;
        player.massFine = 16000 << 12;
        player.speedFine = 300 << 14;
        player.pose.axes = core::fixed::identityAxes();
        player.pose.position = {0, 32000, 0};
        player.slowStepIn = 0;
        player.step(world);

        const int32_t mach = player.mach;

        REQUIRE(mach > 0x400);

        const int32_t above = corrected ? mach : mach - 0x400;

        CHECK(player.aero.rollGain == 100 + above);
        CHECK(player.aero.alphaLimit == 1000 + 2 * above);
        delete &world;
    }

    delete &game;
}
