// The live scene behind the menu's pages (.claude/docs/player.md "The live background"): the mission of
// scene/MenuScene.h run without a pilot and drawn by the modern renderer with OpenGL ES 2.0, as on the other platforms
// (src/app/LiveBackground.cpp). Loaded on a thread of its own (Screen::sceneBegin), then run by the flight's thread and
// drawn by the window's, never by both at once: the flight's waits while a page is drawn. Built as the portable
// libraries are.
#pragma once

#include "FlightIo.h"
#include "PlayerBridge.h"
#include "render/classic/FlightPictures.h"
#include "render/gl/Gl.h"
#include "scene/FrameSnapshot.h"
#include "sim/HeadlessFlight.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::render::modern
{
class ModernRenderer;
}

namespace reborn::player
{

class LiveScene
{
public:
    // ---- its own thread

    // The mission read and opened in the memory of `io`, at so many ms of the day; null without memory for it. What
    // failed is in error().
    static LiveScene* load(bridge::Io& io, uint32_t msOfDay);

    // ---- the flight's thread

    // Why it cannot be shown (any more); empty: nothing.
    std::string_view error() const
    {
        return {error_.data(), errorLength_};
    }

    // The simulation brought to the clock's `now` (ms) once its next frame is due; whether it was.
    bool step(uint32_t now);
    // The ms until its next frame.
    uint32_t wait(uint32_t now);
    // Its time of day, in ms.
    int64_t timeMs();
    // It has rested: its pictures go on from now, none is late.
    void rested();

    // The aircraft's room in the page of kScreenWidth x screenHeight() pixels.
    void setRoom(float left, float right)
    {
        left_ = left;
        right_ = right;
    }

    // The ground around the aircraft and every model seen are made: it can be shown.
    bool whole() const
    {
        return whole_;
    }

    // How long its pictures took the window's thread since the last call, in µs: how many, all of them, the longest.
    struct Times
    {
        uint32_t pictures = 0;
        uint64_t all = 0;
        uint64_t longest = 0;
        uint64_t ground = 0;
        uint64_t objects = 0;
        uint64_t passes = 0;
    };

    Times takeTimes();
    // What the renderer's parts hold now (the ground's chunks, the models, the draws), for the log.
    void describe(bridge::Path& line) const;

    // ---- the window's thread, its context current

    // Whether it has another picture than the one drawn last.
    bool moved() const
    {
        return moved_;
    }

    // The latest picture into the framebuffer bound; the renderer is made at the first one. False: it cannot be drawn
    // (error()).
    bool draw(const render::gl::Functions& gl, unsigned long long (*microseconds)(), unsigned depthBits,
              unsigned stencilBits);
    // The renderer given back, before the scene's memory goes.
    void giveBack();

private:
    // The flight's host: the last line of its log is why a scene does not load.
    class QuietHost final : public sim::FlightHost
    {
    public:
        explicit QuietHost(bridge::Io& io) : io_(io) {}
        void log(std::string_view line) override;
        std::span<uint8_t> memory(size_t size) override;

        std::string_view last() const
        {
            return {text_.data(), length_};
        }

    private:
        bridge::Io& io_;
        std::array<char, 160> text_{};
        size_t length_ = 0;
    };

    explicit LiveScene(bridge::Io& io);
    void open(uint32_t msOfDay);
    void fail(std::string_view a, std::string_view b = {});
    bool makeRenderer(const render::gl::Functions& gl, unsigned long long (*microseconds)());
    void setSun();

    bridge::Io io_;
    bridge::FolderFiles files_;
    QuietHost host_;
    sim::FlightSetup setup_;
    std::optional<render::classic::FlightPictures> pictures_;
    std::optional<sim::FlightRun> run_;
    scene::FrameSnapshot shown_{}; // the latest picture's, its night lightened
    bool begun_ = false;
    bool moved_ = true;
    float left_ = 0.0f;
    float right_ = static_cast<float>(kScreenWidth);
    render::modern::ModernRenderer* modern_ = nullptr; // the window's thread's
    bool whole_ = false;
    Times times_;
    std::array<char, 200> error_{};
    size_t errorLength_ = 0;
};

} // namespace reborn::player
