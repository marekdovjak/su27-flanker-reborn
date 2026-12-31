// A flight's picture in the modern look (.claude/docs/player.md "The modern look"): the world, the cockpit with its
// instruments and the HUD drawn by the modern renderer and the controls over them by render/touch, all of it by the
// phone's graphics chip with OpenGL ES 2.0. The flight's thread runs the simulation and makes what is drawn (the
// snapshot, the 2D list, the controls' shapes); the window's gives the chip its orders while the flight's waits
// (Screen::flight), so nothing is copied and the map's blocks are never read by both. Built as the portable libraries
// are.
#pragma once

#include "FlightIo.h"
#include "PlayerBridge.h"
#include "data/ProgramSettings.h"
#include "render/classic/FlightPictures.h"
#include "scene/OutsideLook.h"
#include "scene/TouchControls.h"
#include "sim/HeadlessFlight.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace reborn::player
{

// The modern picture's settings on these phones until the player's own (User\reborn.ini) say otherwise: the least
// detail, for the most pictures a second.
data::ProgramSettings phoneSettings();

// The window's clock (PlayerBridge.h) as the renderer takes one: the two types are not the same everywhere.
uint64_t (*rendererClock(unsigned long long (*microseconds)()))();

class ModernFlight
{
public:
    // What a picture took, in µs: the window's thread giving the chip its orders (all of it and its parts), the picture
    // shown, and, of the few pictures it was waited for, the chip's own work.
    struct Times
    {
        uint32_t pictures = 0;
        uint64_t orders = 0;
        uint64_t longest = 0;
        uint64_t ground = 0;
        uint64_t objects = 0;
        uint64_t passes = 0;
        uint64_t overlay = 0;
        uint64_t controls = 0;
        uint64_t shown = 0;
        uint32_t waited = 0;
        uint64_t chip = 0;
        uint32_t memoryUsed = 0; // the chip's, in KB: the most, and all there is (FlightShown)
        uint32_t memoryAll = 0;
    };

    // `alike`: each picture as a PC's of the same step (the checks'): everything in reach made before it, nothing
    // predicted between the steps, nothing coming softly.
    ModernFlight(render::classic::FlightPictures& pictures, sim::FlightHost& host,
                 const data::ProgramSettings& settings, bool alike);

    // ---- the flight's thread

    // A frame ran: its picture is drawn next, `sinceStepUs` after its step's moment, at `nowUs` of the clock.
    void take(int64_t sinceStepUs, uint64_t nowUs);
    // The same frame's picture again, at a later moment.
    void again(int64_t sinceStepUs, uint64_t nowUs);

    // The outside view turned by the fingers from now on: the look stays the caller's, eased here picture by picture.
    void setLook(scene::OutsideLookControl* look)
    {
        look_ = look;
    }

    // A later picture of the same frame is another one: the smooth motion is on.
    bool moves() const
    {
        return !alike_ && settings_.smooth != data::SmoothSetting::Off;
    }

    // The controls over the pictures from now on; the shapes stay the caller's.
    void setControls(std::span<const scene::TouchShape> shapes)
    {
        shapes_ = shapes;
    }

    // Why it cannot be drawn; empty: nothing.
    std::string_view error() const
    {
        return {error_.data(), errorLength_};
    }

    // The ground around the camera and every model the picture wants are made.
    bool whole() const
    {
        return whole_;
    }

    Times takeTimes();
    // What the last picture held, for the log.
    void describe(bridge::Path& line) const;

    // ---- the window's thread, its context current

    // The latest frame into the framebuffer bound, kScreenWidth x screenHeight() pixels; what draws is made at the
    // first one. `last`: what was measured of the picture before. False: it cannot be drawn (error()).
    bool draw(unsigned long long (*microseconds)(), unsigned depthBits, unsigned stencilBits, const FlightShown& last);
    // What draws given back, before the flight's memory goes.
    void giveBack();

private:
    struct Drawing;

    bool make(unsigned long long (*microseconds)());
    void turnCamera(uint64_t nowUs);
    void takeSun();
    void fail(std::string_view a, std::string_view b = {});

    render::classic::FlightPictures& pictures_;
    sim::FlightHost& host_;
    data::ProgramSettings settings_;
    bool alike_;
    std::span<const scene::TouchShape> shapes_;
    int64_t sinceStepUs_ = 0;
    uint64_t nowUs_ = 0;
    scene::OutsideLookControl* look_ = nullptr;
    scene::OutsideFollow follow_; // the numpad's steps followed
    scene::OutsideLag lag_;
    uint64_t turnedUs_ = 0; // the outside view's camera moved on to here
    bool fresh_ = false;    // a frame the smooth motion has not been given yet
    bool whole_ = false;
    uint32_t draws_ = 0; // of the picture drawn last
    bool sunTaken_ = false;
    std::span<const uint8_t> sunIndices_; // the sun's picture: its frame indices, and where they are drawn
    std::span<const uint8_t> sunDrawn_;
    int32_t sunWidth_ = 0;
    int32_t sunHeight_ = 0;
    int32_t sunHotX_ = 0;
    int32_t sunHotY_ = 0;
    Drawing* drawing_ = nullptr; // the window's thread's
    Times times_;
    std::array<char, 240> error_{};
    size_t errorLength_ = 0;
};

} // namespace reborn::player
