// The outside view turned and zoomed by the mouse and by touch (.claude/docs/scene.md "The outside view by the mouse
// and touch"): the picture's own look over the original's outside view (F2), kept apart from the original's state: a
// heading and a pitch added to its angles and a factor on its distance. The views add it where the original places
// the camera, so the numpad's steps, the original's limits and the camera kept above the ground still apply, and the
// look none gives the original's camera exactly. The gestures (a drag, the wheel, a finger's drag, two fingers' pinch)
// move a target; the look shown follows it eased by time (the modern picture at each refresh; classic flat takes the
// target at each simulation frame). The numpad's own steps are the original's state; the modern picture shows the
// camera following them evenly (OutsideFollow), a key held given again at each frame (CameraKeysHeld). Nothing here
// reaches the simulation. Portable, no <cmath>.
#pragma once

#include "core/Types.h"
#include "scene/PoseSmoothing.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace reborn::data
{
struct ProgramSettings;
}

namespace reborn::scene
{

// The original's angles: a whole turn.
inline constexpr double kAngleTurn = 16384.0;

// The look over the outside view: none is the original's camera.
struct OutsideLook
{
    double heading = 0.0; // added to the view's heading, in the original's angles (0x4000 a turn; -0x2000..0x2000)
    double pitch = 0.0;   // added to its pitch (the sum within the original's -0x1000..0x1000)
    double zoom = 1.0;    // its distance times this (within the original's least and most)

    bool none() const
    {
        return heading == 0.0 && pitch == 0.0 && zoom == 1.0;
    }

    bool operator==(const OutsideLook&) const = default;
};

// Which ways of a drag are turned round.
enum class LookInvert : uint8_t
{
    None,
    Across, // a drag to the right turns the other way
    Up,     // a drag down lowers the camera
    Both
};

// The look's settings (app.md "The settings": `outside-*`).
struct OutsideLookSettings
{
    uint32_t turnDegrees = 180; // a drag across the window's height turns by so many degrees
    LookInvert invert = LookInvert::None;
    uint32_t wheelPercent = 15;      // a notch of the wheel: the distance so many percent nearer or farther
    uint32_t nearestPercent = 10;    // the look's zoom from so many percent of the numpad's distance
    uint32_t farthestPercent = 1000; // to so many
    uint32_t easeMs = 60;            // the look shown follows the target by this time constant (0: at once)
};

// Those of the player's settings.
OutsideLookSettings outsideLookSettings(const data::ProgramSettings& settings);

// The look's target, moved by the gestures, and the look shown, eased after it.
class OutsideLookControl
{
public:
    void setSettings(const OutsideLookSettings& settings);

    const OutsideLookSettings& settings() const
    {
        return settings_;
    }

    // A drag of so many window heights to the right and down: the camera round its object (a drag to the right moves
    // it to the left round the object, as the numpad's 4, and turns the view to the right; a drag down raises it, as
    // the numpad's 8), unless inverted.
    void drag(double across, double down);
    // Notches of the wheel, positive away from the player: nearer.
    void wheel(double notches);
    // Two fingers' distance apart now over before: more than 1 (spread) brings it nearer.
    void pinch(double ratio);
    // The original's camera again (the target none; the look shown eases to it).
    void reset();
    // The target as the views limited it at a frame (Views::outsideLook after it): the pitch, the zoom and the raise
    // above the ground taken, so nothing builds up past a limit.
    void limitTo(const OutsideLook& limited);
    // The look shown on by so many µs towards the target (by the time constant; at once without one). The heading
    // the shortest way round.
    void ease(double elapsedUs);

    // The look shown set to the target (classic flat follows the frames).
    void jump()
    {
        shown_ = target_;
    }

    const OutsideLook& target() const
    {
        return target_;
    }

    const OutsideLook& shown() const
    {
        return shown_;
    }

private:
    void clampZoom();

    OutsideLookSettings settings_{};
    OutsideLook target_{};
    OutsideLook shown_{};
};

// One finger drags, two pinch (positions in the window's pixels); more fingers do nothing until fewer are down.
class TouchGestures
{
public:
    static constexpr size_t kFingers = 10;

    struct Gesture
    {
        bool drag = false; // one finger moved by dx, dy
        double dx = 0.0;
        double dy = 0.0;
        bool pinch = false; // two fingers apart by ratio times what they were
        double ratio = 1.0;
    };

    Gesture down(uint64_t finger, double x, double y);
    Gesture move(uint64_t finger, double x, double y);
    Gesture up(uint64_t finger);

    // All fingers let go (the window lost).
    void clear()
    {
        count_ = 0;
    }

    size_t count() const
    {
        return count_;
    }

private:
    struct Finger
    {
        uint64_t id = 0;
        double x = 0.0;
        double y = 0.0;
    };

    size_t find(uint64_t finger) const;

    std::array<Finger, kFingers> fingers_{};
    size_t count_ = 0;
};

// e^-x for x >= 0 (0 past about 700).
double expNegative(double x);
// From one of the original's angles to another the shortest way round (-0x2000..0x2000).
double angleDifference(double to, double from);
// An angle of the original's within -0x2000..0x2000.
double wrapAngle(double angle);

// What the outside view placed its camera from at a picture (Views; scene.md "The outside view by the mouse and
// touch"), for the modern picture to turn it to the look shown at a refresh.
struct OutsidePlacement
{
    bool placed = false; // the outside view drew this picture
    int32_t heading = 0; // the angles the direction was made from (the original's +4 and +10 in), the look's in
    int32_t pitch = 0;
    int32_t lookHeading = 0; // the look's part of them
    int32_t lookPitch = 0;
    double lookZoom = 1.0;    // the look's zoom the distance was made with
    int32_t distance = 0;     // the eye's distance from the object as placed (world units)
    int32_t baseDistance = 0; // the original's (without the look's zoom)
    int32_t nearest = 0;      // the distance's least and most (world units)
    int32_t farthest = 0;
    int32_t floor = 0; // the lowest the eye may be where it was placed (world units, up)
    // The eye's shift in the object's axes, in the offset (a ship's place, an object on the ground looked at higher).
    smooth::Vec3d shift{};
};

// The camera shown less the outside view's own (the numpad's steps followed): none is the camera as placed.
struct OutsideLag
{
    double heading = 0.0;  // added to the view's angles, in the original's
    double pitch = 0.0;    // (the sum within the original's limits)
    double distance = 1.0; // its distance times this
    smooth::Vec3d shift{}; // added to the eye: OutsideFollow gives it in the object's axes

    bool none() const
    {
        return heading == 0.0 && pitch == 0.0 && distance == 1.0 && shift.x == 0.0 && shift.y == 0.0 && shift.z == 0.0;
    }
};

// The modern picture's camera after the outside view's own (the numpad's turns and zooms, the views' own raises),
// which moves by steps at the simulation's frames: at each refresh two followers in a row, each by the same time
// constant, so that a held key's steps make one even motion (one follower alone starts anew at each step). Taken at
// once: the first picture of an outside view, another view, another object, the time constant 0.
class OutsideFollow
{
public:
    void setEaseMs(uint32_t ms)
    {
        easeMs_ = ms;
    }

    uint32_t easeMs() const
    {
        return easeMs_;
    }

    // The next picture is taken at once (another picture than the modern one is shown).
    void forget()
    {
        following_ = false;
    }

    // A refresh of the picture of `object` in the view `view`, so many µs after the last: how far the camera shown is
    // from the placed one. `ahead` (CameraKeysHeld::ahead): the followed camera is the placed one moved by it.
    OutsideLag follow(uint32_t view, uint32_t object, const OutsidePlacement& placed, double elapsedUs,
                      const OutsideLag& ahead = OutsideLag{});

private:
    struct Place
    {
        double heading = 0.0;
        double pitch = 0.0;
        double distance = 0.0;
        smooth::Vec3d shift{};
    };

    uint32_t easeMs_ = 60;
    bool following_ = false;
    uint32_t view_ = 0;
    uint32_t object_ = 0;
    Place between_{}; // the first follower
    Place shown_{};   // the second, after the first
};

// The original's steps of the outside view's camera by one key: 4 and 6 turn, 8 and 2 raise (more with one of the
// modifiers but the Shifts held), * and / the distance times this / 0x4000.
inline constexpr int16_t kOutsideTurnStep = 0x80;
inline constexpr int16_t kOutsideTurnStepFaster = 0x200;
inline constexpr int16_t kOutsideRaiseStep = 0x44;
inline constexpr int16_t kOutsideRaiseStepFaster = 0x111;
inline constexpr int32_t kOutsideNearer = 0x3333;
inline constexpr int32_t kOutsideFarther = 0x5000;
inline constexpr uint16_t kOutsideFasterModifiers = 0x3C;

// The camera's keys of the numpad held down in the window while the modern picture shows an outside view: given again
// at the frames by the clock, not by the keyboard's repeat, which waits up to half a second after the press and then
// comes unevenly to the frames. As many a second as the keyboard's fastest repeat gives (about 30). Between the frames
// the part of a step the clock has come to is told to the camera shown (`ahead`), so it moves evenly.
class CameraKeysHeld
{
public:
    static constexpr double kWaitUs = 110000.0; // from the press to the first given again (a short press: one step)
    static constexpr double kEveryUs = 31250.0; // from one to the next: the original's fastest pictures
    static constexpr double kZoomEveryUs = 200000.0; // the zoom's: 1 : 3 in a second
    static constexpr uint32_t kMostAtOnce = 8;       // after a stall
    static constexpr size_t kKeys = 16;

    // A key's place on the keyboard (its scan code, 0x100 added for an extended key) is one of the camera's: numpad 7 8
    // 9 4 6 1 2 3, * and /.
    static bool cameraKey(uint16_t place);
    // The camera's key that another key stands for while an outside view is shown, for a keyboard without a numpad: the
    // cursor's , / ; . for 4 6 8 2, the radar zoom's = and - for * and /; 0 for any other. They keep what they do in
    // the game.
    static uint16_t standsFor(uint16_t place);

    void pressed(uint16_t place);
    void released(uint16_t place);
    bool held(uint16_t place) const;
    void clear();

    struct Again
    {
        uint16_t place = 0; // the camera's key
        uint32_t times = 0;
    };

    // At a frame: how many times each held key's camera key is given again, into `again`, their count. Not `even`
    // (another picture or view: the keyboard's own repeat stands): none, the time held passed over.
    size_t frame(uint64_t nowUs, bool even, std::array<Again, kKeys>& again);

    static bool zooms(uint16_t key)
    {
        return key == 0x37 || key == 0x135;
    }

    static double everyUs(uint16_t key)
    {
        return zooms(key) ? kZoomEveryUs : kEveryUs;
    }

    // At a refresh: what the held 4 6 8 2 * / (or the keys that stand for them) have come to by the clock less what was
    // given at the frames (up to a few steps; a little under none just after a frame), as a move of the placed camera
    // within its limits. A ship's place (7 9 1 3) is not told. `modifiers` the keys' (sim::KeyState).
    OutsideLag ahead(uint64_t nowUs, uint16_t modifiers, const OutsidePlacement& placed) const;

private:
    struct Held
    {
        uint16_t place = 0;   // the key held
        uint16_t key = 0;     // the camera's key: the same, or the one it stands for
        bool timed = false;   // sinceUs set (the first frame after the press)
        bool started = false; // given again already: sinceUs the first time's
        uint64_t sinceUs = 0;
        uint64_t given = 0;
    };

    std::array<Held, kKeys> held_{};
    size_t count_ = 0;
};

// The outside camera turned from the look it was placed with to another (the modern picture's look shown), and to the
// place behind the view's own that `lag` gives (its shift in the world's axes): `offset` (the eye from the subject,
// world units) and `axes` (the camera's, rows) of the placed camera on input, turned on output; the eye kept at the
// floor or above it by raising the pitch (`subjectY` the subject's height as drawn). False, nothing changed, when the
// look and the lag give the placed camera.
bool turnOutsideCamera(const OutsidePlacement& placed, const OutsideLook& look, double subjectY, smooth::Vec3d& offset,
                       smooth::Axes3d& axes, const OutsideLag& lag = OutsideLag{});

} // namespace reborn::scene
