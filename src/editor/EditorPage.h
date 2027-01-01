// The editor's page (.claude/docs/mission-editor.md "The page"): the bar, the kinds' strip, the panel of what is
// selected, the map with the mission's things over the ground the application draws, and what the pointer, the fingers
// and the keys do there. Built of ui's elements; files, flights and the ground's picture are the application's.
#pragma once

#include "editor/Commands.h"
#include "editor/FlightRules.h"
#include "editor/MapCamera.h"
#include "editor/MissionDocument.h"
#include "editor/MissionRules.h"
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

// What the page is told of the game and the device.
struct EditorFacts
{
    bool touch = false;
    FlightRules rules; // the aircraft types, the weapons, the airfields
    UnitRules units;   // what else can be put on the map
};

struct EditorAction
{
    enum class What : uint8_t
    {
        Nothing,
        Leave,     // to the menu; whatever is not saved is thrown away
        Save,      // into the player's missions as `name`; `replace`: over another of that name
        SaveLeave, // then to the menu
        SaveShare, // then the same as Share
        Share,     // the mission's file as it was saved last, given to others
        Fly,       // a copy of the mission as it is now
        MapView,   // the map's view was switched: a setting
        Show,      // the object kind `kind` in the encyclopedia, then back here
    };
    What what = What::Nothing;
    uint16_t kind = 0;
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

    // `clipboard`: the application's, so that what is copied here can be pasted into the next mission opened.
    EditorPage(MissionDocument& document, Clipboard& clipboard) : document_(document), clipboard_(clipboard) {}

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
    // The document was opened: `file` its name in a folder, `own` whether SAVE writes that file; `recordingBehind`:
    // that file has a longer recording behind its mission which the document does not know of (work that was left).
    void opened(std::string_view file, bool own, bool recordingBehind = false);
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

    // The file has a longer recording behind its mission, lost when the changed mission is saved over it.
    bool recordingBehind() const
    {
        return document_.hasTail() || recordingBehind_;
    }

    EditorAction build(ui::Ui& ui);

    // A message over the page; the question whether the file of that name is replaced.
    void tell(std::string_view title, std::string_view text);
    // `saves`: the action that found it there.
    void askReplace(std::string_view name, EditorAction::What saves);

    EditorAction key(EditorKey key);
    // The map moved by the right button or two fingers: begun at a place of the page, on by the places since and how
    // much farther from each other the fingers are, then ended. What one finger had begun is taken back.
    void beginGrab(double x, double y);
    void grab(double x, double y, double times);

    void endGrab()
    {
        gesture_ = Gesture::None;
    }

    // The right button or Escape while a box is drawn: the selection stays as it was.
    void dropBox();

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
        Share, // the work goes into the file before it is given on, or not
        Name,
        Recording, // the file's longer recording would be lost
        Replace,
        Message,
        Which,
        Pick,
        Briefing,
        Later, // the player's flight comes later than the mission begins
    };
    // What a tap on the map does.
    enum class Mode : uint8_t
    {
        Select,
        Box, // a drag draws a box round what is to be selected
        NewFlight,
        AddPoints, // of the flight in hand
        NewUnit,   // of newSign_, until another mode is chosen
        NewMark,
    };
    // What the panel shows of the mission itself.
    enum class Sheet : uint8_t
    {
        None,
        Rules,
        Weather,
        Failures,
    };
    // What the list beside the panel is of.
    enum class Pick : uint8_t
    {
        Aircraft,
        Side,
        Task,
        Pilot,
        Action,
        NewSide, // from here on not of a flight
        UnitSide,
        UnitSkill,
        MissionSide,
        LowSkill,
        HighSkill,
        Toughness,
        Failure,
    };

    struct Option
    {
        std::string text;
        int32_t value = 0;
        bool on = false;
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
        PressBox,  // down where a box may begin
        Pan,
        Drag,
        Box,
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
    void flightTab(ui::Ui& ui, const Item& item, const Group& group, float y);
    void weaponsTab(ui::Ui& ui, const Item& item, const Group& group, float y);
    void routeTab(ui::Ui& ui, const Item& item, const Group& group, float y);
    // The place of a row's control; its name is written at the left.
    ui::Box control(ui::Ui& ui, float y, float high, std::string_view name, float words = 96.0f);
    void pickRow(ui::Ui& ui, float y, float high, std::string_view label, std::string_view name, std::string_view value,
                 Pick pick, size_t pilot = 0, float words = 96.0f);
    std::vector<Option> options() const;
    void choose(int32_t value);
    void banner(ui::Ui& ui);
    // The number that joins the presses of one control on one thing.
    uint32_t steps(ItemId id, int32_t point, int32_t what);
    // The same of a number, which is a step of its own when it was written.
    uint32_t steps(const ui::Ui::NumberResult& put, ItemId id, int32_t point, int32_t what);
    void setMode(Mode mode);
    bool canAdd() const;
    bool somebodyPlays() const;
    const Item* flightInHand() const;
    size_t pointBefore(const Group& group) const; // the one a new point comes after
    const AirfieldFacts* airfieldAt(double x, double y) const;
    void addFlightAt(double x, double y);
    void addPointAt(double x, double y);
    // What the original's editor puts right in the routes of these flights, as a part of the command `joins`.
    void settle(const std::vector<ItemId>& flights, CommandKind kind, uint32_t joins);
    std::vector<ItemId> flightsInHand() const;
    void unitPanel(ui::Ui& ui, const Item& item);

    // EditorPanels.cpp
    bool canPlace() const;
    uint8_t unitSide() const; // of the next new unit
    const Item* unitInHand() const;
    void addUnitAt(double x, double y);
    void addMarkAt(double x, double y);
    void placingPanel(ui::Ui& ui);
    // `whose`: another's list begins at the kind it has.
    bool kindList(ui::Ui& ui, const ui::Box& box, UnitSign sign, uint16_t& kind, int64_t whose);
    ui::Ui::NumberResult courseRow(ui::Ui& ui, float y, float high, int32_t& course);
    bool markChoice(ui::Ui& ui, float y, uint8_t& mode);
    void openSheet(Sheet sheet);
    void sheetPanel(ui::Ui& ui);
    float sheetRow(const ui::Ui& ui, float y, size_t rows) const;
    void rulesSheet(ui::Ui& ui, float y);
    void failuresSheet(ui::Ui& ui, float y);
    void weatherSheet(ui::Ui& ui, float y);
    void sheetOptions(std::vector<Option>& all) const;
    void sheetChoose(int32_t value);
    void openBriefing();
    void keepBriefing();
    void briefingPage(ui::Ui& ui);

    // The panel's name of what is selected, beside it the way to its page in the encyclopedia.
    void heading(ui::Ui& ui, std::string_view name, uint16_t kind);
    float row(ui::Ui& ui, float y, std::string_view name, std::string_view value);
    void statusLine(ui::Ui& ui);
    void overPage(ui::Ui& ui, EditorAction& action);
    ItemId playerLater() const; // the player's flight when it is not there from the beginning, else 0
    void mapInput(ui::Ui& ui);
    void tap(double x, double y);
    void tapBeside(double x, double y); // with Shift: the thing there is selected too, or no more
    bool inBox(double x, double y) const;
    void selectBox();
    void showMission();
    void deleteThem();
    // `how`: Save, SaveLeave or SaveShare.
    void save(EditorAction& action, EditorAction::What how);
    void saveInto(EditorAction& action); // the file it was opened from
    void askName(std::string_view more); // after the file's own name

    MissionDocument& document_;
    Clipboard& clipboard_;
    EditorFacts facts_;
    GroundHeight ground_ = [](double, double) { return 0.0; };
    mutable std::unordered_map<uint64_t, double> heights_;
    MapCamera camera_;
    bool shown_ = false; // the mission was brought into view since it was opened
    std::string file_;
    bool own_ = false;
    bool recordingBehind_ = false;

    // The page's parts, in points.
    float barHigh_ = 58.0f;
    float panelWide_ = 330.0f;
    ui::Box map_;
    ui::Box panel_;
    ui::Box strip_;
    ui::Box zoom_;

    Tab tab_ = Tab::Route;
    Mode mode_ = Mode::Select;
    ui::Box banner_;     // what the mode asks for, over the map
    uint16_t asked_ = 0; // the kind whose page in the encyclopedia is wanted
    Pick pick_ = Pick::Aircraft;
    size_t pickPilot_ = 0;
    float pickY_ = 0.0f;
    uint8_t newType_ = 0;      // of the next new flight: as last chosen
    uint8_t newSide_ = 0;      // 0: the player's
    std::vector<ItemId> made_; // here: until its load is chosen it follows the task
    std::array<int64_t, 3> stepsOf_{};
    uint32_t stepsJoin_ = 0;
    ItemId loadsOf_ = 0; // whose loads are shown: another's begin at the one it has

    Sheet sheet_ = Sheet::None;
    UnitSign newSign_ = UnitSign::AirDefence;
    std::array<uint16_t, 5> newKinds_{}; // by the sign: as last chosen
    int16_t newHeading_ = 0;
    uint8_t unitSide_ = 0; // 0: not the player's
    uint8_t newMark_ = 0;
    int64_t kindsOf_ = 0; // whose kinds are shown
    std::vector<char> titleText_;
    size_t titleLength_ = 0;
    std::vector<char> briefText_;
    size_t briefLength_ = 0;
    std::string titleWas_;
    std::string briefWas_;

    std::vector<Mark> marks_;
    Gesture gesture_ = Gesture::None;
    double downX_ = 0.0;
    double downY_ = 0.0;
    MapPoint grabbed_; // the ground under the finger that moves the map
    double grabScale_ = 1.0;
    Picked dragged_;
    double dragX_ = 0.0; // from the pointer to the mark
    double dragY_ = 0.0;
    uint32_t joins_ = 0; // the last number given to what is one step of the history
    bool dragMoved_ = false;
    double boxX_ = 0.0; // the box's corner under the pointer; the other one is where it was pressed
    double boxY_ = 0.0;
    bool boxAdds_ = false;
    double pointerX_ = -1.0;
    double pointerY_ = -1.0;

    Over over_ = Over::None;
    bool overNew_ = false;                                // it is built the first time
    EditorAction::What saves_ = EditorAction::What::Save; // what follows once it is saved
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
