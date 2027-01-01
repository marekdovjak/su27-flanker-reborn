// The menu's and the editor's elements (.claude/docs/ui.md): buttons, choices, switches, sliders, numbers, lists,
// fields of text. A page is a function that names its elements each time it is built, once for every input and once
// to be drawn; an element says at once what the input did with it. The same elements answer a mouse, fingers, keys and
// a gamepad. Knows no window, no GL and no game. Portable.
#pragma once

#include "core/Types.h"
#include "ui/Canvas.h"

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace reborn::ui
{

enum class Direction : uint8_t
{
    Left,
    Right,
    Up,
    Down,
};

struct Input
{
    enum class Kind : uint8_t
    {
        None,     // the page built only to be drawn
        Move,     // the pointer at (x, y) of the window's pixels
        Down,     // the left button or a finger
        Up,       // let go
        Cancel,   // the pointer is gone
        Wheel,    // notches up: `amount`; what scrolls by them: `scroll`
        Go,       // the next element that way: `direction`
        Next,     // Tab
        Previous, // Shift+Tab
        Press,    // Enter, the space bar, the pad's lower button
        Back,     // Escape, the pad's right button
        PageUp,
        PageDown,
        Home,
        End,
        Text,  // typed or pasted into a field
        Erase, // Backspace
        Delete,
        SelectAll,
        Copy,
        Cut,
    };
    Kind kind = Kind::None;
    Direction direction = Direction::Down;
    bool finger = false;
    bool shift = false; // the selection goes with the cursor
    float x = 0.0f;
    float y = 0.0f;
    float amount = 0.0f;
    float scroll = 0.0f;   // the notches as the system wants a list moved (the other way with its natural scrolling)
    std::string_view text; // must live until the page is built
};

// The window: its size in pixels, the pixels of a point, what the system keeps for itself at the edges (pixels).
struct Area
{
    float width = 1280.0f;
    float height = 720.0f;
    float scale = 1.0f;
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;
};

enum class ButtonKind : uint8_t
{
    Plain,
    On,   // the one chosen
    Go,   // the green one: into the aircraft
    Red,  // what cannot be taken back
    Dim,  // cannot be pressed
    Bare, // only its text (a column's name)
};

struct ButtonLook
{
    ButtonKind kind = ButtonKind::Plain;
    float size = 17.0f;
    Align align = Align::Middle;
    std::string_view sub; // a smaller line under the text
    float opacity = 1.0f; // the text's
};

// The colours the pages share.
inline constexpr Colour kInk = colour(0x0D1514);
inline constexpr Colour kPanel = colour(0x121D1C);
inline constexpr Colour kWell = colour(0x0A1110);
inline constexpr Colour kGreen = colour(0x2F8A5B);
inline constexpr Colour kChosen = colour(0x2F6B4C);
inline constexpr Colour kLight = colour(0xFFFFFF);

class Ui
{
public:
    // The canvas must live while this does. `spoken`: room for the words of the page drawn last (for a test, and
    // later for a voice); may be empty.
    explicit Ui(Canvas& canvas, std::span<char> spoken = {});

    // ---- a build of the page

    // The layout's size for a window: points, made smaller where the page would not fit (`least` its smallest size) and
    // a little larger where there is much more room than `usual`.
    void setArea(const Area& area, const Box& least, const Box& usual);

    float width() const
    {
        return width_;
    }

    float height() const
    {
        return height_;
    }

    // The whole window in points, the system's edges too: for what lies under everything.
    Box window() const;

    float unit() const
    {
        return unit_;
    }

    // Larger letters in the same boxes, the small ones enlarged the most: for a display of a few inches. The sizes and
    // the lines' heights a page gives stay those of the usual letters.
    void setLargeLetters(bool large)
    {
        large_ = large;
    }

    bool largeLetters() const
    {
        return large_;
    }

    // What a size is drawn as, and what a line of it takes at least: for a page that measures its texts itself.
    float letters(float size) const;
    float lines(float size, float high) const;

    void begin(const Input& input, uint64_t milliseconds);
    void end();

    // The time of this pass, in ms, as begin() got it.
    uint64_t now() const
    {
        return now_;
    }

    // Something moves by itself: build and draw again at the next picture.
    bool moving() const
    {
        return moving_;
    }

    // Something is pressed and not let go yet.
    bool holding() const
    {
        return held_ != 0;
    }

    // Escape or the pad's right button, once: the page asks for it after its elements (a field takes it first).
    bool back();

    // For what lies under all elements (the editor's map), after them: whether no element took this input; and the
    // input taken by the page itself.
    bool free() const
    {
        return !used_ && enabled_ && held_ == 0;
    }

    void take()
    {
        used_ = true;
    }

    // This build's input, its place in points.
    const Input& input() const
    {
        return input_;
    }

    Canvas& canvas()
    {
        return canvas_;
    }

    // Elements named from here on do nothing (they lie under a question).
    void enable(bool on)
    {
        enabled_ = on;
    }

    bool enabled() const
    {
        return enabled_;
    }

    // ---- the elements. A name is the element's for good, unlike on the page; where it was pressed is kept by it.

    bool button(std::string_view name, const Box& box, std::string_view text, const ButtonLook& look = {});
    // One of several beside each other; true when another was chosen (`chosen` is then it). chosen past the end: none.
    bool choice(std::string_view name, const Box& box, std::span<const std::string_view> texts, size_t& chosen,
                float size = 15.0f);
    // On or off, 56 x 30; what is pressed is the whole of `box`, its right end the switch.
    bool toggle(std::string_view name, const Box& box, bool& on);
    // 0..1 along the box, in steps of `step` (keys go by them too).
    bool slider(std::string_view name, const Box& box, float& value, float step);
    // A number's text between − and +: -1 or 1 pressed, 0 nothing. Held down it goes on, faster and faster.
    int32_t stepper(std::string_view name, const Box& box, std::string_view text, float size = 17.0f);

    // A number of many steps between − and +. A press on it or Enter takes it in hand: − and + then go by the page's
    // larger step, digits write it (Enter or going elsewhere takes them, Escape does not). Pressed again it is let go.
    struct NumberResult
    {
        int32_t by = 0;     // as of a stepper
        bool large = false; // by the larger step
        bool typed = false; // `value` was written, held to the lowest and the highest
        int32_t value = 0;

        bool any() const
        {
            return by != 0 || typed;
        }
    };

    // `text`: the number as it is shown; `low` and `high` of what is written, in what the text counts in.
    NumberResult number(std::string_view name, const Box& box, std::string_view text, int32_t low, int32_t high,
                        float size = 17.0f);

    // A time of day between − and +. Its hours, minutes and seconds are taken in hand by a press or by Enter: − and +
    // go by that one, digits write it and go on to the next. With none in hand − and + go by `usual` seconds.
    struct ClockResult
    {
        int32_t by = 0;     // seconds later (sooner: below 0)
        int32_t typed = -1; // the time written, in seconds of the day; -1: none
    };

    ClockResult clock(std::string_view name, const Box& box, int32_t now, bool seconds, int32_t usual,
                      float size = 17.0f);
    // One line of typed text in `text` (`length` bytes of it in use); true when it changed.
    bool field(std::string_view name, const Box& box, std::span<char> text, size_t& length, std::string_view empty,
               float size = 17.0f);

    // A text of many lines, broken at its words, with its own scrolling: typed, selected, copied as `field`; Enter
    // breaks a line, Escape leaves it. A finger's tap puts the cursor, its drag scrolls, held still it takes a word,
    // and a row of buttons does what the keys do. True when the text changed. Defined in TextArea.cpp.
    bool textArea(std::string_view name, const Box& box, std::span<char> text, size_t& length, std::string_view empty,
                  float size = 17.0f, float lineHeight = 26.0f);

    // The field in which Enter was pressed.
    bool entered(std::string_view name) const
    {
        return entered_ == idOf(name);
    }

    // A list of rows as high as each other. Between beginList and endList the page draws rows first..last (each at
    // row(i)), cut at the list's box.
    struct ListResult
    {
        bool chosen = false;    // another row is it now (or the same pressed again)
        bool tapped = false;    // by the pointer or a finger
        bool activated = false; // pressed twice, or by Enter: do what the row is for
    };

    void beginList(std::string_view name, const Box& box, float rowHeight, size_t count, size_t& chosen, size_t& first,
                   size_t& last);
    Box row(size_t index) const;
    ListResult endList();
    // The list's row brought into view when the page next draws it.
    void show(std::string_view name, size_t index);
    // A list or a text back at its start.
    void toStart(std::string_view name);

    // What the page draws itself in a box that scrolls where `content` is higher: between the two it draws at the
    // height given back, cut at the box. Keys go by two of `lineHeight`; they come to it only when it scrolls.
    float beginScroll(std::string_view name, const Box& box, float content, float lineHeight);
    void endScroll();
    // The same for a box of elements, at most one on a page: the keys go from element to element, and the box follows
    // them (`around`: how much above and below an element is brought into view with it). An element is pressed only
    // where it is seen, and a finger that drags the page over a slider leaves it as it was.
    float beginElements(std::string_view name, const Box& box, float content, float around);

    // A long text in lines of the box's width, scrolled where it is higher.
    void longText(std::string_view name, const Box& box, std::string_view text, float size, float lineHeight,
                  float opacity = 1.0f);

    // What is turned by dragging over the box, a model to look at: drawn by the page. The wheel goes nearer. The keys
    // pass it by until it is taken in hand by Enter: then the arrows turn it, Page Up and Page Down go nearer and
    // farther; Enter and Escape let it go.
    struct TurnResult
    {
        float across = 0.0f; // points to the right
        float down = 0.0f;
        float nearer = 0.0f; // notches of the wheel
        bool inHand = false; // the keys turn it
    };

    TurnResult turntable(std::string_view name, const Box& box);

    // Without an answer.
    float label(float x, float y, std::string_view text, float size, Weight weight = Weight::Regular,
                float opacity = 1.0f, Align align = Align::Left, float widest = 0.0f);
    void panel(const Box& box, float opacity = 0.78f, float radius = 10.0f);
    void line(float x0, float y, float x1);

    // ---- for the program

    // A box of the page in the window's pixels.
    Box inPixels(const Box& box) const
    {
        return {left_ + box.x * unit_, top_ + box.y * unit_, box.w * unit_, box.h * unit_};
    }

    // The field typed into: its place in pixels and the cursor's from its left edge; false: none.
    bool typing(Box& place, float& caret) const;

    // The page down to `bottom` belongs to the field typed into: the system's keyboard, which moves the picture so that
    // the field stays in sight, leaves this above it too. Called after the field.
    void keepWithField(float bottom)
    {
        typingBox_.h = typing_ && bottom > typingBox_.bottom() ? bottom - typingBox_.y : typingBox_.h;
    }

    // It has many lines.
    bool typingLines() const
    {
        return typing_ && typingLines_;
    }

    // The field typed into is let go, as by Escape: the person closed the system's keyboard.
    void leaveField();
    // True once after a text's PASTE: the program answers with the clipboard's words as Input::Kind::Text.
    bool takePaste();
    // Text a field wants on the clipboard since the last call; empty: none.
    std::string_view takeCopied();
    // The element of that name on the page built last: its place in points; false when it is not there or does
    // nothing.
    bool find(std::string_view name, Box& place) const;
    // A place of the layout in the window's pixels.
    void toPixels(float x, float y, float& px, float& py) const;

    // The page's words of the last build, a line for each text.
    std::string_view spoken() const
    {
        return {spoken_.data(), spokenSize_};
    }

    void focus(std::string_view name);
    // The element the keys act on; empty when none was chosen yet.
    bool focused(std::string_view name) const;

    static constexpr float kFinger = 44.0f; // the least a finger hits without looking, in points

private:
    using Id = uint32_t;

    struct Item
    {
        Id id = 0;
        Box box;
        bool usable = true;
        bool scrolled = false; // in the box of elements
    };

    struct Scroll
    {
        Id id = 0;
        float at = 0.0f;
        float speed = 0.0f; // points a second, after a finger let go
        float most = 0.0f;
        size_t wanted = kNone; // a row to bring into view
        uint64_t used = 0;     // the build it was last on
    };

    static constexpr size_t kNone = static_cast<size_t>(-1);
    static constexpr size_t kMaxItems = 256;
    static constexpr size_t kMaxScrolls = 16;
    static constexpr size_t kMaxCopied = 16384;

    static Id idOf(std::string_view name);
    // The element put on the page; true when it takes input. `focus`: keys can come to it.
    bool add(Id id, const Box& box, bool usable);
    // Pressed and let go on it, or by the keys.
    bool pressed(Id id, const Box& box);
    bool over(const Box& box) const;
    // Whether the place is not cut away by the box of elements being built.
    bool inView(float x, float y) const;
    // − and + at the ends of a number's box, and the box: -1 or 1 when one is pressed or goes on held. `each`: the
    // milliseconds between two, 0: fewer and fewer.
    int32_t ends(Id id, const Box& box, bool usable, uint64_t each);
    float endWide(const Box& box) const;
    void ring(Id id, const Box& box, float radius);
    void say(std::string_view text);
    // A label at the size it is drawn with.
    float write(float x, float y, std::string_view text, float size, Weight weight = Weight::Regular,
                float opacity = 1.0f, Align align = Align::Left, float widest = 0.0f);
    Scroll& scrollOf(Id id);
    // The input's part in a scrolled box: the wheel, a finger that drags. Its place after it.
    void scrollBy(Scroll& scroll, const Box& box, float content, bool elements = false);
    void scrollBar(const Scroll& scroll, const Box& box, float content);
    void moveFocus();
    void follow(const Item& item);
    // The words kept for the clipboard; false: too many, or none.
    bool keepCopy(std::string_view words);

    Canvas& canvas_;
    std::span<char> spoken_;
    size_t spokenSize_ = 0;
    float unit_ = 1.0f;
    float left_ = 0.0f;
    float top_ = 0.0f;
    float width_ = 1280.0f;
    float height_ = 720.0f;
    Area area_;
    bool large_ = false;

    Input input_;       // its place in points
    bool used_ = false; // an element took it
    bool enabled_ = true;
    bool moving_ = false;
    bool keys_ = false; // the last input was a key: the element they act on is marked
    uint64_t now_ = 0;
    uint64_t last_ = 0;
    uint64_t builds_ = 0;
    float x_ = -1.0f;
    float y_ = -1.0f;
    float downX_ = 0.0f;
    float downY_ = 0.0f;
    float dragY_ = 0.0f;
    uint64_t dragTime_ = 0;
    bool finger_ = false;
    Id held_ = 0;    // pressed, not let go
    Id dragged_ = 0; // a list a finger moves
    Id bar_ = 0;     // a list whose bar the mouse holds
    Id focus_ = 0;
    uint64_t heldSince_ = 0;
    uint64_t repeated_ = 0;
    Id lastRowList_ = 0;
    size_t lastRow_ = kNone;
    uint64_t lastRowTime_ = 0;

    std::array<Item, kMaxItems> items_{};
    size_t itemCount_ = 0;
    std::array<Scroll, kMaxScrolls> scrolls_{};

    // The list being built.
    struct
    {
        Id id = 0;
        Box box;
        Box clipBefore;
        float rowHeight = 0.0f;
        float content = 0.0f; // the height of all of it
        float at = 0.0f;
        size_t count = 0;
        size_t* chosen = nullptr;
        ListResult result;
    } list_;

    // The box being scrolled.
    struct
    {
        Id id = 0;
        Box box;
        Box clipBefore;
        float content = 0.0f;
        bool usable = false;
        bool elements = false;
    } scrolled_;

    // The box of elements of the page being built.
    struct
    {
        Id id = 0;
        Box box;
        float around = 0.0f;
    } elements_;

    // The pointer pressed on a slider moves it (a finger in a box of elements only once it goes along it).
    bool slides_ = false;

    // What is turned: where the pointer was, and the one the keys turn.
    float turnedX_ = 0.0f;
    float turnedY_ = 0.0f;
    Id inHand_ = 0;

    // The time in hand.
    struct
    {
        Id id = 0;
        size_t part = kNone; // the hours, the minutes, the seconds
        int32_t digit = -1;  // the first digit of two
    } clock_;

    // The number in hand and what is written of it.
    struct
    {
        Id id = 0;
        int32_t value = 0;
        int32_t digits = 0;
        bool minus = false;
    } number_;

    // Written in a number the page builds after the one that was pressed: it takes it when it comes.
    struct
    {
        Id id = 0;
        int32_t value = 0;
    } written_;

    // The field typed into.
    size_t caret_ = 0;
    size_t anchor_ = 0; // the selection's other end
    float fieldShift_ = 0.0f;
    Box typingBox_;
    float typingCaret_ = 0.0f;
    bool typing_ = false;
    bool typingLines_ = false;
    bool pasteWanted_ = false;
    Id entered_ = 0;
    Id typedInto_ = 0; // the field of the build before
    // The text of many lines typed into.
    float areaColumn_ = -1.0f; // where up and down keep to; less than 0: where the cursor is
    uint64_t areaPressed_ = 0;
    size_t areaPlace_ = 0;
    bool selecting_ = false; // a finger held still, its drag selects
    std::array<char, kMaxCopied> copied_{};
    size_t copiedSize_ = 0;
};

} // namespace reborn::ui
