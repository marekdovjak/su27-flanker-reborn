// A joystick's axes from its own report (platform.md "The axes before the device's first report"): the axes found in
// a report descriptor in the order Windows numbers them, and their places read from a report.
#include "platform/sdl/HidAxes.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <initializer_list>
#include <vector>

using namespace reborn;
using platform::HidAxes;

namespace
{
// A descriptor written item by item.
struct Descriptor
{
    std::vector<uint8_t> bytes;

    Descriptor& item(uint8_t head, std::initializer_list<uint8_t> value = {})
    {
        bytes.push_back(static_cast<uint8_t>(head | (value.size() == 4 ? 3 : value.size())));
        bytes.insert(bytes.end(), value);

        return *this;
    }

    Descriptor& page(uint8_t page)
    {
        return item(0x04, {page});
    }

    Descriptor& usage(uint8_t usage)
    {
        return item(0x08, {usage});
    }

    Descriptor& range(uint8_t lowest, std::initializer_list<uint8_t> highest)
    {
        return item(0x14, {lowest}).item(0x24, highest);
    }

    Descriptor& fields(uint8_t bits, uint8_t count)
    {
        return item(0x74, {bits}).item(0x94, {count});
    }

    Descriptor& input(uint8_t what)
    {
        return item(0x80, {what});
    }

    Descriptor& reportId(uint8_t id)
    {
        return item(0x84, {id});
    }
};

constexpr uint8_t kData = 0x02;  // data, a variable
constexpr uint8_t kArray = 0x00; // data, an array
constexpr uint8_t kPad = 0x03;

// A stick as many are: sixteen buttons, a hat in four bits, the stick in 14 bits each way, a twist and a slider.
Descriptor stick()
{
    Descriptor d;

    d.page(0x01).usage(0x04).item(0xA0, {0x01});
    d.page(0x09).item(0x18, {1}).item(0x28, {16}).range(0, {1}).fields(1, 16).input(kData);
    d.page(0x01).usage(0x39).range(0, {7}).fields(4, 1).input(0x42).input(kPad);
    d.usage(0x30).range(0, {0xFF, 0x3F}).fields(14, 1).input(kData).fields(2, 1).input(kPad);
    d.usage(0x31).fields(14, 1).input(kData).fields(2, 1).input(kPad);
    d.usage(0x35).usage(0x36).range(0, {0xFF, 0x00}).fields(8, 2).input(kData);
    d.item(0xC0);

    return d;
}
} // namespace

TEST_CASE("HidAxes: a stick's four axes, and where a report has them")
{
    HidAxes axes;

    REQUIRE(platform::hidAxesOf(stick().bytes, axes));
    REQUIRE(axes.count == 4);
    CHECK(axes.axes[0].bit == 24);
    CHECK(axes.axes[1].bit == 40);
    CHECK(axes.axes[2].bit == 56);
    CHECK(axes.axes[3].bit == 64);

    // No id, no button, the hat let go, the stick in its middle, the twist too, the slider at its end.
    const std::vector<uint8_t> report{0x00, 0x00, 0x00, 0x3F, 0x00, 0x20, 0x00, 0x20, 0x80, 0xFF};
    int16_t value = 0;

    REQUIRE(platform::hidAxisValue(axes.axes[0], report, value));
    CHECK(value == 1);
    REQUIRE(platform::hidAxisValue(axes.axes[1], report, value));
    CHECK(value == 1);
    REQUIRE(platform::hidAxisValue(axes.axes[2], report, value));
    CHECK(value == 128);
    REQUIRE(platform::hidAxisValue(axes.axes[3], report, value));
    CHECK(value == 32767);

    // The ends of the 14 bits; the bits above them are not the axis's.
    const std::vector<uint8_t> ends{0x00, 0x00, 0x00, 0x3F, 0x00, 0xC0, 0xFF, 0xFF, 0x00, 0x00};

    REQUIRE(platform::hidAxisValue(axes.axes[0], ends, value));
    CHECK(value == -32768);
    REQUIRE(platform::hidAxisValue(axes.axes[1], ends, value));
    CHECK(value == 32767);
    REQUIRE(platform::hidAxisValue(axes.axes[3], ends, value));
    CHECK(value == -32768);
}

TEST_CASE("HidAxes: a report too short, or another's, says nothing")
{
    HidAxes axes;

    REQUIRE(platform::hidAxesOf(stick().bytes, axes));

    int16_t value = 7;
    const std::vector<uint8_t> shortOne{0x00, 0x00, 0x00, 0x3F, 0x00, 0x20, 0x00, 0x20, 0x80};

    CHECK(platform::hidAxisValue(axes.axes[2], shortOne, value));
    CHECK_FALSE(platform::hidAxisValue(axes.axes[3], shortOne, value));

    const std::vector<uint8_t> another{0x02, 0x00, 0x00, 0x3F, 0x00, 0x20, 0x00, 0x20, 0x80, 0xFF};

    CHECK_FALSE(platform::hidAxisValue(axes.axes[0], another, value));
    CHECK_FALSE(platform::hidAxisValue(axes.axes[0], {}, value));
}

TEST_CASE("HidAxes: the order is Windows', not the descriptor's")
{
    // The slider, the turn about Z, Y, X, a byte each.
    Descriptor d;

    d.page(0x01).usage(0x36).usage(0x35).usage(0x31).usage(0x30).range(0, {0xFF, 0x00}).fields(8, 4).input(kData);

    HidAxes axes;

    REQUIRE(platform::hidAxesOf(d.bytes, axes));
    REQUIRE(axes.count == 4);
    CHECK(axes.axes[0].bit == 24); // X
    CHECK(axes.axes[1].bit == 16); // Y
    CHECK(axes.axes[2].bit == 8);  // the turn about Z
    CHECK(axes.axes[3].bit == 0);  // the slider
}

TEST_CASE("HidAxes: reports with ids, a range with a sign, a highest written in one byte")
{
    Descriptor d;

    d.page(0x01).reportId(1).page(0x09).item(0x18, {1}).item(0x28, {8}).range(0, {1}).fields(1, 8).input(kData);
    d.reportId(2).page(0x01).usage(0x30).usage(0x31).range(0x81, {0x7F}).fields(8, 2).input(kData);
    d.usage(0x32).range(0, {0xFF}).fields(8, 1).input(kData);

    HidAxes axes;

    REQUIRE(platform::hidAxesOf(d.bytes, axes));
    REQUIRE(axes.count == 3);
    CHECK(axes.axes[0].reportId == 2);
    CHECK(axes.axes[0].bit == 0);
    CHECK(axes.axes[2].bit == 16);
    CHECK(axes.axes[2].highest == 255);

    int16_t value = 0;
    const std::vector<uint8_t> report{0x02, 0x81, 0x7F, 0xFF};

    REQUIRE(platform::hidAxisValue(axes.axes[0], report, value));
    CHECK(value == -32768);
    REQUIRE(platform::hidAxisValue(axes.axes[1], report, value));
    CHECK(value == 32767);
    REQUIRE(platform::hidAxisValue(axes.axes[2], report, value));
    CHECK(value == 32767);

    const std::vector<uint8_t> middle{0x02, 0x00, 0x80, 0x00};

    REQUIRE(platform::hidAxisValue(axes.axes[0], middle, value));
    CHECK(value == -1);
    REQUIRE(platform::hidAxisValue(axes.axes[1], middle, value)); // below the lowest: held at it
    CHECK(value == -32768);

    const std::vector<uint8_t> buttons{0x01, 0xFF};

    CHECK_FALSE(platform::hidAxisValue(axes.axes[0], buttons, value));
}

TEST_CASE("HidAxes: of two sliders neither is known, the others are")
{
    Descriptor d;

    d.page(0x01).usage(0x30).usage(0x31).usage(0x36).usage(0x37).range(0, {0xFF, 0x00}).fields(8, 4).input(kData);

    HidAxes axes;

    REQUIRE(platform::hidAxesOf(d.bytes, axes));
    REQUIRE(axes.count == 4);
    CHECK(axes.axes[0].known);
    CHECK(axes.axes[1].known);
    CHECK_FALSE(axes.axes[2].known);
    CHECK_FALSE(axes.axes[3].known);

    int16_t value = 0;
    const std::vector<uint8_t> report{0x00, 0x10, 0x20, 0x30, 0x40};

    CHECK_FALSE(platform::hidAxisValue(axes.axes[2], report, value));
}

TEST_CASE("HidAxes: what is no axis is left out")
{
    // Keys as an array, a vendor's own bytes, a constant: none an axis.
    Descriptor d;

    d.page(0x01).usage(0x30).range(0, {0xFF, 0x00}).fields(8, 1).input(kArray);
    d.item(0x04, {0x00, 0xFF}).usage(0x30).fields(8, 2).input(kData);
    d.page(0x01).usage(0x31).fields(8, 1).input(kPad);
    d.usage(0x32).fields(8, 1).input(kData);

    HidAxes axes;

    REQUIRE(platform::hidAxesOf(d.bytes, axes));
    REQUIRE(axes.count == 1);
    CHECK(axes.axes[0].bit == 32);
}

TEST_CASE("HidAxes: a descriptor whose order cannot be told is refused")
{
    HidAxes axes;
    Descriptor twice;

    twice.page(0x01).usage(0x30).usage(0x30).range(0, {0xFF, 0x00}).fields(8, 2).input(kData);
    CHECK_FALSE(platform::hidAxesOf(twice.bytes, axes));

    Descriptor simulation; // a throttle of the simulation's page

    simulation.page(0x01).usage(0x30).range(0, {0xFF, 0x00}).fields(8, 1).input(kData);
    simulation.page(0x02).usage(0xBB).fields(8, 1).input(kData);
    CHECK_FALSE(platform::hidAxesOf(simulation.bytes, axes));

    Descriptor sliders;

    sliders.page(0x01).usage(0x36).usage(0x36).usage(0x37).range(0, {0xFF, 0x00}).fields(8, 3).input(kData);
    CHECK_FALSE(platform::hidAxesOf(sliders.bytes, axes));

    std::vector<uint8_t> cut = stick().bytes;

    cut.back() = 0x26; // an item of two bytes with none after it
    CHECK_FALSE(platform::hidAxesOf(cut, axes));
    CHECK(platform::hidAxesOf({}, axes));
    CHECK(axes.count == 0);
}
