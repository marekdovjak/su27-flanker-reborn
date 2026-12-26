// The editor's page (.claude/docs/mission-editor.md "The page"): the bar, the kinds' strip, the panel of what is
// selected, the map with the mission's things over the ground the application draws, and what the pointer, the fingers
// and the keys do there. Built of ui's elements; files, flights and the ground's picture are the application's.
#pragma once

#include "editor/Commands.h"
#include "editor/MapCamera.h"
#include "editor/MissionDocument.h"
#include "ui/Ui.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace reborn::editor
{

enum class UnitSign : uint8_t
{
    AirDefence,
    Ship,
    Radar,
    Object,
};

struct UnitKindFacts
{
    std::string name;
    UnitSign sign = UnitSign::Object;
    double reach = 0.0; // metres its weapons reach
};

struct AirfieldFacts
{
    double north = 0.0; // metres
    double east = 0.0;
    double half = 1500.0; // of its runway's length
    double course = 0.0;  // the runway's, radians from north to the east
};

// What the page is told of the game and the device.
struct EditorFacts
{
    bool touch = false;
    std::vector<std::string> aircraft; // the types' names
    std::vector<UnitKindFacts> units;  // the ground unit types
    std::vector<AirfieldFacts> airfields;
};

struct EditorAction
{
    enum class What : uint8_t
    {
        Nothing,
        Leave,     // to the menu; whatever is not saved is thrown away
        Save,      // into the player's missions as `name`; `replace`: over another of that name
        SaveLeave, // then to the menu
        Fly,       // a copy of the mission as it is now
        MapView,   // the map's view was switched: a setting
    };
    What what = What::Nothing;
    std::string name;
    bool replace = false;
};

enum class EditorKey : uint8_t
{
    Undo,
    Redo,
    Copy,
    Paste,
    Save,
    SelectAll,
    Delete,
};

class EditorPage
{
public:
    static constexpr ui::Box kLeast{0.0f, 0.0f, 1180.0f, 680.0f};
    static constexpr ui::Box kUsual{0.0f, 0.0f, 1280.0f, 720.0f};

    explicit EditorPage(MissionDocument& document) : document_(document) {}

    void setFacts(EditorFacts facts)
    {
        facts_ = std::move(facts);
    }
    void setTouch(bool touch)
    {
        facts_.touch = touch;
    }
    // The ground's heights, once the map is read; the marks lie on it then.
    void setGround(GroundHeight ground, const MapBounds& bounds);
    // The document was opened: `file` its name in a folder, `own` whether SAVE writes that file.
    void opened(std::string_view file, bool own);
    // It was written as `file`.
    void savedAs(std::string_view file);
    const std::string& file() const
    {
        return file_;
    }
    bool own() const
    {
        return own_;
    }

    EditorAction build(ui::Ui& ui);

    // A message over the page; the question whether the file of that name is replaced.
    void tell(std::string_view title, std::string_view text);
    void askReplace(std::string_view name, bool leaves);

    EditorAction key(EditorKey key);
    // The map moved by the right button or two fingers: begun at a place of the page, on by the places since and how
    // much farther from each other the fingers are, then ended. What one finger had begun is taken back.
    void beginGrab(double x, double y);
    void grab(double x, double y, double times);
    void endGrab()
    {
        gesture_ = Gesture::None;
    }
    bool overMap(double x, double y) const;
    // Something is dragged and not let go.
    bool busy() const
    {
        return gesture_ != Gesture::None;
    }

    MapCamera& camera()
    {
        return camera_;
    }
    const GroundHeight& ground() const
    {
        return ground_;
    }

    // For a script: "flight 1", "flight 1.3" (its route's point), "unit 5": its place on the page.
    std::optional<Picked> named(std::string_view name) const;
    bool placeOf(const Picked& picked, double& x, double& y) const;
    MapPoint groundOf(const Picked& picked) const;

private:
    enum class Over : uint8_t
    {
        None,
        More,
        Leave,
        Name,
        Replace,
        Message,
        Which,
    };
    enum class Tab : uint8_t
    {
        Flight,
        Weapons,
        Route,
    };
    enum class Gesture : uint8_t
    {
        None,
        PressMap,  // down beside what is selected
        PressItem, // down on it
        Pan,
        Drag,
        Grab,
    };
    struct Mark // something on the map
    {
        Picked picked;
        double x = 0.0; // on the page
        double y = 0.0;
    };

    double groundAt(double north, double east) const;
    static bool position(const Item& item, int32_t point, int32_t& x, int32_t& z);
    std::string nameOf(const Picked& picked) const;
    std::string flightName(ItemId id) const;
    std::string aircraftName(uint8_t type) const;
    ui::Colour colourOf(uint8_t side) const;

    void layOut(const ui::Ui& ui);
    void findMarks();
    void drawMap(ui::Ui& ui);
    void drawRoute(ui::Canvas& canvas, const Group& group, ItemId id, bool selected);
    void drawAircraft(ui::Canvas& canvas, double x, double y, double turn, double size, const ui::Colour& colour);
    void drawSign(ui::Canvas& canvas, double x, double y, UnitSign sign, const ui::Colour& colour);
    void topBar(ui::Ui& ui, EditorAction& action);
    void strip(ui::Ui& ui);
    void zoomBar(ui::Ui& ui);
    void panel(ui::Ui& ui);
    void missionPanel(ui::Ui& ui);
    void flightPanel(ui::Ui& ui, const Item& item);
    void routeTab(ui::Ui& ui, const Item& item, const Group& group);
    void unitPanel(ui::Ui& ui, const Item& item);
    float row(ui::Ui& ui, float y, std::string_view name, std::string_view value);
    void statusLine(ui::Ui& ui);
    void overPage(ui::Ui& ui, EditorAction& action);
    void mapInput(ui::Ui& ui);
    void tap(double x, double y);
    void showMission();
    void deleteThem();
    void save(EditorAction& action, bool leaves);

    MissionDocument& document_;
    EditorFacts facts_;
    GroundHeight ground_ = [](double, double) { return 0.0; };
    mutable std::unordered_map<uint64_t, double> heights_;
    MapCamera camera_;
    bool shown_ = false; // the mission was brought into view since it was opened
    std::string file_;
    bool own_ = false;

    // The page's parts, in points.
    float barHigh_ = 58.0f;
    float panelWide_ = 330.0f;
    ui::Box map_;
    ui::Box panel_;
    ui::Box strip_;
    ui::Box zoom_;

    Tab tab_ = Tab::Route;
    Clipboard clipboard_;

    std::vector<Mark> marks_;
    Gesture gesture_ = Gesture::None;
    double downX_ = 0.0;
    double downY_ = 0.0;
    MapPoint grabbed_; // the ground under the finger that moves the map
    double grabScale_ = 1.0;
    Picked dragged_;
    double dragX_ = 0.0; // from the pointer to the mark
    double dragY_ = 0.0;
    uint32_t drags_ = 0;
    bool dragMoved_ = false;
    double pointerX_ = -1.0;
    double pointerY_ = -1.0;

    Over over_ = Over::None;
    bool overNew_ = false; // it is built the first time
    bool leaves_ = false;  // to the menu once it is saved
    std::vector<Picked> which_;
    double whichX_ = 0.0;
    double whichY_ = 0.0;
    std::string messageTitle_;
    std::string messageText_;
    std::string replaceName_;
    std::array<char, 48> name_{};
    size_t nameLength_ = 0;
};

// Whether a mission can be saved under the name on every system: letters, digits, space, - and _.
bool isMissionName(std::string_view name);

} // namespace reborn::editor
