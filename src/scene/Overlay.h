// The 2D overlay of a picture (.claude/docs/scene.md "The 2D overlay"): what the original draws over its 3D world, as a
// list of the rasteriser's primitives in the original's 640 x 480 frame (lines, polygons, symbols, texts, pictures in
// frame indices), each with the drawing state it is drawn with (the view centre, the clip rectangle, the colours, the
// fill mode and pattern, the bitmap mode, the font), in the original's order. render/classic draws the list with its
// rasteriser; the reference frames' primitives are the same calls (frames.md "KIND and ITEM").
#pragma once

#include "core/FixedMath.h"
#include "core/Types.h"
#include "scene/HudInputs.h"
#include "scene/InstrumentInputs.h"

#include <array>
#include <optional>
#include <span>
#include <string_view>

namespace reborn::scene
{

enum class OverlayKind : uint8_t
{
    Line,    // a clipped line, both ends drawn (the rasteriser's slot 1)
    Polygon, // a filled polygon (a rectangle's four corners)
    Symbol,  // a one-colour symbol with its hot spot at the place
    Text,    // `count` characters of the font, the top left of the first at the place
    Picture, // an 'I' picture with its hot spot at the place
    Scene,   // the radar screen's camera picture is drawn here (the snapshot's screen camera; nothing of its own)
    Mirror,  // a rear-view mirror's picture is drawn here (the snapshot's mirror `count`; nothing of its own)
};

// The fonts as the reference frames name them (frames.md "KIND and ITEM": 1 the 8 x 8, 2 the 8 x 16, 3 the status
// line's).
enum class OverlayFont : uint8_t
{
    None = 0,
    Font8x8 = 1,
    Font8x16 = 2,
    Status = 3,
};

// What an item is part of, for the modern renderer (.claude/docs/render-modern.md "The overlay"): the cockpit's
// pictures, the HUD's parts fixed on the cockpit, the HUD's parts that lie on the world (made again at each of the
// display's refreshes from the attitude, the item's own place left), the status line (across the window's width), the
// cockpit's instruments and its lamps. The classic renderer draws every item alike.
enum class OverlayPart : uint8_t
{
    None = 0,
    Cockpit,     // a cockpit picture
    Hud,         // the HUD's texts, symbols and lines fixed on its glass
    HudWaypoint, // the waypoint's circle at the director's bank and pitch
    HudTape,     // the heading tape: its frame, ticks and labels
    HudAircraft, // the aircraft symbol turned by the bank
    HudPitch,    // the pitch line and its number
    StatusLine,  // the outside views' status line
    Instrument,  // an instrument of the cockpit: its needles, glyphs, texts, bars
    Lamp,        // a lamp of the cockpit: its box's pixels of the colour colour2 recoloured
};
inline constexpr size_t kOverlayParts = 10;

// Whether a part lies on the world (its place made from the attitude at each refresh).
constexpr bool worldBound(OverlayPart part)
{
    return part == OverlayPart::HudWaypoint || part == OverlayPart::HudTape || part == OverlayPart::HudAircraft ||
           part == OverlayPart::HudPitch;
}

// The clip rectangle in the frame's pixels, both corners inside.
struct OverlayClip
{
    int16_t x1 = 0;
    int16_t y1 = 0;
    int16_t x2 = 639;
    int16_t y2 = 479;
};

// The drawing state as the original's globals hold it.
struct OverlayState
{
    int16_t centreX = 0;
    int16_t centreY = 0;
    OverlayClip clip{};
    uint8_t colour = 0;  // frame indices (the engine's colour + the base)
    uint8_t colour2 = 0; //
    uint8_t fill = 0;    // the fill mode
    std::array<uint8_t, 8> pattern{};
    uint8_t bitmapMode = 0;
    OverlayFont font = OverlayFont::None;
    std::span<const uint8_t> fontBytes; // the converted font (data's Font)
    OverlayPart part = OverlayPart::None;
    // The fields a renderer's own drawing at a mirror's item left (its world, drawn there) and the list has not set
    // since: the renderer takes those from what its drawing left (kInherited*).
    uint8_t inherited = 0;
};

inline constexpr uint8_t kInheritedColour2 = 0x1;
inline constexpr uint8_t kInheritedFill = 0x2;
inline constexpr uint8_t kInheritedPattern = 0x4;
inline constexpr uint8_t kInheritedBitmapMode = 0x8;
inline constexpr uint8_t kInheritedAll = 0xF;

struct OverlayCorner
{
    int16_t x = 0;
    int16_t y = 0;
};

struct OverlayItem
{
    static constexpr size_t kMaxText = 100; // the original's texts are made in buffers of 100

    OverlayKind kind = OverlayKind::Line;
    OverlayState state{};
    int32_t x1 = 0; // a line's first end; a symbol's, a text's, a picture's place
    int32_t y1 = 0;
    int32_t x2 = 0;
    int32_t y2 = 0;
    // A polygon's corners: four for a rectangle, five for the radar screen's patch over its lower corners.
    static constexpr size_t kMaxCorners = 5;
    std::array<OverlayCorner, kMaxCorners> corners{};
    uint8_t cornerCount = 0;
    std::span<uint8_t> symbol;        // the symbol's bytes: its head and rows (prepared in place when drawn)
    std::span<const uint8_t> picture; // the picture's bytes, its colours mapped
    std::array<char, kMaxText> text{};
    int32_t count = 0; // the text's count as given
    // The same places at a sub-pixel precision (the modern renderer's): the integers' values for the original's
    // calls; the HUD's world-bound parts made at a refresh (drawHudWorld) have their own. A line's width in pixels
    // across its run (rows when flatter than 45 degrees, columns when steeper), centred on the place: 1 for the
    // original's lines.
    float fx1 = 0.0f;
    float fy1 = 0.0f;
    float fx2 = 0.0f;
    float fy2 = 0.0f;
    float width = 1.0f;
    // Of a thick line's lines the first has the whole's width here and the whole's middle in its fine places, the
    // others 0 (a renderer that draws the whole at once skips them); 1 for a line alone.
    uint8_t thick = 1;
};

// The cockpit's pictures the cockpit view draws (the original's five: the front and its pans), each with its place.
inline constexpr size_t kCockpitPictureCount = 5;

// The cockpit as its list drew it, for the modern renderer to fill a window wider than 4:3 with the pictures beside
// the panel and their instruments (.claude/docs/render-modern.md "The cockpit's sides"): every one of the five pictures
// (mapped in the cockpit's light, chosen or not), the item the cockpit's pictures begin at and the drawing state then
// (the cockpit picture's offset as the centre, the clip); the items of the instruments (first to end), what they read
// and keep (the slip balls where every picture moved them, shown or not), whether a padlock hides the panel's.
struct CockpitRecord
{
    bool drawn = false;
    uint16_t start = 0;
    OverlayState state{};
    std::array<std::span<const uint8_t>, kCockpitPictureCount> pictures{};
    uint16_t instrumentsStart = 0;
    uint16_t instrumentsEnd = 0;
    OverlayState instrumentsState{};
    InstrumentInputs inputs{};
    InstrumentState instruments{};
    std::span<const uint8_t> attitudeTape; // the attitude ball's picture in the cockpit's light
    bool padlock = false;
    bool lookAway = false;
    std::optional<core::fixed::TrigTables> trig;
};

// The HUD as its list drew it (drawHud), for the modern renderer to draw its world-bound parts again from another
// attitude: the inputs, and for each part whether it was drawn, the item it began at and the drawing state then.
struct HudRecord
{
    bool drawn = false;
    HudInputs inputs{};
    uint16_t subjectId = 0; // the aircraft whose cockpit the HUD is in (its nose the HUD's boresight)
    int16_t centreX = 0;    // the HUD's centre in the frame (its boresight's pixel)
    int16_t centreY = 0;
    std::array<bool, kOverlayParts> parts{};
    std::array<uint16_t, kOverlayParts> start{};
    std::array<OverlayState, kOverlayParts> state{};
};

// The list and the drawing state its calls change (the original's drawing calls, in their order).
class OverlayList
{
public:
    static constexpr size_t kMaxItems = 1100;

    // Empty, the state set: the state the 3D world's drawing left (its colours, fill mode and pattern stay), the
    // view centre (0, 0) and the whole frame's clip.
    void begin(const OverlayState& start);

    size_t count() const
    {
        return count_;
    }

    const OverlayItem& item(size_t i) const
    {
        return items_[i];
    }

    // Items past kMaxItems are counted here, not kept.
    size_t dropped() const
    {
        return dropped_;
    }

    OverlayState& state()
    {
        return state_;
    }

    // The HUD as drawn into this list (drawn false: no HUD).
    HudRecord& hud()
    {
        return hud_;
    }

    const HudRecord& hud() const
    {
        return hud_;
    }

    // The cockpit as drawn into this list (drawn false: no cockpit).
    CockpitRecord& cockpit()
    {
        return cockpit_;
    }

    const CockpitRecord& cockpit() const
    {
        return cockpit_;
    }

    // The cockpit pictures' light as their bytes are mapped (Scene's CockpitPictures; 0 none): a renderer that keeps
    // a picture's copy knows by it when the bytes changed.
    int32_t cockpitLight = 0;

    // The state.
    void setCentre(int16_t x, int16_t y)
    {
        state_.centreX = x;
        state_.centreY = y;
    }

    void setClip(const OverlayClip& clip)
    {
        state_.clip = clip;
    }

    // An engine's colour: the frame index is the colour + the game colours' base.
    void setColour(uint8_t engineColour);
    // The second colour, as the first (a recoloured polygon's: the colour it takes).
    void setColour2(uint8_t engineColour);

    void setFillMode(uint8_t mode)
    {
        state_.fill = mode;
        state_.inherited = static_cast<uint8_t>(state_.inherited & ~kInheritedFill);
    }

    void setBitmapMode(uint8_t mode)
    {
        state_.bitmapMode = mode;
        state_.inherited = static_cast<uint8_t>(state_.inherited & ~kInheritedBitmapMode);
    }

    void setFont(OverlayFont font, std::span<const uint8_t> bytes)
    {
        state_.font = font;
        state_.fontBytes = bytes;
    }

    // The part the next items belong to.
    void setPart(OverlayPart part)
    {
        state_.part = part;
    }

    // The part begins here: its drawing state and its first item recorded in the HUD's record (a HUD part).
    void beginHudPart(OverlayPart part);
    // The rasteriser's slot 13: the clip narrowed to (x1, y1)..(x2, y2) + the view centre; true when not empty.
    bool narrowClip(int32_t x1, int32_t y1, int32_t x2, int32_t y2);

    // The calls.
    void line(int32_t x1, int32_t y1, int32_t x2, int32_t y2);
    // A line at sub-pixel places of a width (the modern renderer's; the integers its places rounded down).
    void lineAt(float x1, float y1, float x2, float y2, float width);
    // A symbol or a text at a sub-pixel place (the modern renderer's).
    void symbolAt(std::span<uint8_t> bytes, float x, float y);
    void textAt(float x, float y, std::span<const char> characters, int32_t count);
    // A line and beside it one more (width 2) or two (3 and up) a pixel down, or right when steeper than 45 degrees.
    void thickLine(int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t width);
    // The same with its ends' places before they were rounded down (the modern renderer's).
    void thickLine(int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t width, const std::array<float, 4>& ends);
    // The polygon of the rectangle's four corners (x1, y1), (x2, y1), (x2, y2), (x1, y2), each cut to 16 bits.
    void rectangle(int32_t x1, int32_t y1, int32_t x2, int32_t y2);
    // The polygon of up to kMaxCorners corners (the radar screen's patch over its lower corners).
    void polygon(std::span<const OverlayCorner> corners);
    // The radar screen's camera picture belongs here: a renderer draws the world through the snapshot's screen camera
    // into the clip in force, then goes on with the items after it (.claude/docs/scene.md "The radar screen").
    void scene();
    // A rear-view mirror's picture belongs here: a renderer draws the world through the snapshot's mirror camera into
    // its own picture and copies it through the mirror's spans into the clip in force (scene.md "The mirrors").
    void mirror(size_t index);
    void symbol(std::span<uint8_t> bytes, int32_t x, int32_t y);
    // `count` characters; the item keeps the first kMaxText of them.
    void text(int32_t x, int32_t y, std::span<const char> characters, int32_t count);
    void picture(std::span<const uint8_t> bytes, int32_t x, int32_t y);
    // The same with its place before it was rounded (the modern renderer's).
    void pictureAt(std::span<const uint8_t> bytes, int32_t x, int32_t y, float fineX, float fineY);

private:
    OverlayItem* add(OverlayKind kind);

    std::array<OverlayItem, kMaxItems> items_;
    size_t count_ = 0;
    size_t dropped_ = 0;
    OverlayState state_{};
    HudRecord hud_{};
    CockpitRecord cockpit_{};
};

} // namespace reborn::scene
