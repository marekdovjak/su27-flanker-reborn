// The outside view turned and zoomed by the mouse and by touch (.claude/docs/scene.md "The outside view by the mouse
// and touch"): the picture's own look over the original's outside view (F2), kept apart from the original's state: a
// heading and a pitch added to its angles and a factor on its distance. The views add it where the original places
// the camera, so the numpad's steps, the original's limits and the camera kept above the ground still apply, and the
// look none gives the original's camera exactly. The gestures (a drag, the wheel, a finger's drag, two fingers' pinch)
// move a target; the look shown follows it eased by time (the modern picture at each refresh; classic flat takes the
// target at each simulation frame). Nothing here reaches the simulation. Portable, no <cmath>.
#pragma once

#include "core/Types.h"
#include "scene/PoseSmoothing.h"

#include <array>
#include <cstddef>
#include <cstdint>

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
};

// The outside camera turned from the look it was placed with to another (the modern picture's look shown): `offset`
// (the eye from the subject, world units) and `axes` (the camera's, rows) of the placed camera on input, turned on
// output; the eye kept at the floor or above it by raising the pitch (`subjectY` the subject's height as drawn). False,
// nothing changed, when the look gives the placed camera.
bool turnOutsideCamera(const OutsidePlacement& placed, const OutsideLook& look, double subjectY, smooth::Vec3d& offset,
                       smooth::Axes3d& axes);

} // namespace reborn::scene
