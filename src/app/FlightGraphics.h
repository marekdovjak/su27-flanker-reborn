// The pages over a flight's picture (.claude/docs/menu.md "The pause's menu", "The settings in a flight"): the pause's
// menu and the settings' pages it leads to, GRAPHICS by a key of its own too. The menu's own rows (menu::SettingsPages)
// used by the window's mouse, fingers, keys and gamepad, each change handed to the flight at once and written into the
// settings' file when it is let go; drawn over the finished picture of any renderer.
#pragma once

#include "app/CommandLine.h"
#include "app/FilmHand.h"
#include "app/MenuScript.h"
#include "app/PageInput.h"
#include "data/Controls.h"
#include "data/ProgramSettings.h"
#include "menu/SettingsPages.h"
#include "platform/Platform.h"
#include "render/gl/Gl.h"
#include "render/ui/UiPainter.h"
#include "ui/Canvas.h"
#include "ui/Ui.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace reborn::app
{

class FlightGraphics
{
public:
    // The key that opens and closes the page GRAPHICS: U, no key of the game's or of the program's.
    static constexpr uint16_t kScanKey = 0x16;

    // The flight's picture drawn into the framebuffer bound, at a size and a depth of its own (a script's `shot`).
    using Picture = std::function<void(int32_t width, int32_t height, int32_t depthBits, int32_t stencilBits)>;

    // `touch`: flown by fingers; `waits`: the flight stands still while the page is open.
    FlightGraphics(const Options& options, bool touch, bool waits);
    ~FlightGraphics();

    // The flight's assignments (controls.md "Over a flight"), read at each opening; none given: no page CONTROLS.
    void setControls(const data::Controls* controls, const data::UsualAxes& axes)
    {
        controls_ = controls;
        axes_ = axes;
    }

    // --graphics-script's lines; false logged.
    bool readScript();

    bool isOpen() const
    {
        return open_;
    }

    // False logged: it cannot be drawn.
    bool open(const render::gl::Functions& gl, menu::SettingsPages::OverPage page);
    // What was changed and not written yet is.
    void close();
    // Everything of GL given back, and made again when it was there (a context that is a new one).
    void dropGl();
    bool makeGl(const render::gl::Functions& gl);

    // The pages are filmed (--video with --graphics-script): laid out for the video's picture, used by a hand that is
    // seen. At every refresh, with the film's clock.
    void film(int32_t width, int32_t height, uint64_t us);

    const FilmHand& hand() const
    {
        return hand_;
    }

    // The script's own events of the window, before the system's.
    bool scripted(platform::Event& event);
    // While it is open the window's events are its own.
    void event(const platform::Event& event);
    void gamepad(const platform::GamepadState& pad);

    // The table of the controls is the page: the devices are for it. It asks something over itself; it waits for a
    // key: whatever is pressed, but Ctrl, Shift and Alt first, is that.
    bool showsControls() const;
    bool asks() const;
    bool waitsForKey() const;

    // At every refresh while it is open: the page built for the window as it is, the script's next line. False: the
    // script failed (logged).
    bool refresh(const platform::Window& window, const menu::OverFlight& flight,
                 std::span<const data::DeviceState> devices, const Picture& picture);
    // What was pressed since the last call: the pages are to be closed; the flight is to be ended (closed too); a
    // picture is wanted, the full screen or a window.
    bool closeAsked();
    bool endAsked();
    std::optional<data::RendererSetting> rendererAsked();
    std::optional<bool> fullscreenAsked();
    // The settings changed since the last call put into the flight's own; whether there were any.
    bool takeChanges(data::ProgramSettings& settings);
    bool takeControls(data::Controls& controls);

    void draw(int32_t width, int32_t height);
    // The log's line at the flight's end; empty: it was never opened.
    std::string summary() const;

private:
    struct Page; // large: made when it is opened first

    void setArea(const ui::Area& area, bool touch);
    void feed(const ui::Input& input);
    void flushMove();
    void readDevices(std::span<const data::DeviceState> devices);
    void write();
    bool scriptStep(const Picture& picture);
    bool shot(const MenuScriptLine& line, const Picture& picture);
    bool failed(const MenuScriptLine& line, const std::string& why) const;

    const Options& options_;
    bool touch_;
    bool open_ = false;
    bool fresh_ = false; // not built since it was opened
    menu::OverFlight flight_;
    bool phone_ = false;
    bool pageTouch_ = false;
    ui::Area area_;
    std::unique_ptr<Page> page_;
    const render::gl::Functions* gl_ = nullptr;
    PageInput input_;
    std::optional<ui::Input> move_; // the last of the moves in a row
    uint32_t padBefore_ = 0;        // the pad's buttons at the last look
    bool close_ = false;
    bool end_ = false;
    std::optional<data::RendererSetting> renderer_;
    std::optional<bool> fullscreen_;
    std::vector<std::string_view> changed_; // not taken by the flight yet
    std::vector<std::string_view> kept_;    // not written yet
    const data::Controls* controls_ = nullptr;
    data::UsualAxes axes_;
    std::optional<data::DeviceState> scriptedDevice_; // a script's in place of the real ones, on the page alone
    bool lettersRead_ = false;
    bool controlsChanged_ = false; // not taken by the flight yet, not written yet
    bool controlsKept_ = true;
    uint64_t opened_ = 0;
    uint64_t changes_ = 0;

    std::vector<MenuScriptLine> script_;
    size_t scriptAt_ = 0;
    uint64_t pausedTo_ = 0;
    uint64_t untilFrom_ = 0;
    std::deque<platform::Event> made_;
    FilmHand hand_;
    AxisSweep sweep_;
    int32_t filmWidth_ = 0;
    int32_t filmHeight_ = 0;
};

} // namespace reborn::app
