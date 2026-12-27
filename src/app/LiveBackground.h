// The menu's live background (.claude/docs/menu.md "The live background"): a Su-27 parked on its runway, drawn by the
// modern renderer from a mission of the game flown without a pilot, at the device's own time of day. Loaded on a thread
// of its own while the menu is used already; it hears no key, makes no sound and writes no file.
#pragma once

#include "app/CommandLine.h"
#include "data/ProgramSettings.h"
#include "render/gl/Gl.h"

#include <cstdint>
#include <memory>
#include <optional>

namespace reborn::app
{

class LiveBackground
{
public:
    // Where the aircraft has its place on the picture, in pixels: right of the buttons.
    struct Room
    {
        float left = 0.0f;
        float right = 0.0f;
    };

    LiveBackground();
    ~LiveBackground();
    LiveBackground(const LiveBackground&) = delete;
    LiveBackground& operator=(const LiveBackground&) = delete;

    // Begins to load the scene; nothing when it is there, or gave up in this start. `minute`: this time of day in place
    // of the device's, which then is not followed (a script's).
    void start(const Options& options, const data::ProgramSettings& settings, std::optional<int> minute = std::nullopt);
    // Drawn by these settings from the next picture on.
    void setSettings(const data::ProgramSettings& settings);
    // Until it is loaded, or could not be.
    void wait();
    // The scene and what it made in GL given back (the context current). The next start loads it again.
    void stop();

    // The context is a new, empty one: what the scene had in GL given back, then made again. The menu's own things of
    // GL lie between the two.
    void dropGl();
    void makeGl(const render::gl::Functions& gl);

    // Its mission runs on by the wall clock's ms; true: there is another picture to show, at most about 30 a second.
    bool refresh(const render::gl::Functions& gl, uint64_t now);
    // How much of it is seen over the calm background, 0 to 1: 0 while it is not loaded, then it comes in.
    float shown(uint64_t now) const;

    // The scene into the bound framebuffer; `depthBits`, `stencilBits`: the framebuffer's. `whole`: the ground made
    // whole first (a picture kept), not a part a picture.
    void draw(int32_t width, int32_t height, const Room& room, int32_t depthBits, int32_t stencilBits,
              bool whole = false);
    // The time a picture took with its swap: a device too slow for it gets the calm background back for this start.
    void tookUs(uint64_t us);

private:
    struct Scene;
    struct Parts;
    void load(const Options& options, std::optional<int> minute);
    void take(const render::gl::Functions& gl, uint64_t now);
    bool makeModern(const render::gl::Functions& gl, Scene& scene);
    void giveUp(const char* why);

    std::unique_ptr<Parts> parts_;
};

} // namespace reborn::app
