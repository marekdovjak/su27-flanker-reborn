// The mission editor in the menu's window (.claude/docs/mission-editor.md): its page over the map's ground, the
// mission's file opened and saved, the work kept while it is not saved, the copy that is flown.
#pragma once

#include "app/CommandLine.h"
#include "app/MissionFolders.h"
#include "editor/EditorPage.h"
#include "platform/Platform.h"
#include "render/gl/Gl.h"
#include "ui/Ui.h"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace reborn::app
{

class EditorWindow
{
public:
    enum class Asks
    {
        Nothing,
        Leave, // back to the menu
        Fly,   // flightFile() flown, then back here
        Show,  // shownKind() in the encyclopedia, then back here
        Share, // savedFile() given to others, then back here
    };

    // Begins to read the map on a thread of its own. `clipboard`: what is copied, kept from one mission to the next.
    EditorWindow(const Options& options, const MissionFolders& folders, editor::Clipboard& clipboard);
    ~EditorWindow();
    EditorWindow(const EditorWindow&) = delete;
    EditorWindow& operator=(const EditorWindow&) = delete;

    // Whether work not saved was left by a start that ended without asking.
    static bool hasLeftWork(const MissionFolders& folders);
    // That work; a new mission when there is none.
    bool openLeftWork(std::string& error);
    void tellLeftWork();
    // A message over the page.
    void tell(std::string_view title, std::string_view text);
    void openNew();
    // The mission's file; `own`: one of the player's, saved where it is.
    bool open(const std::string& path, bool own, std::string& error);

    // The page for one input.
    void setArea(ui::Ui& ui, const ui::Area& area) const;
    void build(ui::Ui& ui, bool touch);
    // An event the page's elements do not take: the right button, a second finger, the keys with Ctrl. True: it is
    // done with. `cancel`: what one finger began is off.
    bool event(const platform::Event& event, const ui::Ui& ui, bool& cancel);
    // The ground and the map's objects into the bound framebuffer, which has a depth. `whole`: every object at once,
    // else a part of those that are new in the view, the rest with the next pictures.
    void draw(const render::gl::Functions& gl, const ui::Ui& ui, int32_t width, int32_t height, bool whole = false);
    // Whether there is something new to draw; the work is written when it rests.
    bool refresh(uint64_t now);
    // It is put aside (the system may end the program): the work is written now.
    void keepWork();
    // The map is read (a script waits for it).
    bool ready() const;

    // What it had in GL given back; the next draw makes it again.
    void dropGl();

    Asks takeAsks();
    const std::string& flightFile() const;
    // The mission's file among the player's own; for one saved at least once.
    std::string savedFile() const;
    uint16_t shownKind() const;
    std::string title() const;

    // A script's word: "look <north km> <east km> <metres a point>", "drag <name> <north km> <east km>"; false with
    // why. `feed` gives the page an input.
    bool script(std::string_view line, ui::Ui& ui, const std::function<void(const ui::Input&)>& feed, std::string& why);

    // Where a script's "put", "press" or "drag" is on the page, in pixels: the place, and where it is drawn to.
    bool scriptPlace(std::string_view line, const ui::Ui& ui, std::array<float, 4>& at, bool& drags,
                     std::string& why) const;

private:
    struct Parts;
    void act(const editor::EditorAction& action);
    void save(const editor::EditorAction& action);
    void writeFlight();
    void dropWork();

    std::unique_ptr<Parts> parts_;
};

} // namespace reborn::app
