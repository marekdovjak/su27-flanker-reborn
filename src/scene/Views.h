// The views and their cameras (.claude/docs/scene.md "The views"): which view is shown and what its camera is each
// picture, as the original's views place its view camera: the cockpit view F1 (the camera at the player's drawn pose
// and eye, turned by the cockpit's pan; its view rectangle and corners) and the outside views (the object followed,
// its distance and direction, the numpad's commands, the camera kept above the ground): F2 the aircraft, F4 the ground
// units, F8 the ships (a ship's camera place along, up and across it); the tower F3 (from the nearest tower, looking at
// the subject); the chase view F6 (a camera behind the object that lags after it); the two that follow the weapons of
// the aircraft they watch: Outside+ F5 (the outside view's camera) and Chase+ F7 (the chase view's); the map F10 (the
// world from high above, kept while high, the objects' marks, the picked object, the clock) and the clock F11 (its
// face, the time running fast). The renderer's camera takes the pose, the view rectangle and the corners given here.
// The outside view takes the picture's own look over it (the mouse's and touch's turn and zoom, scene.md "The outside
// view by the mouse and touch"), none by default.
#pragma once

#include "core/FixedMath.h"
#include "core/Pose.h"
#include "core/Types.h"
#include "data/ViewTables.h"
#include "scene/OutsideLook.h"
#include "sim/HeadlessFlight.h"
#include "sim/Keys.h"
#include "sim/ObjectHold.h"

namespace reborn::sim
{
class World;
class SimObject;
class Ground;
} // namespace reborn::sim

namespace reborn::scene
{

// A view, by the function key that chooses it (the frames' input `view`); 0 none.
enum class ViewKind : uint8_t
{
    None = 0,
    Cockpit = 1,     // F1
    Outside = 2,     // F2
    Tower = 3,       // F3
    Ground = 4,      // F4
    OutsidePlus = 5, // F5
    Chase = 6,       // F6
    ChasePlus = 7,   // F7
    Ship = 8,        // F8
    Map = 10,        // F10
    Clock = 11,      // F11
};

// The view on the screen as the camera keeps it: its rectangle (right = left + width - 1, bottom = top + height - 1
// when set; the cockpit's pan moves the bottom alone).
struct ViewRect
{
    int16_t left = 0;
    int16_t top = 0;
    int16_t width = 0;
    int16_t height = 0;
    int16_t right = 0;
    int16_t bottom = 0;

    void set(int16_t newLeft, int16_t newTop, int16_t newWidth, int16_t newHeight);
};

// The original's SphereInView (render-classic.md "The camera"): a sphere's centre in camera space, scaled by the
// camera's scale, against the view pyramid widened by 3 radii; -1 outside, 0 in (`scale` the depth's, for the near
// side). The map's objects and the drawn AI aircraft's switches (Views::moveDrawnSwitches) take it.
int32_t sphereInView(int32_t x, int32_t y, int32_t z, int32_t radius, int32_t scale);

// The view's corners at a distance, in the camera's units (a distance of 0 or less is kept as -1).
struct ViewCorners
{
    int16_t left = 0;
    int16_t top = 0;
    int16_t right = 0;
    int16_t bottom = 0;
    int16_t distance = 0;
};

// The camera's scale of a view's corners (Camera_prepare): false when it faults (the original draws no world then).
bool cameraScale(const ViewCorners& corners, core::fixed::Vector3s& scale);

// What a camera's drawing of the world writes into it (the original's AiAircraft_drawState): each AI aircraft that
// camera draws as a model, but the one of `hiddenId`, has its switches' parts moved on to the clock (sim.md "What
// the simulation reads from the picture").
void moveDrawnSwitches(sim::World& world, const core::fixed::Pose& pose, const ViewCorners& corners, uint16_t hiddenId);

// The camera relative to the object it follows (scene.md "The views"), so a renderer that draws the objects between
// the simulation's steps composes the camera each refresh from its subject's smoothed pose (render-modern.md
// "Smooth motion"): the cockpit view's eye and look turned in the subject's axes, the outside view's offset in the
// world's (its axes its own); the tower's eye at its place (or the way from it to the subject shortened), looking at
// the subject.
struct CameraSubject
{
    uint16_t id = 0;                // the object (0: none; the camera drawn as it is)
    bool turnsWithIt = false;       // the cockpit: `offset` and `look` in the subject's axes; else in the world's
    core::fixed::Vector3i offset{}; // the eye from the subject's position (the cockpit: in the subject's axes)
    core::fixed::Axes look{};       // the camera's axes (rows, 1.14): in the subject's axes, or the world's
    bool lags = false;              // the chase camera: `offset` and `look` move from step to step
    // The tower: the eye at `place` in the world, brought nearer the subject by `nearer` halvings of the way left
    // (the eye the subject's position less the way >> nearer; 0: at the place), its look along the line to the subject
    // with the world's down as the camera's.
    bool watches = false;
    core::fixed::Vector3i place{};
    int16_t nearer = 0;
};

// What a view gives the renderer's camera each picture.
struct ViewCamera
{
    core::fixed::Pose pose{}; // the camera in the world: axis 0 right, axis 1 down, axis 2 ahead
    ViewRect rect{};
    ViewCorners corners{};
    CameraSubject subject{};
    OutsidePlacement outside{}; // the outside view's: what its camera was placed from (placed false otherwise)
};

// The views' own commands besides the keys (the original's codes).
inline constexpr uint8_t kCommandEnter = 0;   // entered, or its object changed
inline constexpr uint8_t kCommandLetGo = 1;   // the object let go
inline constexpr uint8_t kCommandWeapon = 2;  // the object's weapon followed
inline constexpr uint8_t kCommandSubject = 3; // the outside view takes the subject

// The cockpit's state flags (the original's cockpit state byte) this code sets.
enum CockpitStateFlag : uint8_t
{
    kCockpitPadlockAircraft = 0x1, // the padlock: on an aircraft
    kCockpitPadlockAirfield = 0x2, // on an airfield
    kCockpitPadlockGround = 0x4,   // on a point of the ground
    kCockpitPadlockAny = 0x7,      // any of them (none takes another's bit away)
    kCockpitLookAway = 0x8,        // the look far off the front: the readouts drawn
    kCockpitChooseItems = 0x10,    // the shown cockpit items to be chosen again
    kCockpitChooseItems2 = 0x20,   // the same, never set
};

// The HUD's centre's height on the cockpit's picture (the original's code sets it: 176); the look's pitch is counted
// from it.
inline constexpr int16_t kHudCentreY = 0xB0;

// A view that follows an object (the original's ObjectView: Outside, Outside+ and Chase+).
struct OutsideViewState
{
    static constexpr uint16_t kFollowWeapons = 0x100; // of mustHave: no object's flag, the weapons it fires followed

    uint16_t mustHave = 0x1010; // flags the object must have
    uint16_t mustNot = 0x100;   // flags it must not have
    sim::ObjectHold object;     // the object followed (held: one gone from the world is looked at a while more)
    int16_t distance = 0x40;    // in 1/64 of the kind's radius
    int16_t heading = -0x555;   // the camera's angles around it
    int16_t pitch = 0x1C7;

    bool followsWeapons() const
    {
        return (mustHave & kFollowWeapons) != 0;
    }
};

// The tower view (F3, the original's TowerView): its place, at the nearest tower's top or beside the subject's path,
// and its zoom (the way to the subject halved so many times; -1 before it was first entered).
struct TowerViewState
{
    core::fixed::Vector3i place{};
    int16_t zoom = -1;
};

// A ship's camera place (the original's globals, every outside view's): along, up and across the ship in fractions of
// its half length, height and width (1.14 of +-1; the numpad's 7 and 1, 9 and 3 by 0x3FF; 5 back to 0).
struct ShipPlace
{
    int16_t along = 0;
    int16_t up = 0;
    int16_t across = 0;
};

// The chase view's camera as it lags after the object, in 1/8 units and axes << 3 (the original's).
struct ChaseCamera
{
    core::fixed::Vector3i position{};
    core::fixed::Vector3i ahead{0, 0x20000, 0};
    core::fixed::Vector3i down{0, 0x20000, 0};
    core::fixed::Vector3i velocity{0, 0x20000, 0};
    int32_t placedAt = 0;     // when it was last moved, in the clock's sub-steps
    int32_t catchUpUntil = 0; // until when it moves faster
};

// The cockpit view's look (the original's pan and its angles).
struct CockpitViewState
{
    int16_t lookX = 0; // the pan across, in pixels of the cockpit's panorama (steps of 0x140, within +-0x500)
    int16_t lookY = 0; // up (steps of 0xA0, within -0xF0..0x30C)
    int16_t lookHeading = 0;
    int16_t lookPitch = 0;
    int16_t pictureX = 0; // the cockpit picture's offset (-lookX, lookY)
    int16_t pictureY = 0;
    uint8_t state = 0; // CockpitStateFlag
};

// The cockpit view's padlock (scene.md "The padlock"): what the look follows; whether it does is the cockpit's state
// (kCockpitPadlock*).
struct CockpitPadlock
{
    static constexpr int32_t kGroundPoint = -1;

    sim::ObjectHold target; // the aircraft last chosen: kept when a key of the pan ends the padlock
    // The point otherwise: an airfield's place by its slot, or the ground's.
    int32_t airfield = kGroundPoint;
    core::fixed::Vector3i ground{};
    int32_t hold = 0; // the pictures it lasts out of sight
};

// The map's flags (the original's).
enum MapFlag : uint8_t
{
    kMapShown = 0x1,           // the map is the view shown
    kMapRedraw = 0x2,          // its world to be drawn again (else the kept picture)
    kMapPicked = 0x4,          // an object picked (pickedId): the views that follow an object start at it
    kMapClickPending = 0x8,    // a click to look at, at the next picture
    kMapPickedOnScreen = 0x10, // the picked object's mark drawn this picture (its label then)
    kMapShowAll = 0x20,        // every object shown (the mission's option), not only what the player's side knows
};

// The map (F10, the original's MapView): its camera's place straight above the ground (its axes fixed: looking down),
// its flags, the click and the picked object.
struct MapViewState
{
    static constexpr core::fixed::Vector3i kStart{0xEE096, 0x4F5857, 0x14BD67};

    core::fixed::Vector3i position = kStart; // x, the height, z
    uint8_t flags = kMapRedraw;
    std::array<uint8_t, 5> sideColours{7, 0xD, 0xE, 0xC, 3}; // engine colours by side
    int32_t clickX = 0;
    int32_t clickY = 0;
    int32_t pickedX = 0; // the picked object's mark on the screen
    int32_t pickedY = 0;
    int16_t pickedId = 0;
};

// A mark of an object on the map: its place on the original's 640 x 480 screen, its colour (an engine colour) and its
// glyph (MapGlyph).
enum class MapGlyph : uint8_t
{
    None,     // no mark (the object counts for the click all the same)
    Symbol,   // data::MapTables::symbols[index]
    Aircraft, // data::MapTables::aircraftSymbols[index]: by its class and heading
};

struct MapMark
{
    int32_t x = 0;
    int32_t y = 0;
    uint8_t colour = 0;
    MapGlyph glyph = MapGlyph::None;
    uint8_t index = 0;
    uint16_t id = 0;
};

// What the map drew at its last picture, for the overlay: its world drawn again (and kept) or the kept picture, the
// marks in their order (an object may come more than once), the cursor.
struct MapPicture
{
    static constexpr size_t kMaxMarks = 1024;

    bool redrawn = false;
    std::array<MapMark, kMaxMarks> marks{};
    size_t markCount = 0;
    size_t marksLeftOut = 0;
};

// The map's camera's view on the screen as the original's camera prepares it from the map's rectangle (640 x 480) and
// corners (+-0x4000 across, +-0x3000 up and down at 0x4000): the scale and the half sizes its marks are placed by.
inline constexpr int16_t kMapScaleX = 0x3000;
inline constexpr int16_t kMapScaleY = 0x4000;
inline constexpr int16_t kMapScaleZ = 0x3000;
inline constexpr int16_t kMapHalfWidth = 321;
inline constexpr int16_t kMapHalfHeight = 241;

// The map's camera's numpad command (the original's MapView command): 8 and 2 along x, 4 and 6 along z, * nearer and
// / farther, each by the height >> 5 (>> 3 with a modifier but the Shifts), within the map's limits; 5 the start; every
// key the world drawn again.
void mapCommand(MapViewState& map, uint8_t key, uint16_t modifiers);

// The clock's digits from the steps of 1/16 s since the mission's midnight: the day (from 1) in two digits (its tens
// as they are: 10 and more from the 100th day), then hh mm ss.
struct ClockDigits
{
    std::array<uint8_t, 8> digits{};
};
ClockDigits clockDigits(uint32_t steps);

// The views of a flight: the keys they take (sim::ViewKeys) and the camera of each picture.
class Views final : public sim::ViewKeys
{
public:
    // The game's data the views read (the cockpit view's rectangle, the screen's aspect, the pan's bottoms, the
    // pilot's eye) come from the world's GameData.
    Views() = default;

    // sim::ViewKeys: a view's F-key, a command or the peek, as the key handler meets it.
    void viewKey(sim::World& world, uint8_t key) override;
    // sim::ViewKeys: a numpad key to the current view's command (the cursor buttons' turns).
    void viewCommand(sim::World& world, uint8_t key) override;
    // sim::ViewKeys: what a step tells the views (scene.md "The views that follow a weapon", "After an ejection and a
    // crash").
    void weaponReleased(sim::World& world, const sim::SimObject& shooter, sim::SimObject& weapon) override;
    void seatMade(sim::World& world, const sim::SimObject& from, sim::SimObject& seat) override;
    void flightOver(sim::World& world) override;

    // The original's ViewFrame up to the view's drawing: the player followed when its aircraft is placed, the subject
    // checked (the player gone: the first aircraft), the wanted view entered, then the current view's camera placed
    // (its draw without the drawing). False when there is no subject (nothing is drawn).
    bool frame(sim::World& world);
    // What the picture's drawing writes into the world (the original's AiAircraft_drawState): each AI aircraft the
    // view's camera draws as a model has its switches' parts moved on to the clock (sim.md "What the simulation reads
    // from the picture"). Called by frame when the world is drawn.
    void moveDrawnSwitches(sim::World& world) const;

    ViewKind current = ViewKind::None;
    ViewKind wanted = ViewKind::None;
    ViewKind f1 = ViewKind::Cockpit; // what F1 shows: the cockpit, or the outside view once the player is gone
    sim::ObjectHold subject;         // the aircraft whose cockpit is shown, or the seat its pilot is in
    bool followedPlayer = false;
    // A click of the mouse on the map (the window's, in the original's 640 x 480 screen): picked at the next picture.
    // Nothing while the map is not shown.
    void mapClick(int32_t x, int32_t y);

    ViewCamera camera{};
    // What the view's drawing writes for the picture's end: the eye's height and the g the palette fades by.
    int32_t eyeHeight = 0;
    int16_t gLoad = 0;
    bool drawn = false; // the last frame placed the camera
    // The 3D world drawn this picture (the map's kept picture and the clock draw none: false).
    bool worldDrawn = false;
    // The map's own picture or the clock's: its world kept (the map's redrawn), the clock's picture made (entered).
    bool clockEntered = false;
    // The cockpit's items this picture a pixel lower: its shake (the pictures left are the player's, counted here).
    bool cockpitLower = false;

    CockpitViewState cockpit{};
    CockpitPadlock padlock{};
    OutsideViewState outside{};
    TowerViewState tower{};
    OutsideViewState ground{0x810, 0x200, {}, 0x40, -0x555, 0x1C7};
    OutsideViewState outsidePlus{0x1110, 0, {}, 0x40, -0x555, 0x1C7};
    OutsideViewState chase{0x1010, 0x100, {}, 0x40, 0, 0};
    OutsideViewState chasePlus{0x1110, 0, {}, 0x40, 0, 0};
    OutsideViewState ship{0xA10, 0, {}, 0x40, -0x555, 0x1C7};
    ShipPlace shipPlace{};
    MapViewState map{};
    MapPicture mapPicture{};
    // The mouse's place in the original's 640 x 480 screen (the map's cursor; the picture's own input): set to the
    // middle when the map is entered, as the original sets its cursor, and moved by the window.
    int32_t cursorX = 320;
    int32_t cursorY = 240;
    // Told when the map is left: the time of day's countdown and the palette at once (the original's picture's end,
    // called by the map's leave). Null: the time of day's alone.
    sim::PictureListener* pictureEnds = nullptr;
    // The two that follow weapons: the aircraft whose weapons are followed, the weapon it released since the last
    // picture, the distance the view had before it took one.
    sim::ObjectHold weaponsOf;
    sim::ObjectHold weaponReleasedNow;
    int16_t distanceBefore = 0;
    ChaseCamera chaseCamera{};
    // The outside view's camera (the original's globals): the direction from the object, the distance, the offset,
    // the shift of ground units' and ships' cameras, the clock until a dead object is left.
    core::fixed::Vector3s outsideDirection{};
    int32_t outsideDistance = 0;
    core::fixed::Vector3i outsideOffset{};
    core::fixed::Vector3s outsideShift{};
    int32_t goneClock = 0;
    // The outside views' target (F9, the original's one for all of them): the camera looks past the object at it while
    // it is alive and within 12 km of it.
    sim::ObjectHold outsideTarget;

    // The picture's own look over the outside view (the mouse's and touch's; none: the original's camera exactly):
    // given before a frame, limited where the camera is placed (the pitch and the zoom to the original's limits, the
    // pitch raised to keep the eye above the ground), so read back after it. With the look not none the eye is also
    // kept above the ground's height under it by the picture's own ground (`lookGround`, null: the original's
    // lowest only), never the simulation's (its blocks' cache is the simulation's).
    OutsideLook outsideLook{};
    sim::Ground* lookGround = nullptr;
    // What the camera was last placed from (its look's whole parts among them).
    OutsidePlacement outsidePlacement{};

    // The peek (numpad 0 held): the view and the cockpit's look before it.
    bool peekReady = true;
    ViewKind viewBeforePeek = ViewKind::None;
    int16_t peekLookX = 0;
    int16_t peekLookY = 0;
    uint8_t peekState = 0;

private:
    void peek(sim::World& world, uint8_t key);
    void followPlayer(sim::World& world);
    bool playerGone(sim::World& world);
    void switchToWanted(sim::World& world);
    // The wanted view is not the current one.
    bool switches() const;
    void enter(sim::World& world, ViewKind view);
    void leave(sim::World& world, ViewKind view);
    void command(sim::World& world, ViewKind view, uint8_t key);
    void next(sim::World& world, ViewKind view);
    // The state of a view that follows an object (null: another view).
    OutsideViewState* objectView(ViewKind view);

    void cockpitEnter(sim::World& world);
    void cockpitCommand(sim::World& world, uint8_t key);
    void cockpitDraw(sim::World& world);

    // Padlock.cpp: the padlock's key (numpad *), and each picture before the camera.
    void padlockKey(sim::World& world);
    void padlockAirfield(const sim::World& world, const sim::SimObject& subject);
    void padlockGround(const sim::World& world);
    void padlockNextAircraft(sim::World& world, const sim::SimObject& subject);
    void padlockPicture(sim::World& world, const sim::SimObject& subject);
    void padlockLetGo(sim::World& world);

    // What every view that follows an object does: entered, the next object, a weapon released taken.
    void objectEnter(sim::World& world, ViewKind view);
    void objectNext(sim::World& world, ViewKind view);
    void objectFollowWeapon(sim::World& world, ViewKind view);

    void outsideCommand(sim::World& world, ViewKind view, uint8_t key);
    void outsidePlace(sim::World& world, OutsideViewState& state, const sim::SimObject& watched);
    int32_t outsideFloor(const core::fixed::Vector3i& eye);
    void outsideDraw(sim::World& world, ViewKind view);
    // F9: the next aircraft near the object as the outside views' target.
    void nextOutsideTarget(sim::World& world, const sim::SimObject* watched);
    // The camera's direction and offset past the object at the target; false (the target let go) without one alive
    // within reach.
    bool aimAtOutsideTarget(const sim::SimObject& watched);

    // TowerView.cpp: the tower view (F3).
    void towerEnter(sim::World& world);
    void towerNext(sim::World& world);
    void towerCommand(uint8_t key);
    void towerDraw();

    // MapView.cpp: the map (F10) and the clock (F11).
    void mapEnter(sim::World& world);
    void mapLeave(sim::World& world);
    void mapNext(sim::World& world);
    void mapDraw(sim::World& world);
    void mapObject(const sim::World& world, const sim::SimObject& object, const core::fixed::Pose& own);
    void clockEnter(sim::World& world);
    void clockLeave(sim::World& world);

    // ChaseView.cpp
    void chaseCommand(sim::World& world, ViewKind view, uint8_t key);
    void chaseWanted(sim::World& world, const sim::SimObject& watched, ChaseCamera& wanted) const;
    void chaseDraw(sim::World& world, ViewKind view);
    void chaseShow(sim::World& world, const core::fixed::Vector3i& eye, const core::fixed::Vector3s& up);
};

// The outside view's limits (the original's): the eye's distance at most, its lowest height and the pitch the
// camera is raised to at most to keep it there; with the look over it the eye kept so far above the ground too.
inline constexpr int32_t kOutsideMostDistance = 96000;
inline constexpr int32_t kOutsideLowest = 0x20;
inline constexpr int16_t kOutsidePitchMost = 0xE38;
inline constexpr int32_t kLookAboveGround = 0x40;
// The pitch the camera is raised by at a time while it is too low (the numpad's 8 without a modifier).
inline constexpr int16_t kOutsideRaise = 0x44;
// F9's target: chosen nearer than 10 km to the object (its approximate length), looked at while within 12 km.
inline constexpr int32_t kTargetNearest = 320000;
inline constexpr int32_t kTargetFarthest = 0x5DC00;

// The outside view's camera placed (the original's, after its command): the distance at least `least` (in 1/64 of
// the radius, the state's), the direction from the angles, the distance times the radius at most kOutsideMostDistance
// (the state's distance cut to it), the offset the direction times it. With the look over it: its heading added, its
// pitch added within the original's -0x1000..0x1000 (the look's pitch cut so), the distance times its zoom within the
// least and the most (the look's zoom cut so); its angles in whole units. The look none: the original's exactly.
struct OutsideGeometry
{
    core::fixed::Vector3s direction{}; // from the eye to the object, 1.14
    int32_t distance = 0;              // world units
    core::fixed::Vector3i offset{};    // the object's position less the eye's
    OutsidePlacement placement{};      // what it was placed from (placed and floor not set)
};
// (The state is the outside view's or Outside+'s.)
OutsideGeometry placeOutside(const core::fixed::TrigTables& trig, OutsideViewState& outside, OutsideLook& look,
                             int16_t radius, int16_t least);

// The cockpit view's command (the original's): the numpad's look around (4/6 across by 0x140, 8/2 up and down by 0xA0,
// 7/9/1/3 both, 5 ahead, 0 down at the panel's foot, . at the panel, the padlock's keys: what they choose or let go is
// the views'); false for a key it does not take (the pan is not set again then).
bool cockpitLookKey(CockpitViewState& cockpit, uint8_t key);

// What the pan gives the fire control: its look, unless a padlock holds it.
struct CockpitLookOut
{
    bool fireControl = false;
    int16_t lookAzimuth = 0;
    int16_t lookElevation = 0;
};

// The pan after a command (the original's): clamped, evened to its steps (across 0x140, up 0xA0; down only to the
// panel) or with a padlock on to 4 and 2 pixels and kept above the padlock's floor, the cockpit picture's offset, the
// view's bottom by the pan's column (the whole screen when ejected), the look's heading and pitch from it, the fire
// control's look (none ahead below 0x75, 0xCC more up to 0xE8) and the "look away" flag.
CockpitLookOut applyCockpitPan(CockpitViewState& cockpit, ViewRect& rect, const data::ViewTables& tables, bool ejected,
                               int16_t hudY);

// The cockpit view's corners for its view rectangle (the original's enter): +-10,000 across, the height's by the
// rectangle's aspect times the screen's, at 0x43A8.
ViewCorners cockpitCorners(const ViewRect& rect, int16_t aspectNumerator, int16_t aspectDenominator);
// The camera's rectangle and corners as the cockpit view sets them when it is entered; the other views keep them.
void setWholeScreen(ViewCamera& camera, const data::ViewTables& tables);

} // namespace reborn::scene
