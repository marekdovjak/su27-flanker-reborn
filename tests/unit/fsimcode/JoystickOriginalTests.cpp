// sim's joystick against the original's own routines, run from the player's FSIM.LBB (Windows x86, with the game folder
// given to CMake as REBORN_GAME_DIR; without it the cases say so and pass): an axis's deflection over random axes and
// readings, the joystick's reader each step through the original's step of the controls (the trims, the reader, the
// buttons copied) with its joystick answered by this test, the centring (.claude/docs/sim.md "The joystick", "Tests").
#include "sim/Input.h"
#include "sim/Joystick.h"
#include "unit/fsimcode/OriginalImage.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <string>

using namespace reborn;
using reborn::test::OriginalImage;

namespace
{
// SCE 1.5's routines and globals.
constexpr uint32_t kDeflection = 0x4111E0;     // cdecl (axis, reading): the value in ax
constexpr uint32_t kJoystickReader = 0x411280; // stdcall, no arguments
constexpr uint32_t kCentre = 0x4115E0;         // stdcall, no arguments
constexpr uint32_t kUpdateTrims = 0x411620;    // stdcall, no arguments: the trims, the reader, the buttons copied
constexpr uint32_t kJoyFlags = 0x4623F0;       // the joystick's flags (0: none)
constexpr uint32_t kJoyGetPosEx = 0x4623F4;    // its reading's function
constexpr uint32_t kControls = 0x462A30;       // the keys, buttons, pitch, roll, rudder, throttle, trims, held keys
constexpr uint32_t kReader = 0x462A48;         // the controls' reader
constexpr uint32_t kJoystickButtons = 0x462A54;
constexpr uint32_t kButtonsCopied = 0x462A58;
constexpr uint32_t kCalibration = 0x47E930; // the calibration as the reader keeps it

constexpr uint32_t kReturnX = 0x1, kReturnY = 0x2, kReturnZ = 0x4, kReturnR = 0x8, kReturnButtons = 0x80,
                   kReturnRaw = 0x100;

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

private:
    uint32_t state_ = 0x7C3A91E5u;
};

uint32_t addressOf(const void* p)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p));
}

OriginalImage* original()
{
    static OriginalImage image;
    static bool tried = false;
    static bool loaded = false;

    if (!tried)
    {
        tried = true;

        const std::string folder = reborn::test::gameFolder();

        loaded = !folder.empty() && image.load(folder + "/FSIM.LBB");
    }

    return loaded ? &image : nullptr;
}

template <typename T>
void put(OriginalImage& image, uint32_t place, T value)
{
    std::memcpy(image.bytesAt(place), &value, sizeof(T));
}

template <typename T>
T get(OriginalImage& image, uint32_t place)
{
    T value{};

    std::memcpy(&value, image.bytesAt(place), sizeof(T));

    return value;
}

// The joystick the original reads: this test's readings, given as joyGetPosEx gives its raw data.
sim::JoystickReading given;

uint32_t __stdcall givenPosition(uint32_t /*id*/, uint8_t* info)
{
    const uint32_t x = static_cast<uint16_t>(given.x);
    const uint32_t y = static_cast<uint16_t>(given.y);
    const uint32_t z = static_cast<uint16_t>(given.throttle);
    const uint32_t r = static_cast<uint16_t>(given.rudder);
    const uint32_t buttons = given.buttons;

    std::memcpy(info + 0x8, &x, 4);
    std::memcpy(info + 0xC, &y, 4);
    std::memcpy(info + 0x10, &z, 4);
    std::memcpy(info + 0x14, &r, 4);
    std::memcpy(info + 0x20, &buttons, 4);

    return 0;
}

int16_t randomReading(Random& random)
{
    const uint32_t kind = random.next() % 4;

    return kind == 0   ? static_cast<int16_t>(random.next())
           : kind == 1 ? static_cast<int16_t>(random.range(0, 255))
                       : static_cast<int16_t>(random.range(0, 0x3FFF));
}

data::JoystickAxisCalibration randomAxis(Random& random)
{
    if (random.next() % 4 == 0)
    {
        return {static_cast<int16_t>(random.next()), static_cast<int16_t>(random.range(-50, 300)),
                static_cast<int16_t>(random.next()), static_cast<int16_t>(random.next())};
    }

    const int16_t most = random.next() % 2 == 0 ? int16_t{255} : int16_t{0x3FFF};
    const int16_t centre = static_cast<int16_t>(random.range(most / 4, most - most / 4));

    return {centre, static_cast<int16_t>(random.next() % 3 == 0 ? random.range(0, 40) : 0),
            static_cast<int16_t>(random.range(0, centre)), static_cast<int16_t>(random.range(centre, most))};
}

data::JoystickCalibration randomCalibration(Random& random)
{
    data::JoystickCalibration c = data::defaultJoystickCalibration();

    c.axes = static_cast<uint8_t>(random.next() & 0xF);

    for (uint16_t& buttons : c.buttons)
    {
        buttons = static_cast<uint16_t>(random.next() % 2 == 0 ? random.next() : random.next() & 0xF303);
    }

    c.x = randomAxis(random);
    c.y = randomAxis(random);
    c.rudder = randomAxis(random);
    c.throttlePairs = static_cast<int16_t>(random.range(1, 6));

    int16_t at = static_cast<int16_t>(random.range(-100, 100));

    for (int16_t i = 0; i < c.throttlePairs; ++i)
    {
        c.throttle[static_cast<size_t>(2 * i)] = at;
        c.throttle[static_cast<size_t>(2 * i + 1)] = static_cast<int16_t>(random.range(0, 0x1000));
        at = static_cast<int16_t>(at + random.range(1, 6000));
    }

    return c;
}

// The calibration as the original's loading leaves it (the ends made distances from the centre).
void putCalibration(OriginalImage& image, const data::JoystickCalibration& c, const sim::PlayerInput& input)
{
    std::array<uint8_t, data::kJoystickCalibrationSize> bytes = data::joystickCalibrationBytes(c);

    const auto axis = [&](size_t at, const sim::JoystickAxis& a)
    {
        std::memcpy(bytes.data() + at, &a.centre, 2);
        std::memcpy(bytes.data() + at + 2, &a.deadZone, 2);
        std::memcpy(bytes.data() + at + 4, &a.below, 2);
        std::memcpy(bytes.data() + at + 6, &a.above, 2);
    };

    axis(0x22, input.joystickX);
    axis(0x2A, input.joystickY);
    axis(0x32, input.joystickRudder);
    std::memcpy(image.bytesAt(kCalibration), bytes.data(), bytes.size());
}

// The original's controls as this program's input holds them, and back.
void putControls(OriginalImage& image, const sim::PlayerInput& input)
{
    put<uint16_t>(image, kControls + 0x0, input.keys);
    put<uint16_t>(image, kControls + 0x2, input.buttons);
    put<int16_t>(image, kControls + 0x4, input.pitch);
    put<int16_t>(image, kControls + 0x6, input.roll);
    put<int16_t>(image, kControls + 0x8, input.rudder);
    put<int16_t>(image, kControls + 0xA, input.throttle);
    put<int16_t>(image, kControls + 0xC, input.trimRoll);
    put<int16_t>(image, kControls + 0xE, input.trimPitch);
    put<int16_t>(image, kControls + 0x10, input.trimRudder);
    put<uint8_t>(image, kControls + 0x12, input.heldControls);
    put<uint8_t>(image, kControls + 0x13, input.heldTrims);
    put<uint16_t>(image, kJoystickButtons, input.joystickButtons);
    put<uint16_t>(image, kButtonsCopied, input.buttonsCopied);
}

void checkControls(OriginalImage& image, const sim::PlayerInput& input)
{
    CHECK(get<uint16_t>(image, kControls + 0x0) == input.keys);
    CHECK(get<uint16_t>(image, kControls + 0x2) == input.buttons);
    CHECK(get<int16_t>(image, kControls + 0x4) == input.pitch);
    CHECK(get<int16_t>(image, kControls + 0x6) == input.roll);
    CHECK(get<int16_t>(image, kControls + 0x8) == input.rudder);
    CHECK(get<int16_t>(image, kControls + 0xA) == input.throttle);
    CHECK(get<int16_t>(image, kControls + 0xC) == input.trimRoll);
    CHECK(get<int16_t>(image, kControls + 0xE) == input.trimPitch);
    CHECK(get<int16_t>(image, kControls + 0x10) == input.trimRudder);
    CHECK(get<uint16_t>(image, kJoystickButtons) == input.joystickButtons);
    CHECK(get<uint16_t>(image, kButtonsCopied) == input.buttonsCopied);
}

uint32_t deviceFlags(const sim::JoystickDevice& device)
{
    return kReturnX | kReturnY | (device.throttle ? kReturnZ : 0u) | (device.rudder ? kReturnR : 0u) | kReturnButtons |
           kReturnRaw;
}
} // namespace

TEST_CASE("joystick original: an axis's deflection as JoyAxis_deflection, random axes and readings")
{
    OriginalImage* image = original();

    if (image == nullptr)
    {
        MESSAGE("no game folder (REBORN_GAME_DIR): the original's routines not run");
        return;
    }

    Random random;
    int differences = 0;

    for (int i = 0; i < 400000; ++i)
    {
        const sim::JoystickAxis axis = sim::joystickAxis(randomAxis(random));
        std::array<int16_t, 4> kept{axis.centre, axis.deadZone, axis.below, axis.above};
        const int16_t reading = randomReading(random);
        const uint32_t args[] = {addressOf(kept.data()), static_cast<uint32_t>(static_cast<int32_t>(reading))};
        const test::OriginalResult theirs = image->callStack(kDeflection, args, 2);
        const int16_t ours = sim::joystickDeflection(axis, reading);

        if (theirs.exception != 0)
        {
            // A distance the 16 bits made negative over an end of 0 or less: the original faults, this program 0.
            CHECK(ours == 0);

            continue;
        }

        if (ours != static_cast<int16_t>(theirs.eax) && ++differences <= 3)
        {
            CAPTURE(axis.centre);
            CAPTURE(axis.deadZone);
            CAPTURE(axis.below);
            CAPTURE(axis.above);
            CAPTURE(reading);
            CHECK(ours == static_cast<int16_t>(theirs.eax));
        }
    }

    CHECK(differences == 0);
}

TEST_CASE("joystick original: each step's controls by the joystick as UpdateTrims reads them, random flights")
{
    OriginalImage* image = original();

    if (image == nullptr)
    {
        MESSAGE("no game folder (REBORN_GAME_DIR): the original's routines not run");
        return;
    }

    Random random;

    put<uint32_t>(*image, kJoyGetPosEx, addressOf(reinterpret_cast<const void*>(&givenPosition)));
    put<uint32_t>(*image, kReader, addressOf(image->at(kJoystickReader)));

    for (int flight = 0; flight < 2000; ++flight)
    {
        const data::JoystickCalibration c = randomCalibration(random);
        const sim::JoystickDevice device{true, random.next() % 4 != 0, random.next() % 4 != 0};

        put<uint32_t>(*image, kJoyFlags, deviceFlags(device));

        sim::PlayerInput input;

        input.keys = static_cast<uint16_t>(random.next());
        input.buttons = static_cast<uint16_t>(random.next());
        input.joystickButtons = static_cast<uint16_t>(random.next());
        input.buttonsCopied = static_cast<uint16_t>(random.next());
        input.throttle = static_cast<int16_t>(random.range(0, 0x1000));
        input.rudder = static_cast<int16_t>(random.range(-0x1000, 0x1000));
        given = {randomReading(random), randomReading(random), randomReading(random), randomReading(random),
                 static_cast<uint8_t>(random.next() & 0xF)};
        input.joystick = given;
        input.selectReader({true, device, c});

        // The centring the original does at the choice, from the same readings.
        putCalibration(*image, c, input);
        putControls(*image, input);
        put<int16_t>(*image, kCalibration + 0x22, c.x.centre);
        put<int16_t>(*image, kCalibration + 0x2A, c.y.centre);
        put<int16_t>(*image, kCalibration + 0x32, c.rudder.centre);
        REQUIRE(image->callStack(kCentre, nullptr, 0).exception == 0);
        CHECK(get<int16_t>(*image, kCalibration + 0x22) == input.joystickX.centre);
        CHECK(get<int16_t>(*image, kCalibration + 0x2A) == input.joystickY.centre);
        CHECK(get<int16_t>(*image, kCalibration + 0x32) == input.joystickRudder.centre);

        for (int step = 0; step < 40; ++step)
        {
            if (random.next() % 3 == 0)
            {
                given = {randomReading(random), randomReading(random), randomReading(random), randomReading(random),
                         static_cast<uint8_t>(random.next() & 0xF)};
            }

            input.joystick = given;
            input.heldControls = static_cast<uint8_t>(random.next() % 3 == 0 ? random.next() : 0);
            input.heldTrims = static_cast<uint8_t>(random.next() % 4 == 0 ? random.next() & 0x3F : 0);

            if (random.next() % 5 == 0)
            {
                input.buttons = static_cast<uint16_t>(input.buttons ^ (1u << (random.next() % 16)));
            }

            putControls(*image, input);

            const test::OriginalResult theirs = image->callStack(kUpdateTrims, nullptr, 0);

            if (theirs.exception != 0)
            {
                break; // a fault in a calibration no editor writes (the deflection's): this program's 0, above
            }

            input.updateTrims();
            CAPTURE(flight);
            CAPTURE(step);
            checkControls(*image, input);
        }
    }

    put<uint32_t>(*image, kJoyFlags, 0);
    put<uint32_t>(*image, kJoyGetPosEx, 0);
}
