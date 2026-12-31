// The menu used by a script instead of a person, for the tests (--menu-script, .claude/docs/menu.md "A script").
#pragma once

#include "app/FilmHand.h"
#include "data/Controls.h"
#include "ui/Ui.h"

#include <string>
#include <vector>

namespace reborn::app
{

struct MenuScriptLine
{
    enum class What
    {
        Wait,   // until every file's line is read
        Tap,    // the element `text` pressed by the mouse
        Finger, // by a finger
        Pinch,  // two fingers in the editor's map, `scale` times farther from each other at the end
        Key,    // the key `text`
        Type,   // `text` typed
        Device, // a joystick in place of the real ones, moved as `text` says (--device-script's, all at picture 0)
        Expect, // the page's words have `text`
        Lacks,  // they have it not
        Until,  // waited until they have it, 30 s at most
        Shot,   // the page drawn into the BMP `text`, `width` x `height` pixels at `scale`, for fingers or not
        Trace,  // the next flight's state trace into `text`
        Pause,  // `width` ms
        Remove, // the file `text` is deleted, as another program would
        Live,   // the live background at the time of day `width` (its minute), whole from the next picture on
        Folder, // the next folder asked for is `text`, without the system's dialog
        Write,  // a text of 8,000 letters in a field over the whole window, to be tried by hand
        Editor, // the word `text` for the open editor (EditorWindow::script)
        Drop,   // the files `text` ("|" between them) dropped onto the window at once
        Open,   // the same opened with the program from another one
        DropInFlight, // each when the next flight has begun
        OpenInFlight,
        System,  // SHARE has the system's own window from now on, to be tried by hand
        Renew,   // everything of GL made anew, as after the system took the context
        Pocket,  // the pages of a phone with Symbian from now on, 640 x 360
        Film,    // the pages into a video's file from now on: Film::open's words
        FilmEnd, // the file's end
        Aim,     // filmed: the pointer over the element `text` ("<element> [<across> <down>]", shares of it)
        Stroke,  // filmed: "<element> <across> <down> <across> <down> <ms>": pressed there, drawn there, let go
        Wheel,   // filmed: "<notches> <ms>" where the pointer is
        Label,   // filmed: a key's name shown
        Note,    // filmed: a quiet line at the picture's foot
        Sweep,   // the script's joystick: "axis<n> <from %> <to %> <ms>"
        Pointer, // filmed: "on" or "off", whether the pointer is seen
        Quit,
    };
    What what = What::Quit;
    std::string text;
    int number = 0; // of the line in the file
    int width = 1280;
    int height = 720;
    float scale = 1.0f;
    bool touch = false;
};

// The file's lines; false with the reason logged.
bool readMenuScript(const std::string& path, std::vector<MenuScriptLine>& lines);

// Where "<element> [<across> <down>]" is, in pixels: its middle, or shares of its size (@: the whole page); false: not
// on the page.
bool elementPlace(const std::string& text, const ui::Ui& ui, float& x, float& y);

// The words for the hand of a film alone (Aim, Stroke, Wheel, Label, Note, Pointer), on the page as it is built; false
// with why.
bool filmWord(const MenuScriptLine& line, FilmHand& hand, const ui::Ui& ui, std::string& why);

// A key's name in a script as it is written on the key.
std::string keyLabel(std::string_view name);

// An axis of the script's joystick moved in time (Sweep).
class AxisSweep
{
public:
    bool begin(const std::string& text, uint64_t nowUs);

    bool on() const
    {
        return on_;
    }

    void give(data::DeviceState& device, uint64_t nowUs);

private:
    bool on_ = false;
    size_t axis_ = 0;
    float from_ = 0.0f;
    float to_ = 0.0f;
    uint64_t startUs_ = 0;
    uint64_t us_ = 0;
};

} // namespace reborn::app
