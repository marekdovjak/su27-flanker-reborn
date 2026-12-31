// core's random generators (src/core/Random.h) on the start of known sequences; every platform. Against the original's
// own routines: RandomPoseOriginalTests.cpp (Windows x86, with the game).
#include "core/Random.h"

#include "unit/Test.h"

#include <cstdint>

using namespace reborn::core;
using namespace reborn::core::random;

static_assert(nextState(0) == 1);
static_assert(nextState(1) == 0x015A4E36u);

TEST_CASE("random: the step, from 0 and around the wrap")
{
    const uint32_t expected[] = {0x1u, 0x15A4E36u, 0x8082A52Fu, 0xAAE684BCu, 0x442C2EDu};
    uint32_t state = 0;

    for (const uint32_t value : expected)
    {
        state = nextState(state);
        CHECK(state == value);
    }

    CHECK(nextState(0xFFFFFFFFu) == 0xFEA5B1CCu); // -0x15A4E35 + 1
}

TEST_CASE("random: the simulation's draw in a range")
{
    SimRandom random(12345);

    // The state after each step and the number drawn, the range's low 16 bits only (0x10000 is 0, -1 is 0xFFFF).
    const int32_t ranges[] = {100, 100, 0x10000, 0xFFFF, 1, 7, 0x12345, -1};
    const uint32_t states[] = {0x3BC559CEu, 0xE1A45BA7u, 0xAAA9DB94u, 0xDC198DA5u,
                               0xCB74992Au, 0xA89281B3u, 0xD5C76410u, 0x40649751u};
    const int32_t draws[] = {46, 76, 0, 47153, 0, 2, 6050, 32967};

    for (int i = 0; i < 8; ++i)
    {
        CHECK(random.draw(ranges[i]) == draws[i]);
        CHECK(random.state() == states[i]);
    }

    // Every draw stays below its range.
    random.seed(0xDEADBEEFu);

    bool inside = true;

    for (int i = 0; i < 10000; ++i)
    {
        const int32_t range = 1 + i % 300;
        const int32_t value = random.draw(range);

        inside = inside && value >= 0 && value < range;
    }

    CHECK(inside);
}

TEST_CASE("random: the clouds' generator returns its new state")
{
    CloudRandom clouds;

    CHECK(clouds.next() == 1u);
    CHECK(clouds.next() == 0x15A4E36u);
    CHECK(clouds.state() == 0x15A4E36u);
    clouds.seed(0xFFFFFFFFu);
    CHECK(clouds.next() == 0xFEA5B1CCu);

    // The same step as the simulation's, on a state of its own.
    SimRandom sim(77);
    CloudRandom other(77);

    sim.draw(5);
    CHECK(other.next() == sim.state());
}
